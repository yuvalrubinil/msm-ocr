"""Real handwritten symbols from MathWriting (Google, 2024), as pen strokes. https://github.com/google-research/mathwriting

MathWriting has 230k handwritten expressions, and 6k single symbols cut out of them. The expressions don't say which
strokes make which symbol, so we cut them ourselves: strokes that overlap left to right are one symbol (the two bars of
an "=", the dot of an "i"). An expression is kept only when that gives exactly as many symbols as its LaTeX has, and then
they're labelled in order. Fractions and roots overlap, so they never match, and are left out.

Only the symbols we need are kept, as strokes: generate_dataset.py draws them with the page's own pen.
The first run reads the 3 GB archive once (a few minutes) and keeps what it found in glyphs.pkl, next to it.

    python mathwriting.py            build glyphs.pkl, and print how many of each symbol there are
    python mathwriting.py --sheet    also draw some of each in mathwriting.png, to check by eye
"""
import argparse, html, pickle, re, tarfile
from collections import Counter, defaultdict
import numpy as np
import sources

# MathWriting's split -> ours. Its symbols are cut from its train inks.
SPLIT = {"train": "train", "symbols": "train", "valid": "val", "test": "test"}
# A LaTeX token -> our symbol. Everything else is drawn but not kept.
KEEP = {**{d: d for d in "0123456789"}, "+": "+", r"\times": "×", "/": "/", r"\div": "÷", "(": "(", ")": ")", "<": "<", ">": ">",
        r"\approx": "≈", "?": "?", r"\lt": "<", r"\gt": ">"}
# Commands that are one symbol on paper, so they can be counted. An expression with any other command is skipped.
ONE = set(r"""\alpha \beta \gamma \delta \epsilon \varepsilon \zeta \eta \theta \vartheta \iota \kappa \lambda \mu \nu \xi \pi
\varpi \rho \varrho \sigma \varsigma \tau \upsilon \phi \varphi \chi \psi \omega \Gamma \Delta \Theta \Lambda \Xi \Pi \Sigma
\Upsilon \Phi \Psi \Omega \times \div \cdot \pm \mp \le \ge \leq \geq \ne \neq \approx \sim \simeq \equiv \infty \partial
\nabla \forall \exists \in \notin \subset \subseteq \cup \cap \rightarrow \leftarrow \Rightarrow \to \lt \gt \prime \ell
\int \sum \prod \oint \{ \} \| \% \# \& \_ \angle \perp \circ \bullet \star \ast \neg \wedge \vee \oplus \otimes \odot
\mid \emptyset \hbar \aleph""".split())
TOKEN = re.compile(r"\\[a-zA-Z]+|\\.|.")
# Width / height a symbol may have. Many of MathWriting's are written small and quick, as a power: a 2 twice as wide as
# it's high. Drawn as a whole digit, that's no 2 anyone writes on a worksheet.
SHAPE = {**{d: (.2, 1.15) for d in "023456789"}, "1": (0, .7), "(": (0, .75), ")": (0, .75), "/": (0, 1), "?": (0, .8),
         "+": (.45, 1.8), "×": (.5, 1.7), "<": (.5, 1.7), ">": (.45, 1.5), "÷": (.45, 1.8), "≈": (.8, 2.2)}


def tokens(label):
    """The symbols an expression is written with, left to right, or None if we can't tell."""
    out = []
    for t in TOKEN.findall(label):
        if t in "{}_^ ":
            continue
        if t.startswith("\\") and t not in ONE:
            return None
        out.append(t)
    return out


def parse(text):
    """-> (label, strokes): each stroke an N x 2 array, y down."""
    label = re.search(r'type="normalizedLabel">(.*?)</annotation>', text) or re.search(r'type="label">(.*?)</annotation>', text)
    strokes = []
    for t in re.findall(r"<trace(?:\s[^>]*)?>(.*?)</trace>", text, re.S):
        pts = np.array([[float(v) for v in p.split()[:2]] for p in t.split(",") if p.strip()], np.float32)
        if len(pts):
            strokes.append(pts)
    return html.unescape(label.group(1)) if label else "", strokes


