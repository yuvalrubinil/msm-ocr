# msm-ocr for Android

Reads math exercises with the camera, on the device. Nothing is sent anywhere. Android 7 or newer, on 64-bit phones.

## Install

It isn't published yet. `npm run android`, in the root of this repo, builds it into `src/sdk/react-native/android/maven`. Copy that folder into your project as `maven/`, then:

```kotlin
// settings.gradle.kts
dependencyResolutionManagement { repositories { google(); mavenCentral(); maven("maven") } }

// app/build.gradle.kts
dependencies { implementation("com.mathocr:scanner:0.1.0") }
```

Nothing else: it brings its own camera permission, and asks the user for it.

## Scan

```kotlin
class MainActivity : ComponentActivity() {
    private val scan = registerForActivityResult(ScanMath()) { exercises ->
        for (e in exercises) println(e.latex) // such as "\frac{12}{36} = \frac{\square}{3}", where \square is a blank
    }

    fun onScanPressed() = scan.launch()
}
```

It opens a whole screen. It shows the camera and, in a box, the exercise in the middle of the picture, or the one that was tapped. Pressing the box lets the user fix it. Then comes the list of what was scanned so far, with two buttons: scan more, or confirm, which returns them all. If the user goes back instead, the list is empty.

Each exercise has its `latex`, and `edited`: did the user change what was read?

## More

- **Other words or languages:** have strings of the same names as in [mathocr.xml](scanner/src/main/res/values/mathocr.xml) in your app.
- **In Compose:** `MathScanner(onResult, onCancel = …)` is the scanner as part of a screen of yours. `MathExercise(latex)` draws an exercise; it only knows the LaTeX that this SDK writes.
- **A photo instead of the camera:** `MathOcr.read(context, uri)`, not on the main thread.

It follows the phone's light or dark mode.

## Run the example app

Needs JDK 17 or 21, NDK 30.0.16248370 and CMake 3.31.6 (both from Android's `sdkmanager`), and a phone connected over USB.

```sh
cd src/sdk/android
export ANDROID_HOME=~/Android/Sdk JAVA_HOME=~/.local/jdk-21   # wherever yours are
./gradlew :example:installRelease
```
