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
| [to_json](to_json.md) | Turns named symbols into exercises | `src/vision_pipeline/to_json/` |
| [SDK](sdk.md) | The camera screen that other apps add | `src/sdk/` |

`src/vision_pipeline/pipeline.cpp` runs the three steps in order.

## What it reads

- Digits, `+ − × ÷`, `=`, decimals, fractions, and blanks (`?`, an empty line)
- Horizontal and vertical exercises, and long division (without the working under it)
- Printed and handwritten

It reads what is written, and doesn't check if the answer is right. The page must be the right way up.

**Not yet:** parentheses, letters, word problems, mixed or nested fractions, and long multiplication with several steps.
