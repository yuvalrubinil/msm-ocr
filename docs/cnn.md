# 2. cnn: name the symbols

**In:** one 32×32 image per glyph. **Out:** what it is, and how sure the network is.

## The network

It picks one of 20 answers: `0`–`9`, `+`, `×`, `/`, `?` (also a box □, both mean a missing number), `(`, `)`, `<`, `>`, `≈`, or **reject** (not a symbol: a smudge, or two digits stuck together).

An empty comparison circle ○ is learned as `0`: in handwriting it looks just like one. [to_json](to_json.md) tells them apart by where it is.

It's tiny, so it's fast on any phone: about 76,000 numbers in a 150 KB file, `assets/model/`. It was trained with PyTorch, and runs on the phone with ncnn.

On test symbols it never saw, it's right **97.5%** of the time. Those are from generated pages, so real photos can differ.

## Repair (`repair.cpp`)

When the network isn't sure, maybe the piece was cut badly. So it tries:

- **joining** it to a neighbor: a broken digit
- **splitting** it in two: touching digits

It keeps the change only if the network is clearly surer after it.

## Training

The network learns from fake worksheet photos, where we know the right answers. What's in them, and where it comes from: [the dataset](dataset.md).

| Step | Script (in `src/vision_pipeline/cnn/`) | What it does |
|---|---|---|
| 1 | `dataset/generate_dataset.py` | Download the sources (only the first time), make the pages, then cut out the symbols with the phone's own C++ code |
| 2 | `training/train.py` | Train |
| 3 | `training/evaluate.py` | Score it |
| 4 | `training/compare.py` | Compare it with the models before it, on the test split and the benchmark |
| 5 | `training/shortfall.py` | Pictures of the benchmark exercises it reads worse than another model |
| 6 | copy `assets/models/<name>/ncnn` to `assets/model/` | Make it the model. If the classes changed, update `kClasses` in `cnn/net.h` to match |

The commands, step by step: [training a new model](training.md). After changing the C++ in `cv/`, run `dataset/make_crops.py` and train again: the network should learn from what the phone really sees.

Next: [to_json](to_json.md)
