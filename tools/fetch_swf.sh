#!/bin/sh
# Downloads the original movie, as published by Lambta, and checks it.
#   tools/fetch_swf.sh   ->  orig/akoopasrevenge2v2p9p0p4.swf
set -eu
cd "$(dirname "$0")/.."
F=akoopasrevenge2v2p9p0p4.swf
URL=https://lambta.co/shareswfs/$F
SHA=93dbdfde69286b65a3d1eae15b3a44217f513160169ffd651e1e77eb74b097fb
mkdir -p orig
[ -f "orig/$F" ] || curl -fsSL -o "orig/$F" "$URL"
echo "$SHA  orig/$F" | shasum -a 256 -c -
