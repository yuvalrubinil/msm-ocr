"""The benchmark: real photos, and what's really written on them. See docs/benchmark.md.

    python3 src/vision_pipeline/tools/benchmark.py            score every exercise, by type
    python3 src/vision_pipeline/tools/benchmark.py --all      also list the ones read right
    python3 src/vision_pipeline/tools/benchmark.py --check    fail if an exercise that was right isn't any more (CI)
    python3 src/vision_pipeline/tools/benchmark.py --save     accept the result as the new baseline for --check
    python3 src/vision_pipeline/tools/benchmark.py --check-release   fail if anything is worse than the last release (CI, at a release)
    python3 src/vision_pipeline/tools/benchmark.py --release 0.1.0   a release: keep its results, and add its table to docs/benchmark.md
    python3 src/vision_pipeline/tools/benchmark.py --markdown        the table as Markdown, for release notes

Every run compares with the last release.

Needs build/read_math. Only the standard library, so CI needs nothing but Python.
"""
import argparse, datetime, hashlib, json, re, subprocess, sys
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
BENCH = ROOT / "assets/benchmark"
HISTORY = ROOT / "docs/benchmark.md"
RELEASES = BENCH / "releases.json"
COLUMNS = (("right", "right"), ("tap", "with a tap"), ("score", "score"))
COLOR = sys.stdout.isatty()  # only in a terminal, not in logs or files


def paint(text, good):
    """Green if it got better, red if worse: ANSI colors in a terminal, a dot in Markdown."""
    if good is None:
        return text
    if COLOR:
        return f"\033[{32 if good else 31}m{text}\033[0m"
    return text


def change(now, then, markdown, more_is_better=True):
    """The change since the last release, colored: " (+12)", or nothing."""
    if then is None or now == then:
        return ""
    good = (now > then) == more_is_better
    text = f"{now - then:+d}" if isinstance(now, int) else f"{round((now - then) * 100):+d}"
    if text in ("+0", "-0"):
        return ""
    return f" {'🟢' if good else '🔴'} {text}" if markdown else " " + paint(f"({text})", good)
# Best first. "tap": read right, but only shown where the user taps (no "=", and a "-" or "/" that may be a stray mark).
STATUS = {"right": "✓", "tap": "☝", "partly": "~", "missed": "✗"}
RANK = {s: i for i, s in enumerate(reversed(list(STATUS)))}


def tokens(latex):
    """Digits one by one, LaTeX commands whole: how far apart two readings are."""
    return re.findall(r"\\[a-z]+|\\\\|\d|[^\s\d]", latex)


def distance(a, b):
    row = list(range(len(b) + 1))
    for i, x in enumerate(a, 1):
        prev, row[0] = row[0], i
        for j, y in enumerate(b, 1):
            prev, row[j] = row[j], min(row[j] + 1, row[j - 1] + 1, prev + (x != y))
    return row[-1]


def similarity(a, b):
    ta, tb = tokens(a), tokens(b)
    return 1 - distance(ta, tb) / max(len(ta), len(tb), 1)


def types_of(exercise, kind):
    """What kind of exercise it is. One exercise counts toward each of its types."""
    latex, layout = exercise["latex"], exercise["layout"]
    found = [layout, kind]
    fractions = re.findall(r"\\frac\{([^{}]*)\}\{([^{}]*)\}", latex)
    if fractions:
        found.append("fraction")
    if any(re.search(r"[-+(]|\\times|\\div", part) for f in fractions for part in f):
        found.append("calculation in a fraction")
    if "(" in latex:
        found.append("brackets")
    if "[" in latex:
        found.append("square brackets")
    if "^" in latex:
        found.append("power")
    if re.match(r"\s*-|.*\( -", latex):
        found.append("negative number")
    if re.search(r"\d\\frac", latex):
        found.append("mixed number")
    if re.search(r"<|>|\\bigcirc", latex):
        found.append("comparison")
    if "\\approx" in latex:
        found.append("estimation")
    if "\\square" in latex:
        found.append("blank")
    if layout == "horizontal" and len(re.findall(r"\\times|\\div| \+ | - ", latex)) >= 2:
        found.append("several operations")
    if layout == "horizontal" and len(re.findall(r"=|\\approx", latex)) >= 2:
        found.append("several =")
    if layout == "horizontal" and "=" not in latex:
        found.append("no =")
    return found


def read(build, model, photos):
    """What msm-ocr reads on each photo, with the guesses that are only shown on a tap."""
    command = [build / "read_math", "--details", "--guesses", "--model", model, *photos]
    run = subprocess.run(command, capture_output=True, text=True)
    if run.returncode:  # a version from before guesses
        run = subprocess.run([c for c in command if c != "--guesses"], capture_output=True, text=True, check=True)
    decoder, at, docs = json.JSONDecoder(), 0, []
    while at < len(run.stdout):
        doc, at = decoder.raw_decode(run.stdout, at)
        docs.append(doc["exercises"])
        while at < len(run.stdout) and run.stdout[at].isspace():
            at += 1
    return docs


