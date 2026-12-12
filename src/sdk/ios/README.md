# msm-ocr for iOS

Reads math exercises with the camera, on the device. Nothing is sent anywhere. iOS 15 or newer.

**Not built or run on a Mac yet.** Only the C++ and `Core.swift` are tested, on Linux.

## Install

1. On a Mac with Xcode 16 or newer and CMake: `src/sdk/ios/build-core.sh`
2. In Xcode: File > Add Package Dependencies > Add Local, and choose `src/sdk/ios`
3. In the app's Info.plist, say why it needs the camera. Without this, iOS doesn't allow it:

```xml
<key>NSCameraUsageDescription</key>
<string>To scan exercises</string>
```

## Scan

```swift
import MathOcr

.fullScreenCover(isPresented: $scanning) {
    MathScanner { exercises in
        for e in exercises { print(e.latex) } // such as "\frac{12}{36} = \frac{\square}{3}", where \square is a blank
    }
}
```

It shows the camera and, in a box, the exercise in the middle of the picture, or the one that was tapped. Pressing the box lets the user fix it. Then comes the list of what was scanned so far, with two buttons: scan more, or confirm, which returns them all. It closes itself.

Each exercise has its `latex`, and `edited`: did the user change what was read?

## More

- **In UIKit:** `let exercises = await MathOcr.scan(from: viewController)`. If the user closes it, the list is empty.
- **Other words or languages:** `MathScanner(labels: …)`, with a `ScannerLabels`.
- **Drawing an exercise:** `MathExercise(latex)`. It only knows the LaTeX that this SDK writes.
- **A photo instead of the camera:** `try await MathOcr.read(image)`

It follows the phone's light or dark mode.

## Example app and tests

- **Example:** `Example/MathOcrExample.xcodeproj`, after `build-core.sh`. Its UI test shows the simulator a picture instead of the camera.
- **On Linux:** `Tests/run.sh` tests `Core.swift`.
- **Without a Mac:** `.github/workflows/ios.yml` does all of it on GitHub, and `react-native.yml` the React Native app.
