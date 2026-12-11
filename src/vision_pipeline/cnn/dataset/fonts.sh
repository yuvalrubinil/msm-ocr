#!/usr/bin/env bash
# Download 19 handwriting-style fonts into fonts/. https://github.com/google/fonts
# License: OFL. Pinned to one commit, so the files never change.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/../../../.."
mkdir -p assets/dataset && cd assets/dataset
url=https://raw.githubusercontent.com/google/fonts/0971bed9ebd93c249db44ee5a31ec097da47fe24/ofl

mkdir -p fonts
for font in ArchitectsDaughter-Regular Caveat CoveredByYourGrace Delius-Regular Gaegu-Regular GloriaHallelujah \
    Handlee-Regular IndieFlower-Regular Kalam-Regular LovedbytheKing Mali-Regular Neucha NothingYouCouldDo \
    OvertheRainbow PatrickHand-Regular ReenieBeanie ShadowsIntoLight SwankyandMooMoo Zeyada; do
    file=fonts/$font.ttf
    [[ -e $file ]] && continue
    folder=${font%-Regular}
    name=$font
    [[ $font == Caveat ]] && name='Caveat%5Bwght%5D'  # Google's file is Caveat[wght].ttf
    curl -fsSL --retry 3 -o "$file.part" "$url/${folder,,}/$name.ttf"
    mv "$file.part" "$file"
    echo "$file"
done
echo "fonts: OK"