def score(answers, got):
    """Pair every answer with what was read, best pairs first. -> [(status, score, what was read)], extra exercises."""
    pairs = []
    for i, want in enumerate(answers):
        for j, g in enumerate(got):
            best = max(similarity(w, g["latex"]) for w in [want["latex"], *want.get("also", [])])
            if best >= .5:
                pairs.append((best, not g.get("guessed"), i, j))
    result, taken = [("missed", 0.0, None)] * len(answers), set()
    for best, sure, i, j in sorted(pairs, reverse=True):
        if result[i][0] != "missed" or j in taken:
            continue
        taken.add(j)
        status = "partly" if best < 1 else "right" if sure else "tap"
        result[i] = (status, best, got[j]["latex"])
    extra = sum(1 for j, g in enumerate(got) if j not in taken and not g.get("guessed"))
    return result, extra


def version():
    git = lambda *a: subprocess.run(["git", *a], cwd=ROOT, capture_output=True, text=True).stdout.strip()
    commit = git("rev-parse", "--short", "HEAD") or "?"
    return commit + ("+" if git("status", "--porcelain", "--", "src", "assets/model") else "")


def table(types, before, markdown):
    """The table, with the change since the last release after each number: "76% (+12)"."""
    def cell(t, key):
        now = types[t][key] / types[t]["n"]
        if not before:
            return f"{now:.0%}"
        if t not in before["types"]:
            return f"{now:.0%} (new)"
        return f"{now:.0%}" + change(now, before["types"][t][key] / before["types"][t]["n"], markdown)
    order = sorted(types, key=lambda t: (t != "all", -types[t]["n"], t))
    head = ["type", "exercises", *(name for _, name in COLUMNS)]
    rows = [[t, str(int(types[t]["n"])), *(cell(t, key) for key, _ in COLUMNS)] for t in order]
    if markdown:
        lines = ["| " + " | ".join(head) + " |", "|---|" + "---:|" * (len(head) - 1)]
        return "\n".join(lines + ["| " + " | ".join(r) + " |" for r in rows])
    visible = lambda c: len(re.sub(r"\033\[[0-9;]*m", "", c))  # colors take no room
    widths = [max(visible(r[i]) for r in [head, *rows]) for i in range(len(head))]
    pad = lambda c, w, left: (c + " " * (w - visible(c))) if left else (" " * (w - visible(c)) + c)
    fmt = lambda r: "  ".join(pad(c, widths[i], i == 0) for i, c in enumerate(r))
    return "\n".join([fmt(head), *(fmt(r) for r in rows)])


def compare(results, against, truth):
    """Exercises that got better or worse than in `against`, a {photo: [status]}."""
    better, worse = [], []
    for name, statuses in results.items():
        for i, status in enumerate(statuses):
            old = against.get(name, [])
            if i >= len(old):
                continue
            line = f"{name}: {truth[name]['exercises'][i]['latex']}  was {old[i]}, now {status}"
            if RANK[status] < RANK[old[i]]:
                worse.append(line)
            elif RANK[status] > RANK[old[i]]:
                better.append(line)
    return better, worse


def score_drops(scores, against, truth):
    """Exercises read partly right both times, but less right now than in `against`, a {photo: [score]}."""
    drops = []
    for name, now in scores.items():
        old = against.get(name, [])
        for i, (s, o) in enumerate(zip(now, old)):
            if s < o - .005:
                drops.append(f"{name}: {truth[name]['exercises'][i]['latex']}  scored {o:.2f}, now {s:.2f}")
    return drops


