# Release checklist

## Before tagging

- [ ] Confirm the version matches in `package.json`, `CHANGELOG.md`, and the store listing.
- [ ] Run `npm ci` and `npm test`.
- [ ] Run `npm run screenshots:store` and review all ten screenshots.
- [ ] Confirm screenshot order is Light, Scene focus, Scenes, Rooms, Connect.
- [ ] Run `npm run assets` and review the icons and marketing banner.
- [ ] Run `pebble build` and install the PBW on physical Gabbro and Emery hardware.
- [ ] Confirm a normal build omits the screenshot-only demo command.
- [ ] Pair with a real BSB002 bridge from a clean install.
- [ ] Verify discovery timeout and BSB003/HTTPS-only compatibility messaging.
- [ ] Verify buttons, touch, wake-tap suppression, swipe-back, persistence, and offline errors.
- [ ] Confirm the public repository URL in `docs/STORE_LISTING.md` resolves.
- [ ] Confirm the store description is within RePebble's 1,600-character limit.

## Submission

- [ ] Upload `build/hueble.pbw`.
- [ ] Upload the 144×144 and 80×80 store icons.
- [ ] Upload the 720×320 marketing banner.
- [ ] Upload five native screenshots for each supported platform.
- [ ] Copy the description and release notes from `docs/STORE_LISTING.md`.
- [ ] Select Gabbro and Emery only, and use the Remotes category.
- [ ] Publish a Git tag and GitHub release for the submitted version.
