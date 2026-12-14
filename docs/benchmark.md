# The benchmark

Real photos of worksheets, and what's really written on them. It's how we know whether a change made msm-ocr better or worse at what matters: reading real pages.

```sh
python3 src/vision_pipeline/tools/benchmark.py            # after building (see the main README)
python3 src/vision_pipeline/tools/benchmark.py --all      # also list the exercises read right
```

## As pictures

To see the exercises on the photos, with what was read:

```sh
python3 src/vision_pipeline/tools/benchmark_pictures.py                        # every photo with an exercise not read right
python3 src/vision_pipeline/tools/benchmark_pictures.py --worse                # only what's worse than the release before
python3 src/vision_pipeline/tools/benchmark_pictures.py hand-7.jpeg            # only this photo
```

It writes `build/benchmark-pictures/<photo>.png`: the photo with a numbered box around each exercise read, and beside it what's written and what was read. Green is right, orange partly, red an extra, and gray a guess shown only on a tap. A missed exercise has no box. `--all` draws every photo.

To see the same thing symbol by symbol, between two models: `training/shortfall.py` (see [training.md](training.md)).

## What's in it

`assets/benchmark/`:

| | |
|---|---|
| `photos/` | 37 photos: printed worksheets (also fractions added and subtracted, mixed numbers, comparisons, estimation, decimals, long division, chains with several `=`, negative numbers, powers, division with remainder, long multiplication with its steps and big brackets around fractions), a child's handwritten pages, one photographed from several sides, a worksheet on a screen, and one drawn for testing |
| `answers.json` | every exercise on every photo, as msm-ocr should write it in LaTeX, and its layout. Exercises cut off at the edge of a photo are left out |
| `baseline.json` | how each exercise did when the benchmark was last saved, for CI |
| `releases.json` | the results of every release, on the photos of its day: the tables below |

Some exercises are there because msm-ocr can't read them yet, such as square brackets. They show what's left to do. See the [roadmap](roadmap.md).

## How it scores

Each exercise read is paired with the closest answer. Every exercise gets one of:

| | |
|---|---|
| ✓ right | read exactly right |
| ☝ with a tap | read right, but only shown where the user taps: it has no `=` and a `−` or `÷`, which might be stray marks |
| ~ partly | read, but not exactly. Its score is how close: the share of its symbols that are right |
| ✗ missed | not read at all |

Then, by type of exercise: how many are right, and right with a tap. An exercise counts toward each of its types: horizontal or vertical, printed or handwritten, fraction, brackets, blank, power… And the number of extra exercises: things read as an exercise that aren't one.

## In CI

On every push and pull request that changes the pipeline, `.github/workflows/benchmark.yml` builds it, runs the tests and runs `benchmark.py --check`. It fails if an exercise that was read right isn't any more. Exercises that got better are listed, and don't fail it.

Its summary has the table compared with the release before, and two lists: what's worse than it, and what's better. Each says which photo to scan to try it yourself, what's written, how each version did, and what's read now. What's worse is drawn in the run's `benchmark-pictures` artifact. Being worse than the release before warns, and fails only a release.

**After an improvement**, or a change you accept, save the result as the new baseline, and commit `baseline.json`:

```sh
python3 src/vision_pipeline/tools/benchmark.py --save
```

**To add a photo**, put it in `photos/` and write its exercises in `answers.json`, then `--save`.

## Every release

Every run compares with the release before: the newest release whose code isn't this code. The benchmark keeps growing, so that release is built from git (once, in `build/releases/<version>/`) and run again on today's photos: both versions face the same benchmark. After each number is how much it changed, in percentage points, and then which exercises got better or worse. `--than <version>` compares with another release.

A release stops if anything is worse than the release before: an exercise, an exercise's score, or more extra exercises on the same photos (`--check-release`). To release anyway, see [releasing](releasing.md).

At a release, `npm run release <version>` runs `benchmark.py --release <version>`. That keeps the results in `assets/benchmark/releases.json`, adds the table below, and the table goes into the release notes too. `--markdown` prints the table on its own.

### before 0.1.0

The last commit before brackets, missing numbers and the new model: where we started.

2026-12-12, commit `1e2d5f9`, model `f5598e89`. The first one.

| type | exercises | right | with a tap | score |
|---|---:|---:|---:|---:|
| all | 87 | 44% | 44% | 56% |
| printed | 66 | 33% | 33% | 48% |
| horizontal | 52 | 21% | 21% | 30% |
| brackets | 35 | 0% | 0% | 20% |
| vertical | 35 | 77% | 77% | 95% |
| several operations | 32 | 0% | 0% | 5% |
| handwritten | 21 | 76% | 76% | 81% |
| blank | 17 | 65% | 65% | 79% |
| fraction | 16 | 38% | 38% | 56% |
| no = | 16 | 0% | 0% | 0% |
| power | 5 | 0% | 0% | 0% |
| calculation in a fraction | 4 | 0% | 0% | 0% |
| negative number | 3 | 0% | 0% | 0% |
| square brackets | 1 | 0% | 0% | 0% |

