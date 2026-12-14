"""The benchmark: real photos, and what's really written on them. See docs/benchmark.md.

    python3 src/vision_pipeline/tools/benchmark.py            score every exercise, by type
    python3 src/vision_pipeline/tools/benchmark.py --all      also list the ones read right
    python3 src/vision_pipeline/tools/benchmark.py --check    fail if an exercise that was right isn't any more (CI)
    python3 src/vision_pipeline/tools/benchmark.py --save     accept the result as the new baseline for --check
    python3 src/vision_pipeline/tools/benchmark.py --check-release   fail if anything is worse than the release compared with
    python3 src/vision_pipeline/tools/benchmark.py --release 0.1.0   a release: keep its results, and add its table to docs/benchmark.md
    python3 src/vision_pipeline/tools/benchmark.py --markdown        the table as Markdown, for release notes
    python3 src/vision_pipeline/tools/benchmark.py --summary FILE    also the whole comparison as Markdown, for CI
    python3 src/vision_pipeline/tools/benchmark.py --than 0.1.0      compare with another release

Every run compares with the release before this code: the newest one whose code isn't this code. That release is built
from git, once, in build/releases/<version>/, and run again on today's photos, so both face the same benchmark.

To see the exercises it gets wrong, as pictures: benchmark_pictures.py.

Needs build/read_math, git and CMake (or uv). Only the standard library, so CI needs nothing but Python.
"""
import argparse, datetime, hashlib, json, re, shutil, subprocess, sys
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
BENCH = ROOT / "assets/benchmark"
HISTORY = ROOT / "docs/benchmark.md"
RELEASES = BENCH / "releases.json"
COLUMNS = (("right", "right"), ("tap", "with a tap"))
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


def pretty(latex):
    """Easier to read than LaTeX: 2¾ as 2(3/4), a vertical exercise as 342 - 254 (vertical), long division as
    84 ÷ 4 = 21 (long division)."""
    out = latex or ""
    for a, b in [("\\square", "□"), ("\\times", "×"), ("\\div", "÷"), ("\\bigcirc", "○"), ("\\approx", "≈")]:
        out = out.replace(a, b)
    division = re.fullmatch(r"\\begin\{array\}\{rl?\} (?:(.*?) &? ?\\\\ )?(.*?) ?\\enclose\{(longdiv|left,top|top,right)\}\{(.*?)\}(?: & (.*?))? \\end\{array\}", out)
    if division:
        answer, left, _, dividend, right = division.groups()
        out = f"{dividend} ÷ {(left or right or '').strip()}" + (f" = {answer.strip()}" if answer and answer.strip() else "") + " (long division)"
    elif out.startswith("\\begin{array}"):
        rows = re.sub(r"\\begin\{array\}\{\w+\} | \\end\{array\}", "", out).split(" \\\\ ")
        line = next((k for k, r in enumerate(rows) if r.startswith("\\hline")), len(rows))
        answer = " ".join([rows[line].replace("\\hline", "").strip(), *rows[line + 1:]]).strip() if line < len(rows) else ""
        out = " ".join(rows[:line]) + (f" = {answer}" if answer else "") + " (vertical)"
    for a, b in [("\\frac{", "("), ("}{", "/"), ("^{", "^("), ("}", ")"), ("{", "(")]:
        out = out.replace(a, b)
    return out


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
    if re.search(r"\(( -)? \\frac|\\frac\{[^{}]*\}\{[^{}]*\} \)", latex):
        found.append("brackets around fractions")
    if "[" in latex:
        found.append("square brackets")
    if "^" in latex:
        found.append("power")
    if re.match(r"\s*-|.*(\(|[-+=]|\\times|\\div) - ?[\d\\(]", latex):
        found.append("negative number")
    if "\\;" in latex:
        found.append("remainder")
    if layout == "vertical" and latex.count("\\hline") >= 2:
        found.append("long multiplication")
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
    """Pair every answer with what was read, best pairs first.
    -> [(status, score, what was read, its index in got)], the indexes of the extra exercises."""
    pairs = []
    for i, want in enumerate(answers):
        for j, g in enumerate(got):
            best = max(similarity(w, g["latex"]) for w in [want["latex"], *want.get("also", [])])
            if best >= .5:
                pairs.append((best, not g.get("guessed"), i, j))
    result, taken = [("missed", 0.0, None, None)] * len(answers), set()
    for best, sure, i, j in sorted(pairs, reverse=True):
        if result[i][0] != "missed" or j in taken:
            continue
        taken.add(j)
        status = "partly" if best < 1 else "right" if sure else "tap"
        result[i] = (status, best, got[j]["latex"], j)
    extra = [j for j, g in enumerate(got) if j not in taken and not g.get("guessed")]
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


