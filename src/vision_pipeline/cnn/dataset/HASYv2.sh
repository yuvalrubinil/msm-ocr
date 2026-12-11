#!/usr/bin/env bash
# Download HASYv2 (+ × /) and verify it. https://zenodo.org/records/259444
# License: ODbL.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/../../../.."
mkdir -p assets/dataset && cd assets/dataset
file=HASYv2.tar.bz2

if [[ ! -e $file ]]; then
    curl -fL --retry 3 -o "$file.part" https://zenodo.org/records/259444/files/HASYv2.tar.bz2
    mv "$file.part" "$file"
fi
echo "fddf23f36e24b5236f6b3a0880c778e3  $file" | md5sum --check
