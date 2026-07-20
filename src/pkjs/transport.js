var pebble = null;
var sending = false;
var queue = [];

function init(instance) {
  pebble = instance;
}

function pump() {
  if (!pebble || sending || !queue.length) return;
  var message = queue.shift();
  sending = true;
  pebble.sendAppMessage(message, function () {
    sending = false;
    pump();
  }, function (error) {
    sending = false;
    console.log("Hueble AppMessage failed: " + JSON.stringify(error));
    pump();
  });
}

function send(message) {
  queue.push(message);
  pump();
}

function clear() {
  queue = [];
}

module.exports = { init: init, send: send, clear: clear };