def run(build, model, truth, names):
    """One build on the photos: {types, exercises: {photo: [status]}, scores, reads (what was read), extras, extra,
    results: {photo: [(status, score, latex, index)]}}."""
    docs = read(build, model, [BENCH / "photos" / n for n in names])
    types = defaultdict(lambda: defaultdict(float))
    out = {"exercises": {}, "scores": {}, "reads": {}, "extras": {}, "results": {}}
    for name, got in zip(names, docs, strict=True):
        result, extra = score(truth[name]["exercises"], got)
        out["results"][name], out["extras"][name] = result, len(extra)
        out["exercises"][name] = [r[0] for r in result]
        out["scores"][name] = [round(r[1], 3) for r in result]
        out["reads"][name] = [r[2] for r in result]
        for want, (status, s, _, _) in zip(truth[name]["exercises"], result):
            for t in ["all", *types_of(want, truth[name]["kind"])]:
                types[t]["n"] += 1
                types[t]["right"] += status == "right"
                types[t]["tap"] += status in ("right", "tap")
                types[t]["score"] += s
    out["types"] = {t: dict(v) for t, v in types.items()}
    out["extra"] = sum(out["extras"].values())
    return out


# The release to compare with is run again, on today's photos: the benchmark grows, and both must face the same one.
CODE = ["src/vision_pipeline", "assets/model"]  # what a release is built from
NOT_READING = [":(exclude)src/vision_pipeline/tools", ":(exclude)src/vision_pipeline/tests",
               ":(exclude)src/vision_pipeline/cnn/training", ":(exclude)*.md"]  # changes here read nothing differently


def git(*args):
    return subprocess.run(["git", *args], cwd=ROOT, capture_output=True, text=True)


def commit_of(release):
    """A release's commit: its tag, else its "Release <version>" commit, else the commit it was kept at if that was clean.
    None if it isn't committed yet: the release being made."""
    v = release["version"]
    tag = git("rev-parse", "-q", "--verify", f"refs/tags/v{v}^{{commit}}")
    if tag.returncode == 0:
        return tag.stdout.strip()
    for line in git("log", "--format=%H %s").stdout.splitlines():
        sha, _, subject = line.partition(" ")
        if subject == f"Release {v}":
            return sha
    kept = release.get("commit", "")
    if kept and not kept.endswith("+"):
        found = git("rev-parse", "-q", "--verify", f"{kept}^{{commit}}")
        return found.stdout.strip() if found.returncode == 0 else None
    return None


def previous(releases, than=None):
    """(release, commit) to compare with: `than`, or the newest release that is neither this code nor not committed yet."""
    if than:
        r = next((r for r in reversed(releases) if r["version"] == than), None)
        if not r:
            sys.exit(f"no release {than}: there's {', '.join(r['version'] for r in releases)}")
        return r, commit_of(r)
    for r in reversed(releases):
        commit = commit_of(r)
        if commit and git("diff", "--quiet", commit, "--", *CODE, *NOT_READING).returncode:
            return r, commit
    return None, None


def build_release(version, commit):
    """Build a release from git into build/releases/<version>/, once. -> that folder, or None if it can't be built."""
    where = ROOT / "build/releases" / version
    stamp, read_math = where / "commit", where / "build/read_math"
    if stamp.exists() and stamp.read_text() == commit and read_math.exists():
        return where
    print(f"building {version} ({commit[:7]}) to run it on today's photos, once: in {where.relative_to(ROOT)}", file=sys.stderr)
    shutil.rmtree(where, ignore_errors=True)
    where.mkdir(parents=True)
    cmake = [shutil.which("cmake")] if shutil.which("cmake") else ["uvx", "cmake"]
    try:
        archive = subprocess.run(["git", "archive", commit, *CODE], cwd=ROOT, capture_output=True, check=True).stdout
        subprocess.run(["tar", "-x", "-C", where], input=archive, capture_output=True, check=True)
        subprocess.run([*cmake, "-S", where / "src/vision_pipeline", "-B", where / "build", "-DCMAKE_BUILD_TYPE=Release"],
                       capture_output=True, check=True)
        subprocess.run([*cmake, "--build", where / "build", "-j", "4", "--target", "read_math"], capture_output=True, check=True)
    except (subprocess.CalledProcessError, FileNotFoundError) as e:
        why = (getattr(e, "stderr", b"") or b"").decode(errors="replace").strip().splitlines()[-3:]
        print(f"couldn't build {version}: {' '.join(why) or e}", file=sys.stderr)
        return None
    stamp.write_text(commit)
    return where


