"""Generate the dataset: fake worksheet photos with labels, in assets/dataset/synthetic/{train,val,test}/ (not in git).

Build the C++ code first. The sources (EMNIST, HASYv2, MathWriting and fonts) are downloaded the first time, into
assets/dataset/sources/ (see sources.py), and never again.

    python generate_dataset.py --count 1000        1000 pages: 800 train, 100 val, 100 test
    python generate_dataset.py --download          only download the sources (--verify: also check every checksum)
    python generate_dataset.py --divide 70 15 15   another divide, in percent
    python generate_dataset.py --preview           also draw review images in synthetic/preview/
    python generate_dataset.py --find-unreadable   only list bad EMNIST digits, so that pages skip them

Then it cuts the symbols out of the pages into synthetic/crops/, for training the CNN (see make_crops.py).

A page is <id>.jpg and <id>.json (every symbol and exercise with its box).
The splits never share an EMNIST digit, a HASY writer, a MathWriting ink or a font, so val and test scores are honest.
"""
import argparse, csv, gzip, hashlib, io, json, tarfile, zipfile
from collections import defaultdict
from functools import lru_cache
from multiprocessing import get_context
from pathlib import Path
import cv2, numpy as np
from fontTools.ttLib import TTFont
from PIL import Image, ImageDraw, ImageFont
import make_crops, mathwriting, sources

HERE = Path(__file__).resolve().parent
DATA = make_crops.DATA
OUT = DATA / "synthetic"
REJECTED = HERE / "EMNIST_rejected.txt"
SPLITS = ("train", "val", "test")
DIGITS = "0123456789"
HASY_DIR = {"+": "plus", "×": "times", "/": "slash", "<": "less", ">": "greater", "≈": "approx"}
# Height relative to a digit, and vertical center (0 = digit top, 1 = digit bottom).
SIZE = {"+": (.55, .55), "×": (.5, .55), "-": (.08, .55), "=": (.3, .55), "÷": (.5, .55), "·": (.13, .55),
        "/": (1.1, .5), "?": (1.05, .5), ":": (.45, .6), ".": (.13, .97), ",": (.28, 1.05), "(": (1.25, .5), ")": (1.25, .5),
        "□": (.95, .5), "<": (.55, .55), ">": (.55, .55), "≈": (.38, .55), "○": (.95, .5)}
HASY_CLASSES = {"+": "plus", r"\times": "times", "x": "times", "X": "times", r"\ast": "times", "/": "slash", "<": "less", ">": "greater",
                r"\approx": "approx"}
HAND_FONTS = [str(sources.path(d)) for d in sources.HAND_FONTS]
PRINT_FONTS = [str(sources.path(d)) for d in sources.PRINT_FONTS]
LABEL_FONT = next(f for f in PRINT_FONTS if f.endswith("/DejaVuSans.ttf"))  # for the review images
# Of every 5 fonts, one is kept for val and one for test.
FONTS = {sp: {kind: [f for i, f in enumerate(fonts) if {3: "val", 4: "test"}.get(i % 5, "train") == sp]
              for kind, fonts in (("hand", HAND_FONTS), ("print", PRINT_FONTS))} for sp in SPLITS}
NORMAL = {"×": "*", "·": "*", "÷": "/", ":": "/"}
COLORS = {"emnistdigits": (0, 150, 0), "HASY": (220, 120, 0), "mathwriting": (0, 150, 170), "synthetic_font": (200, 0, 160),
          "synthetic_stroke": (30, 60, 230)}  # RGB


# ---------- EMNIST and HASY ----------

SYMBOLS = defaultdict(list)  # (source, split, name) -> images, dark ink on white


def emnist(part):
    """Images and labels of EMNIST's own "train" or "test" part."""
    with zipfile.ZipFile(sources.path(sources.EMNIST)) as zf:
        raw = lambda kind, header: np.frombuffer(gzip.decompress(zf.read(f"gzip/emnist-digits-{part}-{kind}-ubyte.gz")), np.uint8, offset=header)
        # EMNIST stores images transposed, light ink on black.
        return 255 - raw("images-idx3", 16).reshape(-1, 28, 28).transpose(0, 2, 1), raw("labels-idx1", 8)


def load_emnist():
    rejected = set(map(int, REJECTED.read_text().split())) if REJECTED.exists() else set()
    for i, (img, y) in enumerate(zip(*emnist("train"))):
        if i not in rejected:
            SYMBOLS["emnistdigits", "train", str(y)].append(img)
    for i, (img, y) in enumerate(zip(*emnist("test"))):  # EMNIST's test part, halved
        SYMBOLS["emnistdigits", ("val", "test")[i % 2], str(y)].append(img)


def hasy_split(user):
    """A writer is in one split only. One writer drew about 85% of these symbols, so that one is in train."""
    if user == "16925":
        return "train"
    # The "137" was picked so that every symbol is in every split.
    return {0: "val", 1: "test"}.get(int(hashlib.md5(f"137:{user}".encode()).hexdigest(), 16) % 5, "train")


def load_hasy():
    found = []
    with tarfile.open(sources.path(sources.HASY)) as tar:
        files = {m.name.removeprefix("./"): m for m in tar.getmembers() if m.isfile()}
        table = io.TextIOWrapper(tar.extractfile(files["hasy-data-labels.csv"]), "utf-8", newline="")
        rows = [r for r in csv.DictReader(table) if r["latex"] in HASY_CLASSES]
        for r in sorted(rows, key=lambda r: files[r["path"]].offset):  # in archive order, which is faster
            png = np.frombuffer(tar.extractfile(files[r["path"]]).read(), np.uint8)
            found.append((r["path"], hasy_split(r["user_id"]), HASY_CLASSES[r["latex"]], cv2.imdecode(png, 0)))
    for _, split, name, img in sorted(found, key=lambda f: f[0]):
        SYMBOLS["HASY", split, name].append(img)


INKS = {}  # (split, symbol) -> MathWriting symbols, as strokes; see mathwriting.py
# The part of handwritten symbols taken from MathWriting, where it has them: of the digits not drawn by code, and of the rest.
MATHWRITING = {"digit": .3, "symbol": .4}


def load_mathwriting():
    INKS.update(mathwriting.load())


def from_ink(name, h, pen, r, split):
    """A MathWriting symbol h px high, drawn with the page's pen; None if there's none of it in this split."""
    pool = INKS.get((split, name))
    # A symbol it has few of, such as "?", is taken less often, or those few would be seen over and over: the full share
    # from 1000 of them in train.
    if not pool or r.random() > len(INKS.get(("train", name), [])) / 1000:
        return None
    strokes = [np.asarray(st, np.float32) for st in pool[r.integers(len(pool))]]
    k, pad = 4, int(pen * 2 + 6)
    strokes = [st * h for st in strokes]
    allp = np.vstack(strokes)
    lo = allp.min(0)
    w, hh = (allp.max(0) - lo + 2 * pad).astype(int) + 1
    m = np.zeros((hh * k, w * k), np.uint8)
    for st in strokes:
        q = np.round((st - lo + pad) * k).astype(np.int32)
        if len(q) == 1 or np.ptp(st, 0).max() < pen * .5:  # a dot
            cv2.circle(m, tuple(map(int, q.mean(0))), max(2, int(pen * .75 * k)), 255, -1, cv2.LINE_AA)
        else:
            cv2.polylines(m, [q], False, 255, max(2, int(pen * k)), cv2.LINE_AA)
    return crop(cv2.resize(m, (w, hh), interpolation=cv2.INTER_AREA).astype(np.float32) / 255)


# ---------- one symbol: an ink mask (float 0..1, tightly cropped) ----------

def crop(m, t=.15):
    ys, xs = np.where(m > t)
    if len(ys) == 0:
        return m
    y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
    return m[max(0, y0 - 1):y1 + 1, max(0, x0 - 1):x1 + 1]


# ---------- strokes drawn by code ----------

def _smooth(pts, n=14):
    """Catmull-Rom curve through the points."""
    p = np.array([pts[0], *pts, pts[-1]], float)
    if len(pts) == 2:
        return np.array(pts, float)
    out = []
    for i in range(1, len(p) - 2):
        t = np.linspace(0, 1, n, endpoint=False)[:, None]
        a, b, c, d = p[i - 1:i + 3]
        out.append(.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t ** 2 + (3 * b - a - 3 * c + d) * t ** 3))
    return np.vstack([*out, p[-1:]])


