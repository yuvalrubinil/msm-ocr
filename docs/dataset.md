# The dataset

What the [CNN](cnn.md) learns from. Everything is generated: fake worksheet photos, where we know every symbol. Then the phone's own C++ code cuts them into symbols, so the network learns from exactly what the phone will show it.

```
sources ──▶ generate_dataset.py ──▶ pages (.jpg + .json) ──▶ make_crops.py ──▶ crops (32×32) ──▶ train.py
            fake worksheet photos    with the right answers    the phone's cv code    one per symbol
```

None of it is in git:

```
assets/dataset/
  sources/              downloaded by generate_dataset.py, the first time
    emnist/gzip.zip
    hasy/HASYv2.tar.bz2
    mathwriting/          mathwriting-2024.tgz (3 GB), and glyphs.pkl: the symbols we use, cut out of it
    fonts/hand/         19 handwriting fonts
    fonts/print/        20 printed fonts
  synthetic/            the pages and crops it makes
assets/models/          trained networks
```

## Sources

| Source | What it is | Gives | License | Downloaded from |
|---|---|---|---|---|
| **Printed fonts** | 20 free fonts: Times (Nimbus Roman, Liberation Serif, TeX Gyre Termes), Helvetica and Arial (Nimbus Sans, Liberation Sans, TeX Gyre Heros), Palatino, Bookman, Century, DejaVu, Noto, Lato, Carlito, Latin Modern, URW Gothic, Avant Garde | every symbol, printed | Free: OFL, GUST, or AGPL with a font exception | Google Fonts, URW base35, Liberation, DejaVu, CTAN |
| **Handwriting fonts** | 19 Google Fonts that look handwritten: Caveat, Kalam, Indie Flower, Patrick Hand… | every symbol, "handwritten" | OFL | Google Fonts |
| **EMNIST Digits** | Real handwritten digits, scanned from forms (NIST) | `0`–`9` | **Not confirmed**, see below | NIST |
| **HASYv2** | Real handwritten math symbols | `+`, `×`, `/`, `<`, `>`, `≈` | ODbL | Zenodo |
| **MathWriting** | Real handwritten math expressions, as pen strokes, by many writers (Google, 2024) | `0`–`9`, `+ × ÷ / ( ) < > ≈ ?` | **CC BY-NC-SA 4.0: non-commercial only** | Google Cloud Storage |
| **Drawn by code** | Strokes drawn by `generate_dataset.py`, with random shape, size, slant and pen | digits, `+ × / ? ( ) < > ≈ □ ○ = − ÷ : . ,` | Ours | — |

`generate_dataset.py` downloads whatever is missing before it starts, and never downloads a file twice. Everything is pinned to one version and checked against its SHA-256, so the data never changes under us, on any machine. The list is in `dataset/sources.py`. `EMNIST_rejected.txt` lists 8,036 EMNIST digits that are left out because even people can't read them. It also lists 1s that lean so far they look like `/`. Make the list with `generate_dataset.py --find-unreadable`.

**MathWriting** labels whole expressions, not each symbol, so `dataset/mathwriting.py` cuts them: strokes that overlap left to right are one symbol, and an expression is kept only when that gives as many symbols as its LaTeX has. Fractions and roots never match, so they're left out. Symbols shaped unlike their kind are dropped too, such as a 2 twice as wide as it's high, written small as a power (`SHAPE`). Then two small networks, each judging the half it didn't train on, drop the symbols that were labelled wrong. It reads the archive once, a few minutes, and keeps the symbols as strokes in `glyphs.pkl`, so pages draw them with their own pen. Its own train, valid and test splits stay apart, like EMNIST's. It has few `?`, `÷` and `≈` (under 150 each), so those are taken less often: the full share needs 1,000 of a symbol in train, or the same few would be seen over and over.

**What comes from where:**

