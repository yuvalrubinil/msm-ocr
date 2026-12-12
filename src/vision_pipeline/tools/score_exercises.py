"""Score whole exercises on synthetic pages: how many are read completely right?

    uv run python src/vision_pipeline/tools/score_exercises.py --split val --count 100
    uv run python src/vision_pipeline/tools/score_exercises.py --true-symbols    grouping alone, given perfect symbols
"""
import argparse, json, subprocess
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
TOKENS = {"·": ".", "×": "*", "÷": "/", ":": "/", "line": "-", "frac": "-", "blank": "-", "□": "?", "|": "1"}


def overlap(a, b):
    w = min(a[0] + a[2], b[0] + b[2]) - max(a[0], b[0])
    h = min(a[1] + a[3], b[1] + b[3]) - max(a[1], b[1])
    inter = max(0, w) * max(0, h)
    return inter / (a[2] * a[3] + b[2] * b[3] - inter)


def documents(text):
    decoder, at = json.JSONDecoder(), 0
    while at < len(text):
        doc, at = decoder.raw_decode(text, at)
        yield doc["exercises"]
        while at < len(text) and text[at].isspace():
            at += 1


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--split", default="val")
    ap.add_argument("--count", type=int, default=100)
    ap.add_argument("--skip", type=int, default=0, help="leave out the first pages")
    ap.add_argument("--build", type=Path, default=ROOT / "build")
    ap.add_argument("--model", type=Path, default=ROOT / "assets/model")
    ap.add_argument("--true-symbols", action="store_true")
    ap.add_argument("--misses", type=int, default=0, help="print this many mistakes")
    a = ap.parse_args()
    pages = sorted((ROOT / "assets/dataset/synthetic" / a.split).glob("*.json"))[a.skip:][:a.count]
    truth = [json.loads(p.read_text()) for p in pages]
    if a.true_symbols:
        lines = []
        for t in truth:
            for s in t["symbols"]:
                c = TOKENS.get(s["char"], s["char"])
                lines.append(f"{c} {' '.join(map(str, s['box']))} {int(s['char'] in '÷:')}\n")
            lines.append("end\n")
        run = subprocess.run([a.build / "group_tokens"], input="".join(lines), capture_output=True, text=True, check=True)
    else:
        run = subprocess.run([a.build / "read_math", "--details", "--model", a.model, *(p.with_suffix(".jpg") for p in pages)],
                             capture_output=True, text=True, check=True)
    total, right, found, extra = Counter(), Counter(), Counter(), 0
    for page, t, got in zip(pages, truth, documents(run.stdout), strict=True):
        left = list(got)
        for e in t["exercises"]:
            best = max(left, key=lambda g: overlap(e["box"], g["box"]), default=None)
            hit = best is not None and overlap(e["box"], best["box"]) > .3
            if hit:
                left.remove(best)
            if not e["complete"]:
                continue
            layout = "fraction" if any("/" in o for o in e["operands"]) else e["layout"]
            ok = hit and all(best[k] == e[k] for k in ("operands", "operators", "answer"))
            for key in ("all", layout, t["kind"] + " page"):
                total[key] += 1
                found[key] += hit
                right[key] += ok
            if not ok and a.misses > 0:
                a.misses -= 1
                print(f"{page.stem} {layout} at {e['box'][:2]}: {e['text']}  read as  {best['text'] if hit else 'nothing'}")
        extra += len(left)
    for key, n in total.items():
        print(f"{key:12} {right[key] / n:7.2%} right, {found[key] / n:7.2%} found, of {n}")
    print(f"{extra / len(pages):.2f} exercises per page that aren't there")


if __name__ == "__main__":
    main()
