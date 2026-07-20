# RePebble store listing

## Metadata

- **Name:** Hueble
- **Category:** Remotes
- **Website:** https://github.com/Nicell/hueble
- **Source:** https://github.com/Nicell/hueble
- **Version:** 1.0.0
- **Platforms:** Pebble Round 2 (Gabbro), Pebble Time 2 (Emery)

## Short description

Your Hue rooms and scenes, right on your Pebble.

## Description

Hueble is a focused, watch-first remote for Philips Hue. Open it directly into
your last room, toggle its lights, adjust brightness, or activate a scene
without reaching for your phone.

Rooms and scenes are designed for quick repeat use: Hueble remembers where
you were, shows scene previews derived from the colors reported by your
bridge, and supports both hardware buttons and touch gestures. Pairing also
happens from the watch—follow the directions and press the physical button on
your bridge. There is no separate settings page.

Hueble connects directly from PebbleKit JavaScript on the paired phone to a
Hue Bridge on the same local network. It has no backend, accounts,
advertising, analytics, or trackers.

A Hue Bridge v2 (model BSB002) with local HTTP access enabled is required.
Hue Bridge Pro (BSB003) and other HTTPS-only bridges are not supported because
PebbleKit JavaScript cannot install Hue's private certificate authority. The
watch and phone must be connected, and the phone must be able to reach the
bridge over local Wi-Fi.

Hueble is an independent companion and is not affiliated with or endorsed by
Signify or Philips Hue.

## Initial release notes

Initial Hueble release with watch-only bridge pairing, remembered room and
focus, room power and brightness control, API-derived scene previews, scene
activation, touch and button navigation, Bridge Pro detection, and layouts
tailored for Pebble Round 2 and Pebble Time 2.

## Asset checklist

- Large icon: `store-assets/icon-large.png` — 144×144 PNG.
- Small icon: `store-assets/icon-small.png` — 80×80 PNG.
- Marketing banner: `store-assets/marketing-banner.png` — 720×320 PNG.
- Gabbro screenshots: `screenshots/store/gabbro/` — five unframed 260×260 PNGs.
- Emery screenshots: `screenshots/store/emery/` — five unframed 200×228 PNGs.
- Watch launcher icon: `resources/menu-icon.png` — 25×25 black, white, and transparent PNG; not a store icon.

Upload each platform's five individual screenshots in filename order: Light,
Scene focus, Scenes, Rooms, then Connect. Do not upload the contact sheets in
`screenshots/store/`.