def before_run(truth, names, than=None):
    """The release to compare with, run on these photos as run() gives it, with its version; None if there's none.
    If it can't be built, its results as kept at its release, on the photos it had then ("fresh": False)."""
    releases = json.loads(RELEASES.read_text()) if RELEASES.exists() else []
    r, commit = previous(releases, than)
    if not r:
        return None
    where = commit and build_release(r["version"], commit)
    if where:
        return {**run(where / "build", where / "assets/model", truth, names), "version": r["version"], "commit": commit[:7], "fresh": True}
    return {"version": r["version"], "commit": r.get("commit", "?"), "fresh": False, "types": r["types"], "exercises": r["exercises"],
            "scores": r.get("scores", {}), "extras": None, "extra": r["extra"]}


def changes(now, before):
    """Exercises better or worse than in `before`: [(photo, index, (status, score) before, (status, score) now)].
    Worse also when partly both times but less right; with no scores before (the baseline), by status only."""
    better, worse = [], []
    for name, statuses in now["exercises"].items():
        old, old_scores = before["exercises"].get(name, []), before.get("scores", {}).get(name, [])
        for i, (status, s) in enumerate(zip(statuses, now["scores"][name])):
            if i >= len(old):
                continue
            o = old_scores[i] if i < len(old_scores) else None
            item = (name, i, (old[i], o), (status, s))
            if RANK[status] < RANK[old[i]] or (status == old[i] == "partly" and o is not None and s < o - .005):
                worse.append(item)
            elif RANK[status] > RANK[old[i]] or (status == old[i] == "partly" and o is not None and s > o + .005):
                better.append(item)
    return better, worse


def more_extras(now, before):
    """Photos with more extra exercises than in `before`: [(photo, before, now)]; or the total, on the photos it had."""
    if before["extras"] is not None:
        return [(n, before["extras"][n], now["extras"][n]) for n in now["extras"] if now["extras"][n] > before["extras"].get(n, 0)]
    extra = sum(now["extras"][n] for n in before["exercises"] if n in now["extras"])
    return [("the photos it had", before["extra"], extra)] if extra > before["extra"] else []


def shown(status, s):
    return f"{STATUS[status]} {status}" + (f" {s:.2f}" if status == "partly" and s is not None else "")


def as_lines(items, now, truth):
    out = []
    for name, i, (was, ws), (st, ns) in items:
        read = now["reads"][name][i]
        out.append(f"{name}: {pretty(truth[name]['exercises'][i]['latex'])}  was {shown(was, ws)}, now {shown(st, ns)}"
                   + (f"\n      reads now: {pretty(read) if read else '(nothing)'}" if st != "right" else ""))
    return out


def as_table(items, now, truth, version):
    cell = lambda text: text.replace("|", "\\|")
    rows = ["| photo | written | " + version + " | now | reads now |", "|---|---|---|---|---|"]
    for name, i, (was, ws), (st, ns) in items:
        read = now["reads"][name][i]
        rows.append(f"| {name} | {cell(pretty(truth[name]['exercises'][i]['latex']))} | {shown(was, ws)} | {shown(st, ns)} | "
                    + (cell(pretty(read)) if read else "(nothing)") + " |")
    return "\n".join(rows)


