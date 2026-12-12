#!/bin/sh
# Does ios/RCTMathOcr.mm have every method of the spec that React Native generates from ts/NativeMathOcr.ts?
# On Linux, so that a mismatch fails before it costs Mac minutes. Needs `npm install` in example/.
set -e
cd "$(dirname "$0")/../example"
mm=../ios/RCTMathOcr.mm
out=$(mktemp -d)
node node_modules/react-native/scripts/generate-codegen-artifacts.js -p . -o "$out" -t ios >/dev/null
spec=$(find "$out" -name MathOcrSpec.h)
missing=0
for m in $(sed -n '/@protocol NativeMathOcrSpec/,/@end/p' "$spec" | grep -oE '^- \([^)]*\)[A-Za-z]+' | tr -d ' '); do
  tr -d ' ' < "$mm" | grep -qE -- "$(printf '%s' "$m" | sed 's/[]()*[]/\\&/g')([^A-Za-z0-9_]|\$)" || { echo "::error::$mm doesn't implement $m"; missing=1; }
done
exit $missing