def _shape(ch, r, neat=False):
    """Strokes in a unit box: (points, curved?). Dots are single points. neat: printed, not handwritten."""
    u = r.uniform
    j = lambda *pts: [(x + r.normal(0, .025), y + r.normal(0, .02)) for x, y in pts]  # slightly off, as people draw
    if ch == "4" and r.random() < .5:   # open 4 with a sharp corner and a low bowl, in one stroke
        low, up, x = u(.68, .98), u(.02, .45), u(.5, .75)
        return [(j((u(0, .08), 0), (u(0, .12), low * .5), (u(.1, .28), low), (x, up), (x + u(-.02, .06), u(.6, .8)), (x + u(0, .3), u(.92, 1.02))),
                 r.random() < .5)]
    if ch == "4":   # open 4: a "u" whose right stroke runs on below
        low, tail = u(.48, .8), u(.95, 1.1)
        x = u(.62, .85)
        s = [([(u(.02, .12), 0), (u(.02, .1), low * .65), (u(.18, .28), low), (x * .75, low * .97), (x, low * u(.6, .8))], True)]
        s.append(([(x + u(-.04, .06), u(-.02, .18)), (x + u(-.03, .04), tail)], False))
        return s
    if ch == "1":   # flagged 1
        x = u(.42, .62)
        return [([(u(0, .12), u(.2, .6)), (x, 0), (x + u(-.14, .04), 1)], False)]
    if ch == "7":   # crossed 7
        x = u(.28, .42)
        y = u(.46, .58)
        return [([(0, u(0, .06)), (u(.62, .75), u(-.03, .04)), (x, 1)], False), ([(x - u(.1, .2), y), (x + u(.3, .42), y + u(-.06, .03))], False)]
    if ch == "0":
        w = u(.5, .8)
        return [(j((w * .6, 0), (w * .1, .2), (0, .6), (w * .4, 1), (w * .9, .8), (w, .35), (w * u(.5, .7), u(-.02, .06))), True)]
    if ch == "2":
        w, foot = u(.5, .75), u(.9, 1)
        s = [(0, u(.08, .25)), (w * .5, 0), (w * .95, .22), (w * .6, .62), (w * .1, foot)]
        if r.random() < .4:  # with a loop at the corner
            return [(j(*s, (w * .05, foot - .12), (w * .4, foot - .08), (w * u(1, 1.4), foot)), True)]
        return [(j(*s), True), (j((w * .1, foot), (w * u(.95, 1.4), foot + u(-.1, .03))), False)]
    if ch == "3":
        w, mid = u(.5, .75), u(.38, .5)
        return [(j((w * u(0, .2), u(.02, .12)), (w * .55, 0), (w * .9, .18), (w * u(.3, .5), mid), (w * .95, mid + .22), (w * .7, .94), (0, u(.88, 1))), True)]
    if ch == "5":
        w = u(.5, .75)
        return [(j((w * .25, 0), (w * .12, .42), (w * .6, .38), (w, .66), (w * .65, .96), (0, u(.88, 1))), True),
                (j((w * .25, 0), (w * u(.8, 1.3), u(-.06, .06))), False)]
    if ch == "6":
        w = u(.5, .75)
        return [(j((w * u(.6, 1), 0), (w * .25, .3), (0, .7), (w * .35, 1), (w * .95, .82), (w * .75, .55), (w * .12, u(.62, .78))), True)]
    if ch == "8":
        w, mid = u(.45, .7), u(.42, .52)
        return [(j((w * .9, u(.08, .18)), (w * .5, 0), (w * .1, .2), (w * .5, mid), (w, .76), (w * .5, 1), (0, .76), (w * .5, mid), (w * .9, .2), (w * u(.6, .9), u(0, .08))), True)]
    if ch == "9":   # a loop, sometimes small, with a long tail
        w, loop = u(.35, .65), u(.3, .5)
        return [(j((w, loop * .35), (w * .55, 0), (0, loop * .5), (w * .4, loop), (w * .95, loop * .45), (w * u(.85, 1), .6), (w * u(.2, .95), 1)), True)]
    if ch == "+":
        return [([(0, .5 + u(-.06, .06)), (1, .5 + u(-.08, .06))], False), ([(.5 + u(-.08, .08), 0), (.5 + u(-.08, .08), 1)], False)]
    if ch == "×":
        return [([(u(0, .1), u(0, .1)), (u(.9, 1), u(.9, 1))], False), ([(u(.9, 1), u(0, .1)), (u(0, .1), u(.9, 1))], False)]
    if ch == "/":
        return [([(u(.4, .55), 0), (0, 1)], False)]
    if ch == "-":
        return [([(0, u(-.05, .05)), (1, u(-.05, .05))], False)]
    if ch == "=":
        return [([(0, u(0, .06)), (1, u(-.04, .06))], False), ([(u(0, .06), .42 + u(-.04, .04)), (1, .42 + u(-.06, .04))], False)]
    if ch == "÷":
        return [([(0, .5), (1, .5 + u(-.05, .05))], False), ([(.5 + u(-.06, .06), .04)], False), ([(.5 + u(-.06, .06), .96)], False)]
    if ch == ":":
        return [([(0, 0)], False), ([(u(-.05, .05), 1)], False)]
    if ch in "·.":
        return [([(0, 0)], False)]
    if ch == ",":
        return [([(.2, 0), (.25, .4), (0, 1)], True)]
    if ch == "□":   # a box for a missing number: printed, or drawn in one or two strokes
        w = u(.75, 1.25)
        if neat:
            return [([(0, 0), (w, 0), (w, 1), (0, 1), (0, 0)], False)]
        c = [(x + r.normal(0, .04), y + r.normal(0, .04)) for x, y in ((0, 0), (w, 0), (w, 1), (0, 1))]
        if r.random() < .3:
            return [([c[0], c[1], c[2]], False), ([c[0], c[3], c[2]], False)]
        return [([*c, (c[0][0] + u(-.04, .1), c[0][1] + u(-.06, .1))], False)]
    if ch in "<>":   # two arms meeting at a point, sometimes curved
        tip, spread = u(.4, .6), u(-.08, .08)
        arms = j((1, spread), (0, tip), (1, 1 + spread))
        if ch == ">":
            arms = [(1 - x, y) for x, y in arms]
        return [(arms, r.random() < .25)]
    if ch == "≈":   # two waves, one above the other; the top one sometimes shorter
        amp, gap = u(.07, .14), u(.32, .5)

        def wave(y0, start):
            xs = np.linspace(start, 1, 7)
            return [(x, y0 + amp * np.sin((x - start) / (1 - start) * 2 * np.pi + np.pi)) for x in xs]
        return [(j(*wave(0, u(0, .15) if r.random() < .3 else 0)), True), (j(*wave(gap, 0)), True)]
    if ch == "○":   # the empty circle of a comparison: round, sometimes a little open or overlapping
        w, a0 = u(.85, 1.15), u(0, 2 * np.pi)
        a = np.linspace(a0, a0 + 2 * np.pi + u(-.25, .35), 10)
        k = 1 + r.normal(0, .04, len(a))
        pts = [((1 + np.cos(t) * s) * w / 2, (1 + np.sin(t) * s) / 2) for t, s in zip(a, k)]
        return [(pts if neat else j(*pts), True)]
    if ch in "()":   # part of a circle, sometimes stretched, flattened or leaning
        sweep = np.deg2rad(u(60, 105))
        a = np.linspace(-sweep / 2, sweep / 2, 5) + u(-.12, .12)
        xs, ys = (1 - np.cos(a)) * u(.6, 1.15), np.sin(a)
        xs, ys = xs + u(-.1, .1) * (ys - ys.min()), (ys - ys.min()) / np.ptp(ys)
        if ch == ")":
            xs = -xs
        return [(list(zip(xs - xs.min(), ys)), True)]
    if ch == "?":
        if r.random() < .5:   # like a 3 that ends in a stem
            hook = j((0, u(.05, .15)), (.25, 0), (.5, .15), (u(.2, .35), u(.34, .42)), (u(.35, .5), .5), (u(.2, .35), u(.68, .78)))
        else:
            hook = [(0, .18), (.25, 0), (.55, .12), (.5, .36), (.25, .52), (.26, .74)]
        if not neat:  # children's: the hook taller or squashed, and the dot far below, a dash, or left out
            stretch = u(.75, 1.05)
            hook = [(x, y * stretch) for x, y in hook]
        x, low = hook[-1][0] + u(-.06, .06), hook[-1][1]
        dot = r.choice(["dot", "far", "dash", "none"], p=[.55, .25, .12, .08]) if not neat else "dot"
        tail = {"dot": [([(x, .98)], False)], "far": [([(x, min(low + u(.3, .5), 1.25))], False)],
                "dash": [([(x, .9), (x + u(-.03, .03), 1)], False)], "none": []}[dot]
        return [(hook, True)] + tail
    raise KeyError(ch)


STROKES = set("0123456789+×/-=÷:·.,?()□<>≈○")


