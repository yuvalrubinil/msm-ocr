#!/bin/sh
# Builds MathOcrCore.xcframework, the C++ part. Needs a Mac with Xcode and CMake. Again after changing the C++.
set -e
cd "$(dirname "$0")"
build() {  # name, SDK, processors
    cmake -S Core -B "../../../build/ios/$1" -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT="$2" -DCMAKE_OSX_ARCHITECTURES="$3" \
        -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 -DCMAKE_BUILD_TYPE=Release
    cmake --build "../../../build/ios/$1" --target MathOcrCore -j 8
}
build device iphoneos arm64
build simulator iphonesimulator "arm64;x86_64"
rm -rf MathOcrCore.xcframework
xcodebuild -create-xcframework -output MathOcrCore.xcframework \
    -framework ../../../build/ios/device/MathOcrCore.framework \
    -framework ../../../build/ios/simulator/MathOcrCore.framework
