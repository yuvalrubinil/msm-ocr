#!/usr/bin/env bash
# Download EMNIST Digits (0-9) and verify it. https://www.nist.gov/itl/products-and-services/emnist-dataset
# License: unconfirmed (no official terms found; confirm before shipping).
# The checksum is from our download; NIST publishes none we found.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/../../../.."
mkdir -p assets/dataset && cd assets/dataset
file=gzip.zip

if [[ ! -e $file ]]; then
    curl -fL --retry 3 -o "$file.part" https://biometrics.nist.gov/cs_links/EMNIST/gzip.zip
    mv "$file.part" "$file"
fi
echo "fb9bb67e33772a9cc0b895e4ecf36d2cf35be8b709693c3564cea2a019fcda8e  $file" | sha256sum --check
