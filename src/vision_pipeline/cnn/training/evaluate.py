"""Step 2 of training: score a trained CNN.

    uv run python src/vision_pipeline/cnn/training/evaluate.py assets/models/cnn16/best.pt                 on the test symbols
    uv run python src/vision_pipeline/cnn/training/evaluate.py assets/models/cnn16/best.pt --photos        also read your photos, into assets/models/cnn16/photos/
"""
import argparse, json, subprocess, tempfile
from collections import Counter
from pathlib import Path
import cv2, numpy as np, torch
from data import Crops
from model import CLASSES, load

ROOT = Path(__file__).resolve().parents[4]


@torch.no_grad()
def score(net, crops):
    guess = torch.cat([net(x).argmax(1) for x, _ in crops.batches()])
    y, right = crops.labels, guess == crops.labels
    rows = lambda names, key: "  ".join(f"{n} {right[key == i].float().mean():.2%}" for i, n in enumerate(names) if (key == i).any())
    print(f"all {right.float().mean():.2%} of {len(y):,}")
    print("by class: ", rows(CLASSES, y))
    print("by source:", rows(crops.source_names, crops.sources))
    wrong = Counter(zip(y[~right].tolist(), guess[~right].tolist()))
    print("mistakes: ", ", ".join(f"{CLASSES[t]} read as {CLASSES[g]}: {n}" for (t, g), n in wrong.most_common(12)))


@torch.no_grad()
def photos(net, device, out):
    out.mkdir(parents=True, exist_ok=True)
    paths = sorted(p for p in (ROOT / "assets/benchmark/photos").rglob("*") if p.suffix.lower() in (".jpg", ".jpeg", ".png"))
    for p in paths:
        with tempfile.NamedTemporaryFile() as f:
            run = subprocess.run([ROOT / "build/find_symbols", "--images", f.name, p], capture_output=True, text=True, check=True)
            images = np.fromfile(f.name, np.uint8).reshape(-1, 1, 32, 32)
        if not len(images):
            continue
        boxes = [s["box"] for s in json.loads(run.stdout)["symbols"] if s["kind"] == "glyph"]
        prob, guess = net(torch.from_numpy(images).to(device).float() / 255).softmax(1).max(1)
        im = cv2.imread(str(p))
        for (x, y, w, h), pr, g in zip(boxes, prob.tolist(), guess.tolist()):
            name = CLASSES[g].replace("×", "x").replace("reject", "")
            color = (0, 150, 0) if pr > .8 else (0, 120, 255)
            cv2.rectangle(im, (x, y), (x + w, y + h), color if name else (170, 170, 170), 1)
            cv2.putText(im, name, (x, max(14, y - 3)), cv2.FONT_HERSHEY_SIMPLEX, .8, color, 2)
        cv2.imwrite(str(out / p.name), im)
    print(f"{len(paths)} photos in {out}")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("model", type=Path)
    ap.add_argument("--split", default="test")
    ap.add_argument("--photos", action="store_true")
    a = ap.parse_args()
    device = "cuda" if torch.cuda.is_available() else "cpu"
    net = load(a.model, device)
    score(net, Crops(a.split, device))
    if a.photos:
        photos(net, device, a.model.resolve().parent / "photos")


if __name__ == "__main__":
    main()
