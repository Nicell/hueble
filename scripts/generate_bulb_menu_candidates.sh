#!/bin/sh
set -eu

ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
OUTPUT="$ROOT/store-assets/concepts/bulb-menu-icons"
PREVIEW_DIR=$(mktemp -d "${TMPDIR:-/tmp}/hueble-bulbs.XXXXXX")
trap 'rm -rf "$PREVIEW_DIR"' EXIT

command -v magick >/dev/null
mkdir -p "$OUTPUT"

# PebbleOS supplies layout spacing outside a launcher bitmap and draws the
# resource at native size. These use the full 25x25 canvas, the original icon
# set's pixel grid, and roughly two-pixel strokes.

# A — familiar outline bulb, maximized within the full canvas.
magick -size 25x25 xc:none +antialias \
  -fill black -draw 'polygon 9,0 15,0 19,2 22,5 23,9 22,13 19,16 17,18 17,19 7,19 7,18 5,16 2,13 1,9 2,5 5,2' \
  -fill white -draw 'polygon 9,2 15,2 18,4 20,6 21,9 20,12 17,15 15,17 9,17 7,15 4,12 3,9 4,6 6,4' \
  -fill black -draw 'rectangle 7,19 17,21 rectangle 8,22 16,23 rectangle 10,24 14,24' \
  -fill white -draw 'rectangle 8,20 16,20 rectangle 9,22 15,22' \
  -define png:color-type=6 "$OUTPUT/a-outline.png"

# B — filled glass with one large Y-shaped filament.
magick -size 25x25 xc:none +antialias \
  -fill black -draw 'polygon 9,0 15,0 19,2 22,5 23,9 22,13 19,16 17,18 17,19 7,19 7,18 5,16 2,13 1,9 2,5 5,2 rectangle 7,19 17,21 rectangle 8,22 16,23 rectangle 10,24 14,24' \
  -fill white -draw 'polygon 6,6 9,6 12,10 15,6 18,6 13,12 13,18 11,18 11,12 rectangle 8,20 16,20 rectangle 9,22 15,22' \
  -define png:color-type=6 "$OUTPUT/b-filament.png"

# C — lit bulb; the rays deliberately establish the canvas edges.
magick -size 25x25 xc:none +antialias \
  -fill black -draw 'rectangle 11,0 13,2 rectangle 0,8 3,10 rectangle 21,8 24,10 polygon 3,1 5,1 8,4 6,6 polygon 19,1 21,1 18,6 16,4 polygon 8,3 16,3 20,6 21,10 20,14 17,17 16,19 8,19 7,17 4,14 3,10 4,6' \
  -fill white -draw 'polygon 9,5 15,5 18,7 19,10 18,13 15,16 14,17 10,17 9,16 6,13 5,10 6,7' \
  -fill black -draw 'rectangle 7,19 17,21 rectangle 8,22 16,23 rectangle 10,24 14,24' \
  -fill white -draw 'rectangle 8,20 16,20 rectangle 9,22 15,22' \
  -define png:color-type=6 "$OUTPUT/c-lit.png"

# D — geometric globe, using the entire height with a broad focal fill.
magick -size 25x25 xc:none +antialias \
  -fill black -draw 'circle 12,9 12,0 polygon 3,10 21,10 18,17 17,19 7,19 6,17 rectangle 7,19 17,21 rectangle 8,22 16,23 rectangle 10,24 14,24' \
  -fill white -draw 'circle 12,8 12,2 polygon 6,10 18,10 16,16 15,17 9,17 8,16 rectangle 8,20 16,20 rectangle 9,22 15,22' \
  -define png:color-type=6 "$OUTPUT/d-globe.png"

# E — intentionally stepped 8-bit bulb.
magick -size 25x25 xc:none +antialias \
  -fill black -draw 'rectangle 10,0 14,1 rectangle 6,2 18,3 rectangle 3,4 21,5 rectangle 1,6 23,12 rectangle 3,13 21,15 rectangle 6,16 18,18 rectangle 7,19 17,21 rectangle 8,22 16,23 rectangle 10,24 14,24' \
  -fill white -draw 'rectangle 8,4 16,5 rectangle 5,6 19,11 rectangle 6,12 18,14 rectangle 8,15 16,17 rectangle 8,20 16,20 rectangle 9,22 15,22' \
  -define png:color-type=6 "$OUTPUT/e-stepped.png"

