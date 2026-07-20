var DISCOVERY_URL = "https://discovery.meethue.com/";

function apiError(message, status, detail) {
  var error = new Error(message);
  error.status = status || 0;
  error.detail = detail || null;
  return error;
}

function parseJson(value) {
  try { return JSON.parse(value); }
  catch (error) { throw apiError("Invalid JSON from Hue", 0, error); }
}

function create(options) {
  options = options || {};
  var Xhr = options.XMLHttpRequest ||
            (typeof XMLHttpRequest !== "undefined" ? XMLHttpRequest : null);

  function request(method, url, headers, body, callback) {
    if (!Xhr) return callback(apiError("XMLHttpRequest unavailable"));
    var xhr = new Xhr();
    var complete = false;
    function finish(error, value) {
      if (complete) return;
      complete = true;
      callback(error, value);
    }
    xhr.open(method, url, true);
    Object.keys(headers || {}).forEach(function (name) {
      xhr.setRequestHeader(name, headers[name]);
    });
    xhr.onload = function () {
      var value;
      try { value = parseJson(xhr.responseText || "null"); }
      catch (error) { return finish(error); }
      if (xhr.status < 200 || xhr.status >= 300)
        return finish(apiError("Hue request failed", xhr.status, value));
      finish(null, value);
    };
    xhr.onerror = function () {
      finish(apiError("Could not reach Hue", xhr.status));
    };
    xhr.ontimeout = function () {
      finish(apiError("Hue request timed out", xhr.status));
    };
    xhr.timeout = 10000;
    xhr.send(body === undefined || body === null ? null : JSON.stringify(body));
  }

  function bridgeHeaders(key) {
    return {
      "Content-Type": "application/json",
      "hue-application-key": key
    };
  }

  function bridgeBase(address) {
    // PebbleKit JS cannot install or pin Hue's private root-bridge CA. The v1
    // local API remains available over HTTP on compatible bridges, so keep the
    // entire client-only path there instead of failing TLS before Hue can
    // return its link-button response.
    return String(address || "").replace(/^https:\/\//, "http://");
  }

  function v1Error(value) {
    if (!Array.isArray(value)) return null;
    for (var index = 0; index < value.length; index++) {
      if (!value[index] || !value[index].error) continue;
      var detail = value[index].error;
      return apiError(detail.description || "Hue request failed",
                      detail.type === 1 ? 403 : 0, detail);
    }
    return null;
  }

  return {
    discover: function (callback) {
      request("GET", DISCOVERY_URL, {}, null, function (error, value) {
        if (error) return callback(error);
        var bridges = (Array.isArray(value) ? value : []).map(function (bridge) {
          return {
            id: bridge.id || "",
            address: "http://" + bridge.internalipaddress,
            modelId: bridge.modelid || bridge.modelId || "",
            name: bridge.productName || bridge.name || "",
            port: bridge.port || 0
          };
        }).filter(function (bridge) { return bridge.address !== "http://undefined"; });
        callback(null, bridges);
      });
    },
    bridgeInfo: function (address, callback) {
      // /api/config is available before pairing on HTTP-capable bridges and
      // includes modelid. Bridge Pro redirects this request to HTTPS, which
      // PebbleKit JS cannot complete because it cannot trust Hue's private CA.
      request("GET", bridgeBase(address) + "/api/config", {}, null, callback);
    },
    createApplicationKey: function (address, callback) {
      request("POST", bridgeBase(address) + "/api",
        {"Content-Type": "application/json"}, {
        devicetype: "hueble#pebble"
      }, function (error, value) {
        if (error) return callback(error);
        var item = Array.isArray(value) && value.length ? value[0] : null;
        if (item && item.success && item.success.username)
          return callback(null, item.success.username);
        if (item && item.error && item.error.type === 101) {
          var linkError = apiError("Link button not pressed", 0, item.error);
          linkError.linkRequired = true;
          return callback(linkError);
        }
        callback(apiError("Bridge rejected pairing", 0, value));
      });
    },
    resources: function (credentials, callback) {
      request("GET", bridgeBase(credentials.address) + "/api/" +
        encodeURIComponent(credentials.applicationKey), {}, null,
        function (error, value) {
          if (error) return callback(error);
          callback(v1Error(value), value);
        });
    },
    sceneDetails: function (credentials, id, callback) {
      request("GET", bridgeBase(credentials.address) + "/api/" +
        encodeURIComponent(credentials.applicationKey) + "/scenes/" +
        encodeURIComponent(id), {}, null,
        function (error, value) {
          if (error) return callback(error);
          callback(v1Error(value), value);
        });
    },
    setGroupedLight: function (credentials, id, body, callback) {
      var action = {};
      if (body.on && body.on.on !== undefined) action.on = !!body.on.on;
      if (body.dimming && body.dimming.brightness !== undefined) {
        action.bri = Math.max(1, Math.min(254,
          Math.round(body.dimming.brightness * 254 / 100)));
      }
      request("PUT", bridgeBase(credentials.address) + "/api/" +
        encodeURIComponent(credentials.applicationKey) + "/groups/" +
        encodeURIComponent(id) + "/action",
        {"Content-Type": "application/json"}, action,
        function (error, value) {
          if (error) return callback(error);
          callback(v1Error(value), value);
        });
    },
    recallScene: function (credentials, id, groupId, callback) {
      request("PUT", bridgeBase(credentials.address) + "/api/" +
        encodeURIComponent(credentials.applicationKey) + "/groups/" +
        encodeURIComponent(groupId) + "/action",
        {"Content-Type": "application/json"}, {scene: id},
        function (error, value) {
          if (error) return callback(error);
          callback(v1Error(value), value);
        });
    }
  };
}

function byName(left, right) {
  return left.name.toLowerCase() < right.name.toLowerCase() ? -1 :
         left.name.toLowerCase() > right.name.toLowerCase() ? 1 : 0;
}

function clamp(value, minimum, maximum) {
  return Math.max(minimum, Math.min(maximum, value));
}

function rgbValue(red, green, blue) {
  return (clamp(Math.round(red), 0, 255) << 16) |
         (clamp(Math.round(green), 0, 255) << 8) |
          clamp(Math.round(blue), 0, 255);
}

// Convert Hue's CIE xy values into a compact sRGB preview color. This is a
// representative scene swatch, not an attempt to emulate a particular lamp's
// gamut on the watch.
function xyToRgb(xy, brightness) {
  if (!xy || !(xy.x > 0) || !(xy.y > 0)) return null;
  var level = clamp(brightness === undefined ? 70 : brightness, 20, 100) / 100;
  var x = xy.x;
  var y = xy.y;
  var z = 1 - x - y;
  var X = level / y * x;
  var Y = level;
  var Z = level / y * z;
  var red = X * 1.656492 - Y * 0.354851 - Z * 0.255038;
  var green = -X * 0.707196 + Y * 1.655397 + Z * 0.036152;
  var blue = X * 0.051713 - Y * 0.121364 + Z * 1.011530;
  var maximum = Math.max(red, green, blue);
  if (maximum > 1) {
    red /= maximum;
    green /= maximum;
    blue /= maximum;
  }
  function gamma(value) {
    value = Math.max(0, value);
    return value <= 0.0031308 ? 12.92 * value :
           1.055 * Math.pow(value, 1 / 2.4) - 0.055;
  }
  return rgbValue(gamma(red) * 255, gamma(green) * 255,
                  gamma(blue) * 255);
}

function mirekToRgb(mirek) {
  if (!(mirek > 0)) return null;
  var amount = clamp((mirek - 153) / (454 - 153), 0, 1);
  // Cool daylight to warm candlelight. Pebble's 64-color quantization does the
  // final reduction, so a simple stable interpolation is preferable here.
  return rgbValue(210 + 45 * amount, 235 - 55 * amount,
                  255 - 165 * amount);
}

function hueSatToRgb(hue, saturation, brightness) {
  if (hue === undefined || saturation === undefined) return null;
  var h = ((hue % 65536) + 65536) % 65536 * 6 / 65536;
  var s = clamp(saturation, 0, 254) / 254;
  var v = clamp(brightness === undefined ? 178 : brightness, 1, 254) / 254;
  var sector = Math.floor(h);
  var fraction = h - sector;
  var p = v * (1 - s);
  var q = v * (1 - s * fraction);
  var t = v * (1 - s * (1 - fraction));
  var channels = sector === 0 ? [v, t, p] :
                 sector === 1 ? [q, v, p] :
                 sector === 2 ? [p, v, t] :
                 sector === 3 ? [p, q, v] :
                 sector === 4 ? [t, p, v] : [v, p, q];
  return rgbValue(channels[0] * 255, channels[1] * 255,
                  channels[2] * 255);
}

function scenePreviewColors(scene) {
  var colors = [];
  function add(color) {
    if (color === null || color === undefined) return;
    for (var index = 0; index < colors.length; index++)
      if (colors[index] === color) return;
    if (colors.length < 4) colors.push(color);
  }
  function brightness(item) {
    return item && item.dimming && item.dimming.brightness !== undefined ?
           item.dimming.brightness : 70;
  }
  var palette = scene.palette || {};
  (palette.color || []).forEach(function (item) {
    add(xyToRgb(item.color && item.color.xy, brightness(item)));
  });
  (palette.color_temperature || []).forEach(function (item) {
    add(mirekToRgb(item.color_temperature && item.color_temperature.mirek));
  });
  if (!colors.length) (scene.actions || []).forEach(function (entry) {
    var action = entry.action || {};
    add(xyToRgb(action.color && action.color.xy, brightness(action)));
    add(mirekToRgb(action.color_temperature &&
                   action.color_temperature.mirek));
  });
  return colors;
}

function v1ScenePreviewColors(scene) {
  var colors = [];
  function add(color) {
    if (color === null || color === undefined) return;
    for (var index = 0; index < colors.length; index++)
      if (colors[index] === color) return;
    if (colors.length < 4) colors.push(color);
  }
  var states = scene.lightstates || {};
  Object.keys(states).forEach(function (id) {
    var state = states[id] || {};
    var brightness = state.bri === undefined ? 70 : state.bri * 100 / 254;
    if (Array.isArray(state.xy) && state.xy.length >= 2)
      add(xyToRgb({x: state.xy[0], y: state.xy[1]}, brightness));
    else if (state.ct) add(mirekToRgb(state.ct));
    else if (state.hue !== undefined && state.sat !== undefined)
      add(hueSatToRgb(state.hue, state.sat, state.bri));
    else if (state.bri !== undefined) {
      // Dimmable-only lights have no color data. A brightness-scaled neutral
      // swatch is more truthful (and more useful) than a missing-gradient
      // placeholder.
      var level = 55 + state.bri * 200 / 254;
      add(rgbValue(level, level, level));
    }
  });
  return colors;
}

function circularDistance(left, right, period) {
  var difference = Math.abs(left - right) % period;
  return Math.min(difference, period - difference);
}

// V1 does not expose a scene status resource. Infer a static active scene by
// comparing the scene's stored light states with the bridge's live states.
// Small tolerances account for bridge rounding without treating a manually
// adjusted room as though it were still on a scene.
function v1SceneMatchScore(scene, lights) {
  var expectedLights = scene &&
    (scene.v1Lightstates || scene.lightstates) || {};
  var ids = Object.keys(expectedLights);
  if (!ids.length) return null;
  var score = 0;
  for (var index = 0; index < ids.length; index++) {
    var expected = expectedLights[ids[index]] || {};
    var light = lights && lights[String(ids[index])];
    var actual = light && light.state;
    if (!actual || actual.reachable === false) return null;
    if (expected.on !== undefined && !!expected.on !== !!actual.on) return null;
    // Color and brightness values are retained by Hue while a light is off,
    // so power is the only meaningful comparison for an off scene light.
    if (expected.on === false) continue;
    if (expected.bri !== undefined) {
      var briDifference = Math.abs(expected.bri - actual.bri);
      if (actual.bri === undefined || briDifference > 3) return null;
      score += briDifference;
    }
    if (Array.isArray(expected.xy) && expected.xy.length >= 2) {
      if (!Array.isArray(actual.xy) || actual.xy.length < 2 ||
          (actual.colormode && actual.colormode !== "xy")) return null;
      var xDifference = Math.abs(expected.xy[0] - actual.xy[0]);
      var yDifference = Math.abs(expected.xy[1] - actual.xy[1]);
      if (xDifference > 0.012 || yDifference > 0.012) return null;
      score += Math.round((xDifference + yDifference) * 1000);
    } else if (expected.ct !== undefined) {
      var ctDifference = Math.abs(expected.ct - actual.ct);
      if (actual.ct === undefined || ctDifference > 5 ||
          (actual.colormode && actual.colormode !== "ct")) return null;
      score += ctDifference;
    } else if (expected.hue !== undefined || expected.sat !== undefined) {
      var hueDifference = expected.hue === undefined ? 0 :
        circularDistance(expected.hue, actual.hue, 65536);
      var satDifference = expected.sat === undefined ? 0 :
        Math.abs(expected.sat - actual.sat);
      if ((expected.hue !== undefined && actual.hue === undefined) ||
          (expected.sat !== undefined && actual.sat === undefined) ||
          hueDifference > 800 || satDifference > 5 ||
          (actual.colormode && actual.colormode !== "hs")) return null;
      score += Math.round(hueDifference / 100) + satDifference;
    }
    if (expected.effect !== undefined && expected.effect !== actual.effect)
      return null;
  }
  return score;
}

function inferV1ActiveScenes(scenes, lights) {
  var bestByRoom = {};
  (scenes || []).forEach(function (scene, index) {
    scene.active = false;
    var score = v1SceneMatchScore(scene, lights);
    if (score === null) return;
    var best = bestByRoom[scene.roomIndex];
    if (!best || score < best.score)
      bestByRoom[scene.roomIndex] = {index: index, score: score};
  });
  Object.keys(bestByRoom).forEach(function (room) {
    scenes[bestByRoom[room].index].active = true;
  });
}

function v1RoomPreviewColors(response, lightIds) {
  var lightstates = {};
  var lights = response && response.lights ? response.lights : {};
  (lightIds || []).forEach(function (id) {
    var light = lights[String(id)];
    if (light && light.state && light.state.on !== false)
      lightstates[String(id)] = light.state;
  });
  return v1ScenePreviewColors({lightstates: lightstates});
}

function parseV1Resources(response) {
  var groups = response && response.groups ? response.groups : {};
  var rooms = Object.keys(groups).filter(function (id) {
    return groups[id] && groups[id].type === "Room";
  }).map(function (id) {
    var group = groups[id];
    var state = group.state || {};
    var action = group.action || {};
    return {
      id: id,
      groupedLightId: id,
      lightIds: group.lights || [],
      name: group.name || "Room",
      on: state.any_on !== undefined ? !!state.any_on : !!action.on,
      brightness: Math.round((action.bri || 0) * 100 / 254)
    };
  }).sort(byName);

  var roomIndex = {};
  rooms.forEach(function (room, index) { roomIndex[room.id] = index; });
  var sourceScenes = response && response.scenes ? response.scenes : {};
  var scenes = Object.keys(sourceScenes).filter(function (id) {
    var scene = sourceScenes[id];
    return scene && scene.group !== undefined &&
           roomIndex[String(scene.group)] !== undefined;
  }).map(function (id) {
    var scene = sourceScenes[id];
    var roomId = String(scene.group);
    return {
      id: id,
      roomId: roomId,
      roomIndex: roomIndex[roomId],
      name: scene.name || "Scene",
      active: false,
      colors: v1ScenePreviewColors(scene),
      v1Lightstates: scene.lightstates || {},
      v1DetailsLoaded: scene.lightstates !== undefined
    };
  }).sort(byName);
  var lights = response && response.lights ? response.lights : {};
  inferV1ActiveScenes(scenes, lights);
  return {rooms: rooms, scenes: scenes, v1Lights: lights};
}

function parseResources(response) {
  if (response && !Array.isArray(response.data) && response.groups)
    return parseV1Resources(response);
  var data = response && Array.isArray(response.data) ? response.data : [];
  var grouped = {};
  data.forEach(function (resource) {
    if (resource.type === "grouped_light") grouped[resource.id] = resource;
  });

  var rooms = data.filter(function (resource) {
    return resource.type === "room";
  }).map(function (room) {
    var service = (room.services || []).filter(function (candidate) {
      return candidate.rtype === "grouped_light";
    })[0];
    var light = service ? grouped[service.rid] : null;
    return {
      id: room.id,
      groupedLightId: service ? service.rid : "",
      name: room.metadata && room.metadata.name ? room.metadata.name : "Room",
      on: !!(light && light.on && light.on.on),
      brightness: light && light.dimming ?
                  Math.round(light.dimming.brightness || 0) : 0
    };
  }).filter(function (room) { return !!room.groupedLightId; }).sort(byName);

  var roomIndex = {};
  rooms.forEach(function (room, index) { roomIndex[room.id] = index; });
  var scenes = data.filter(function (resource) {
    return resource.type === "scene" && resource.group &&
           roomIndex[resource.group.rid] !== undefined;
  }).map(function (scene) {
    return {
      id: scene.id,
      roomId: scene.group.rid,
      roomIndex: roomIndex[scene.group.rid],
      name: scene.metadata && scene.metadata.name ? scene.metadata.name : "Scene",
      active: !!(scene.status && scene.status.active &&
                 scene.status.active !== "inactive"),
      colors: scenePreviewColors(scene)
    };
  }).sort(byName);
  return { rooms: rooms, scenes: scenes };
}

module.exports = {
  create: create,
  parseResources: parseResources,
  v1ScenePreviewColors: v1ScenePreviewColors,
  v1RoomPreviewColors: v1RoomPreviewColors,
  v1SceneMatchScore: v1SceneMatchScore,
  inferV1ActiveScenes: inferV1ActiveScenes
};