| Symbol | Printed | Handwritten |
|---|---|---|
| `0`–`9` | fonts | EMNIST, MathWriting (30% of those not drawn by code), drawn by code, handwriting fonts |
| `+ × /` | fonts | MathWriting (40%), HASYv2 (half of the rest), drawn by code, handwriting fonts |
| `? ( )` | fonts | MathWriting (40%), drawn by code, handwriting fonts |
| `< > ≈` | fonts that have them | MathWriting (40%), HASYv2 (a quarter of `< >`, half of `≈`, of the rest), drawn by code, handwriting fonts |
| `□` (a box for a missing number) | drawn by code, neat | drawn by code, wobbly |
| `○` (the gap of a comparison) | drawn by code, neat | drawn by code, wobbly |
| `÷` | fonts | MathWriting (40%), drawn by code |
| `− = : . ,` | fonts | drawn by code |

**A weak spot:** `□` has no real handwriting, and the real `?`, `(` and `)` are adults', from MathWriting: there's no public dataset of children's brackets and question marks. Scans of real worksheets would be the best check for them, and the best addition to training.

## The pages (`generate_dataset.py`)

Every page is made from a random seed, so the same seed always gives the same page.

**The page**
- 1200×1600 pixels (a quarter are 1600×1200)
- Handwritten (55%), printed (20%), or printed with handwritten answers (25%)
- Digits 28 to 95 pixels high, so it works from near and far

**Rows of exercises**

| Kind | Share of rows | Example |
|---|---|---|
| Vertical | 37% | `23` over `+ 45`, a line, the answer |
| Horizontal | 35% | `17 + 4 = 21` |
| Fractions | 10% | `3/7 + 2/7 = ?`, and mixed numbers (30% of them): `2¾ + 1¼ =` |
| Long division | 10% | `84` under the bar, `4`, sometimes with the working |
| Comparisons | 8% | `3/4 ○ 2/3`, `0.45 < 0.5`, `4 × 6 > 20`: the gap is `<`, `>`, `=`, a circle, a box or a line |

**In the exercises**
- **Operators:** `+ − × ÷`. `×` can be written as `×`, `x` or `·`, and `÷` as `÷`, `:` or `/`.
- **Decimals:** 15% of the `+ − ×` exercises.
- **Wrong answers:** 20% of answers are wrong, as children write them, because we read what's written.
- **Blank answers:** `?`, a box `□` (35% of the blanks), an empty line, or nothing. Sometimes the answer is on the left: `? = 23 × 4`.
- **Missing numbers:** 12% of horizontal exercises leave out a number instead of the answer: `6 × ? = 42`, `□ + 5 = 12`, `6 × ___ = 42`.
- **Estimation:** 7% of horizontal exercises use `≈`: `608 + 391 ≈ 1000`, rounding (`___ ≈ 0.43`), or a fraction to the nearest whole number (`7/9 ≈ ___`).
- **Brackets:** 10% of horizontal exercises (`2 × (4 + 9) =`, `(8 − 2) × 5 =`) and 4% of vertical ones (`(25)`). That's enough to learn them, but not so many that the network starts to see a bracket in every 1.
- **Corrections:** 3% of handwritten digits are written over another digit, as children correct an answer: the new digit traced harder, part of the old one still showing. They're learned as the new digit. 1% are crossed out with a scribble, and learned as **reject**.
- **Question marks:** handwritten ones vary: the hook like a 3, taller or squashed, the dot far below, a dash, or no dot.
- **Labels:** exercise numbers such as `3.`, `.3` (Hebrew worksheets) and `3)`.

**The paper and the photo**
- **The paper:** plain (50%), squared (30%) or ruled (20%), with stains, creases and specks. 40% of pages show mirrored writing from the back of the sheet.
- **The ink:** blue, black, navy or pencil.
- **The photo:** a slight turn and perspective, uneven light, a hand-and-phone shadow (65%), warm indoor light, blur, noise and JPEG compression (quality 55 to 90).

Each page is saved as `<seed>.jpg`, plus `<seed>.json` with every symbol's box and every exercise's text. `--preview` also draws the boxes on a few pages, and makes a sheet of sample symbols, in `synthetic/preview/`.

