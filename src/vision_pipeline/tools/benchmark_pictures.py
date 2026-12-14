"""The benchmark's exercises as pictures: each photo, with a box around every exercise read, and what's wrong.

    python3 src/vision_pipeline/tools/benchmark_pictures.py            every photo with an exercise not read right
    python3 src/vision_pipeline/tools/benchmark_pictures.py --worse    only exercises worse than the release benchmark.py compares with
    python3 src/vision_pipeline/tools/benchmark_pictures.py --worse --than 0.1.0-rc.1   or than another release
    python3 src/vision_pipeline/tools/benchmark_pictures.py --all      every photo, also the ones read right
    python3 src/vision_pipeline/tools/benchmark_pictures.py hand-7.jpeg print-fraction-chains.png   only these

Writes build/benchmark-pictures/<photo>.png, and prints where. On the photo, a numbered box around each exercise read:
green right, blue right with a tap, orange partly, red an extra (not on the photo), and gray a guess that went with no
exercise (shown only on a tap). Beside it, by number: what's written, and what was read. A missed exercise has no box:
it's listed with ✗, and what was read near it is often among the gray ones.

Needs build/read_math, and Pillow. Scores exactly as benchmark.py does.
"""
import argparse, json, sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont, ImageOps

sys.path.insert(0, str(Path(__file__).resolve().parent))
import benchmark as B  # noqa: E402

OUT = B.ROOT / "build/benchmark-pictures"
COLOR = {"right": (0, 150, 60), "tap": (30, 110, 220), "partly": (235, 130, 0), "missed": (210, 30, 30), "extra": (210, 30, 30),
         "guess": (120, 120, 120)}
# With ✗ □ × ÷ ≈ ☝ ○; Pillow's own font has none of them.
FONTS = ["/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf",
         "/System/Library/Fonts/Supplemental/Arial Unicode.ttf", "/Library/Fonts/Arial Unicode.ttf"]
GRAY, BLACK = (110, 110, 110), (0, 0, 0)
HEIGHT, PANEL = 1100, 1000  # the photo's height on the picture, and the width of the text beside it


def font(size):
    for path in FONTS:
        if Path(path).exists():
            return ImageFont.truetype(path, size)
    return ImageFont.load_default(size)


def wrap(draw, text, f, width):
    """Lines that fit in width."""
    lines, line = [], ""
    for word in text.split(" "):
        test = (line + " " + word).strip()
        if line and draw.textlength(test, font=f) > width:
            lines.append(line)
            line = word
        else:
            line = test
    return lines + [line]


