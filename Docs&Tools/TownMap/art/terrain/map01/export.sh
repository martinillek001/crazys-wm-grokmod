#!/usr/bin/env bash
# Geometry and framing are fixed by town_map.WORLD and lib.setup_render.
set -euo pipefail
cd "$(dirname "$0")"
test "$(magick identify -format '%wx%h' map_bg.png)" = 8000x4240
mkdir -p runtime
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
split_level(){
 local scale=$1 cols=$2 rows=$3 prefix=$4
 magick map_bg.png +repage -filter Lanczos -resize "$scale%" -crop 1024x1024 +repage -strip -sampling-factor 4:4:4 -quality 86 "$tmp/%d.jpg"
 for ((i=0;i<rows*cols;i++)); do
  mv "$tmp/$i.jpg" "runtime/bg_${prefix}_r$((i/cols))_c$((i%cols)).jpg"
 done
}
split_level 100 8 5 z1
split_level 50 4 3 z05
magick map_bg.png +repage -filter Lanczos -resize 25% -strip -sampling-factor 4:4:4 -quality 86 runtime/bg_z025.jpg