## The crops (`make_crops.py`)

`build/find_symbols`, the phone's cv code, cuts every page into pieces. Each piece is matched to the true symbols:

| The piece | Becomes |
|---|---|
| Matches one symbol well (overlap ≥ 60%) | that symbol |
| Holds several symbols joined together | **reject** |
| Matches nothing: a speck, a broken piece, a grid line, ink from the back | **reject** |
| The bar of a long division, or a side of a box cut loose | left out: these look just like a 1, but aren't one |
| Too close to call | left out |

A box `□` is learned as `?`: both mean "a number goes here". A circle `○` is learned as `0`, which it looks like; [to_json](to_json.md) tells them apart. Bars, `=`, `÷`, `:`, dots and commas are recognized by shape in [cv](cv.md), so the CNN never sees them.

The crops go to `synthetic/crops/{train,val,test}.npz`: 32×32 images, with their class and source.

## Classes

`0`–`9`, `+`, `×`, `/`, `?`, `(`, `)`, `<`, `>`, `≈`, and **reject**, which is always last. The C++ (`cnn/net.h`) must list them in the same order.

## Training balance (`training/data.py`)

- **Every class equally often:** rare symbols such as `/` count as much as `1`.
- **Brackets half as often:** a `(` looks much like a 1, and brackets are rare on worksheets (`CLASS_WEIGHTS`).
- **Fonts count half:** there are so many font symbols, and real handwriting is harder (`SOURCE_WEIGHTS`).
- **Random distortion** of every image while training: tilt, slant, stretch, shift, pen thickness, ink and noise.

## An honest score

The splits never share a font, an EMNIST digit, a HASY writer or a MathWriting ink: val and test are always someone else's handwriting, or another font. Of every 5 fonts, 3 go to train, 1 to val and 1 to test:

| | Printed fonts |
|---|---|
| train | Carlito, Noto Sans, Noto Serif, Lato, DejaVu Sans, DejaVu Serif, Nimbus Roman, Nimbus Sans, P052, Latin Modern, URW Gothic, URW Bookman |
| val | Liberation Sans, C059, TeX Gyre Heros, TeX Gyre Pagella |
| test | Liberation Serif, TeX Gyre Termes, TeX Gyre Bonum, TeX Gyre Adventor |

Times is in train (Nimbus Roman) and in test (Liberation Serif, Termes), because it's on so many worksheets. So the test checks the Times on real pages, not a Times the network has never seen.

## Size

With `--count 10000`: 8,000 train, 1,000 val and 1,000 test pages, which make about 1.15 million training crops. Making them takes about 40 minutes on 12 cores. Training takes about 4 minutes on a laptop GPU (RTX 4050).

| Source | Share of training crops |
|---|---|
| Fonts, printed and handwriting | 59% |
| EMNIST | 21% |
| Drawn by code | 17% |
| HASYv2 | 1% |
| Reject | 1% |

## Commands

From `src/vision_pipeline/cnn`, after building the C++ (see the [main README](../README.md#development)):

```sh
uv run python dataset/generate_dataset.py --count 10000 --clean --preview  # sources (the first time), pages, then crops
uv run python dataset/generate_dataset.py --download                       # only the sources; --verify checks every checksum
uv run python dataset/make_crops.py                                      # only the crops, after changing the C++ in cv/
```

## Before shipping a model

**MathWriting is non-commercial only** (CC BY-NC-SA 4.0), so a model trained on it may only be used non-commercially. To train without it, set `SOURCE_WEIGHTS["mathwriting"] = 0`, or `MATHWRITING` in `generate_dataset.py` to zero.

**EMNIST's license isn't confirmed.** NIST publishes no terms for it that we found, and the shipped model is trained on it. Confirm it before a public release, or train without it: set `SOURCE_WEIGHTS["emnistdigits"] = 0` and draw more digits by code.
