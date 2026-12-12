# msm-ocr for React Native

Reads math exercises with the camera, on the device. Nothing is sent anywhere. Android 7 or newer, on 64-bit phones. iOS 15.1 or newer is written but not tested yet.

## Install

```sh
npm install msm-ocr   # or the .tgz that `npm pack` makes in the root of this repo
```

Nothing else, if the app uses React Native's New Architecture. On Android it brings its own camera permission. On iOS, run `pod install`, and say why the app needs the camera, in Info.plist's `NSCameraUsageDescription`.

## Scan

```ts
import { scanMath } from 'msm-ocr';

const exercises = await scanMath(); // [{ latex, edited }, ...]
```

It opens a whole screen. It shows the camera and, in a box, the exercise in the middle of the picture, or the one that was tapped. Pressing the box lets the user fix it. Then comes the list of what was scanned so far, with two buttons: scan more, or confirm, which returns them all. If the user goes back instead, the list is empty.

`latex` is such as `"\\frac{12}{36} = \\frac{\\square}{3}"`, where `\\square` is a blank. `edited`: did the user change what was read?

## More

- **Other words or languages:** `scanMath({ labels: { confirm: 'Done' } })`. The names are in [types.ts](ts/types.ts).
- **Drawing an exercise:** `<Latex latex size color style />`. It only knows the LaTeX that this SDK writes.
- **A photo instead of the camera:** `readMath(uri)`
- **Does it run here?** `isSupported()`. Not on 32-bit Android phones: there `scanMath()` and `readMath()` reject with `code` `"NOT_SUPPORTED"`, rather than crash.

It follows the phone's light or dark mode.

## Run the example app

Needs what the [Android SDK](../android/README.md) needs.

```sh
npm run android   # in the root of the repo: builds the Kotlin SDK. Again after changing it
cd src/sdk/react-native/example
npm install
cd android && ./gradlew installRelease
```

Test: `node --test src/sdk/react-native/tests/latex.test.ts`
