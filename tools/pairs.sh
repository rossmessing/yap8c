#!/bin/bash
# pairs.sh OUT.png NAME.pic...: pairs.py, as a PNG (macOS)
o=$1; shift; python3 "$(dirname "$0")/pairs.py" "$o.ppm" "$@" && sips -s format png "$o.ppm" --out "$o" > /dev/null && rm "$o.ppm"
