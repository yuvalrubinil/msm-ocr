# Changelog

What changed in each version, for app developers. The format is [Keep a Changelog](https://keepachangelog.com), and versions follow [Semantic Versioning](https://semver.org).

## [Unreleased]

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