def cut(strokes):
    """Strokes grouped into symbols, left to right: strokes that overlap left to right are one symbol."""
    groups = []  # [x0, x1, [stroke indices]]
    for i in np.argsort([s[:, 0].min() for s in strokes], kind="stable"):
        x0, x1 = strokes[i][:, 0].min(), strokes[i][:, 0].max()
        if groups:
            g = groups[-1]
            overlap = min(x1, g[1]) - max(x0, g[0])
            if overlap > .4 * min(x1 - x0, g[1] - g[0]) or (overlap > 0 and min(x1 - x0, g[1] - g[0]) < 1e-6):
                g[0], g[1] = min(g[0], x0), max(g[1], x1)
                g[2].append(i)
                continue
        groups.append([x0, x1, [i]])
    return [[strokes[i] for i in sorted(g[2])] for g in groups]


def plausible(name, strokes):
    """Is it shaped like this symbol as it's written on a worksheet? strokes: normalized, height 1."""
    w = float(np.ptp(np.vstack(strokes).astype(np.float32)[:, 0]))
    lo, hi = SHAPE[name]
    return lo <= w <= hi


def normalize(strokes):
    """Strokes moved to (0, 0), in units of the symbol's height; float16 to keep the file small."""
    allp = np.vstack(strokes)
    lo, hi = allp.min(0), allp.max(0)
    scale = max(hi[1] - lo[1], 1e-3)
    return [((s - lo) / scale).astype(np.float16) for s in strokes]


def build(archive=None):
    """-> {(split, symbol): [strokes]} from the archive, also saved in glyphs.pkl."""
    archive = archive or sources.path(sources.MATHWRITING)
    found, seen = defaultdict(list), Counter()
    with tarfile.open(archive, "r:gz") as tar:
        for m in tar:
            parts = m.name.split("/")
            if not m.isfile() or len(parts) < 2 or parts[-2] not in SPLIT or not m.name.endswith(".inkml"):
                continue
            split, kind = SPLIT[parts[-2]], parts[-2]
            label, strokes = parse(tar.extractfile(m).read().decode())
            if not strokes:
                continue
            if kind == "symbols":
                if label in KEEP and plausible(KEEP[label], g := normalize(strokes)):
                    found[split, KEEP[label]].append(g)
                continue
            seen["expressions"] += 1
            want = tokens(label)
            if not want or not any(t in KEEP for t in want):
                continue
            groups = cut(strokes)
            if len(groups) != len(want):
                seen["unmatched"] += 1
                continue
            seen["matched"] += 1
            for t, g in zip(want, groups):
                if t in KEEP and plausible(KEEP[t], g := normalize(g)):
                    found[split, KEEP[t]].append(g)
    found = clean(dict(found))
    with open(GLYPHS, "wb") as f:
        pickle.dump(found, f, protocol=pickle.HIGHEST_PROTOCOL)
    print(f"mathwriting: {seen['expressions']} expressions, {seen['matched']} cut into their symbols, "
          f"{seen['unmatched']} with symbols we care about that didn't", flush=True)
    return found


def render(strokes, size=28):
    """A small picture of a symbol: ink 1 on 0, its longer side 20 px, in the middle."""
    import cv2
    allp = np.vstack(strokes).astype(np.float32)
    span = max(float(np.ptp(allp[:, 0])), float(np.ptp(allp[:, 1])), 1e-3)
    s, k = 20 / span, 4
    off = (size - (allp.max(0) - allp.min(0)) * s) / 2 - allp.min(0) * s
    img = np.zeros((size * k, size * k), np.uint8)
    for st in strokes:
        q = np.round((np.asarray(st, np.float32) * s + off) * k).astype(np.int32)
        if len(q) == 1:
            cv2.circle(img, tuple(map(int, q[0])), 2 * k, 255, -1, cv2.LINE_AA)
        else:
            cv2.polylines(img, [q], False, 255, 2 * k, cv2.LINE_AA)
    return cv2.resize(img, (size, size), interpolation=cv2.INTER_AREA)


