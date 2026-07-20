#!/bin/sh
set -eu

ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
OUTPUT="$ROOT/store-assets/concepts/menu-icons"
PREVIEW_DIR=$(mktemp -d "${TMPDIR:-/tmp}/hueble-menu-icons.XXXXXX")
trap 'rm -rf "$PREVIEW_DIR"' EXIT

command -v magick >/dev/null
mkdir -p "$OUTPUT"

# 2C — a ceiling light casting three widening waves.
magick -size 25x25 xc:none +antialias \
  -fill black -draw 'rectangle 11,1 13,4 polygon 7,4 17,4 20,9 4,9' \
  -fill white -draw 'rectangle 7,8 17,9' \
  -fill none -stroke black -strokewidth 2 \
  -draw 'arc 8,10 16,15 0,180' \
  -draw 'arc 6,11 18,18 0,180' \
  -draw 'arc 3,12 21,22 0,180' \
  -define png:color-type=6 "$OUTPUT/2c-downlight.png"

# 2E — a glowing horizon: circular light above a layered scene boundary.
magick -size 25x25 xc:none +antialias \
  -fill black -draw 'circle 12,10 12,3' \
  -fill black -draw 'polygon 3,17 7,15 11,15 15,16 21,18 21,21 3,21' \
  -fill none -stroke white -strokewidth 2 \
  -draw 'polyline 4,17 7,15 11,15 15,16 18,17 21,18' \
  -define png:color-type=6 "$OUTPUT/2e-horizon.png"

# 2H — an illuminated room reduced to an arch, chair, and plant.
magick -size 25x25 xc:none +antialias \
  -fill black -draw 'roundrectangle 3,2 21,22 9,9' \
  -fill white -draw 'roundrectangle 5,4 19,20 7,7' \
  -fill black -draw 'rectangle 2,20 22,22' \
  -fill black -draw 'roundrectangle 6,14 11,19 2,2 rectangle 7,18 12,20' \
  -fill black -draw 'rectangle 16,13 16,18 rectangle 13,12 16,14 rectangle 17,11 19,13 rectangle 15,18 18,20' \
  -define png:color-type=6 "$OUTPUT/2h-room.png"

# 3D — a luminous orb seated in a low control cradle.
magick -size 25x25 xc:none +antialias \
  -fill black -draw 'circle 12,9 12,2' \
  -fill white -draw 'circle 9,6 9,5' \
  -fill black -draw 'roundrectangle 4,16 20,21 2,2' \
  -fill white -draw 'rectangle 6,16 18,17' \
  -define png:color-type=6 "$OUTPUT/3d-orb.png"

# Corrective light motifs — each is reduced to one instantly readable object.

# 4A — pendant shade with only three emitted-light marks.
magick -size 25x25 xc:none +antialias \
  -fill black -draw 'rectangle 11,1 13,5 rectangle 9,5 15,6 rectangle 7,7 17,8 rectangle 5,9 19,11' \
  -fill white -draw 'rectangle 7,11 17,12' \
  -fill black -draw 'polygon 5,15 7,14 8,16 6,18 rectangle 11,14 13,18 polygon 17,14 19,15 18,18 16,16' \
  -define png:color-type=6 "$OUTPUT/4a-pendant-simple.png"

# 4C — one bulb silhouette and a two-line base.
magick -size 25x25 xc:none +antialias \
  -fill black -draw 'circle 12,8 12,2 polygon 5,8 19,8 16,16 8,16 rectangle 8,17 16,19 rectangle 10,20 14,22' \
  -fill white -draw 'rectangle 8,17 16,17 circle 9,6 9,5' \
  -define png:color-type=6 "$OUTPUT/4c-bulb-simple.png"

# 4E — shade, stem, and base; nothing else.
magick -size 25x25 xc:none +antialias \
  -fill black -draw 'polygon 8,3 16,3 20,13 4,13 rectangle 11,13 13,20 rectangle 6,20 18,22' \
  -fill white -draw 'rectangle 6,12 18,13' \
  -define png:color-type=6 "$OUTPUT/4e-table-lamp-simple.png"

# Enlarged nearest-neighbor review strip. Gray represents transparency so the
# actual white pixels remain visible. Order: 2C, 2E, 2H, 3D.
for name in 2c-downlight 2e-horizon 2h-room 3d-orb; do
  magick -size 25x25 xc:'#b8b8b8' "$OUTPUT/$name.png" -composite \
    -filter point -resize 250x250 "$PREVIEW_DIR/$name.png"
done
magick "$PREVIEW_DIR/2c-downlight.png" "$PREVIEW_DIR/2e-horizon.png" \
  "$PREVIEW_DIR/2h-room.png" "$PREVIEW_DIR/3d-orb.png" +append \
  "$ROOT/store-assets/concepts/menu-icon-candidates.png"

for name in 4a-pendant-simple 4c-bulb-simple 4e-table-lamp-simple; do
  magick -size 25x25 xc:'#b8b8b8' "$OUTPUT/$name.png" -composite \
    -filter point -resize 250x250 "$PREVIEW_DIR/$name.png"
done
magick "$PREVIEW_DIR/4a-pendant-simple.png" \
  "$PREVIEW_DIR/4c-bulb-simple.png" \
  "$PREVIEW_DIR/4e-table-lamp-simple.png" +append \
  "$ROOT/store-assets/concepts/menu-icon-simple-lights.png"

for icon in "$OUTPUT"/*.png; do
  colors=$(magick "$icon" -format %k info:)
  if [ "$colors" -gt 3 ]; then
    echo "$icon contains $colors colors; expected at most 3" >&2
    exit 1
  fi
  magick identify "$icon"
done