def worse_than(release, results, scores, extras, truth):
    """Anything worse than in `release`: an exercise, a score, or more extra exercises on the photos it had."""
    _, worse = compare(results, release["exercises"], truth)
    seen = {w.split("  was")[0] for w in worse}
    drops = [d for d in score_drops(scores, release.get("scores", {}), truth) if d.split("  scored")[0] not in seen]
    extra = sum(extras[n] for n in release["exercises"] if n in extras)  # a new photo may bring its own
    return worse + drops + ([f"extra exercises on the same photos: {release['extra']}, now {extra}"] if extra > release["extra"] else [])


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--build", type=Path, default=ROOT / "build")
    ap.add_argument("--model", type=Path, default=ROOT / "assets/model")
    ap.add_argument("--all", action="store_true", help="also list the exercises read right")
    ap.add_argument("--check", action="store_true", help="fail if an exercise got worse than the baseline")
    ap.add_argument("--save", action="store_true", help="make this the baseline for --check")
    ap.add_argument("--check-release", action="store_true",
                    help="fail if anything is worse than the last release: an exercise, a score, or more extra exercises")
    ap.add_argument("--release", metavar="VERSION", help="keep this as a release, and add its table to docs/benchmark.md")
    ap.add_argument("--markdown", action="store_true", help="print only the table, as Markdown")
    a = ap.parse_args()

    truth = json.loads((BENCH / "answers.json").read_text())["photos"]
    names = sorted(truth)
    docs = read(a.build, a.model, [BENCH / "photos" / n for n in names])
    releases = json.loads(RELEASES.read_text()) if RELEASES.exists() else []
    last = releases[-1] if releases else None
    baseline_file = BENCH / "baseline.json"
    baseline = json.loads(baseline_file.read_text()) if baseline_file.exists() else {}

    types = defaultdict(lambda: defaultdict(float))
    results, scores, extras, extra_total, report = {}, {}, {}, 0, []
    for name, got in zip(names, docs, strict=True):
        photo = truth[name]
        result, extra = score(photo["exercises"], got)
        results[name], extra_total = [r[0] for r in result], extra_total + extra
        scores[name], extras[name] = [round(r[1], 3) for r in result], extra
        lines = []
        for want, (status, s, latex) in zip(photo["exercises"], result):
            for t in ["all", *types_of(want, photo["kind"])]:
                types[t]["n"] += 1
                types[t]["right"] += status == "right"
                types[t]["tap"] += status in ("right", "tap")
                types[t]["score"] += s
            if status != "right" or a.all:
                lines.append(f"  {STATUS[status]} {s:4.2f}  {want['latex']}" + (f"\n             read: {latex}" if status == "partly" else ""))
        report.append(f"{name}  {results[name].count('right')}/{len(result)} right" + (f", {extra} extra" if extra else ""))
        report += lines
    types = {t: dict(v) for t, v in types.items()}

    title = f"compared with {last['version']}" if last else "no release to compare with yet"
    if a.markdown:
        print(table(types, last, True))
        print(f"\nExtra exercises, that aren't on the photos: {extra_total}" + change(extra_total, last and last["extra"], True, False))
        return
    print("\n".join(report))
    print(f"\n{title}:\n{table(types, last, False)}")
    print(f"\nextra exercises, that aren't on the photos: {extra_total}" + change(extra_total, last and last["extra"], False, False))
    print("✓ right   ☝ right, shown only on a tap   ~ partly, the score is how close   ✗ missed")
    if last:
        better, worse = compare(results, last["exercises"], truth)
        if better:
            print(paint(f"\nBetter than {last['version']}:", True) + "\n  " + "\n  ".join(better))
        if worse:
            print(paint(f"\nWorse than {last['version']}:", False) + "\n  " + "\n  ".join(worse))
    _, regressions = compare(results, baseline, truth)
    if regressions:
        print(paint("\nWORSE than the baseline:", False) + "\n  " + "\n  ".join(regressions))

    if a.save or a.release:
        baseline_file.write_text(json.dumps(results, indent=1, ensure_ascii=False) + "\n")
        print("\nsaved the baseline")
    if a.release:
        model = hashlib.sha256((a.model / "symbols.bin").read_bytes()).hexdigest()[:8]
        snapshot = {"version": a.release, "date": str(datetime.date.today()), "commit": version(), "model": model,
                    "extra": extra_total, "types": types, "exercises": results, "scores": scores}
        RELEASES.write_text(json.dumps(releases + [snapshot], indent=1, ensure_ascii=False) + "\n")
        section = (f"\n### {a.release}\n\n{snapshot['date']}, commit `{snapshot['commit']}`, model `{model}`. "
                   + (f"Changes are since {last['version']}, in percentage points." if last else "The first one.")
                   + f"\n\n{table(types, last, True)}\n\nExtra exercises, that aren't on the photos: {extra_total}"
                   + change(extra_total, last and last["extra"], True, False) + ".\n")
        HISTORY.write_text(HISTORY.read_text().rstrip("\n") + "\n" + section)
        print(f"kept {a.release} in {RELEASES.relative_to(ROOT)}, and its table in {HISTORY.relative_to(ROOT)}")
    behind = []
    if a.check_release:
        # The release before this one: by the time CI runs, `npm run release` has kept this one's results too.
        now = json.loads((ROOT / "package.json").read_text())["version"]
        before = [r for r in releases if r["version"] != now]
        if before:
            behind, against = worse_than(before[-1], results, scores, extras, truth), before[-1]["version"]
            if behind:
                print(paint(f"\nNot releasing {now}: worse than {against}:", False) + "\n  " + "\n  ".join(behind)
                      + "\nFix it, or release anyway: see docs/releasing.md")
            else:
                print(f"\nnot worse than {against}: ok to release {now}")
    if (a.check and regressions) or behind:
        sys.exit(1)


if __name__ == "__main__":
    main()
