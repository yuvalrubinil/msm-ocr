"""Cut the symbols out of the pages, for training the CNN. Uses the same C++ code the phone runs.

generate_dataset.py runs this as its last step. After changing the C++ code, run it alone:

    uv run python src/vision_pipeline/cnn/dataset/make_crops.py

Writes assets/dataset/synthetic/crops/<split>.npz: images (N x 32 x 32, 255 = ink), labels and sources.
The symbol finder's boxes are matched to the true ones. A box that holds no single known symbol is a "reject".
"""
import argparse, json, os, subprocess, tempfile
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import numpy as np

ROOT = Path(__file__).resolve().parents[4]
DATA = ROOT / "assets/dataset"
FINDER = ROOT / "build/find_symbols"
CLASSES = [*"0123456789", "+", "×", "/", "?", "(", ")", "<", ">", "≈", "reject"]  # "reject" stays last
SOURCES = ["emnistdigits", "HASY", "synthetic_font", "synthetic_stroke", "reject", "mathwriting"]
# Drawn symbols that the CNN learns as another class: a box for a missing number is a blank, like "?". The empty
# circle of a comparison is a 0: grouping tells it from a digit by its place (see circles() in to_json/group.cpp).
SAME = {"□": "?", "○": "0"}


def overlap(a, b, pad=2):
    """Intersection over union of every box in a with every box in b."""
    a, b = (np.array(v, float).reshape(-1, 4) + [-pad, -pad, 2 * pad, 2 * pad] for v in (a, b))
    lo = np.maximum(a[:, None, :2], b[None, :, :2])
    hi = np.minimum(a[:, None, :2] + a[:, None, 2:], b[None, :, :2] + b[None, :, 2:])
    inter = np.clip(hi - lo, 0, None).prod(2)
    return inter / (a[:, 2:].prod(1)[:, None] + b[:, 2:].prod(1)[None] - inter)


def label_boxes(boxes, symbols):
    """For each box the CNN would see: (class, source), or None to leave it out."""
    if not symbols:
        return [("reject", "reject")] * len(boxes)
    drawn = [s["char"] for s in symbols]
    symbols = [s | {"char": SAME.get(s["char"], s["char"])} for s in symbols]
    iou = overlap(boxes, [s["box"] for s in symbols])
    true = np.array([s["box"] for s in symbols], float)
    a = np.array(boxes, float).reshape(-1, 4)
    # How much of each box lies inside each true symbol.
    lo = np.maximum(a[:, None, :2], true[None, :, :2])
    hi = np.minimum(a[:, None, :2] + a[:, None, 2:], true[None, :, :2] + true[None, :, 2:])
    within = np.clip(hi - lo, 0, None).prod(2) / np.maximum(a[:, 2:].prod(1)[:, None], 1)
    centers = true[:, :2] + true[:, 2:] / 2
    solid = np.array([s["char"] in CLASSES for s in symbols])
    out = []
    for (x, y, w, h), row, part in zip(boxes, iou, within):
        inside = (centers[:, 0] > x) & (centers[:, 0] < x + w) & (centers[:, 1] > y) & (centers[:, 1] < y + h)
        best = symbols[row.argmax()]
        if best["char"] == "|":
            out.append(None)  # the bar of a long division looks just like a 1
        elif row.max() < .6 and part.max() > .6 and drawn[part.argmax()] == "□":
            out.append(None)  # a side of a box, cut loose: it looks just like a 1
        elif (inside & solid).sum() > 1 and row.max() < .85:
            out.append(("reject", "reject"))  # several symbols joined together
        elif row.max() >= .6 and not best["cut"]:
            out.append((best["char"], best["source"]) if best["char"] in CLASSES else ("reject", "reject"))
        elif row.max() < .4:
            out.append(("reject", "reject"))  # a speck, or a piece of something
        else:
            out.append(None)  # too close to call
    return out


def cut(pages):
    with tempfile.NamedTemporaryFile() as f:
        run = subprocess.run([FINDER, "--images", f.name, *(p.with_suffix(".jpg") for p in pages)],
                             capture_output=True, text=True, check=True)
        images = np.fromfile(f.name, np.uint8).reshape(-1, 32, 32)
    labels = []
    for page, line in zip(pages, run.stdout.splitlines(), strict=True):
        boxes = [s["box"] for s in json.loads(line)["symbols"] if s["kind"] == "glyph"]
        if boxes:
            labels += label_boxes(boxes, json.loads(page.read_text())["symbols"])
    assert len(labels) == len(images)
    keep = np.array([l is not None for l in labels], bool)
    return images[keep], [l for l in labels if l]


def check():
    if not FINDER.exists():
        raise SystemExit("build the C++ code first: uvx cmake -S src/vision_pipeline -B build && uvx cmake --build build")


def make_crops(splits=("train", "val", "test")):
    check()
    out = DATA / "synthetic/crops"
    out.mkdir(exist_ok=True)
    for split in splits:
        pages = sorted((DATA / "synthetic" / split).glob("*.json"))
        if not pages:
            (out / f"{split}.npz").unlink(missing_ok=True)  # cut from pages that are gone
            continue
        with ThreadPoolExecutor(os.cpu_count() // 2) as pool:
            parts = list(pool.map(cut, [pages[i:i + 25] for i in range(0, len(pages), 25)]))
        images = np.concatenate([p[0] for p in parts])
        labels = [l for p in parts for l in p[1]]
        np.savez(out / f"{split}.npz", images=images, labels=np.array([CLASSES.index(c) for c, _ in labels], np.uint8),
                 sources=np.array([SOURCES.index(s) for _, s in labels], np.uint8),
                 class_names=CLASSES, source_names=SOURCES)
        print(f"{split}: {len(pages)} pages, {len(images)} symbols")
        print("  ", dict(Counter(c for c, _ in labels).most_common()))
        print("  ", dict(Counter(s for _, s in labels).most_common()))


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--splits", nargs="+", default=["train", "val", "test"])
    make_crops(ap.parse_args().splits)