def picture(name, photo, got, result, extra, show, release):
    """The photo with its boxes, and the list beside it: taller than the photo if the list needs it.
    show: which answers to list, by index."""
    im = ImageOps.exif_transpose(Image.open(B.BENCH / "photos" / name)).convert("RGB")
    k = HEIGHT / im.height
    im = im.resize((round(im.width * k), HEIGHT))
    big, small = font(26), font(20)
    measure = ImageDraw.Draw(im)

    # Number what's listed: the answers to show, then what was read and went with none: extras, then guesses.
    paired = {r[3] for r in result}
    guesses = [j for j, g in enumerate(got) if j not in paired and g.get("guessed")] if show or extra else []
    items = ([(i, result[i]) for i in show] + [(None, ("extra", 0.0, got[j]["latex"], j)) for j in extra]
             + [(None, ("guess", 0.0, got[j]["latex"], j)) for j in guesses])

    # The list, as rows: (indent, text, font, color, height).
    rows = [(0, name, font(30), BLACK, 42),
            (0, f"{sum(r[0] == 'right' for r in result)}/{len(result)} right" + (f", {len(extra)} extra" if extra else ""), small, GRAY, 38)]
    for n, (i, (status, s, latex, _)) in enumerate(items, 1):
        mark = {"extra": "extra: not on the photo", "guess": "a guess, with no exercise"}.get(status) or f"{B.STATUS[status]} {s:.2f}"
        if i is not None and release and i < len(release.get(name, [])) and release[name][i] != status:
            mark += f"  (was {release[name][i]})"
        rows.append((0, f"{n}  {mark}", big, COLOR[status], 32))
        width = PANEL - 150
        if i is not None:
            rows += [(30, ("written: " if m == 0 else " " * 15) + l, small, BLACK, 26)
                     for m, l in enumerate(wrap(measure, B.pretty(photo["exercises"][i]["latex"]), small, width))]
        if latex is not None and status != "right":
            rows += [(30, ("read:    " if m == 0 else " " * 15) + l, small, COLOR[status], 26)
                     for m, l in enumerate(wrap(measure, B.pretty(latex), small, width))]
        rows[-1] = rows[-1][:4] + (rows[-1][4] + 12,)

    tall = max(HEIGHT, 18 + sum(r[4] for r in rows) + 50)
    sheet = Image.new("RGB", (im.width + PANEL, tall), "white")
    sheet.paste(im, (0, 0))
    draw = ImageDraw.Draw(sheet)
    for n, (_, (status, _, _, j)) in enumerate(items, 1):
        if j is None:
            continue
        x, y, w, h = (v * k for v in got[j]["box"])
        draw.rectangle((x - 4, y - 4, x + w + 4, y + h + 4), outline=COLOR[status], width=4)
        tag = str(n)
        tw = draw.textlength(tag, font=big) + 12
        draw.rectangle((x - 4, y - 34, x - 4 + tw, y - 4), fill=COLOR[status])
        draw.text((x + 2, y - 33), tag, font=big, fill="white")
    left, y = im.width + 24, 18
    for indent, text, f, color, height in rows:
        draw.text((left + indent, y), text, font=f, fill=color)
        y += height
    draw.text((left, tall - 34), "green right · blue with a tap · orange partly · red extra · gray a guess · ✗ missed (no box)",
              font=font(17), fill=GRAY)
    return sheet


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("photos", nargs="*", help="only these photos, by name")
    ap.add_argument("--worse", action="store_true", help="only exercises worse than the release before this code, run again on them")
    ap.add_argument("--than", metavar="VERSION", help="with --worse: another release to compare with")
    ap.add_argument("--all", action="store_true", help="also photos read all right, and the exercises read right")
    ap.add_argument("--build", type=Path, default=B.ROOT / "build")
    ap.add_argument("--model", type=Path, default=B.ROOT / "assets/model")
    a = ap.parse_args()

    truth = json.loads((B.BENCH / "answers.json").read_text())["photos"]
    names = [n for n in sorted(truth) if not a.photos or n in a.photos]
    if a.photos and len(names) < len(a.photos):
        sys.exit(f"not in the benchmark: {', '.join(sorted(set(a.photos) - set(names)))}")
    against = B.before_run(truth, names, None if a.than in (None, "previous") else a.than) if a.worse else None
    last = against["exercises"] if against else {}
    docs = B.read(a.build, a.model, [B.BENCH / "photos" / n for n in names])

    OUT.mkdir(parents=True, exist_ok=True)
    for old in OUT.glob("*.png"):
        old.unlink()
    written = []
    for name, got in zip(names, docs, strict=True):
        result, extra = B.score(truth[name]["exercises"], got)
        if a.worse:
            before = last.get(name, [])
            show = [i for i, r in enumerate(result) if i < len(before) and B.RANK[r[0]] < B.RANK[before[i]]]
            if not show:
                continue
        else:
            show = [i for i, r in enumerate(result) if a.all or r[0] != "right"]
        if not show and not extra and not a.all:
            continue
        out = OUT / (Path(name).stem + ".png")
        picture(name, truth[name], got, result, extra, show, last).save(out)
        written.append(out)
    what = f"worse than {against['version'] if against else 'nothing'}" if a.worse else "not read right"
    if not written:
        print(f"no exercise {what}")
        return
    print(f"{len(written)} photos" + ("" if a.all else f" with an exercise {what}") + f", in {OUT.relative_to(B.ROOT)}/:")
    for p in written:
        print(f"  {p.name}")


if __name__ == "__main__":
    main()