def draw_stroke(ch, h, pen, r, neat=False):
    """h: full digit height in px. pen: ink width in px. neat: printed, not handwritten."""
    if ch in "·.":
        pen *= r.uniform(1.2, 1.7)
        scale = 1
    elif ch == "-":
        scale = h * r.uniform(.35, .6)
    elif ch == "=":
        scale = h * r.uniform(.4, .6)
    elif ch == "≈":
        scale = h * r.uniform(.5, .75)
    elif ch in ":,":
        scale = h * SIZE[ch][0] * .7
    else:
        scale = h * SIZE.get(ch, (1, .5))[0] * r.uniform(.9, 1.1)
    k, pad = 4, int(pen * 2 + 6)
    strokes = [(_smooth(p) if curved else np.array(p, float)) for p, curved in _shape(ch, r, neat)]
    strokes = [s * scale + (0 if len(s) < 2 else r.normal(0, scale * .008, s.shape)) for s in strokes]
    allp = np.vstack(strokes)
    lo = allp.min(0)
    w, hh = (allp.max(0) - lo + 2 * pad).astype(int) + 1
    m = np.zeros((hh * k, w * k), np.uint8)
    for s in strokes:
        q = np.round((s - lo + pad) * k).astype(np.int32)
        if len(q) == 1:
            cv2.circle(m, tuple(map(int, q[0])), max(2, int(pen * .75 * k)), 255, -1, cv2.LINE_AA)
        else:
            cv2.polylines(m, [q], False, 255, max(2, int(pen * k)), cv2.LINE_AA)
    return crop(cv2.resize(m, (w, hh), interpolation=cv2.INTER_AREA).astype(np.float32) / 255)


# ---------- real handwriting ----------

def from_dataset(source, name, h, pen, r, split):
    """Load, upscale and redraw a low-resolution sample with the page's pen width."""
    imgs = SYMBOLS[source, split, name]
    g = imgs[r.integers(len(imgs))]
    m = crop(np.pad(1 - g.astype(np.float32) / 255, 2), .4)
    s = h / m.shape[0]
    pad = int(pen * 2 + 4)
    big = cv2.resize(m, None, fx=s, fy=s, interpolation=cv2.INTER_CUBIC)
    big = cv2.GaussianBlur(np.pad(big, pad), (0, 0), max(.6, s * .55))
    ink = (big > .45).astype(np.uint8)
    inner, outer = cv2.distanceTransform(ink, cv2.DIST_L2, 5), cv2.distanceTransform(1 - ink, cv2.DIST_L2, 5)
    ridge = inner[(inner > 0) & (inner >= cv2.dilate(inner, np.ones((3, 3))))]
    half = float(np.median(ridge)) if len(ridge) else 1
    sdf = cv2.GaussianBlur(inner - outer, (0, 0), 1)
    grow = np.clip(pen / 2 - half, -half * .45, pen * .4)
    return crop(np.clip(sdf + grow + .5, 0, 1))


# ---------- fonts ----------

@lru_cache(512)
def _font(path, size):
    return ImageFont.truetype(path, size)


@lru_cache(None)
def _cap(path):
    b = _font(path, 200).getbbox("8", anchor="ls")
    return (b[3] - b[1]) / 200


@lru_cache(None)
def _chars(path):
    """What the font can draw. Anything else would come out as an empty box."""
    f = TTFont(path, fontNumber=0, lazy=True)
    chars = set(map(chr, f.getBestCmap() or {}))
    f.close()
    return chars


def from_font(ch, h, path):
    """Returns mask and its top relative to the digit top, or None if the font has no such character."""
    if ch not in _chars(path):
        return None
    f = _font(path, max(6, int(round(h / _cap(path)))))
    pad = int(h)
    im = Image.new("L", (int(h * 3) + pad, int(h * 4)))
    ImageDraw.Draw(im).text((pad, int(h * 2.5)), ch, 255, font=f, anchor="ls")
    a = np.asarray(im, np.float32) / 255
    if a.max() < .2:
        return None
    top = np.where(a.max(1) > .15)[0][0] - 1
    return crop(a), top - (int(h * 2.5) - h)


def slant(m, k):
    if abs(k) < .01:
        return m
    h, w = m.shape
    pad = int(abs(k) * h) + 2
    M = np.float32([[1, -k, pad + (k * h if k > 0 else 0)], [0, 1, 0]])
    return crop(cv2.warpAffine(m, M, (w + 2 * pad + 2, h)))


def make(ch, h, style, r):
    """-> (mask, top offset from digit top, source name)"""
    if style["kind"] == "font" and ch in "□○":  # few fonts have them, so they're drawn
        m = draw_stroke(ch, h, style["pen"], r, neat=True)
        return m, h * SIZE[ch][1] - m.shape[0] / 2, "synthetic_stroke"
    if style["kind"] == "font":
        res = from_font("x" if ch == "×" and style.get("x") else ch, h, style["font"])
        if res is not None:
            m, top = res
            if ch in "+×÷=-·<>≈":  # fonts place these inconsistently
                top = h * .52 - m.shape[0] / 2
            return m, top, "synthetic_font"
    hh = h * r.uniform(.9, 1.08) if ch in DIGITS else h
    pen = style["pen"] * r.uniform(.9, 1.1)
    m = None
    if ch in DIGITS:
        if r.random() < style["drawn"].get(ch, 0):
            m, src = draw_stroke(ch, hh, pen, r), "synthetic_stroke"
        elif r.random() < MATHWRITING["digit"] and (m := from_ink(ch, hh, pen, r, style["split"])) is not None:
            src = "mathwriting"
        else:
            m, src = from_dataset("emnistdigits", ch, hh, pen, r, style["split"]), "emnistdigits"
    elif r.random() < MATHWRITING["symbol"] and (m := from_ink(ch, hh * SIZE[ch][0], pen, r, style["split"])) is not None:
        src = "mathwriting"
    elif ch in HASY_DIR and r.random() < (.25 if ch in "<>" else .5):  # HASY has few < and >
        m, src = from_dataset("HASY", HASY_DIR[ch], hh * SIZE[ch][0], pen, r, style["split"]), "HASY"
    else:
        m, src = draw_stroke(ch, hh, pen, r), "synthetic_stroke"
    if ch in DIGITS and r.random() < OVERWRITTEN:
        # A child's correction: the new digit traced over harder, and part of the old one still showing. Still this digit.
        under = draw_stroke(str(r.choice([d for d in DIGITS if d != ch])), hh * r.uniform(.85, 1.05), pen * r.uniform(.7, 1), r)
        hu, wu = under.shape
        keep = r.choice(["top", "bottom", "left", "right"])  # the part that shows
        cut = {"top": np.s_[int(hu * r.uniform(.35, .6)):, :], "bottom": np.s_[:int(hu * r.uniform(.4, .65)), :],
               "left": np.s_[:, int(wu * r.uniform(.35, .6)):], "right": np.s_[:, :int(wu * r.uniform(.4, .65))]}[keep]
        under[cut] = 0
        m = overlay(m, m, *r.uniform(-1, 1, 2) * pen * .6)  # traced twice
        m = overlay(m, under, r.normal(0, .06) * m.shape[1], r.normal(0, .05) * m.shape[0])
    elif ch in DIGITS and r.random() < CROSSED_OUT:  # crossed out: not a digit any more
        m, src = overlay(m, scribble(m.shape[1], m.shape[0], pen, r), 0, 0), "reject"
    if style.get("slant"):
        m = slant(m, style["slant"] + r.normal(0, .02))
    if ch in DIGITS:
        top = h - m.shape[0] + r.normal(0, h * .03)
    else:
        top = h * SIZE[ch][1] - m.shape[0] / 2 + r.normal(0, h * .03)
    return m, top, src


OVERWRITTEN = .03  # handwritten digits written over another digit, as children correct an answer
CROSSED_OUT = .01  # handwritten digits scribbled over: a reject


def overlay(m, other, dx, dy):
    """Both masks in one, `other` moved by dx, dy from m's top left. m stays where it was: its top left is kept."""
    dx, dy = int(round(dx)), int(round(dy))
    x0, y0 = min(0, dx), min(0, dy)
    w, h = max(m.shape[1], dx + other.shape[1]) - x0, max(m.shape[0], dy + other.shape[0]) - y0
    out = np.zeros((h, w), np.float32)
    out[-y0:-y0 + m.shape[0], -x0:-x0 + m.shape[1]] = m
    s = np.s_[dy - y0:dy - y0 + other.shape[0], dx - x0:dx - x0 + other.shape[1]]
    out[s] = np.maximum(out[s], other)
    return out


