# Changelog

What changed in each version, for app developers. The format is [Keep a Changelog](https://keepachangelog.com), and versions follow [Semantic Versioning](https://semver.org).

## [Unreleased]

### Added

- **Mixed numbers:** `2¾ + 1¼ =` is read as `2\frac{3}{4} + 1\frac{1}{4} =`.
- **Comparisons:** `0.45 < 0.5`, `4 \times 6 > 20`. An empty circle or box between the two sides, for the child's answer, is `\bigcirc`: `\frac{3}{4} \bigcirc \frac{2}{3}`.
- **Estimation:** `608 + 391 \approx 1000`, and rounding: `\square \approx 0.43`, `\frac{7}{9} \approx \square`.
- The keypad has `< >` and `≈` keys. Tap an empty circle, then press `<`, `>` or `=` to fill it.
- `Latex` and `MathExercise` draw `\bigcirc` as a circle and `\approx` as `≈`. Screen readers say a mixed number as "2 and 3/4".

### Changed

- A new model, which also knows `<`, `>` and `≈`. It learned from more real handwriting too (MathWriting), and is right on 97.5% of test symbols (was 95.9%).
- The keypad: `fraction` and `blank` share a key, and so do `0 .` and `= ≈`.
- If your app reads the LaTeX itself: expect `\bigcirc`, `<`, `>`, `\approx`, and a number right before `\frac` with no space (a mixed number).

### Fixed

- Fractions on a page with a big or small title: the numerator and denominator are no longer too far from the bar.
- A minus right before a fraction is no longer read as a blank: `1 − 3/8 =`.
- A box touching its fraction bar is a missing numerator: `□/6`.
- The flag at the top of a handwritten `1` is no longer read as a decimal point.

### Known limitations

- Handwriting: a digit written over another, such as a corrected `2`, may be skipped. On the benchmark, 3 handwritten exercises that 0.2.0 read are now read only partly.

## [0.2.0] - 2026-12-12

### Added

- `isSupported()`: does msm-ocr run on this phone? Where it doesn't, `scanMath()` and `readMath()` reject with `code` `"NOT_SUPPORTED"`. Kotlin: `MathOcr.isSupported()`.

### Fixed

- A 32-bit Android phone no longer crashes the app: msm-ocr isn't built for one, and now says so instead.

### Benchmark

87 exercises on 15 real photos ([how it's scored](docs/benchmark.md)), compared with the last release:

| type | exercises | right | with a tap | score |
|---|---:|---:|---:|---:|
| all | 87 | 76% | 78% | 90% |
| printed | 66 | 76% | 79% | 90% |
| horizontal | 52 | 63% | 67% | 86% |
| brackets | 35 | 74% | 74% | 85% |
| vertical | 35 | 94% | 94% | 97% |
| several operations | 32 | 66% | 72% | 86% |
| handwritten | 21 | 76% | 76% | 91% |
| blank | 17 | 65% | 65% | 92% |
| fraction | 16 | 56% | 56% | 80% |
| no = | 16 | 25% | 38% | 66% |
| power | 5 | 0% | 0% | 29% |
| calculation in a fraction | 4 | 75% | 75% | 75% |
| negative number | 3 | 0% | 0% | 0% |
| square brackets | 1 | 0% | 0% | 59% |

Extra exercises, that aren't on the photos: 3

## [0.1.0-rc.1] - 2026-12-12

The first pre-release, to try before 0.1.0. Android only; iOS is coming.

```sh
npm install msm-ocr@next
```

### Added

- `scanMath()`: a full-screen scanner. The camera, a keypad to fix what was read, and the list to confirm. Light and dark mode.
- `readMath(uri)`: reads every exercise in a photo, without the scanner.
- `<Latex>`: draws an exercise as math.
- Reads printed and handwritten exercises:
  - `+ − × ÷`, several operations in a row, decimals
  - brackets, nested too: `2 × (4 + 9) =`
  - fractions, and a calculation as a fraction: `(16 + 4) × 18` over `6`
  - blanks and missing numbers, as `?`, a line or a box: `6 × ? = 42`
  - vertical exercises and long division
- Tap an exercise on the camera screen to choose it. It stays on that exercise as the phone moves. A tap also shows an exercise that's only maybe one, such as `4·3 − 10`, which has no `=`.
- `labels`, to translate the scanner.
- Everything runs on the phone: no server, no account, no internet. About 0.12 s per read.

### Known limitations

- Android 7+ on 64-bit phones, and React Native's New Architecture (0.76+).
- iOS apps still build, but `scanMath()` says it isn't available there yet.
- Doesn't read mixed numbers, remainders, `<` `>`, powers, percent, negative numbers or letters yet. See the [roadmap](docs/roadmap.md).
- Reads what's written; it doesn't check answers. The page must be the right way up.

### Benchmark

87 exercises on 15 real photos ([how it's scored](docs/benchmark.md)), compared with the code before this release:

| type | exercises | right | with a tap | score |
|---|---:|---:|---:|---:|
| all | 87 | 76% 🟢 +32 | 78% 🟢 +34 | 90% 🟢 +34 |
| printed | 66 | 76% 🟢 +42 | 79% 🟢 +45 | 90% 🟢 +42 |
| horizontal | 52 | 63% 🟢 +42 | 67% 🟢 +46 | 86% 🟢 +56 |
| brackets | 35 | 74% 🟢 +74 | 74% 🟢 +74 | 85% 🟢 +65 |
| vertical | 35 | 94% 🟢 +17 | 94% 🟢 +17 | 97% 🟢 +2 |
| several operations | 32 | 66% 🟢 +66 | 72% 🟢 +72 | 86% 🟢 +81 |
| handwritten | 21 | 76% | 76% | 91% 🟢 +11 |
| blank | 17 | 65% | 65% | 92% 🟢 +13 |
| fraction | 16 | 56% 🟢 +19 | 56% 🟢 +19 | 80% 🟢 +24 |
| no = | 16 | 25% 🟢 +25 | 38% 🟢 +38 | 66% 🟢 +66 |
| power | 5 | 0% | 0% | 29% 🟢 +29 |
| calculation in a fraction | 4 | 75% 🟢 +75 | 75% 🟢 +75 | 75% 🟢 +75 |
| negative number | 3 | 0% | 0% | 0% |
| square brackets | 1 | 0% | 0% | 59% 🟢 +59 |

Extra exercises, that aren't on the photos: 3 🟢 -8.

[Unreleased]: https://github.com/yuvalrubinil/msm-ocr/compare/v0.2.0...HEAD
[0.2.0]: https://github.com/yuvalrubinil/msm-ocr/releases/tag/v0.2.0
[0.1.0-rc.1]: https://github.com/yuvalrubinil/msm-ocr/releases/tag/v0.1.0-rc.1
