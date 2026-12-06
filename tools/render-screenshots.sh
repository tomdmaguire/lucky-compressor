#!/bin/sh
# Renders every promo-site screenshot in docs/assets (and the Lucky Labs card) in the scene it needs.
# Build LuckyCompressorSnapshot first.
set -eu
cd "$(dirname "$0")/.."
snapshot="$PWD/build/LuckyCompressorSnapshot"

"$snapshot" fet docs/assets/fet.png
"$snapshot" opto-colour docs/assets/opto-colour.png
"$snapshot" ask docs/assets/ask.png

if [ -d ../lucky-labs/docs/assets ]; then
    cp docs/assets/opto-colour.png ../lucky-labs/docs/assets/lucky-compressor.png
    echo "copied opto-colour.png to ../lucky-labs/docs/assets/lucky-compressor.png"
fi