def scribble(w, h, pen, r):
    """Back and forth over a w x h box, as when a child crosses out a digit."""
    k, n = 4, int(r.integers(7, 12))  # dense: a digit with a line or two through it may still be read
    m = np.zeros((h * k, w * k), np.uint8)
    xs = np.where(np.arange(n) % 2, r.uniform(.75, 1, n), r.uniform(0, .25, n)) * w
    ys = np.sort(r.uniform(.05, .95, n)) * h
    cv2.polylines(m, [np.stack([xs * k, ys * k], 1).astype(np.int32)], False, 255, max(2, int(pen * k)), cv2.LINE_AA)
    return cv2.resize(m, (w, h), interpolation=cv2.INTER_AREA).astype(np.float32) / 255


# ---------- pages ----------

class Page:
    def __init__(self, w, h, r):
        self.w, self.h, self.r = w, h, r
        self.ink = np.zeros((h, w), np.float32)       # ink coverage
        self.color = np.zeros((h, w, 3), np.float32)  # ink color
        self.ids = np.zeros((h, w), np.int32)         # which symbol owns each pixel
        self.symbols, self.exercises = [], []

        self.pending, self.taken = [], []

    def stamp(self, m, x, y, color, char, source, exercise):
        self.pending.append((m, int(round(x)), int(round(y)), color, char, source, exercise))

    def bounds(self):
        return (min(p[1] for p in self.pending), min(p[2] for p in self.pending),
                max(p[1] + p[0].shape[1] for p in self.pending), max(p[2] + p[0].shape[0] for p in self.pending))

    def commit(self, margin=0, meta=None):
        """Draw everything pending, unless it leaves the page or runs into something. Returns its box, or None."""
        if not self.pending:
            return None
        x0, y0, x1, y1 = box = self.bounds()
        fits = x0 >= 0 and y0 >= 0 and x1 <= self.w and y1 <= self.h and not any(
            x0 < b[2] + margin and x1 > b[0] - margin and y0 < b[3] + margin and y1 > b[1] - margin for b in self.taken)
        if fits:
            for m, x, y, color, char, source, exercise in self.pending:
                s = np.s_[y:y + m.shape[0], x:x + m.shape[1]]
                self.ink[s] = np.maximum(self.ink[s], m)
                self.color[s][m > .05] = color
                self.symbols.append({"char": "reject" if source == "reject" else char, "source": source, "exercise": exercise})
                self.ids[s][m > .3] = len(self.symbols)
            self.taken.append(box)
            if meta:
                self.exercises.append(meta)
        self.pending = []
        return box if fits else None


