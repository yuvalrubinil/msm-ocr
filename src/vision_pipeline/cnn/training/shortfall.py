"""Where one model falls short of another, as pictures: every benchmark exercise model X reads worse than model Y.

    python training/shortfall.py cnn16-v8 cnn16-v4

Writes assets/models/<X>/shortfall-vs-<Y>-1.png, -2.png...: each exercise cut out of its photo, with what each model
read. Over every symbol: Y's class and how sure it was (blue), under it: X's (black); a red box where they differ.
Models as in compare.py: a folder name in assets/models/, or a path to best.pt.
"""
import argparse, json, subprocess, tempfile
import cv2, numpy as np, torch
from compare import B, ROOT, Model, bench

BLUE, BLACK, RED, GREEN, GRAY = (150, 70, 0), (0, 0, 0), (0, 0, 220), (0, 150, 0), (110, 110, 110)  # BGR
PER_IMAGE = 8


def pretty(latex):
    out = latex.replace("\\begin{array}{r} ", "").replace(" \\end{array}", "").replace(" \\\\ \\hline", " |").replace(" \\\\ ", " ; ")
    for a, b in [("\\square", "□"), ("\\times", "x"), ("\\div", ":"), ("\\bigcirc", "O"), ("\\approx", "~"), ("\\frac{", "("),
                 ("}{", "/"), ("^{", "^("), ("}", ")"), ("{", "(")]:
        out = out.replace(a, b)
    return out


@torch.no_grad()
def symbols(photo, models):
    """The photo's symbols as cv finds them: [(box, {model name: (class, how sure)})]."""
    with tempfile.NamedTemporaryFile() as f:
        run = subprocess.run([ROOT / "build/find_symbols", "--images", f.name, photo], capture_output=True, text=True, check=True)
        images = np.fromfile(f.name, np.uint8).reshape(-1, 1, 32, 32)
    boxes = [s["box"] for s in json.loads(run.stdout)["symbols"] if s["kind"] == "glyph"]
    names = {}
    for m in models:
        p, k = m.net(torch.from_numpy(images).float() / 255).softmax(1).max(1) if len(images) else (torch.zeros(0), torch.zeros(0, dtype=torch.long))
        names[m.name] = [(m.classes[i], float(q)) for q, i in zip(p, k)]
    return [(b, {n: v[i] for n, v in names.items()}) for i, b in enumerate(boxes)]


def text(img, s, at, color, scale=.6, bold=1):
    cv2.putText(img, s, at, cv2.FONT_HERSHEY_SIMPLEX, scale, color, bold, cv2.LINE_AA)


def row(photo, want, x, y, readings, found):
    """One exercise: the photo around it with both models' symbols, and a panel with what each read."""
    im = cv2.imread(str(B.BENCH / "photos" / photo))
    boxes = [readings[n][1][j]["box"] for n, (_, _, j) in ((x.name, readings[x.name][0]), (y.name, readings[y.name][0])) if j is not None]
    if boxes:
        b = np.array(boxes)
        x0, y0 = b[:, 0].min(), b[:, 1].min()
        x1, y1 = (b[:, 0] + b[:, 2]).max(), (b[:, 1] + b[:, 3]).max()
        pad = int(max(40, .3 * (y1 - y0)))
        x0, y0, x1, y1 = max(0, x0 - pad), max(0, y0 - pad), min(im.shape[1], x1 + pad), min(im.shape[0], y1 + pad)
    else:
        x0, y0, y1, x1 = 0, 0, *im.shape[:2]
    crop = im[y0:y1, x0:x1].copy()
    s = min(900 / crop.shape[1], 360 / crop.shape[0])
    crop = cv2.copyMakeBorder(cv2.resize(crop, None, fx=s, fy=s), 34, 34, 0, 900 - int(crop.shape[1] * s), cv2.BORDER_CONSTANT, value=(255, 255, 255))
    for (bx, by, bw, bh), seen in found:
        if not (x0 <= bx and bx + bw <= x1 and y0 <= by and by + bh <= y1):
            continue
        (cx, px), (cy, py) = seen[x.name], seen[y.name]
        X, Y, W, H = int((bx - x0) * s), int((by - y0) * s) + 34, int(bw * s), int(bh * s)
        cv2.rectangle(crop, (X, Y), (X + W, Y + H), RED if cx != cy else GREEN, 2)
        text(crop, f"{cy} {py:.0%}", (X, Y - 6), BLUE, .55, 2)
        text(crop, f"{cx} {px:.0%}", (X, Y + H + 20), BLACK, .55, 2)
    panel = np.full((crop.shape[0], 620, 3), 255, np.uint8)
    text(panel, photo, (10, 30), BLACK, .7, 2)
    text(panel, f"written: {pretty(want['latex'])}"[:62], (10, 70), GREEN, .55, 1)
    for k, (m, color) in enumerate(((y, BLUE), (x, BLACK))):
        status, score, j = readings[m.name][0]
        got = pretty(readings[m.name][1][j]["latex"]) if j is not None else "(missed)"
        text(panel, f"{m.name}: {status} {score:.2f}  {got}"[:62], (10, 110 + 34 * k), color, .55, 1)
    text(panel, f"above a box: {y.name}, under it: {x.name}; red: they differ", (10, panel.shape[0] - 14), GRAY, .45, 1)
    return np.hstack([crop, panel])


def main():
    ap = argparse.ArgumentParser(description="pictures of every benchmark exercise model X reads worse than model Y")
    ap.add_argument("x", help="the model that falls short")
    ap.add_argument("y", help="the model it falls short of")
    a = ap.parse_args()
    x, y = Model(a.x), Model(a.y)
    runs, truth = {}, None
    for m in (x, y):
        runs[m.name], truth = bench(m)
    rows, lines = [], []
    for photo in sorted(truth):
        found = None
        for k, want in enumerate(truth[photo]["exercises"]):
            (sx, cx, _), (sy, cy, _) = runs[x.name][photo][1][k], runs[y.name][photo][1][k]
            if not (B.RANK[sx] < B.RANK[sy] or (sx == sy == "partly" and cx < cy - .005)):
                continue
            found = found or symbols(B.BENCH / "photos" / photo, (x, y))
            readings = {m.name: (runs[m.name][photo][1][k], runs[m.name][photo][0]) for m in (x, y)}
            rows.append(row(photo, want, x, y, readings, found))
            lines.append(f"  {photo}: {want['latex']}  {y.name} {sy} {cy:.2f}, {x.name} {sx} {cx:.2f}")
    if not rows:
        return print(f"{x.name} reads nothing worse than {y.name}")
    print(f"{x.name} reads {len(rows)} exercises worse than {y.name}:\n" + "\n".join(lines))
    width = max(r.shape[1] for r in rows)
    rows = [np.pad(r, ((0, 8), (0, width - r.shape[1]), (0, 0)), constant_values=200) for r in rows]
    for i in range(0, len(rows), PER_IMAGE):
        out = x.pt.parent / f"shortfall-vs-{y.name}-{i // PER_IMAGE + 1}.png"
        cv2.imwrite(str(out), np.vstack(rows[i:i + PER_IMAGE]))
        print(out.relative_to(ROOT))


if __name__ == "__main__":
    main()