def summary(now, before, truth, names, regressions):
    """The whole comparison as Markdown: for GitHub's run summary."""
    n = int(now["types"]["all"]["n"])
    out = ["## Benchmark", ""]
    if not before:
        out += [f"{len(names)} photos, {n} exercises. No release to compare with yet.", "", table(now["types"], None, True)]
    else:
        v = before["version"]
        how = (f"Today's build and {v} (`{before['commit']}`), both run on today's {len(names)} photos: {n} exercises."
               if before["fresh"] else f"Compared with {v}'s results as kept at its release: it couldn't be built to run on today's photos.")
        out += [how + f" 🟢 better than {v}, 🔴 worse, in percentage points.", "", table(now["types"], before, True)]
    out += ["", f"Extra exercises, that aren't on the photos: {now['extra']}" + change(now["extra"], before and before["extra"], True, False)]
    if before:
        better, worse = changes(now, before)
        extras = more_extras(now, before)
        if worse or extras:
            out += ["", f"### Worse than {before['version']}: {len(worse)}", ""]
            if worse:
                out += [as_table(worse, now, truth, before["version"]), ""]
            out += [f"More extra exercises on {p}: {b}, now {a}" for p, b, a in extras]
            out += ["", "To try them yourself: the photos are in `assets/benchmark/photos/`. "
                        "Each one drawn with what it reads: the benchmark-pictures artifact, below."]
        else:
            out += ["", f"### Nothing is worse than {before['version']}"]
        if better:
            out += ["", f"<details><summary>Better than {before['version']}: {len(better)}</summary>", "",
                    as_table(better, now, truth, before["version"]), "", "</details>"]
    if regressions:
        out += ["", "### WORSE than the baseline: this fails the check", "", as_table(regressions, now, truth, "baseline")]
    return "\n".join(out) + "\n"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--build", type=Path, default=ROOT / "build")
    ap.add_argument("--model", type=Path, default=ROOT / "assets/model")
    ap.add_argument("--than", metavar="VERSION", help="the release to compare with; else the one before this code")
    ap.add_argument("--all", action="store_true", help="also list the exercises read right, and every one that got better")
    ap.add_argument("--check", action="store_true", help="fail if an exercise got worse than the baseline")
    ap.add_argument("--save", action="store_true", help="make this the baseline for --check")
    ap.add_argument("--check-release", action="store_true",
                    help="fail if anything is worse than the release compared with: an exercise, a score, or more extra exercises")
    ap.add_argument("--release", metavar="VERSION", help="keep this as a release, and add its table to docs/benchmark.md")
    ap.add_argument("--markdown", action="store_true", help="print only the table, as Markdown")
    ap.add_argument("--summary", type=Path, metavar="FILE", help="also write the whole comparison as Markdown, for CI")
    a = ap.parse_args()

    truth = json.loads((BENCH / "answers.json").read_text())["photos"]
    names = sorted(truth)
    now = run(a.build, a.model, truth, names)
    before = before_run(truth, names, a.than)
    baseline_file = BENCH / "baseline.json"
    baseline = json.loads(baseline_file.read_text()) if baseline_file.exists() else {}
    _, regressions = changes(now, {"exercises": baseline})

    if a.markdown:
        print(table(now["types"], before, True))
        print(f"\nExtra exercises, that aren't on the photos: {now['extra']}" + change(now["extra"], before and before["extra"], True, False))
        return
    report = []
    for name in names:
        result, extra = now["results"][name], now["extras"][name]
        report.append(f"{name}  {now['exercises'][name].count('right')}/{len(result)} right" + (f", {extra} extra" if extra else ""))
        for want, (status, s, latex, _) in zip(truth[name]["exercises"], result):
            if status != "right" or a.all:
                report.append(f"  {STATUS[status]} {s:4.2f}  {want['latex']}" + (f"\n             read: {latex}" if status == "partly" else ""))
    print("\n".join(report))
    if before:
        title = (f"compared with {before['version']} ({before['commit']}), run on the same {len(names)} photos" if before["fresh"]
                 else f"compared with {before['version']}'s results as kept at its release (it couldn't be built)")
    else:
        title = "no release to compare with yet"
    print(f"\n{title}:\n{table(now['types'], before, False)}")
    print(f"\nextra exercises, that aren't on the photos: {now['extra']}" + change(now["extra"], before and before["extra"], False, False))
    print("✓ right   ☝ right, shown only on a tap   ~ partly, the score is how close   ✗ missed")
    behind = []
    if before:
        better, worse = changes(now, before)
        behind = as_lines(worse, now, truth) + [f"more extra exercises on {p}: {b}, now {n}" for p, b, n in more_extras(now, before)]
        if better:
            print(paint(f"\nBetter than {before['version']}: {len(better)}", True)
                  + (":\n  " + "\n  ".join(as_lines(better, now, truth)) if a.all else " (--all lists them)"))
        print(paint(f"\nWorse than {before['version']}:", False) + "\n  " + "\n  ".join(behind) if behind
              else f"\nnothing is worse than {before['version']}")
    if regressions:
        print(paint("\nWORSE than the baseline:", False) + "\n  " + "\n  ".join(as_lines(regressions, now, truth)))
    if a.summary:
        a.summary.write_text(summary(now, before, truth, names, regressions))

    if a.save or a.release:
        baseline_file.write_text(json.dumps(now["exercises"], indent=1, ensure_ascii=False) + "\n")
        print("\nsaved the baseline")
    if a.release:
        releases = json.loads(RELEASES.read_text()) if RELEASES.exists() else []
        model = hashlib.sha256((a.model / "symbols.bin").read_bytes()).hexdigest()[:8]
        snapshot = {"version": a.release, "date": str(datetime.date.today()), "commit": version(), "model": model,
                    "extra": now["extra"], "types": now["types"], "exercises": now["exercises"], "scores": now["scores"]}
        RELEASES.write_text(json.dumps(releases + [snapshot], indent=1, ensure_ascii=False) + "\n")
        section = (f"\n### {a.release}\n\n{snapshot['date']}, commit `{snapshot['commit']}`, model `{model}`. "
                   + (f"Changes are since {before['version']}, run on the same photos, in percentage points." if before else "The first one.")
                   + f"\n\n{table(now['types'], before, True)}\n\nExtra exercises, that aren't on the photos: {now['extra']}"
                   + change(now["extra"], before and before["extra"], True, False) + ".\n")
        HISTORY.write_text(HISTORY.read_text().rstrip("\n") + "\n" + section)
        print(f"kept {a.release} in {RELEASES.relative_to(ROOT)}, and its table in {HISTORY.relative_to(ROOT)}")
    if (a.check and regressions) or (a.check_release and behind):
        sys.exit(1)


if __name__ == "__main__":
    main()