# F — a cleaner pear-shaped evolution of D: rounded, but visibly a bulb.
magick -size 25x25 xc:none +antialias \
  -fill black -draw 'polygon 9,0 15,0 19,2 21,5 22,8 21,12 19,15 16,18 16,19 8,19 8,18 5,15 3,12 2,8 3,5 6,2 rectangle 7,19 17,21 rectangle 8,22 16,23 rectangle 10,24 14,24' \
  -fill white -draw 'polygon 9,2 15,2 18,4 19,6 20,9 19,11 17,14 14,17 10,17 7,14 5,11 4,9 5,6 7,4 rectangle 8,20 16,20 rectangle 9,22 15,22' \
  -define png:color-type=6 "$OUTPUT/f-pear.png"

# G — D's circular crown pulled into a narrower neck for a clearer silhouette.
magick -size 25x25 xc:none +antialias \
  -fill black -draw 'circle 12,8 12,0 polygon 4,8 20,8 19,13 17,16 15,19 9,19 7,16 5,13 rectangle 7,19 17,21 rectangle 8,22 16,23 rectangle 10,24 14,24' \
  -fill white -draw 'circle 12,8 12,2 polygon 6,8 18,8 17,12 15,15 14,17 10,17 9,15 7,12 rectangle 8,20 16,20 rectangle 9,22 15,22' \
  -define png:color-type=6 "$OUTPUT/g-round-pear.png"

# H — E's stepped construction with smaller, more controlled transitions.
magick -size 25x25 xc:none +antialias \
  -fill black -draw 'rectangle 10,0 14,1 rectangle 7,2 17,3 rectangle 5,4 19,5 rectangle 3,6 21,11 rectangle 4,12 20,14 rectangle 6,15 18,16 rectangle 8,17 16,19 rectangle 7,19 17,21 rectangle 8,22 16,23 rectangle 10,24 14,24' \
  -fill white -draw 'rectangle 9,4 15,5 rectangle 6,6 18,10 rectangle 7,11 17,13 rectangle 8,14 16,16 rectangle 8,20 16,20 rectangle 9,22 15,22' \
  -define png:color-type=6 "$OUTPUT/h-soft-step.png"

# I — a faceted pear: crisp at 25px without E's blocky horizontal bands.
magick -size 25x25 xc:none +antialias \
  -fill black -draw 'polygon 9,0 15,0 18,2 20,4 21,7 21,11 19,14 16,17 16,19 8,19 8,17 5,14 3,11 3,7 4,4 7,2 rectangle 7,19 17,21 rectangle 8,22 16,23 rectangle 10,24 14,24' \
  -fill white -draw 'polygon 9,2 15,2 17,4 18,5 19,8 19,10 17,13 14,17 10,17 7,13 5,10 5,8 6,5 7,4 rectangle 8,20 16,20 rectangle 9,22 15,22' \
  -define png:color-type=6 "$OUTPUT/i-faceted.png"

# Gray means transparent in the review strip. The order is A through E.
for name in a-outline b-filament c-lit d-globe e-stepped; do
  magick -size 25x25 xc:'#b8b8b8' "$OUTPUT/$name.png" -composite \
    -filter point -resize 200x200 "$PREVIEW_DIR/$name.png"
done
magick "$PREVIEW_DIR/a-outline.png" "$PREVIEW_DIR/b-filament.png" \
  "$PREVIEW_DIR/c-lit.png" "$PREVIEW_DIR/d-globe.png" \
  "$PREVIEW_DIR/e-stepped.png" +append \
  "$ROOT/store-assets/concepts/bulb-menu-candidates.png"

# Refinement strip, ordered F through I.
for name in f-pear g-round-pear h-soft-step i-faceted; do
  magick -size 25x25 xc:'#b8b8b8' "$OUTPUT/$name.png" -composite \
    -filter point -resize 200x200 "$PREVIEW_DIR/$name.png"
done
magick "$PREVIEW_DIR/f-pear.png" "$PREVIEW_DIR/g-round-pear.png" \
  "$PREVIEW_DIR/h-soft-step.png" "$PREVIEW_DIR/i-faceted.png" +append \
  "$ROOT/store-assets/concepts/bulb-menu-refinements.png"

for icon in "$OUTPUT"/*.png; do
  colors=$(magick "$icon" -format %k info:)
  if [ "$colors" -ne 3 ]; then
    echo "$icon contains $colors colors; expected exactly 3" >&2
    exit 1
  fi
  magick identify "$icon"
done
