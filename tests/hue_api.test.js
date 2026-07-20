const test = require("node:test");
const assert = require("node:assert/strict");

const hueApi = require("../src/pkjs/hue_api");

test("reads the unauthenticated bridge model over HTTP", () => {
  let openedUrl = "";
  function MockXhr() {}
  MockXhr.prototype.open = function (method, url) {
    assert.equal(method, "GET");
    openedUrl = url;
  };
  MockXhr.prototype.setRequestHeader = function () {};
  MockXhr.prototype.send = function () {
    this.status = 200;
    this.responseText = JSON.stringify({modelid: "BSB002"});
    this.onload();
  };

  const api = hueApi.create({XMLHttpRequest: MockXhr});
  api.bridgeInfo("https://192.168.1.2", (error, info) => {
    assert.equal(error, null);
    assert.equal(info.modelid, "BSB002");
  });
  assert.equal(openedUrl, "http://192.168.1.2/api/config");
});

test("maps Hue rooms, grouped lights, and scenes", () => {
  const parsed = hueApi.parseResources({data: [
    {
      id: "room-bedroom",
      type: "room",
      metadata: {name: "Bedroom"},
      services: [{rid: "group-bedroom", rtype: "grouped_light"}]
    },
    {
      id: "group-bedroom",
      type: "grouped_light",
      on: {on: true},
      dimming: {brightness: 54.6}
    },
    {
      id: "scene-relax",
      type: "scene",
      metadata: {name: "Relax"},
      group: {rid: "room-bedroom", rtype: "room"}
    }
  ]});

  assert.deepEqual(parsed.rooms, [{
    id: "room-bedroom",
    groupedLightId: "group-bedroom",
    name: "Bedroom",
    on: true,
    brightness: 55
  }]);
  assert.deepEqual(parsed.scenes, [{
    id: "scene-relax",
    roomId: "room-bedroom",
    roomIndex: 0,
    name: "Relax",
    active: false,
    colors: []
  }]);
});

test("derives scene preview colors from Hue palette data", () => {
  const parsed = hueApi.parseResources({data: [
    {
      id: "room-bedroom",
      type: "room",
      metadata: {name: "Bedroom"},
      services: [{rid: "group-bedroom", rtype: "grouped_light"}]
    },
    {id: "group-bedroom", type: "grouped_light"},
    {
      id: "scene-relax",
      type: "scene",
      metadata: {name: "Relax"},
      group: {rid: "room-bedroom", rtype: "room"},
      status: {active: "static"},
      palette: {
        color: [
          {color: {xy: {x: 0.55, y: 0.40}}, dimming: {brightness: 60}},
          {color: {xy: {x: 0.25, y: 0.20}}, dimming: {brightness: 70}}
        ],
        color_temperature: [
          {color_temperature: {mirek: 350}, dimming: {brightness: 50}}
        ]
      }
    }
  ]});

  assert.equal(parsed.scenes[0].active, true);
  assert.equal(parsed.scenes[0].colors.length, 3);
  parsed.scenes[0].colors.forEach(color => {
    assert.equal(Number.isInteger(color), true);
    assert.ok(color >= 0 && color <= 0xffffff);
  });
});

test("ignores scenes outside a discovered room", () => {
  const parsed = hueApi.parseResources({data: [{
    id: "scene-zone",
    type: "scene",
    metadata: {name: "Everywhere"},
    group: {rid: "zone-home", rtype: "zone"}
  }]});
  assert.equal(parsed.rooms.length, 0);
  assert.equal(parsed.scenes.length, 0);
});

test("maps Hue v1 rooms and scenes for the client-only HTTP path", () => {
  const parsed = hueApi.parseResources({
    groups: {
      "2": {
        name: "Bedroom",
        type: "Room",
        state: {any_on: true},
        action: {on: true, bri: 157}
      },
      "3": {name: "Upstairs", type: "Zone", action: {on: true, bri: 200}}
    },
    scenes: {
      "scene-relax": {
        name: "Relax",
        group: "2",
        lightstates: {
          "1": {on: true, bri: 180, xy: [0.55, 0.4]},
          "2": {on: true, bri: 100, ct: 350}
        }
      },
      "scene-zone": {name: "All upstairs", group: "3"}
    }
  });

  assert.deepEqual(parsed.rooms, [{
    id: "2",
    groupedLightId: "2",
    lightIds: [],
    name: "Bedroom",
    on: true,
    brightness: 62
  }]);
  assert.equal(parsed.scenes.length, 1);
  assert.equal(parsed.scenes[0].name, "Relax");
  assert.equal(parsed.scenes[0].roomIndex, 0);
  assert.equal(parsed.scenes[0].colors.length, 2);
});

test("infers the active Hue v1 scene from live light states", () => {
  const parsed = hueApi.parseResources({
    groups: {
      "2": {name: "Bedroom", type: "Room", lights: ["1", "2"],
            state: {any_on: true}, action: {on: true, bri: 180}}
    },
    lights: {
      "1": {state: {on: true, reachable: true, bri: 180,
                    xy: [0.55, 0.4], colormode: "xy"}},
      "2": {state: {on: true, reachable: true, bri: 101,
                    ct: 350, colormode: "ct"}}
    },
    scenes: {
      "scene-bright": {name: "Bright", group: "2", lightstates: {
        "1": {on: true, bri: 254, ct: 250},
        "2": {on: true, bri: 254, ct: 250}
      }},
      "scene-relax": {name: "Relax", group: "2", lightstates: {
        "1": {on: true, bri: 180, xy: [0.55, 0.4]},
        "2": {on: true, bri: 100, ct: 350}
      }}
    }
  });

  assert.equal(parsed.scenes.find(scene => scene.name === "Relax").active, true);
  assert.equal(parsed.scenes.find(scene => scene.name === "Bright").active, false);
});

test("does not claim a v1 scene after the room was manually adjusted", () => {
  const parsed = hueApi.parseResources({
    groups: {"2": {name: "Bedroom", type: "Room"}},
    lights: {"1": {state: {on: true, bri: 140, ct: 350,
                             colormode: "ct"}}},
    scenes: {"scene-relax": {name: "Relax", group: "2", lightstates: {
      "1": {on: true, bri: 180, ct: 350}
    }}}
  });

  assert.equal(parsed.scenes[0].active, false);
});

test("renders hue/saturation and dimming-only v1 scene previews", () => {
  const colors = hueApi.v1ScenePreviewColors({lightstates: {
    "1": {on: true, bri: 200, hue: 50000, sat: 220},
    "2": {on: true, bri: 100}
  }});

  assert.equal(colors.length, 2);
  colors.forEach(color => assert.ok(color >= 0 && color <= 0xffffff));
});