Extra exercises, that aren't on the photos: 11.

### 0.1.0-rc.1

2026-12-12, commit `66fd7d2`, model `14949a8e`. Changes are since before 0.1.0, in percentage points.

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

### 0.2.0

2026-12-12, commit `dede93f+`, model `14949a8e`. Changes are since 0.1.0-rc.1, in percentage points.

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

Extra exercises, that aren't on the photos: 3.

### 0.3.0

2026-12-14, commit `8baf322+`, model `38d17c72`. Changes are since 0.2.0, in percentage points.

| type | exercises | right | with a tap | score |
|---|---:|---:|---:|---:|
| all | 314 | 89% 🟢 +13 | 90% 🟢 +12 | 96% 🟢 +6 |
| printed | 288 | 91% 🟢 +15 | 92% 🟢 +13 | 97% 🟢 +7 |
| horizontal | 229 | 87% 🟢 +23 | 88% 🟢 +20 | 95% 🟢 +9 |
| fraction | 153 | 91% 🟢 +35 | 91% 🟢 +35 | 97% 🟢 +16 |
| blank | 93 | 90% 🟢 +26 | 90% 🟢 +26 | 97% 🟢 +5 |
| no = | 82 | 83% 🟢 +58 | 85% 🟢 +48 | 92% 🟢 +26 |
| comparison | 58 | 98% (new) | 98% (new) | 98% (new) |
| vertical | 56 | 93% 🔴 -1 | 93% 🔴 -1 | 98% 🟢 +1 |
| mixed number | 48 | 83% (new) | 83% (new) | 96% (new) |
| several operations | 46 | 70% 🟢 +4 | 74% 🟢 +2 | 92% 🟢 +6 |
| brackets | 39 | 77% 🟢 +3 | 77% 🟢 +3 | 89% 🟢 +4 |
| long division | 29 | 100% (new) | 100% (new) | 100% (new) |
| handwritten | 26 | 69% 🔴 -7 | 69% 🔴 -7 | 90% 🔴 -1 |
| several = | 14 | 64% (new) | 64% (new) | 92% (new) |
| estimation | 7 | 100% (new) | 100% (new) | 100% (new) |
| calculation in a fraction | 6 | 67% 🔴 -8 | 67% 🔴 -8 | 83% 🟢 +8 |
| power | 5 | 0% | 0% | 29% |
| negative number | 3 | 0% | 0% | 17% 🟢 +17 |
| square brackets | 1 | 0% | 0% | 88% 🟢 +29 |

Extra exercises, that aren't on the photos: 4 🔴 +1.

### 0.4.0

2026-12-14, commit `573478f+`, model `38d17c72`. Changes are since 0.3.0, run on the same photos, in percentage points.

| type | exercises | right | with a tap |
|---|---:|---:|---:|
| all | 396 | 88% 🟢 +17 | 91% 🟢 +20 |
| printed | 370 | 89% 🟢 +18 | 93% 🟢 +21 |
| horizontal | 299 | 85% 🟢 +19 | 90% 🟢 +22 |
| fraction | 166 | 86% 🟢 +2 | 92% 🟢 +8 |
| blank | 126 | 93% 🟢 +26 | 93% 🟢 +26 |
| no = | 95 | 77% 🟢 +5 | 91% 🟢 +17 |
| brackets | 76 | 70% 🟢 +30 | 83% 🟢 +43 |
| vertical | 68 | 94% 🟢 +18 | 94% 🟢 +18 |
| several operations | 67 | 60% 🟢 +12 | 79% 🟢 +28 |
| comparison | 58 | 98% | 98% |
| mixed number | 48 | 83% | 83% |
| power | 38 | 53% 🟢 +53 | 79% 🟢 +79 |
| long division | 29 | 100% | 100% |
| handwritten | 26 | 69% | 69% |
| negative number | 23 | 87% 🟢 +87 | 91% 🟢 +91 |
| remainder | 16 | 94% 🟢 +94 | 94% 🟢 +94 |
| brackets around fractions | 15 | 27% 🟢 +27 | 93% 🟢 +93 |
| several = | 14 | 64% | 64% |
| long multiplication | 12 | 100% 🟢 +100 | 100% 🟢 +100 |
| estimation | 7 | 100% | 100% |
| calculation in a fraction | 6 | 67% | 67% |
| square brackets | 1 | 0% | 0% |

Extra exercises, that aren't on the photos: 6 🟢 -1.
