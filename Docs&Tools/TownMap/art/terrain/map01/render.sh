#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
"${BPY_PYTHON:-python}" -Bu build.py
for i in 0 1 2 3 4; do
 offset=64
 if ((i==0)); then offset=0; fi
 magick "row$i.png" -crop "8000x848+0+$offset" +repage "band$i.png"
done
magick band{0..4}.png -append +repage map_bg.png
bash export.sh
