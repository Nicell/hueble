var CREDENTIALS_KEY = "hueble.credentials.v1";
var SELECTED_ROOM_KEY = "hueble.selected_room.v1";

function parse(value, fallback) {
  if (!value) return fallback;
  try { return JSON.parse(value); }
  catch (error) { return fallback; }
}

function create(store) {
  return {
    credentials: function () {
      return parse(store.getItem(CREDENTIALS_KEY), {});
    },
    setBridge: function (bridge) {
      var current = this.credentials();
      current.bridgeId = bridge.id || current.bridgeId || "";
      current.address = bridge.address || current.address || "";
      if (bridge.applicationKey)
        current.applicationKey = bridge.applicationKey;
      store.setItem(CREDENTIALS_KEY, JSON.stringify(current));
      return current;
    },
    setApplicationKey: function (key) {
      var current = this.credentials();
      current.applicationKey = key;
      store.setItem(CREDENTIALS_KEY, JSON.stringify(current));
    },
    clearApplicationKey: function () {
      var current = this.credentials();
      delete current.applicationKey;
      store.setItem(CREDENTIALS_KEY, JSON.stringify(current));
    },
    selectedRoomId: function () {
      return store.getItem(SELECTED_ROOM_KEY) || "";
    },
    setSelectedRoomId: function (id) {
      if (id) store.setItem(SELECTED_ROOM_KEY, id);
    }
  };
}

module.exports = { create: create };
