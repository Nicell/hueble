#!/bin/sh
set -eu

ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
SOURCE="$ROOT/store-assets/source"
OUTPUT="$ROOT/store-assets"
MENU_ICON="$ROOT/resources/menu-icon.png"
TEMP_DIR=$(mktemp -d "${TMPDIR:-/tmp}/hueble-store-assets.XXXXXX")
TEMP_BANNER="$TEMP_DIR/banner.png"
TEMP_SVG="$TEMP_DIR/banner.svg"
GABBRO_FRAME="$SOURCE/repebble-gabbro.png"
EMERY_FRAME="$SOURCE/repebble-emery.png"
trap 'rm -rf "$TEMP_DIR"' EXIT

command -v rsvg-convert >/dev/null
command -v magick >/dev/null
command -v curl >/dev/null

mkdir -p "$OUTPUT" "$ROOT/resources"

if [ ! -f "$GABBRO_FRAME" ]; then
  GABBRO_FRAME="$TEMP_DIR/repebble-gabbro.png"
  curl --fail --silent --show-error --location \
    --output "$GABBRO_FRAME" \
    "https://apps.repebble.com/images/screenshot_slider_background_gabbro.png"
fi
if [ ! -f "$EMERY_FRAME" ]; then
  EMERY_FRAME="$TEMP_DIR/repebble-emery.png"
  curl --fail --silent --show-error --location \
    --output "$EMERY_FRAME" \
    "https://apps.repebble.com/images/screenshot_slider_background_emery_v2.png"
fi

rsvg-convert --width 144 --height 144 \
  --output "$OUTPUT/icon-large.png" "$SOURCE/icon.svg"
rsvg-convert --width 80 --height 80 \
  --output "$OUTPUT/icon-small.png" "$SOURCE/icon.svg"
node "$ROOT/scripts/embed_store_banner_images.js" \
  "$SOURCE/marketing-banner.svg" "$TEMP_SVG" \
  "$SOURCE/icon.svg" \
  "$ROOT/screenshots/store/gabbro/01-light.png" \
  "$ROOT/screenshots/store/emery/03-scenes.png" \
  "$GABBRO_FRAME" "$EMERY_FRAME"
rsvg-convert --width 720 --height 320 \
  --output "$TEMP_BANNER" "$TEMP_SVG"
cp "$TEMP_BANNER" "$OUTPUT/marketing-banner.png"

# Draw the selected faceted bulb directly on the full 25 px grid. Its compact
# pear silhouette stays recognizable without a tiny filament or decorative
# rays, and no arbitrary safety padding is baked into the bitmap.
# Pebble launcher art must remain exactly black, white, and transparent.
magick -size 25x25 xc:none +antialias \
  -fill black -draw 'polygon 9,0 15,0 18,2 20,4 21,7 21,11 19,14 16,17 16,19 8,19 8,17 5,14 3,11 3,7 4,4 7,2 rectangle 7,19 17,21 rectangle 8,22 16,23 rectangle 10,24 14,24' \
  -fill white -draw 'polygon 9,2 15,2 17,4 18,5 19,8 19,10 17,13 14,17 10,17 7,13 5,10 5,8 6,5 7,4 rectangle 8,20 16,20 rectangle 9,22 15,22' \
  -define png:color-type=6 "$MENU_ICON"

magick identify "$OUTPUT/icon-small.png" "$OUTPUT/icon-large.png" \
  "$OUTPUT/marketing-banner.png" "$MENU_ICON"
