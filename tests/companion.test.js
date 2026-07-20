const test = require("node:test");
const assert = require("node:assert/strict");

const companionModule = require("../src/pkjs/companion");

function scheduler() {
  let now = 0;
  let nextId = 1;
  let jobs = [];
  return {
    later(fn, delay) {
      const job = {id: nextId++, at: now + delay, fn};
      jobs.push(job);
      return job.id;
    },
    cancel(id) {
      jobs = jobs.filter(job => job.id !== id);
    },
    advance(delay) {
      const target = now + delay;
      while (true) {
        jobs.sort((a, b) => a.at - b.at);
        const job = jobs[0];
        if (!job || job.at > target) break;
        jobs.shift();
        now = job.at;
        job.fn();
      }
      now = target;
    },
    now: () => now
  };
}

test("loads Hue resources during the connection animation", () => {
  const clock = scheduler();
  const messages = [];
  let resourceRequestAt = -1;
  let credentials = {};
  const storage = {
    credentials: () => credentials,
    setBridge: bridge => { credentials = {...credentials, ...bridge}; },
    setApplicationKey: key => { credentials.applicationKey = key; },
    clearApplicationKey: () => { delete credentials.applicationKey; },
    selectedRoomId: () => "",
    setSelectedRoomId: () => {}
  };
  const api = {
    discover: callback => callback(null, [{id: "bridge", address: "https://bridge"}]),
    createApplicationKey: (address, callback) => callback(null, "key"),
    resources: (auth, callback) => {
      resourceRequestAt = clock.now();
      callback(null, {data: [
        {id: "room", type: "room", metadata: {name: "Bedroom"},
         services: [{rid: "group", rtype: "grouped_light"}]},
        {id: "group", type: "grouped_light", on: {on: true},
         dimming: {brightness: 60}}
      ]});
    }
  };
  const companion = companionModule.create({
    api,
    storage,
    transport: {
      send: message => messages.push({...message}),
      clear: () => { messages.length = 0; }
    },
    setTimeout: clock.later,
    clearTimeout: clock.cancel
  });

  companion.start();
  clock.advance(700);
  assert.equal(resourceRequestAt, 700, "resource loading starts as pairing succeeds");
  assert.equal(messages.at(-1).STATE, 3, "connection animation is visible");
  assert.equal(messages.some(message => message.STATE === 5), false);

  clock.advance(1599);
  assert.equal(messages.some(message => message.STATE === 5), false,
               "completed checkmark holds for about one second");
  clock.advance(1);
  assert.equal(messages.at(-1).STATE, 5, "ready opens immediately after the hold");
  assert.equal(messages.some(message => message.STATE === 4), false,
               "fast loading does not flash a redundant loading screen");
});

test("stops discovery after ten seconds", () => {
  const clock = scheduler();
  const messages = [];
  const companion = companionModule.create({
    api: {discover: () => {}},
    storage: {
      credentials: () => ({}),
      selectedRoomId: () => "",
      setSelectedRoomId: () => {}
    },
    transport: {
      send: message => messages.push({...message}),
      clear: () => {}
    },
    setTimeout: clock.later,
    clearTimeout: clock.cancel
  });

  companion.start();
  clock.advance(9999);
  assert.equal(messages.at(-1).STATE, 1);
  clock.advance(1);
  assert.equal(messages.at(-1).STATE, 6);
  assert.equal(messages.at(-1).STATUS_TEXT, "No Hue Bridge found");
});

test("rejects a Bridge Pro before asking for its link button", () => {
  const clock = scheduler();
  const messages = [];
  let pairingCalls = 0;
  const companion = companionModule.create({
    api: {
      discover: callback => callback(null, [{
        id: "pro", address: "http://192.168.1.2", modelId: "BSB003"
      }]),
      createApplicationKey: () => { pairingCalls++; }
    },
    storage: {
      credentials: () => ({}),
      selectedRoomId: () => "",
      setSelectedRoomId: () => {}
    },
    transport: {
      send: message => messages.push({...message}),
      clear: () => {}
    },
    setTimeout: clock.later,
    clearTimeout: clock.cancel
  });

  companion.start();
  assert.equal(messages.at(-1).STATE, 6);
  assert.equal(messages.at(-1).STATUS_TEXT,
               "Bridge Pro won't work\nRequires HTTPS");
  assert.equal(pairingCalls, 0);
});

test("stops loading a saved bridge after ten seconds", () => {
  const clock = scheduler();
  const messages = [];
  const companion = companionModule.create({
    api: {resources: () => {}},
    storage: {
      credentials: () => ({
        address: "http://192.168.1.2", applicationKey: "saved-key"
      }),
      selectedRoomId: () => "",
      setSelectedRoomId: () => {}
    },
    transport: {
      send: message => messages.push({...message}),
      clear: () => {}
    },
    setTimeout: clock.later,
    clearTimeout: clock.cancel
  });

  companion.start();
  clock.advance(9999);
  assert.equal(messages.at(-1).STATE, 4);
  clock.advance(1);
  assert.equal(messages.at(-1).STATE, 6);
  assert.equal(messages.at(-1).STATUS_TEXT, "Can't reach the bridge");
});

test("hydrates the remembered room before sending its first ready snapshot", () => {
  const clock = scheduler();
  const messages = [];
  const detailCalls = [];
  const credentials = {
    address: "http://192.168.1.2", applicationKey: "saved-key"
  };
  const companion = companionModule.create({
    api: {
      resources: (auth, callback) => callback(null, {
        groups: {
          "1": {name: "Office", type: "Room", lights: ["1"],
                state: {any_on: true}, action: {on: true, bri: 254}},
          "2": {name: "Bedroom", type: "Room", lights: ["2"],
                state: {any_on: true}, action: {on: true, bri: 180}}
        },
        lights: {
          "1": {state: {on: true, reachable: true, bri: 254,
                        ct: 250, colormode: "ct"}},
          "2": {state: {on: true, reachable: true, bri: 180,
                        ct: 350, colormode: "ct"}}
        },
        scenes: {
          office: {name: "Concentrate", group: "1"},
          bedroom: {name: "Relax", group: "2"}
        }
      }),
      sceneDetails: (auth, id, callback) => {
        detailCalls.push(id);
        callback(null, {lightstates: id === "bedroom" ?
          {"2": {on: true, bri: 180, ct: 350}} :
          {"1": {on: true, bri: 254, ct: 250}}});
      }
    },
    storage: {
      credentials: () => credentials,
      selectedRoomId: () => "2",
      setSelectedRoomId: () => {},
      clearApplicationKey: () => {}
    },
    transport: {
      send: message => messages.push({...message}),
      clear: () => { messages.length = 0; }
    },
    setTimeout: clock.later,
    clearTimeout: clock.cancel
  });

  companion.start();
  const readyIndex = messages.findIndex(message => message.STATE === 5);
  const bedroomIndex = messages.findIndex(message =>
    message.SCENE_NAME === "Relax" && message.SCENE_ACTIVE === 1 &&
    message.SCENE_COLOR_COUNT > 0);
  assert.equal(detailCalls[0], "bedroom");
  assert.ok(bedroomIndex >= 0 && bedroomIndex < readyIndex,
            "active scene and gradient arrive before READY");
});
