const test = require("node:test");
const assert = require("node:assert/strict");

const storageModule = require("../src/pkjs/storage");

function memoryStorage() {
  const values = new Map();
  return {
    getItem: key => values.has(key) ? values.get(key) : null,
    setItem: (key, value) => values.set(key, String(value))
  };
}

test("persists bridge credentials without losing the application key", () => {
  const storage = storageModule.create(memoryStorage());
  storage.setBridge({id: "bridge-a", address: "https://192.0.2.1"});
  storage.setApplicationKey("secret-local-key");
  storage.setBridge({id: "bridge-a", address: "https://192.0.2.2"});
  assert.deepEqual(storage.credentials(), {
    bridgeId: "bridge-a",
    address: "https://192.0.2.2",
    applicationKey: "secret-local-key"
  });
});

test("remembers a room by stable Hue resource id", () => {
  const storage = storageModule.create(memoryStorage());
  storage.setSelectedRoomId("room-bedroom");
  assert.equal(storage.selectedRoomId(), "room-bedroom");
});
