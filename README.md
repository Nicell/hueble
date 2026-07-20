# Hueble

Hueble is a watch-first Philips Hue controller for Pebble. The phone-side
PebbleKit JavaScript discovers and talks to a Hue Bridge on the local network;
the watch owns onboarding, navigation, animation, and feedback.

## Current UX

Fresh install:

1. Open Hueble on the watch.
2. Hueble discovers a bridge on the current Wi-Fi network.
3. The watch displays an animated Hue Bridge and asks for its physical button.
4. The phone companion polls locally until the bridge grants an application
   key. No Pebble settings page is involved.
5. The watch confirms with a checkmark and haptic, loads rooms/scenes, and
   opens the remembered room.

Controls:

- **Up/Down or vertical swipe:** move focus between Room, Light, and Scene.
- **Select:** open the focused picker or toggle the focused light control.
- **Tap:** open Room or Scene directly, focus Light, or use its toggle.
- **Drag the brightness track:** set the current room's brightness.
- **Back or swipe right:** leave a picker; Back from the workspace exits.

The selected room is stored by stable Hue resource ID on the phone and cached
on the watch for immediate startup feedback.

## Architecture

```text
Pebble C app <-> AppMessage <-> PebbleKit JS <-> HTTP/v1 <-> Hue Bridge
```

- `src/c/` contains the native state, persistence, rendering, animations, and
  button interaction.
- `src/pkjs/hue_api.js` owns Hue discovery, pairing, API v1 resources, and
  control requests.
- `src/pkjs/companion.js` is the onboarding/control state machine.
- `src/pkjs/transport.js` serializes AppMessage delivery.

## Bridge compatibility

Hueble works directly with a Hue Bridge v2 (`BSB002`) while that bridge still
allows its local v1 API over HTTP. Hue Bridge Pro (`BSB003`) is not supported:
it requires HTTPS using Hue's private bridge certificate authority, while
PebbleKit JavaScript exposes no API for installing that authority, pinning the
bridge certificate, or overriding certificate validation.

Hue has deprecated local HTTP support more broadly, so future Bridge v2
firmware may also become incompatible. Supporting HTTPS-only bridges would
require a native change in the Pebble phone app or an additional local/remote
proxy; it cannot be implemented by this watchapp's PebbleKit JavaScript alone.

## Development

```sh
npm test
pebble build
pebble install --emulator gabbro
```

Target platforms currently match the companion Pebble projects used as design
references: `gabbro` and `emery`.

## Release assets

The release artwork and native store screenshots are reproducible:

```sh
npm run screenshots:store
npm run assets
```

The store gallery leads with the Light workspace, followed by Scene focus,
the full scene picker, room picker, and finally onboarding. Store copy lives
in `docs/STORE_LISTING.md`; the full preflight is in
`docs/RELEASE_CHECKLIST.md`. Hueble is independent software and is not
affiliated with or endorsed by Signify or Philips Hue.
