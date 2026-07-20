var hueApi = require("./hue_api");

var COMMAND_BOOT = 1;
var COMMAND_RETRY = 2;
var COMMAND_TOGGLE = 3;
var COMMAND_SELECT_ROOM = 4;
var COMMAND_ACTIVATE_SCENE = 5;
var COMMAND_BRIGHTNESS = 6;

var STATE_STARTING = 0;
var STATE_SEARCHING = 1;
var STATE_PRESS_LINK = 2;
var STATE_CONNECTING = 3;
var STATE_SYNCING = 4;
var STATE_READY = 5;
var STATE_ERROR = 6;

var MAX_ROOMS = 8;
var MAX_SCENES = 16;
var SEARCH_TIMEOUT_MS = 10000;
var LOAD_TIMEOUT_MS = 10000;

function create(options) {
  var api = options.api;
  var storage = options.storage;
  var transport = options.transport;
  var later = options.setTimeout;
  var cancelLater = options.clearTimeout;
  var running = false;
  var pairingTimer = null;
  var searchTimer = null;
  var searchGeneration = 0;
  var loadTimer = null;
  var loadGeneration = 0;
  var model = null;

  function cancelSearchTimer() {
    if (!searchTimer) return;
    cancelLater(searchTimer);
    searchTimer = null;
  }

  function cancelLoadTimer() {
    if (!loadTimer) return;
    cancelLater(loadTimer);
    loadTimer = null;
  }

  function beginLoadTimeout(status) {
    var generation = ++loadGeneration;
    cancelLoadTimer();
    loadTimer = later(function () {
      loadTimer = null;
      if (!running || generation !== loadGeneration) return;
      fail(status, new Error("bridge load timed out"));
    }, LOAD_TIMEOUT_MS);
    return generation;
  }

  function sendState(state, status, extra) {
    var message = extra || {};
    message.STATE = state;
    message.STATUS_TEXT = status || "";
    transport.send(message);
  }

  function fail(status, error) {
    cancelSearchTimer();
    cancelLoadTimer();
    if (pairingTimer) {
      cancelLater(pairingTimer);
      pairingTimer = null;
    }
    running = false;
    searchGeneration++;
    loadGeneration++;
    console.log("Hueble: " + status + ": " +
                (error && error.message ? error.message : "unknown"));
    sendState(STATE_ERROR, status, {
      ERROR_CODE: error && error.status ? error.status : 0
    });
  }

  function isBridgePro(bridge, info) {
    var modelId = String((info && (info.modelid || info.modelId)) ||
                         bridge.modelId || "").toUpperCase();
    var name = String((info && (info.name || info.productName)) ||
                      bridge.name || "").toLowerCase();
    return modelId === "BSB003" || name.indexOf("bridge pro") >= 0;
  }

  function unsupportedBridge() {
    var error = new Error("Hue Bridge Pro requires trusted HTTPS");
    error.status = 426;
    error.unsupported = true;
    fail("Bridge Pro won't work\nRequires HTTPS", error);
  }

  function selectedRoomIndex(rooms) {
    var selectedId = storage.selectedRoomId();
    for (var index = 0; index < rooms.length; index++)
      if (rooms[index].id === selectedId) return index;
    return 0;
  }

  function sendScene(scene, index) {
    var message = {
      SCENE_INDEX: index,
      SCENE_NAME: scene.name,
      SCENE_ROOM_INDEX: scene.roomIndex,
      SCENE_ACTIVE: scene.active ? 1 : 0,
      SCENE_COLOR_COUNT: scene.colors.length
    };
    for (var color = 0; color < scene.colors.length && color < 4; color++)
      message["SCENE_COLOR_" + color] = scene.colors[color];
    transport.send(message);
  }

  function updateActiveScenes(target) {
    if (!target || !target.v1Lights) return [];
    var previous = target.scenes.map(function (scene) { return scene.active; });
    hueApi.inferV1ActiveScenes(target.scenes, target.v1Lights);
    var changed = [];
    target.scenes.forEach(function (scene, index) {
      if (scene.active !== previous[index]) changed.push(index);
    });
    return changed;
  }

  function hydrateScenePreviews(credentials, target, predicate, notify,
                                callback) {
    if (!api.sceneDetails || !target || !target.v1Lights) {
      if (callback) callback();
      return;
    }
    var indices = [];
    target.scenes.forEach(function (scene, index) {
      if (!scene.v1DetailsLoaded && (!predicate || predicate(scene)))
        indices.push(index);
    });
    if (!indices.length) {
      if (callback) callback();
      return;
    }
    var cursor = 0;
    var active = 0;
    var remaining = indices.length;
    function finishOne(index, error, detail) {
      active--;
      var scene = target.scenes[index];
      if (!error && scene) {
        scene.v1DetailsLoaded = true;
        scene.v1Lightstates = detail && detail.lightstates || {};
        scene.colors = hueApi.v1ScenePreviewColors(detail || {});
        var changed = updateActiveScenes(target);
        if (notify && model === target) {
          var sent = {};
          sendScene(scene, index);
          sent[index] = true;
          changed.forEach(function (changedIndex) {
            if (!sent[changedIndex])
              sendScene(target.scenes[changedIndex], changedIndex);
          });
        }
      }
      remaining--;
      if (!remaining) {
        if (callback) callback();
        return;
      }
      pump();
    }
    function pump() {
      while (active < 3 && cursor < indices.length) {
        (function (index) {
          active++;
          api.sceneDetails(credentials, target.scenes[index].id,
            function (error, detail) { finishOne(index, error, detail); });
        })(indices[cursor++]);
      }
    }
    pump();
  }

  function enrichScenePreviews(credentials, target) {
    hydrateScenePreviews(credentials, target, null, true);
  }

  function sendSnapshot(snapshotState) {
    if (!model) return;
    transport.clear();
    sendState(snapshotState === undefined ? STATE_SYNCING : snapshotState,
              snapshotState === STATE_CONNECTING ? "Bridge connected" :
              "Sending rooms", {
      ROOM_COUNT: model.rooms.length,
      SCENE_COUNT: model.scenes.length,
      SELECTED_ROOM: model.selectedRoom
    });
    model.rooms.forEach(function (room, index) {
      transport.send({
        ROOM_INDEX: index,
        ROOM_NAME: room.name,
        ROOM_ON: room.on ? 1 : 0,
        ROOM_BRIGHTNESS: room.brightness
      });
    });
    model.scenes.forEach(sendScene);
    sendState(STATE_READY, "Ready", {SELECTED_ROOM: model.selectedRoom});
  }

  function loadResources(credentials, callback) {
    api.resources(credentials, function (error, response) {
      if (error) return callback(error);
      var parsed = hueApi.parseResources(response);
      parsed.rooms = parsed.rooms.slice(0, MAX_ROOMS);
      parsed.scenes = parsed.scenes.filter(function (scene) {
        return scene.roomIndex < parsed.rooms.length;
      }).slice(0, MAX_SCENES);
      if (!parsed.rooms.length) {
        var emptyError = new Error("empty resource list");
        emptyError.noRooms = true;
        return callback(emptyError);
      }
      parsed.selectedRoom = selectedRoomIndex(parsed.rooms);
      storage.setSelectedRoomId(parsed.rooms[parsed.selectedRoom].id);
      // The remembered room is the first screen the user sees. Resolve its
      // v1 scene definitions before READY so neither its active marker nor its
      // gradient visibly changes a moment after launch. Other rooms continue
      // hydrating in the background.
      hydrateScenePreviews(credentials, parsed, function (scene) {
        return scene.roomIndex === parsed.selectedRoom;
      }, false, function () { callback(null, parsed); });
    });
  }

  function setActiveScene(roomIndex, sceneIndex) {
    if (!model) return;
    model.scenes.forEach(function (scene, index) {
      if (scene.roomIndex !== roomIndex) return;
      var next = index === sceneIndex;
      if (scene.active === next) return;
      scene.active = next;
      sendScene(scene, index);
    });
  }

  function failLoad(error) {
    if (error && error.status === 403) storage.clearApplicationKey();
    fail(error && error.noRooms ? "No Hue rooms found" :
         error && error.status === 403 ? "Pairing expired" :
         "Can't reach the bridge", error);
  }

  function sync(credentials) {
    sendState(STATE_SYNCING, "Loading your home");
    var generation = beginLoadTimeout("Can't reach the bridge");
    loadResources(credentials, function (error, parsed) {
      if (!running || generation !== loadGeneration) return;
      cancelLoadTimer();
      if (error) return failLoad(error);
      model = parsed;
      running = false;
      sendSnapshot(STATE_SYNCING);
      enrichScenePreviews(credentials, model);
    });
  }

  function syncDuringConnectionAnimation(credentials) {
    var animationDone = false;
    var loadDone = false;
    var spinnerShown = false;
    var loadError = null;
    var loadedModel = null;
    var generation = beginLoadTimeout("Can't load your home");

    function finishIfReady() {
      if (!animationDone || !loadDone) return;
      if (loadError) return failLoad(loadError);
      model = loadedModel;
      running = false;
      sendSnapshot(spinnerShown ? STATE_SYNCING : STATE_CONNECTING);
      enrichScenePreviews(credentials, model);
    }

    sendState(STATE_CONNECTING, "Bridge connected");
    loadResources(credentials, function (error, parsed) {
      if (!running || generation !== loadGeneration) return;
      cancelLoadTimer();
      loadDone = true;
      loadError = error;
      loadedModel = parsed;
      finishIfReady();
    });
    pairingTimer = later(function () {
      pairingTimer = null;
      animationDone = true;
      if (!loadDone) {
        spinnerShown = true;
        sendState(STATE_SYNCING, "Loading your home");
      }
      finishIfReady();
    }, 1600);
  }

  function beginPairing(bridge) {
    var attempts = 0;
    sendState(STATE_PRESS_LINK, "Waiting for the bridge", {
      BRIDGE_NAME: bridge.id || "Hue Bridge"
    });

    function attempt() {
      pairingTimer = null;
      attempts++;
      api.createApplicationKey(bridge.address, function (error, key) {
        if (!error && key) {
          storage.setApplicationKey(key);
          syncDuringConnectionAnimation(storage.credentials());
          return;
        }
        if (error && error.linkRequired && attempts < 30) {
          pairingTimer = later(attempt, 1500);
          return;
        }
        fail(error && error.linkRequired ? "Button wasn't pressed" :
             "Bridge pairing failed", error);
      });
    }
    pairingTimer = later(attempt, 700);
  }

  function discoverAndPair() {
    var generation = ++searchGeneration;
    sendState(STATE_SEARCHING, "Checking your Wi-Fi");
    cancelSearchTimer();
    cancelLoadTimer();
    loadGeneration++;
    searchTimer = later(function () {
      searchTimer = null;
      if (!running || generation !== searchGeneration) return;
      fail("No Hue Bridge found", new Error("discovery timed out"));
    }, SEARCH_TIMEOUT_MS);
    api.discover(function (error, bridges) {
      if (!running || generation !== searchGeneration) return;
      if (error) return fail("Couldn't search this Wi-Fi", error);
      if (!bridges.length)
        return fail("No Hue Bridge found", new Error("no bridges"));
      var saved = storage.credentials();
      var bridge = bridges[0];
      bridges.forEach(function (candidate) {
        if (saved.bridgeId && candidate.id === saved.bridgeId) bridge = candidate;
      });
      if (isBridgePro(bridge)) return unsupportedBridge();

      function pair() {
        if (!running || generation !== searchGeneration) return;
        cancelSearchTimer();
        storage.setBridge(bridge);
        beginPairing(bridge);
      }

      if (!api.bridgeInfo) return pair();
      api.bridgeInfo(bridge.address, function (infoError, info) {
        if (!running || generation !== searchGeneration) return;
        if (isBridgePro(bridge, info)) return unsupportedBridge();
        if (infoError)
          return fail("Bridge unavailable\nPro isn't supported", infoError);
        pair();
      });
    });
  }

  function start(force) {
    if (running && !force) return;
    if (pairingTimer) {
      cancelLater(pairingTimer);
      pairingTimer = null;
    }
    cancelSearchTimer();
    running = true;
    var credentials = storage.credentials();
    if (credentials.address && credentials.applicationKey) {
      sync(credentials);
    } else {
      discoverAndPair();
    }
  }

  function actionResult(requestId, success, roomIndex) {
    var message = {
      REQUEST_ID: requestId,
      ACTION_RESULT: success ? 1 : -1
    };
    if (model && roomIndex >= 0 && roomIndex < model.rooms.length) {
      message.ROOM_INDEX = roomIndex;
      message.ROOM_ON = model.rooms[roomIndex].on ? 1 : 0;
      message.ROOM_BRIGHTNESS = model.rooms[roomIndex].brightness;
    }
    transport.send(message);
  }

  function toggleRoom(index, requestId) {
    if (!model || !model.rooms[index]) return actionResult(requestId, false, -1);
    var room = model.rooms[index];
    var next = !room.on;
    api.setGroupedLight(storage.credentials(), room.groupedLightId,
      {on: {on: next}}, function (error) {
        if (!error) {
          room.on = next;
          setActiveScene(index, -1);
        }
        actionResult(requestId, !error, index);
      });
  }

  function activateScene(index, requestId) {
    if (!model || !model.scenes[index]) return actionResult(requestId, false, -1);
    var scene = model.scenes[index];
    api.recallScene(storage.credentials(), scene.id,
      model.rooms[scene.roomIndex].groupedLightId, function (error) {
      if (!error && model.rooms[scene.roomIndex]) {
        model.rooms[scene.roomIndex].on = true;
        setActiveScene(scene.roomIndex, index);
      }
      actionResult(requestId, !error, scene.roomIndex);
      if (!error && api.resources) {
        later(function () {
          api.resources(storage.credentials(), function (readError, snapshot) {
            if (readError || !model || !model.scenes[index]) return;
            var room = model.rooms[scene.roomIndex];
            scene.colors = hueApi.v1RoomPreviewColors(
              snapshot, room.lightIds || []);
            sendScene(scene, index);
          });
        }, 350);
      }
      });
  }

  function setBrightness(index, value, requestId) {
    if (!model || !model.rooms[index]) return actionResult(requestId, false, -1);
    var room = model.rooms[index];
    var level = Math.max(1, Math.min(100, Math.round(value)));
    api.setGroupedLight(storage.credentials(), room.groupedLightId,
      {on: {on: true}, dimming: {brightness: level}}, function (error) {
        if (!error) {
          room.on = true;
          room.brightness = level;
          setActiveScene(index, -1);
        }
        actionResult(requestId, !error, index);
      });
  }

  return {
    phoneReady: function () {
      sendState(STATE_STARTING, "Phone connected");
    },
    handleCommand: function (command, requestId, value) {
      if (command === COMMAND_BOOT) {
        if (model) sendSnapshot(STATE_SYNCING);
        else start(false);
      } else if (command === COMMAND_RETRY) {
        start(true);
      } else if (command === COMMAND_TOGGLE) {
        toggleRoom(value, requestId);
      } else if (command === COMMAND_SELECT_ROOM) {
        if (model && model.rooms[value]) {
          model.selectedRoom = value;
          storage.setSelectedRoomId(model.rooms[value].id);
          transport.send({SELECTED_ROOM: value, ACTION_RESULT: 1,
                          REQUEST_ID: requestId});
        }
      } else if (command === COMMAND_ACTIVATE_SCENE) {
        activateScene(value, requestId);
      } else if (command === COMMAND_BRIGHTNESS) {
        setBrightness(model ? model.selectedRoom : -1, value, requestId);
      }
    },
    start: start
  };
}

module.exports = { create: create };
