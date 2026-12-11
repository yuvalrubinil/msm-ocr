#!/bin/sh
# Makes the files to send to developers, in build/release:
#   npm run release 0.2.0
set -e
cd "$(dirname "$0")/../.."
echo "$1" | grep -qE '^[0-9]+\.[0-9]+\.[0-9]+$' || { echo "Which version? Now it's $(node -p 'require("./package.json").version'). For example: npm run release 0.2.0"; exit 1; }
export ANDROID_HOME="${ANDROID_HOME:-$HOME/Android/Sdk}"
[ -d "$HOME/.local/jdk-21" ] && export JAVA_HOME="${JAVA_HOME:-$HOME/.local/jdk-21}"

npm pkg set "version=$1"
rm -rf src/sdk/react-native/android/maven   # or the old version would be sent too
mkdir -p build/release
npm pack --silent --pack-destination build/release >/dev/null   # builds the Kotlin SDK first
rm -f "build/release/msm-ocr-kotlin-$1.zip"
(cd src/sdk/react-native/android && zip -qr "../../../../build/release/msm-ocr-kotlin-$1.zip" maven)
echo "Made:"
ls build/release/*"$1"*