def clean(glyphs, least=.1):
    """Leave out symbols that were labelled wrong: when one stroke went to the wrong symbol and another was split off,
    the count still matches and every label after it is off by one. Two small models each judge the half they didn't
    train on; a symbol whose label gets under 10% is dropped. Unlike EMNIST's unreadable digits (see generate_dataset.py),
    this is done in every split: these are mistakes of our cutting, not hard handwriting."""
    import torch
    from torch import nn
    dev = "cuda" if torch.cuda.is_available() else "cpu"
    torch.manual_seed(0)
    keys = sorted(glyphs)
    names = sorted({n for _, n in keys})
    owner = [(key, i) for key in keys for i in range(len(glyphs[key]))]
    x = torch.from_numpy(np.stack([render(glyphs[k][i]) for k, i in owner])).float()[:, None].div(255).to(dev)
    y = torch.tensor([names.index(k[1]) for k, _ in owner], device=dev)
    half = torch.randperm(len(y), device=dev) % 2
    prob = torch.zeros(len(y), device=dev)
    for part in (0, 1):
        tr, te = (half != part).nonzero()[:, 0], (half == part).nonzero()[:, 0]
        c = lambda i, o: [nn.Conv2d(i, o, 3, padding=1), nn.BatchNorm2d(o), nn.ReLU(), nn.MaxPool2d(2)]
        net = nn.Sequential(*c(1, 32), *c(32, 64), *c(64, 64), nn.Flatten(), nn.Dropout(.3), nn.Linear(576, len(names))).to(dev)
        opt = torch.optim.AdamW(net.parameters(), 2e-3)
        # Every symbol as often as the others: there are far more digits than "?" or "≈".
        weight = (1 / torch.bincount(y[tr], minlength=len(names)).clamp(min=1).float())[y[tr]]
        for _ in range(4):
            for b in tr[torch.multinomial(weight, len(tr), replacement=True)].split(512):
                opt.zero_grad()
                nn.functional.cross_entropy(net(x[b]), y[b]).backward()
                opt.step()
        net.eval()
        with torch.no_grad():
            for b in te.split(4096):
                prob[b] = net(x[b]).softmax(1).gather(1, y[b, None])[:, 0]
    bad = (prob < least).cpu().numpy()
    out = defaultdict(list)
    for (key, i), drop in zip(owner, bad):
        if not drop:
            out[key].append(glyphs[key][i])
    dropped = Counter(k[1] for (k, _), d in zip(owner, bad) if d)
    print(f"mathwriting: left out {int(bad.sum()):,} of {len(bad):,} as labelled wrong:", dict(sorted(dropped.items())), flush=True)
    return dict(out)


GLYPHS = sources.path(sources.MATHWRITING).with_name("glyphs.pkl")


def load():
    if GLYPHS.exists():
        with open(GLYPHS, "rb") as f:
            return pickle.load(f)
    return build()


def counts(glyphs):
    names = sorted({n for _, n in glyphs})
    for sp in ("train", "val", "test"):
        print(f"{sp:5}", "  ".join(f"{n} {len(glyphs.get((sp, n), [])):,}" for n in names))


def sheet(glyphs, out="mathwriting.png", n=24):
    import cv2
    names = sorted({n for _, n in glyphs})
    cell = 48
    img = np.full((len(names) * cell, n * cell), 255, np.uint8)
    r = np.random.default_rng(0)
    for row, name in enumerate(names):
        pool = [g for sp in ("train", "val", "test") for g in glyphs.get((sp, name), [])]
        for k in range(min(n, len(pool))):
            strokes = pool[r.integers(len(pool))]
            w = max(float(np.vstack(strokes)[:, 0].max()), 1e-3)
            s = (cell - 12) / max(1, w)
            for st in strokes:
                q = (np.asarray(st, np.float32) * s + 6).astype(np.int32)
                cv2.polylines(img, [q + [k * cell, row * cell]], False, 0, 2, cv2.LINE_AA)
        cv2.putText(img, name, (2, row * cell + 12), cv2.FONT_HERSHEY_SIMPLEX, .4, 120, 1)
    cv2.imwrite(out, img)
    print("drew", out)


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--sheet", action="store_true", help="draw some of each symbol in mathwriting.png")
    ap.add_argument("--archive", help="read this archive instead (such as the small excerpt), without saving")
    a = ap.parse_args()
    if a.archive:
        GLYPHS = sources.ROOT / "mathwriting/glyphs-excerpt.pkl"
    g = build(a.archive) if a.archive or not GLYPHS.exists() else load()
    counts(g)
    if a.sheet:
        sheet(g)
