# How it works

A phone photo goes in, the math exercises on it come out. Everything runs on the phone.

```
camera picture
      │
      ▼
┌─ vision pipeline (C++) ───────────────────────────┐
│  1. cv       finds the symbols    → little images │
│  2. cnn      names each one       → 1 7 + 4 = 2 1 │
│  3. to_json  groups them          → 17 + 4 = 21   │
└───────────────────────────────────────────────────┘
      │
      ▼
SDK: shows it, lets the user fix it, gives it to the app
```

| Part | In one line | Code |
|---|---|---|
| [cv](cv.md) | Cleans the photo and cuts it into symbols | `src/vision_pipeline/cv/` |
| [cnn](cnn.md) | A small neural network names each symbol | `src/vision_pipeline/cnn/` |
| [dataset](dataset.md) | What the cnn learns from: fake worksheet photos | `src/vision_pipeline/cnn/dataset/` |
| [to_json](to_json.md) | Turns named symbols into exercises | `src/vision_pipeline/to_json/` |
| [SDK](sdk.md) | The camera screen that other apps add | `src/sdk/` |
| [benchmark](benchmark.md) | Real photos, to measure every change on | `assets/benchmark/` |

`src/vision_pipeline/pipeline.cpp` runs the three steps in order.

## What it reads

- Digits, `+ − × ÷`, `=`, decimals, fractions and brackets, also brackets as tall as the fractions in them
- Negative numbers and powers: `−3 + 5 =`, `(−3)²`, `2³ = 8`
- Division with a remainder, in brackets: `47 : 5 = 9 (2)`
- Mixed numbers: `2¾ + 1¼ =`
- Comparisons, with `<`, `>`, or an empty circle or box for the answer: `3/4 ○ 2/3`, `0.45 < 0.5`
- Estimation with `≈`: `608 + 391 ≈ 1000`, `7/9 ≈ ___`
- Blanks, for the answer or a missing number: `?`, a box `□`, or an empty line (`6 × ? = 42`)
- Several operations in a row: `3 + (4 − 1) × 2 = 9`
- Horizontal and vertical exercises, long multiplication with its steps, and long division (without the working under it)
- Printed and handwritten

It reads what is written, and doesn't check if the answer is right. The page must be the right way up.

**Not yet:** percent, square brackets, repeating decimals, letters and word problems. What comes next, and why: the [roadmap](roadmap.md).

## Speed

Reading time on a real phone (POCO X8 Pro Max), on the CPU:

| | Typical | Slowest page |
|---|---|---|
| What the camera sees | 0.12 s | 0.28 s |
| A whole photo | 0.20 s | 0.37 s |

This is the median of 21 reads of each of 12 worksheet photos, printed and handwritten. Pages with more writing take longer, and so do slower phones. Loading the model takes 3 ms.

The scanner shows an exercise once two reads agree, so it should appear about a quarter of a second after you aim at it.
