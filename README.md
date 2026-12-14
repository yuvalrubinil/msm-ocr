<div align="center">

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/logo-dark.svg">
  <img src="docs/images/logo-light.svg" alt="msm-ocr" height="88">
</picture>

### Mobile Simple Math OCR

Point the phone at a worksheet, and get its math exercises.<br>
A ready-made scanner for your app, for Kotlin, Swift and React Native.

![Android](https://img.shields.io/badge/Android-7%2B-007AFF?style=flat-square)
![iOS](https://img.shields.io/badge/iOS-15%2B_preview-8E8E93?style=flat-square)
![React Native](https://img.shields.io/badge/React_Native-New_Architecture-007AFF?style=flat-square)

[Quick start](#quick-start) · [Guides](#guides) · [How it works](docs/how_it_works.md) · [Roadmap](docs/roadmap.md)

<br>

<img src="docs/images/scan.png" width="235" alt="The camera, with a box around an exercise"> &nbsp;
<img src="docs/images/fix.png" width="235" alt="A keypad to fix the exercise"> &nbsp;
<img src="docs/images/confirm.png" width="235" alt="The list of scanned exercises">

**Scan** &nbsp;→&nbsp; **Check** &nbsp;→&nbsp; **Confirm**

</div>

## Why msm-ocr

- **Fast:** reads what the camera sees in about 0.12 seconds, 8 times a second. [Measured on a phone](docs/how_it_works.md#speed).
- **Private:** reads everything on the phone. No server, no account, no internet.
- **Ready-made:** the camera, the editor and the list are included, in light and dark mode. You write a few lines.
- **Forgiving:** users can fix a wrong digit before your app gets it.
- **Print and handwriting:** `+ − × ÷`, brackets, fractions, mixed numbers, decimals, negative numbers, powers (`2³`), missing numbers (`6 × ? = 42`), comparisons (`3/4 ○ 2/3`), estimation (`608 + 391 ≈ 1000`), division with a remainder (`47 : 5 = 9 (2)`), vertical exercises, long multiplication with its steps and long division.

## Quick start

**React Native**

```ts
import { scanMath } from 'msm-ocr';

const exercises = await scanMath();
```

**Kotlin**

```kotlin
val scan = registerForActivityResult(ScanMath()) { exercises ->
    // the user pressed Confirm
}

scan.launch()
```

**Swift**

```swift
.fullScreenCover(isPresented: $scanning) {
    MathScanner { exercises in
        // the user pressed Confirm
    }
}
```

**What you get**

```js
[
  { latex: "12 \\times 4 = 48", edited: false },
  { latex: "35 + 18 = 53",    edited: true  },  // the user changed it
]
```

LaTeX is a standard way to write math as text. To show it as math, use our `Latex` (React Native) or `MathExercise` (Kotlin, Swift).

## Guides

React Native: `npm install msm-ocr`. Kotlin: the Android library is in each [GitHub Release](https://github.com/yuvalrubinil/msm-ocr/releases), not on Maven yet. Each guide has the steps.

| Platform | Needs | Status |
|---|---|---|
| [Android, Kotlin](src/sdk/android/README.md) | Android 7+, 64-bit phone | Works |
| [React Native](src/sdk/react-native/README.md) | New Architecture, and the same phones | Works on Android, iOS in preview |
| [iOS, Swift](src/sdk/ios/README.md) | iOS 15+ | Preview: built and tested in the simulator, not yet on an iPhone |

## How it works

```
photo  →  cv                →  cnn              →  to_json            →  your app
          finds the symbols    names each one      builds exercises
```

[Read more](docs/how_it_works.md): [cv](docs/cv.md), [cnn](docs/cnn.md), [the dataset](docs/dataset.md), [to_json](docs/to_json.md), the [SDK](docs/sdk.md) and [the benchmark](docs/benchmark.md), a page each.

**Good to know:** msm-ocr reads what's written, and doesn't check the answers. It doesn't read percent, square brackets, letters or word problems yet: see the [roadmap](docs/roadmap.md).

## Development

```
src/sdk/               what apps install: android, ios, react-native
src/vision_pipeline/   the C++ that reads a photo, and the CNN's training
assets/model/          the trained CNN, as the phone runs it
assets/benchmark/      real worksheet photos and what's written on them: the benchmark
docs/                  how it works, the dataset and the roadmap
```

<details>
<summary><b>Build and test</b></summary>

<br>

On Linux, with [uv](https://docs.astral.sh/uv/), a C++ compiler and Node 22. For the apps, see the guides.

```sh
# the pipeline
uvx cmake -S src/vision_pipeline -B build && uvx cmake --build build -j
for t in symbols layout repair; do build/test_$t; done
build/read_math photo.jpg
python3 src/vision_pipeline/tools/benchmark.py   # real photos: what's read right, by type of exercise

# the SDK
uvx cmake -S src/sdk/shared -B build/shared && uvx cmake --build build/shared && build/shared/test_shared
node --test src/sdk/react-native/tests/latex.test.ts
```

CI runs all of this on every push, and fails if an exercise in the [benchmark](docs/benchmark.md) that was read right isn't any more. A release also stops if the benchmark is worse than the last release, unless you release by hand anyway.

To publish a version: [releasing](docs/releasing.md).

</details>

<details>
<summary><b>Train the CNN</b></summary>

<br>

```sh
cd src/vision_pipeline/cnn
uv run python dataset/generate_dataset.py --count 20000 --clean   # downloads its sources the first time; --clean replaces old pages
uv run python training/train.py --name mine --images 60000 --rounds 60
uv run python training/evaluate.py ../../../assets/models/mine/best.pt
uv run python training/compare.py cnn16-v8 mine       # against the current model, on the test split and the benchmark
uv run python training/shortfall.py mine cnn16-v8     # pictures of what it reads worse
cp ../../../assets/models/mine/ncnn/symbols.* ../../../assets/model/
```

If the classes changed, update `kClasses` and `kClassCount` in `src/vision_pipeline/cnn/net.h` too. Every step: [training a new model](docs/training.md). More in [the dataset](docs/dataset.md) and [cnn](docs/cnn.md).

</details>

## License

[MIT](LICENSE). What changed in each version: [CHANGELOG](CHANGELOG.md).
