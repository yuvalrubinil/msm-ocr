"""Score the symbol finder on synthetic pages: how many exercise symbols get a box of their own?

    uv run python src/vision_pipeline/tools/score.py --split train --count 100
"""
import argparse, json, subprocess
from collections import Counter
from pathlib import Path
import numpy as np

# What the symbol finder should call each symbol. Everything else is a glyph.
KINDS = {"-": "bar", "line": "bar", "frac": "bar", "blank": "bar", "=": "equals", "÷": "divide", ":": "colon", "·": "dot", ",": "comma"}
ROOT = Path(__file__).resolve().parents[3]


def overlap(a, b, pad=2):
    """Intersection over union of every box in a with every box in b."""
    a, b = (np.array(v, float).reshape(-1, 4) + [-pad, -pad, 2 * pad, 2 * pad] for v in (a, b))
    lo = np.maximum(a[:, None, :2], b[None, :, :2])
    hi = np.minimum(a[:, None, :2] + a[:, None, 2:], b[None, :, :2] + b[None, :, 2:])
    inter = np.clip(hi - lo, 0, None).prod(2)
    return inter / (a[:, 2:].prod(1)[:, None] + b[:, 2:].prod(1)[None] - inter)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--split", default="val")
    ap.add_argument("--count", type=int, default=100)
    ap.add_argument("--skip", type=int, default=0, help="leave out the first pages")
    ap.add_argument("--misses", type=int, default=0, help="print this many missed symbols")
    a = ap.parse_args()
    labels = sorted((ROOT / "assets/dataset/synthetic" / a.split).glob("*.json"))[a.skip:][:a.count]
    run = subprocess.run([ROOT / "build/find_symbols", *(p.with_suffix(".jpg") for p in labels)], capture_output=True, text=True, check=True)
    total, found, typed, pages, times, extra = Counter(), Counter(), Counter(), [], [], 0
    for path, line in zip(labels, run.stdout.splitlines()):
        truth, got = json.loads(path.read_text()), json.loads(line)
        complete = {e["id"] for e in truth["exercises"] if e["complete"]}
        iou = overlap([s["box"] for s in truth["symbols"]], [s["box"] for s in got["symbols"]])
        # Each box can count for one symbol only.
        match = {}
        for i, j in sorted(zip(*np.where(iou >= .5)), key=lambda ij: -iou[ij]):
            if i not in match and j not in match.values():
                match[i] = j
        ok = []
        for i, s in enumerate(truth["symbols"]):
            if s["exercise"] not in complete:
                continue
            ok.append(i in match)
            total[s["char"]] += 1
            found[s["char"]] += i in match
            typed[s["char"]] += i in match and got["symbols"][match[i]]["kind"] == KINDS.get(s["char"], "glyph")
            if i not in match and a.misses > 0:
                a.misses -= 1
                print("missed", path.stem, s["char"], s["box"], s["source"], "best overlap", round(float(iou[i].max(initial=0)), 2))
        pages.append((np.mean(ok) if ok else 1, path.stem))
        times.append(got["ms"])
        extra += len(got["symbols"]) - len(match)
    print("boxed:", " ".join(f"{c}:{found[c] / n:.3f}" for c, n in total.most_common()))
    print("right type:", " ".join(f"{c}:{typed[c] / n:.3f}" for c, n in total.most_common()))
    print("worst pages:", *(f"{p}={s:.2f}" for s, p in sorted(pages)[:8]))
    print(f"{found.total() / total.total():.2%} of {total.total()} exercise symbols on {len(pages)} pages, "
          f"{extra / len(pages):.1f} other boxes per page, {np.median(times):.0f} ms per page")


if __name__ == "__main__":
    main()