def bar(width, pen, r, hand):
    """A horizontal line, slightly wobbly if handwritten."""
    k, pad = 4, int(pen * 2 + 4)
    rise = r.normal(0, .02) * width if hand else 0
    hh = int(2 * pad + abs(rise) + 4)
    xs = np.linspace(0, width, 12)
    ys = np.linspace(0, rise, 12) + (np.cumsum(r.normal(0, .3, 12)) if hand else 0)
    ys += hh / 2 - ys.mean()
    m = np.zeros((hh * k, (int(width) + 2 * pad) * k), np.uint8)
    cv2.polylines(m, [np.stack([(xs + pad) * k, ys * k], 1).astype(np.int32)], False, 255, max(2, int(pen * k)), cv2.LINE_AA)
    m = cv2.resize(m, (m.shape[1] // k, hh), interpolation=cv2.INTER_AREA).astype(np.float32) / 255
    rows, cols = np.where(m.max(1) > .1)[0], np.where(m.max(0) > .1)[0]
    return m[rows[0]:rows[-1] + 1, cols[0]:cols[-1] + 1]


def text(page, chars, x, y, h, style, ex):
    """Lay characters left to right; returns the x where they end."""
    r = page.r
    for ch in chars:
        if ch == " ":
            x += h * r.uniform(.25, .45)
            continue
        m, top, src = make(ch, h, style, r)
        op = ch in "+-×÷·:=/<>≈"
        gap = h * (.25 if op else .1) * r.uniform(.7, 1.3)
        page.stamp(m, x + (gap if op else 0), y + top, style["color"], ch, src, ex)
        x += m.shape[1] + gap * (2 if op else 1)
    return x


def digits(n, h, style, r):
    return [make(ch, h, style, r) + (ch,) for ch in reversed(str(n))]


def number(page, glyphs, right, y, h, style, ex, pitch, comma=False):
    """Right-aligned digits in columns, for vertical exercises. Returns left edge."""
    i = 0
    for m, top, src, ch in glyphs:
        if ch == ".":  # between two columns
            page.stamp(m, right - i * pitch - m.shape[1] / 2, y + top, style["color"], ch, src, ex)
            continue
        page.stamp(m, right - (i + .5) * pitch - m.shape[1] / 2, y + top, style["color"], ch, src, ex)
        i += 1
    if comma and i > 3 and i == len(glyphs):
        m, top, src = make(",", h, style, page.r)
        page.stamp(m, right - 3 * pitch - m.shape[1] / 2, y + top, style["color"], ",", src, ex)
    return right - i * pitch


DECIMALS = .15  # this part of the + - × exercises
# This part of the exercises has brackets. Few: enough for the CNN to learn ( and ), not so many that it starts to see
# them in every 1. Horizontal: 2×(4+9)= or (8-2)×5=. Vertical: the second number, as (25).
BRACKETS = {"horizontal": .1, "vertical": .04}
MISSING = .12  # this part of the other horizontal exercises misses a number instead of the answer: 6×?=42


def blank(r):
    """What stands for a missing number: "?" or a box. A line is drawn by the caller."""
    return "□" if r.random() < .35 else "?"


def problem(r):
    op = r.choice(["+", "-", "×", "÷"], p=[.3, .25, .2, .25])
    hi = int(r.choice([10, 100, 1000, 10000], p=[.2, .4, .3, .1]))
    if op in "+-":
        a, b = sorted((int(r.integers(1, hi)), int(r.integers(1, hi))), reverse=True)
        c = a + b if op == "+" else a - b
    else:
        b, c = int(r.integers(2, 13)), int(r.integers(2, 100))
        a, b, c = (b * c, b, c) if op == "÷" else (c, b, b * c)
    if r.random() < .2:  # the child's answer may be wrong
        c = max(0, c + int(r.integers(-9, 10)))
    if op != "÷" and r.random() < DECIMALS:
        n = int(r.choice([1, 2], p=[.65, .35]))
        a, c = (f"{v / 10 ** n:.{n}f}" for v in (a, c))
        b = b if op == "×" else f"{b / 10 ** n:.{n}f}"
    glyph = str(r.choice(["×", "×", "·"])) if op == "×" else str(r.choice(["÷", ":", "/"], p=[.3, .2, .5])) if op == "÷" else str(op)
    return a, b, c, glyph


def bracketed(r):
    """An exercise with brackets. -> (as drawn, as text, operands, operator, answer)"""
    outer = str(r.choice(["×", "+", "-", "÷"], p=[.5, .2, .15, .15]))
    first = outer == "÷" or r.random() < .5   # the brackets come first, as in (8-2)×5
    a = int(r.integers(2, 13))
    v = a * int(r.integers(1, 10)) if outer == "÷" else int(r.integers(2, 25))  # what's in the brackets comes to v
    if outer == "-":  # nothing below 0
        a = int(r.integers(1, v)) if first else v + int(r.integers(0, 20))
    inner = str(r.choice(["+", "-"]))
    b, c = ((b := int(r.integers(1, v))), v - b) if inner == "+" else ((c := int(r.integers(1, 12))) + v, c)
    value = {"×": a * v, "+": a + v, "-": v - a if first else a - v, "÷": v // a}[outer]
    if r.random() < .2:  # the child's answer may be wrong
        value = max(0, value + int(r.integers(-9, 10)))
    glyph = str(r.choice(["×", "×", "·"])) if outer == "×" else str(r.choice(["÷", ":"])) if outer == "÷" else outer
    group = f"({b}{inner}{c})"
    left, right = (group, str(a)) if first else (str(a), group)
    o = NORMAL.get(glyph, glyph)
    return f"{left}{glyph}{right}", f"{left}{o}{right}", [left, right], o, value


def vertical(page, x, y, h, q, a_style):
    r, ex = page.r, len(page.exercises)
    a, b, c, op = problem(r)
    while NORMAL.get(op, op) == "/" or op == "·":
        a, b, c, op = problem(r)
    answer = str(c) if r.random() < .6 else None
    ga, gb = digits(a, h, q, r), digits(b, h, q, r)
    gc = digits(c, h, a_style, r) if answer else []
    widest = max(g[0].shape[1] for g in ga + gb + gc)
    # Mostly clear of each other; sometimes nearly touching, as children write.
    pitch = max(h * r.uniform(.6, .85), widest * r.uniform(1.0, 1.06) if r.random() < .12 else widest + h * r.uniform(.1, .22))
    comma = q["kind"] == "font" and r.random() < .5
    if comma:
        pitch = max(pitch, widest + h * .3)
    if "." in f"{a}{b}":
        pitch = max(pitch, widest + h * r.uniform(.38, .55))
    n = max(len(g) for g in (ga, gb, gc))
    right, gap = x + (n + 1) * pitch + h, h * r.uniform(1.2, 1.5)
    number(page, ga, right, y, h, q, ex, pitch, comma)
    left = number(page, gb, right, y + gap, h, q, ex, pitch, comma)
    brackets = r.random() < BRACKETS["vertical"]
    if brackets:  # around the second number
        for ch in "()":
            m, top, src = make(ch, h, q, r)
            space = h * r.uniform(.05, .2)
            px = left - space - m.shape[1] if ch == "(" else right + space
            page.stamp(m, px, y + gap + top, q["color"], ch, src, ex)
            if ch == "(":
                left = px
            else:
                end = px + m.shape[1]
    m, top, src = make(op, h, q, r)
    ox = min(left, right - len(ga) * pitch) - h * r.uniform(.25, .6) - m.shape[1]
    page.stamp(m, ox, y + gap * r.uniform(.55, 1) + top, q["color"], op, src, ex)
    ly = y + gap + h * r.uniform(1.15, 1.4)
    line = bar(max(right + pitch * .3, end if brackets else 0) - ox, q["pen"], r, q["kind"] == "hand")
    page.stamp(line, ox, ly, q["color"], "line", "synthetic_stroke", ex)
    if answer:
        number(page, gc, right, ly + h * .4, h, a_style, ex, pitch, comma)
    o, b = NORMAL.get(op, op), f"({b})" if brackets else str(b)
    return ({"layout": "vertical", "text": f"{a}{o}{b}={answer or ''}", "operands": [str(a), b], "operators": [o], "answer": answer})


APPROX = .07  # this part of the horizontal exercises use ≈: estimation, 608 + 391 ≈ 1000, or rounding, ___ ≈ 0.43


def estimate(page, x, y, h, q, a_style):
    r, ex = page.r, len(page.exercises)
    answer = None
    if r.random() < .2:  # a fraction to the nearest whole number: 7/9 ≈ ___
        n, d = int(r.integers(1, 20)), int(r.integers(2, 16))
        x = stack(page, n, d, x, y + h * .9, h, q, ex)
        x = text(page, "≈", x, y + h * .9, h, q, ex) + h * .2
        answer = str(round(n / d)) if r.random() < .4 else None
        if answer:
            text(page, answer, x, y + h * .9, h, a_style, ex)
        else:
            page.stamp(bar(h * r.uniform(1.5, 3), q["pen"], r, q["kind"] == "hand"), x, y + h * 1.9, q["color"], "blank", "synthetic_stroke", ex)
        return {"layout": "horizontal", "text": f"{n}/{d}~{answer or '_'}", "operands": [f"{n}/{d}"], "operators": [], "answer": answer}
    if r.random() < .5:  # rounding a number or a decimal, the answer on either side
        v = f"{r.integers(1, 100) / 100:.2f}" if r.random() < .5 else str(int(r.integers(11, 1000)))
        rounded = str(round(float(v), 1)) if "." in v else str(round(int(v), -1))
        if r.random() < .5:
            answer = rounded if r.random() < .4 else None
            if answer:
                x = text(page, answer, x, y, h, a_style, ex)
            else:
                w = h * r.uniform(1.5, 2.5)
                page.stamp(bar(w, q["pen"], r, q["kind"] == "hand"), x, y + h, q["color"], "blank", "synthetic_stroke", ex)
                x += w + h * .2
            text(page, f"≈{v}", x, y, h, q, ex)
            return {"layout": "horizontal", "text": f"{answer or '_'}~{v}", "operands": [v], "operators": [], "answer": answer}
        x = text(page, f"{v}≈", x, y, h, q, ex) + h * .2
        answer = rounded if r.random() < .5 else None
        if answer:
            text(page, answer, x, y, h, a_style, ex)
        return {"layout": "horizontal", "text": f"{v}~{answer or ''}", "operands": [v], "operators": [], "answer": answer}
    op = str(r.choice(["+", "-", "×"], p=[.45, .35, .2]))
    a, b = int(r.integers(11, 1000)), int(r.integers(11, 1000)) if op != "×" else int(r.integers(2, 100))
    if op == "-":
        a, b = max(a, b), min(a, b)
    value = eval(f"{a}{NORMAL.get(op, op)}{b}")
    x = text(page, f"{a}{op}{b}≈", x, y, h, q, ex) + h * .2
    if r.random() < .6:
        answer = str(round(value, -len(str(value)) + 1 if value >= 10 else 0))
        text(page, answer, x, y, h, a_style, ex)
    return {"layout": "horizontal", "text": f"{a}{NORMAL.get(op, op)}{b}~{answer or ''}", "operands": [str(a), str(b)],
            "operators": [NORMAL.get(op, op)], "answer": answer}


def horizontal(page, x, y, h, q, a_style):
    r, ex = page.r, len(page.exercises)
    if r.random() < APPROX:
        return estimate(page, x, y, h, q, a_style)
    if r.random() < BRACKETS["horizontal"]:
        drawn, written, operands, o, c = bracketed(r)
    else:
        a, b, c, op = problem(r)
        o = NORMAL.get(op, op)
        drawn, written, operands = f"{a}{op}{b}", f"{a}{o}{b}", [str(a), str(b)]
        if r.random() < MISSING:  # a number is missing, and the answer is there: 6×?=42
            first = r.random() < .3
            if r.random() < .25:  # an empty line
                x = text(page, "" if first else f"{a}{op}", x, y, h, q, ex) + h * .15
                w = h * r.uniform(1.5, 2.5)
                page.stamp(bar(w, q["pen"], r, q["kind"] == "hand"), x, y + h, q["color"], "blank", "synthetic_stroke", ex)
                x += w + h * .3
                x = text(page, f"{op}{b}=" if first else "=", x, y, h, q, ex) + h * .2
            else:
                x = text(page, f"{blank(r)}{op}{b}=" if first else f"{a}{op}{blank(r)}=", x, y, h, q, ex) + h * .2
            text(page, str(c), x, y, h, a_style, ex)
            operands = ["_", str(b)] if first else [str(a), "_"]
            return {"layout": "horizontal", "text": f"{'_' if first else a}{o}{b if first else '_'}={c}", "operands": operands,
                    "operators": [o], "answer": str(c)}
    roll = r.random()
    answer = str(c) if roll < .55 else None
    if r.random() < .2:  # answer on the left, as in "? = 23·4"
        x = text(page, answer or blank(r), x, y, h, a_style if answer else q, ex)
        text(page, f" = {drawn}", x, y, h, q, ex)
    else:
        x = text(page, f"{drawn}=", x, y, h, q, ex) + h * .2
        if answer:
            text(page, answer, x, y, h, a_style, ex)
        elif roll < .75:
            text(page, blank(r), x, y, h, q, ex)
        elif roll < .92:
            page.stamp(bar(h * r.uniform(1.8, 3), q["pen"], r, q["kind"] == "hand"), x, y + h, q["color"], "blank", "synthetic_stroke", ex)
    return ({"layout": "horizontal", "text": f"{written}={answer or ''}", "operands": operands, "operators": [o], "answer": answer})


MIXED = .3  # this part of the fractions in fraction rows are mixed numbers: 2¾


def stack(page, n, d, x, y, h, q, ex, whole=None):
    """A fraction, its bar level with the middle of a digit at y. With whole, a mixed number: 2¾, the 2 bigger and
    level with the bar. Returns where it ends."""
    r = page.r
    if whole is not None:
        hw = h * r.uniform(1.1, 1.6)
        x = text(page, str(whole), x, y + h * .4 - hw / 2, hw, q, ex) + h * r.uniform(0, .2)
    small = h * (r.uniform(.6, .85) if whole is not None else .85)
    w = max(h * .85, small * .75 * max(len(str(n)), len(str(d))))
    for v, yy in ((n, y + h * .4 - small * 1.15), (d, y + h * .4 + small * .32)):
        for i, ch in enumerate(str(v)):  # a number of one or more digits, centered over the bar
            m, top, src = make(ch, small, q, r)
            cw = small * .7
            page.stamp(m, x + (w - cw * len(str(v))) / 2 + i * cw + (cw - m.shape[1]) / 2, yy + top, q["color"], ch, src, ex)
    page.stamp(bar(w, q["pen"], r, q["kind"] == "hand"), x, y + h * .4, q["color"], "frac", "synthetic_stroke", ex)
    return x + w + h * .1


def fraction(page, x, y, h, q, a_style):
    r, ex = page.r, len(page.exercises)
    d, op = int(r.integers(2, 10)), str(r.choice(["+", "-", "×", "÷"], p=[.4, .3, .15, .15]))
    n1, n2 = sorted((int(r.integers(1, 10)), int(r.integers(1, 10))), reverse=True)
    w1, w2 = (int(r.integers(1, 13)) if r.random() < MIXED else None for _ in range(2))
    x = stack(page, n1, d, x, y, h, q, ex, w1)
    x = text(page, op, x, y, h, q, ex)
    x = stack(page, n2, d, x, y, h, q, ex, w2)
    text(page, "= ?", x, y, h, q, ex)
    a, b = (f"{w} {n}/{d}" if w is not None else f"{n}/{d}" for w, n in ((w1, n1), (w2, n2)))
    o = NORMAL.get(op, op)
    return ({"layout": "horizontal", "text": f"{a}{o}{b}=", "operands": [a, b], "operators": [o], "answer": None})


def comparison(page, x, y, h, q, a_style):
    """Two sides and, between them, the child's < > = or an empty circle or box: 3/4 ○ 2/3, 0.45 < 0.5, 4×6 > 20."""
    r, ex = page.r, len(page.exercises)
    kind = str(r.choice(["fraction", "decimal", "number", "calculation"], p=[.4, .25, .15, .2]))
    d = int(r.integers(2, 13))

    def side(x):
        if kind == "fraction":
            n, dd = int(r.integers(1, 10)), d if r.random() < .5 else int(r.integers(2, 13))
            whole = int(r.integers(1, 10)) if r.random() < .15 else None
            v = f"{whole} {n}/{dd}" if whole is not None else f"{n}/{dd}"
            return stack(page, n, dd, x, y, h, q, ex, whole), v
        if kind == "decimal":
            v = f"{r.integers(1, 100) / 100:.2f}".rstrip("0") if r.random() < .5 else f"{r.integers(1, 1000) / 100:.2f}"
            return text(page, v, x, y, h, q, ex), v
        if kind == "number":
            v = str(int(r.integers(1, 1000)))
            return text(page, v, x, y, h, q, ex), v
        a, b, op = int(r.integers(2, 13)), int(r.integers(2, 13)), str(r.choice(["+", "-", "×"]))
        glyph = str(r.choice(["×", "·"])) if op == "×" else op
        return text(page, f"{a}{glyph}{b}", x, y, h, q, ex), f"{a}{NORMAL.get(op, op)}{b}"

    x, left = side(x)
    x += h * r.uniform(.3, .8)
    gap = str(r.choice(["answer", "○", "□", "line"], p=[.45, .3, .2, .05]))
    sign = None
    if gap == "answer":  # the child's answer, right or not
        sign = "<" if r.random() < .5 else ">"
        if r.random() < .1:
            sign = "="
        x = text(page, sign, x, y, h, a_style, ex)
    elif gap == "line":
        w = h * r.uniform(.8, 1.4)
        page.stamp(bar(w, q["pen"], r, q["kind"] == "hand"), x, y + h, q["color"], "blank", "synthetic_stroke", ex)
        x += w
    else:
        m, top, src = make(gap, h * r.uniform(.9, 1.25), q, r)
        page.stamp(m, x, y + h * .5 - m.shape[0] / 2, q["color"], gap, src, ex)
        x += m.shape[1]
    x += h * r.uniform(.3, .8)
    x, right = side(x)
    return {"layout": "horizontal", "text": f"{left}{sign or '?'}{right}", "operands": [left, right], "operators": [sign or "?"], "answer": None}


def long_division(page, x, y, h, q, a_style):
    """A line over the dividend, a vertical bar, the divisor on its right. The answer is above the line, the working below."""
    r, ex = page.r, len(page.exercises)
    b = int(r.integers(2, 10)) if r.random() < .75 else int(r.integers(10, 26))
    c = int(r.integers(2, 10 ** int(r.choice([1, 2, 3], p=[.2, .5, .3]))))
    a = b * c + (int(r.integers(0, b)) if r.random() < .25 else 0)
    roll = r.random()
    answer = str(c) if roll < .6 else None
    ga, gc = digits(a, h, q, r), digits(c, h, a_style, r)
    pitch = max(g[0].shape[1] for g in ga + gc) + h * r.uniform(.1, .25)
    right = x + len(ga) * pitch + h * .2
    number(page, ga, right, y, h, q, ex, pitch)
    hand, over = q["kind"] == "hand", h * r.uniform(.2, .4)
    bx = right + h * r.uniform(.12, .35)
    top = bar(bx - x + (h * r.uniform(-.1, .15) if hand else q["pen"]), q["pen"], r, hand)
    page.stamp(top, x, y - over, q["color"], "line", "synthetic_stroke", ex)
    side = bar(h * r.uniform(1.4, 1.9), q["pen"], r, hand).T
    page.stamp(side, bx, y - over + (h * r.uniform(-.08, .12) if hand else 0), q["color"], "|", "synthetic_stroke", ex)
    text(page, str(b), bx + side.shape[1] + h * r.uniform(.15, .4), y, h, q, ex)
    if answer:
        number(page, gc, right, y - over - h * r.uniform(1.15, 1.35), h, a_style, ex, pitch)
        if roll < .4:  # with the working
            ly, rest, shown = y, 0, False
            for i, ch in enumerate(str(a)):
                rest = rest * 10 + int(ch)
                if rest < b:
                    continue
                end = right - (len(ga) - 1 - i) * pitch
                if shown:
                    ly += h * 1.35
                    number(page, digits(rest, h, a_style, r), end, ly, h, a_style, ex, pitch)
                take, shown = rest // b * b, True
                ly += h * 1.3
                left = number(page, digits(take, h, a_style, r), end, ly, h, a_style, ex, pitch)
                m, mt, src = make("-", h, a_style, r)
                page.stamp(m, left - h * .2 - m.shape[1], ly + mt, a_style["color"], "-", src, ex)
                page.stamp(bar(end - left + h * .2, a_style.get("pen", q["pen"]), r, hand), left - h * .1, ly + h * 1.2, a_style["color"], "line", "synthetic_stroke", ex)
                rest -= take
            number(page, digits(rest, h, a_style, r), right, ly + h * 1.4, h, a_style, ex, pitch)
    return {"layout": "long division", "text": f"{a}/{b}={answer or ''}", "operands": [str(a), str(b)], "operators": ["/"], "answer": answer}


def ink_color(r):
    base = {"blue": (150, 70, 20), "dark": (40, 35, 35), "navy": (95, 35, 25), "pencil": (95, 92, 90)}  # BGR
    return np.clip(np.array(base[str(r.choice(list(base), p=[.4, .25, .15, .2]))]) + r.normal(0, 10, 3), 0, 255)


def hand_style(r, h, split):
    s = {"kind": "hand", "pen": h * r.uniform(.07, .13), "slant": r.normal(0, .1), "color": ink_color(r), "split": split,
         "drawn": {d: .9 * (r.random() < {"4": .7, "9": .5, "1": .5, "7": .5}.get(d, .35)) for d in DIGITS}}
    if r.random() < .3 and FONTS[split]["hand"]:
        s |= {"kind": "font", "font": str(r.choice(FONTS[split]["hand"]))}
    return s


def noise(w, h, cell, r):
    """Smooth random field, about -1..1."""
    g = r.normal(0, .5, (max(2, h // cell + 2), max(2, w // cell + 2))).astype(np.float32)
    return cv2.resize(g, (w, h), interpolation=cv2.INTER_CUBIC)


def paper(page, kind, h):
    r, W, H = page.r, page.w, page.h
    img = np.full((H, W, 3), r.uniform(225, 252, 1), np.float32) + r.normal(0, 3, 3)
    step = int(h * r.uniform(1.15, 1.5))
    tint = np.array([[215, 195, 165], [205, 205, 205], [215, 190, 190]][r.integers(3)], float)
    if kind in ("squared", "ruled"):
        for yy in range(step, H, step):
            cv2.line(img, (0, yy), (W, yy), tint.tolist(), 2 if r.random() < .05 else 1, cv2.LINE_AA)
    if kind == "squared":
        for xx in range(step, W, step):
            cv2.line(img, (xx, 0), (xx, H), tint.tolist(), 1, cv2.LINE_AA)
    if r.random() < .4:  # writing showing through from the back, mirrored
        back = Page(W, H, r)
        st = hand_style(r, h, page.split) | {"kind": "hand"}
        for _ in range(r.integers(3, 9)):
            horizontal(back, r.uniform(0, W * .6), r.uniform(0, H * .9), h * r.uniform(.8, 1.4), st, st)
            back.commit()
        img -= cv2.GaussianBlur(back.ink[:, ::-1], (0, 0), 2)[..., None] * r.uniform(12, 35)
    for _ in range(r.integers(0, 4)):  # stains
        cx, cy, rad = r.uniform(0, W), r.uniform(0, H), r.uniform(8, 60)
        yy, xx = np.ogrid[:H, :W]
        blob = np.exp(-((xx - cx) ** 2 + (yy - cy) ** 2) / (2 * rad ** 2)) * (noise(W, H, 12, r) > .25)
        img -= cv2.GaussianBlur(blob.astype(np.float32), (0, 0), 1.2)[..., None] * np.array([70, 55, 45]) * r.uniform(.3, 1)
    for _ in range(r.integers(0, 4)):  # creases
        ang, off = r.uniform(0, np.pi), r.uniform(.2, .8)
        yy, xx = np.mgrid[:H, :W].astype(np.float32)
        d = (xx - W * off) * np.cos(ang) + (yy - H * off) * np.sin(ang) + noise(W, H, 200, r) * 15
        img += (np.exp(-(d / 5) ** 2) * r.uniform(-18, 12) + np.tanh(d / 30) * r.uniform(-5, 5))[..., None]
    img += noise(W, H, 60, r)[..., None] * 3
    for _ in range(r.integers(0, 25)):  # specks
        cv2.circle(img, (int(r.integers(W)), int(r.integers(H))), int(r.integers(1, 4)), (r.uniform(60, 160),) * 3, -1, cv2.LINE_AA)
    return img


def shadow(W, H, r):
    """A phone-and-hand shadow: hard-edged, warm, over part of the page."""
    m = np.zeros((H, W), np.uint8)
    x0, y0 = int(W * r.uniform(-.3, .5)), int(H * r.uniform(.3, .8))
    x1, y1 = x0 + int(W * r.uniform(.4, .8)), int(H * 1.3)
    rad = int(W * .08)
    cv2.rectangle(m, (x0 + rad, y0), (x1 - rad, y1), 255, -1)
    cv2.rectangle(m, (x0, y0 + rad), (x1, y1), 255, -1)
    cv2.circle(m, (x0 + rad, y0 + rad), rad, 255, -1)
    cv2.circle(m, (x1 - rad, y0 + rad), rad, 255, -1)
    if r.random() < .5:
        cv2.ellipse(m, (int(W * r.uniform(0, 1)), int(H * r.uniform(.7, 1))), (int(W * .1), int(H * .25)), r.uniform(-50, 50), 0, 360, 255, -1)
    M = cv2.getRotationMatrix2D((W / 2, H / 2), r.uniform(-15, 15) + r.choice([0, 0, 90, 180]), 1.1)
    m = cv2.warpAffine(m, M, (W, H), borderMode=cv2.BORDER_REPLICATE)
    m = cv2.GaussianBlur(m.astype(np.float32) / 255, (0, 0), r.uniform(4, 16))
    return 1 - m[..., None] * (1 - np.array([.48, .56, .62]) * r.uniform(.85, 1.25))


def photograph(page, r):
    """Paper + ink -> something that looks like a phone photo. Also warps the symbol map."""
    W, H = page.w, page.h
    strength = np.clip(.92 + noise(W, H, 25, r) * .12, .6, 1) * page.ink
    img = page.paper * (1 - strength[..., None]) + page.color * strength[..., None]
    src = np.float32([[0, 0], [W, 0], [W, H], [0, H]])
    ang, j = np.deg2rad(r.normal(0, 3)), r.uniform(.01, .06)
    c, s = np.cos(ang), np.sin(ang)
    dst = (src - [W / 2, H / 2]) @ np.array([[c, s], [-s, c]]) * r.uniform(.94, 1.06) + [W / 2, H / 2] + r.uniform(-j, j, (4, 2)) * [W, H]
    M = cv2.getPerspectiveTransform(src, dst.astype(np.float32))
    desks = [(70, 100, 140), (110, 140, 170), (45, 60, 80), (120, 120, 120), (60, 60, 60), (200, 205, 210)]  # wood, grays, white (BGR)
    desk = np.clip(np.array(desks[r.integers(len(desks))]) + r.normal(0, 12, 3), 0, 255)
    img = cv2.warpPerspective(img.astype(np.float32), M, (W, H), flags=cv2.INTER_LINEAR, borderValue=tuple(desk))
    ids = cv2.warpPerspective(page.ids.astype(np.float32), M, (W, H), flags=cv2.INTER_NEAREST).astype(np.int32)
    light = 1 + noise(W, H, max(W, H) // 2, r) * .18
    img *= np.clip(light, .6, 1.2)[..., None]
    if r.random() < .65:
        img *= shadow(W, H, r)
    img *= np.array([r.uniform(.78, 1), r.uniform(.9, 1), 1]) * r.uniform(.75, 1)  # warm indoor light
    img = cv2.GaussianBlur(img, (0, 0), r.uniform(.5, 1.5))
    img += r.normal(0, r.uniform(1, 5), img.shape)
    img = np.clip(img, 0, 255).astype(np.uint8)
    q = int(r.integers(55, 90))
    return img, ids, q


def generate(seed, split, kind=None, only=None):
    r = np.random.default_rng(seed)
    W, H = (1200, 1600) if r.random() < .75 else (1600, 1200)
    page = Page(W, H, r)
    page.split = split
    kind = kind or str(r.choice(["hand", "printed", "mixed"], p=[.55, .2, .25]))
    h = float(np.exp(r.uniform(np.log(28), np.log(95))))
    hand = hand_style(r, h, split)
    if kind == "hand":
        q, ans = hand, hand
    else:
        q = {"kind": "font", "font": str(r.choice(FONTS[split]["print"])), "pen": max(2, h * .05), "color": np.full(3, r.uniform(10, 60)),
             "x": r.random() < .4, "split": split, "drawn": {}}
        ans = hand if kind == "mixed" else q
    pkind = str(r.choice(["plain", "squared", "ruled"], p=[.5, .3, .2]))
    page.paper = paper(page, pkind, h)
    y, k = h * r.uniform(1, 2), 0
    label = str(r.choice(["none", "{}.", ".{}", "{})"], p=[.35, .25, .25, .15]))
    if label == "{})" and q["kind"] != "font":
        label = "{}."
    column = h * r.uniform(5, 9)
    makers = {"vertical": vertical, "horizontal": horizontal, "fraction": fraction, "long division": long_division, "comparison": comparison}
    while y < H - h * 2:
        row = str(r.choice(list(makers), p=[.37, .35, .1, .1, .08]) if only is None else only)
        x, bottom = h * r.uniform(.5, 1.5), y + h
        while x < W - h * 3:
            k += 1
            x0 = x
            if label != "none" and label[0] == "{":
                x = text(page, label.format(k), x, y, h * r.uniform(.6, .9), q, None) + h * r.uniform(.4, .8)
            meta = makers[row](page, x, y + {"fraction": h * .9, "comparison": h * .9, "long division": h * 1.7}.get(row, 0) + r.normal(0, h * .1), h, q, ans)
            if label == ".{}":  # Hebrew worksheets: number on the right
                text(page, label.format(k), page.bounds()[2] + h * r.uniform(.7, 1.4), y, h * r.uniform(.6, 1), q, None)
            # Left-to-right placement shifts by whatever the exercise really occupies.
            shift = int(max(0, x0 - page.bounds()[0]))
            page.pending = [(m, px + shift, *rest) for m, px, *rest in page.pending]
            right = page.bounds()[2]
            box = page.commit(h * .3, meta)
            if box:
                bottom = max(bottom, box[3])
            x = max(right + h * r.uniform(.8, 2), x0 + column)
        y = bottom + h * r.uniform(.6, 1.4)
    img, ids, quality = photograph(page, r)
    total = np.bincount(page.ids.ravel(), minlength=len(page.symbols) + 1)
    out, ex_boxes = [], {}
    for i, s in enumerate(page.symbols, 1):
        ys, xs = np.where(ids == i)
        if len(ys) == 0:
            continue  # pushed out of the photo
        x0, y0, x1, y1 = int(xs.min()), int(ys.min()), int(xs.max()) + 1, int(ys.max()) + 1
        cut = x0 <= 0 or y0 <= 0 or x1 >= W or y1 >= H or total[i] < 4
        out.append(s | {"box": [x0, y0, x1 - x0, y1 - y0], "cut": bool(cut)})
        if s["exercise"] is not None:
            ex_boxes.setdefault(s["exercise"], []).append((x0, y0, x1, y1))
    kept = {}
    for i, e in enumerate(page.exercises):
        b = ex_boxes.get(i)
        n_drawn = sum(s["exercise"] == i for s in page.symbols)
        if b:
            b = np.array(b)
            x0, y0, x1, y1 = b[:, 0].min(), b[:, 1].min(), b[:, 2].max(), b[:, 3].max()
            complete = len(b) == n_drawn and not any(s["exercise"] == i and s["cut"] for s in out)
            kept[i] = e | {"id": i, "box": [int(x0), int(y0), int(x1 - x0), int(y1 - y0)], "complete": complete}
    return img, quality, {"seed": seed, "kind": kind, "paper": pkind, "size": [W, H], "exercises": list(kept.values()), "symbols": out}


def write(job):
    seed, split, kind, only = job
    cv2.setNumThreads(1)
    out = OUT / split
    img, quality, label = generate([seed, SPLITS.index(split)], split, kind, only)
    label["seed"] = seed
    cv2.imwrite(str(out / f"{seed:06d}.jpg"), img, [cv2.IMWRITE_JPEG_QUALITY, quality])
    (out / f"{seed:06d}.json").write_text(json.dumps(label, ensure_ascii=False))


# ---------- review images ----------

def boxes(split):
    font = ImageFont.truetype(LABEL_FONT, 18)
    for p in sorted((OUT / split).glob("*.jpg"))[:8]:
        label = json.loads(p.with_suffix(".json").read_text())
        im = Image.open(p)
        d = ImageDraw.Draw(im)
        for e in label["exercises"]:
            x, y, w, h = e["box"]
            d.rectangle([x - 8, y - 8, x + w + 8, y + h + 8], outline=(120, 120, 120) if e["complete"] else (255, 0, 0), width=2)
            d.text((x - 6, y + h + 9), e["text"], (255, 0, 0), font=font)
        for s in label["symbols"]:
            x, y, w, h = s["box"]
            d.rectangle([x - 1, y - 1, x + w, y + h], outline=COLORS[s["source"]], width=2)
        im.save(OUT / "preview" / f"{split}_{p.stem}_boxes.jpg", quality=88)


def sheet():
    r = np.random.default_rng(0)
    rows = [(c, "EMNIST", lambda c=c: from_dataset("emnistdigits", c, 56, 6, r, "train")) for c in "0123456789"]
    rows += [(c, "HASY", lambda c=c: from_dataset("HASY", HASY_DIR[c], 44, 6, r, "train")) for c in "+×/"]
    rows += [(c, "MathWriting", lambda c=c: from_ink(c, 56 if c in DIGITS else 56 * SIZE[c][0], 6, r, "train")) for c in "0123456789+×/÷()<>?"]
    rows += [(c, "drawn", lambda c=c: draw_stroke(c, 56, 6, r)) for c in DIGITS + "+×/?÷=()□"]

    def font_sample():
        while True:
            res = from_font(str(r.choice(list("0123456789+×?()"))), 50, str(r.choice(HAND_FONTS)))
            if res is not None:
                return res[0]

    rows += [("font", "handwritten", font_sample)] * (2 if HAND_FONTS else 0)
    cell, n = 84, 14
    img = Image.new("L", (150 + n * cell, len(rows) * cell), 255)
    d, font = ImageDraw.Draw(img), ImageFont.truetype(LABEL_FONT, 18)
    for j, (c, src, fn) in enumerate(rows):
        d.text((8, j * cell + 30), f"{c}  {src}", 0, font=font)
        for i in range(n):
            m = fn()
            s = min(1, 70 / max(m.shape))
            m = cv2.resize(m, None, fx=s, fy=s, interpolation=cv2.INTER_AREA)
            g = Image.fromarray((255 - np.clip(m, 0, 1) * 255).astype(np.uint8))
            img.paste(g, (150 + i * cell + (cell - g.width) // 2, j * cell + (cell - g.height) // 2))
    img.save(OUT / "preview" / "symbols.png")


# ---------- unreadable EMNIST digits ----------

def lean(img):
    m = cv2.moments(255 - img)
    return abs(np.degrees(np.arctan2(m["mu11"], m["mu02"])))


def find_unreadable():
    """List unreadable EMNIST training digits in EMNIST_rejected.txt (nothing is deleted).

    Two models each judge the half they did not train on. A digit is rejected when its true label gets
    under 30% probability. A "1" leaning over 25 degrees is rejected too: it can't be told from "/".
    Val and test are left alone, so their scores stay honest.
    """
    import torch  # only needed here
    from torch import nn
    dev = "cuda" if torch.cuda.is_available() else "cpu"
    torch.manual_seed(0)
    imgs, labels = emnist("train")
    x = (1 - torch.from_numpy(imgs.copy()).float()[:, None] / 255).to(dev)
    y = torch.from_numpy(labels.astype(np.int64)).to(dev)
    half = torch.randperm(len(y), device=dev) % 2
    prob = torch.zeros(len(y), device=dev)
    for k in (0, 1):
        tr, te = (half != k).nonzero()[:, 0], (half == k).nonzero()[:, 0]
        c = lambda i, o: [nn.Conv2d(i, o, 3, padding=1), nn.BatchNorm2d(o), nn.ReLU(), nn.MaxPool2d(2)]
        net = nn.Sequential(*c(1, 32), *c(32, 64), *c(64, 64), nn.Flatten(), nn.Dropout(.3), nn.Linear(576, 10)).to(dev)
        opt = torch.optim.AdamW(net.parameters(), 2e-3)
        for _ in range(4):
            for b in tr[torch.randperm(len(tr), device=dev)].split(512):
                opt.zero_grad()
                nn.functional.cross_entropy(net(x[b]), y[b]).backward()
                opt.step()
        net.eval()
        with torch.no_grad():
            for b in te.split(4096):
                prob[b] = net(x[b]).softmax(1).gather(1, y[b, None])[:, 0]
    unreadable = (prob < .3).cpu().numpy()
    slanted = np.array([d == 1 and lean(i) > 25 for i, d in zip(imgs, labels)])
    bad = np.flatnonzero(unreadable | slanted)
    REJECTED.write_text("\n".join(map(str, bad)) + "\n")
    print("unreadable per digit", np.bincount(labels[unreadable], minlength=10).tolist(), "| leaning 1s", int(slanted.sum()), "| total", len(bad))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--count", type=int, default=1000, help="pages in total")
    ap.add_argument("--divide", type=float, nargs=3, default=[80, 10, 10], metavar=("TRAIN", "VAL", "TEST"), help="in percent")
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--kind", choices=["hand", "printed", "mixed"])
    ap.add_argument("--only", choices=["vertical", "horizontal", "fraction", "long division", "comparison"], help="one type of exercise")
    ap.add_argument("--workers", type=int, default=12)
    ap.add_argument("--clean", action="store_true", help="replace the existing pages")
    ap.add_argument("--preview", action="store_true", help="also draw review images")
    ap.add_argument("--find-unreadable", action="store_true", help="only list unreadable EMNIST digits, then stop")
    ap.add_argument("--download", action="store_true", help="only download the sources, then stop")
    ap.add_argument("--verify", action="store_true", help="check every source's checksum, and download again any that's wrong")
    a = ap.parse_args()
    sources.fetch(verify=a.verify)
    if a.download:
        return print(f"all {len(sources.ALL)} sources are in {sources.ROOT}")
    if a.find_unreadable:
        return find_unreadable()
    if sum(a.divide) != 100 or min(a.divide) < 0:
        ap.error("--divide must add up to 100")
    old = [p for sp in SPLITS for ext in ("jpg", "json") for p in (OUT / sp).glob(f"*.{ext}")]
    if old and not a.clean:
        ap.error("synthetic/ already has pages; add --clean to replace them")
    make_crops.check()
    load_emnist()
    load_hasy()
    load_mathwriting()
    for p in old:
        p.unlink()
    val, test = (round(a.count * share / 100) for share in a.divide[1:])
    jobs = []
    for split, n in zip(SPLITS, (a.count - val - test, val, test)):
        (OUT / split).mkdir(parents=True, exist_ok=True)
        jobs += [(seed, split, a.kind, a.only) for seed in range(a.seed, a.seed + n)]
        print(f"{split}: {n} pages", flush=True)
    with get_context("fork").Pool(min(a.workers, len(jobs))) as pool:  # fork: workers share the loaded symbols
        for i, _ in enumerate(pool.imap_unordered(write, jobs), 1):
            if i % 250 == 0 or i == len(jobs):
                print(f"{i}/{len(jobs)}", flush=True)
    if a.preview:
        (OUT / "preview").mkdir(exist_ok=True)
        sheet()
        for split in SPLITS:
            boxes(split)
    make_crops.make_crops()


if __name__ == "__main__":
    main()
