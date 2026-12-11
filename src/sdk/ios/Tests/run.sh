#!/bin/sh
# Tests Core.swift on a Linux computer. Needs Swift (swift.org) and uv.
set -e
cd "$(dirname "$0")/../../../.."
out=build/swift
mkdir -p $out/include
uvx cmake -S src/sdk/ios/Core -B build/core >/dev/null
uvx cmake --build build/core --target MathOcrCore -j 8 >/dev/null
cp src/sdk/ios/Core/mathocr_core.h $out/include/
echo 'module MathOcrCore { header "mathocr_core.h" export * }' > $out/include/module.modulemap
uvx --with pillow python - $out/test.bgra <<'P'
import struct, sys
from PIL import Image, ImageDraw, ImageFont
image = Image.new("RGB", (900, 800), (238, 236, 230))
ImageDraw.Draw(image).text((250, 160), "17 + 4 = 21", fill=(30, 30, 40), font=ImageFont.load_default(60))
r, g, b = image.split()
open(sys.argv[1], "wb").write(struct.pack(">HH", *image.size) + Image.merge("RGBX", (b, g, r, r)).tobytes())
P
swiftc -swift-version 5 -warnings-as-errors -I $out/include -L build/core -lMathOcrCore -Xlinker -rpath -Xlinker "$PWD/build/core" \
    src/sdk/ios/Sources/MathOcr/Core.swift src/sdk/ios/Tests/main.swift -o $out/test
$out/test $out/test.bgra
