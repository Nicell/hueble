var companionModule = require("./companion");
var hueApi = require("./hue_api");
var storageModule = require("./storage");
var transport = require("./transport");

function payloadValue(payload, name) {
  return payload && payload[name] !== undefined ? payload[name] : 0;
}

if (typeof Pebble !== "undefined") {
  transport.init(Pebble);
  var companion = companionModule.create({
    api: hueApi.create(),
    storage: storageModule.create(localStorage),
    transport: transport,
    setTimeout: setTimeout,
    clearTimeout: clearTimeout
  });

  Pebble.addEventListener("ready", function () {
    console.log("Hueble phone companion ready");
    companion.phoneReady();
  });

  Pebble.addEventListener("appmessage", function (event) {
    companion.handleCommand(
      payloadValue(event.payload, "COMMAND"),
      payloadValue(event.payload, "REQUEST_ID") >>> 0,
      payloadValue(event.payload, "ACTION_VALUE"));
  });
}

module.exports = { payloadValue: payloadValue };
