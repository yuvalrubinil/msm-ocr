# 2. cnn: name the symbols

**In:** one 32×32 image per glyph. **Out:** what it is, and how sure the network is.

## The network

It picks one of 15 answers: `0`–`9`, `+`, `×`, `/`, `?`, or **reject** (not a symbol: a smudge, or two digits stuck together).

It's tiny, so it's fast on any phone: about 76,000 numbers in a 150 KB file, `assets/model/`. It was trained with PyTorch, and runs on the phone with ncnn.

On test symbols it never saw, it's right **97.3%** of the time. Those are from generated pages, so real photos can differ.

## Repair (`repair.cpp`)

When the network isn't sure, maybe the piece was cut badly. So it tries:

- **joining** it to a neighbor: a broken digit
- **splitting** it in two: touching digits

It keeps the change only if the network is clearly surer after it.

## Training

The network learns from fake worksheet photos, where we know the right answers.

| Step | Script (in `src/vision_pipeline/cnn/`) | What it does |
|---|---|---|
| 1 | `dataset/EMNIST.sh`, `HASYv2.sh`, `fonts.sh` | Download handwritten digits, signs and fonts |
| 2 | `dataset/generate_dataset.py` | Make the pages, then cut out the symbols with the phone's own C++ code |
| 3 | `training/train.py` | Train |
| 4 | `training/evaluate.py` | Score it |
| 5 | `training/export.py` | Replace the model in `assets/model/` |

The commands are in the [main README](../README.md#development). After changing the C++ in `cv/`, run `dataset/make_crops.py` and train again: the network should learn from what the phone really sees.

Next: [to_json](to_json.md)
