"""Compare trained models side by side: on the test split, and on the benchmark's real photos.

    python training/compare.py cnn16-v4 cnn16-v7 cnn16-v8

A model is a folder name in assets/models/, or a path to its best.pt. The first one is what the others are measured
against ("worse than"). Each model is exported to assets/models/<name>/ncnn the first time, and a model with other
classes than today's (such as cnn16-v4, from before < > ≈) gets its own build in build/classes-<n>. To see where one
model falls short of another: training/shortfall.py.
"""
import argparse, importlib.util, json, re, shutil, subprocess, sys
from collections import defaultdict
from pathlib import Path
import numpy as np, torch
import model as net_module

ROOT = Path(__file__).resolve().parents[4]
PIPELINE = ROOT / "src/vision_pipeline"
MODELS = ROOT / "assets/models"
sys.path.insert(0, str(PIPELINE / "tools"))
import benchmark as B  # noqa: E402

# The classes a model has, by how many there are: as in cnn/net.h, "*" is ×, "~" is ≈, "#" is reject.
KNOWN = {17: "0123456789+*/?()#", 20: "0123456789+*/?()<>~#"}
NAME = {"*": "×", "~": "≈", "#": "reject"}
NOW = re.search(r'kClasses\[\] = "([^"]+)"', (PIPELINE / "cnn/net.h").read_text()).group(1)


class Model:
    def __init__(self, arg):
        p = Path(arg)
        self.pt = p if p.suffix == ".pt" else (p / "best.pt" if p.is_dir() else MODELS / arg / "best.pt")
        if not self.pt.exists():
            raise SystemExit(f"no model at {self.pt}")
        self.name = self.pt.parent.name
        saved = torch.load(self.pt, map_location="cpu", weights_only=True)
        n = saved["weights"]["head.3.weight"].shape[0]
        if n not in KNOWN:
            raise SystemExit(f"{self.name}: {n} classes, which compare.py doesn't know: add them to KNOWN")
        self.chars = KNOWN[n]
        self.classes = [NAME.get(c, c) for c in self.chars]
        self.net = net_module.SymbolNet(saved["width"], n)
        self.net.load_state_dict(saved["weights"])
        self.net.eval()

    def ncnn(self):
        """The exported model's folder, exported the first time."""
        out = self.pt.parent / "ncnn"
        if not (out / "symbols.bin").exists():
            print(f"exporting {self.name} to {out.relative_to(ROOT)}", flush=True)
            export = Path(__file__).with_name("export.py")
            here = importlib.util.find_spec("ncnn") is not None
            command = [sys.executable, export] if here else ["uv", "run", "--group", "export", "python", export]
            run = subprocess.run([*command, self.pt, "--out", out], cwd=Path(__file__).parents[1], capture_output=True, text=True)
            if run.returncode:
                raise SystemExit(f"exporting {self.name} failed:\n{run.stdout}{run.stderr}")
            print("  " + run.stdout.strip().splitlines()[-1], flush=True)
        return out

    def build(self):
        """The C++ build that reads this model: today's, or one made for its classes."""
        if self.chars == NOW:
            return ROOT / "build"
        home = ROOT / f"build/classes-{len(self.chars)}"
        src = home / "src"
        if src.exists():
            shutil.rmtree(src)
        shutil.copytree(PIPELINE, src, ignore=shutil.ignore_patterns("dataset", "training", "__pycache__", ".venv", "*.pt"))
        net_h = src / "cnn/net.h"
        text = re.sub(r'kClasses\[\] = "[^"]+"', f'kClasses[] = "{self.chars}"', net_h.read_text())
        net_h.write_text(re.sub(r"kClassCount = \d+", f"kClassCount = {len(self.chars)}", text))
        cmake = [shutil.which("cmake")] if shutil.which("cmake") else ["uvx", "cmake"]
        print(f"building for {self.name}'s {len(self.chars)} classes in {home.relative_to(ROOT)}", flush=True)
        if not (home / "out/CMakeCache.txt").exists():
            subprocess.run([*cmake, "-S", src, "-B", home / "out", "-DCMAKE_BUILD_TYPE=Release"], check=True, stdout=subprocess.DEVNULL)
        subprocess.run([*cmake, "--build", home / "out", "-j", "--target", "read_math"], check=True, stdout=subprocess.DEVNULL)
        return home / "out"

    @torch.no_grad()
    def guess(self, images):
        """Each image's class, as an index into today's classes; -1 for a class today's don't have."""
        out = torch.cat([self.net(torch.from_numpy(images[i:i + 4096, None]).float() / 255).argmax(1)
                         for i in range(0, len(images), 4096)]).numpy()
        now = [NAME.get(c, c) for c in NOW]
        return np.array([now.index(self.classes[k]) if self.classes[k] in now else -1 for k in out])


def pair(answers, got):
    """Like benchmark.score, but also says which reading went with each answer: [(status, score, index or None)]."""
    pairs = []
    for i, want in enumerate(answers):
        for j, g in enumerate(got):
            best = max(B.similarity(w, g["latex"]) for w in [want["latex"], *want.get("also", [])])
            if best >= .5:
                pairs.append((best, not g.get("guessed"), i, j))
    result, taken = [("missed", 0.0, None)] * len(answers), set()
    for best, sure, i, j in sorted(pairs, reverse=True):
        if result[i][0] != "missed" or j in taken:
            continue
        taken.add(j)
        result[i] = ("partly" if best < 1 else "right" if sure else "tap", best, j)
    extra = sum(1 for j, g in enumerate(got) if j not in taken and not g.get("guessed"))
    return result, extra


def bench(m):
    """The model on every benchmark photo: {photo: (readings, [(status, score, index)], extra)}."""
    truth = json.loads((B.BENCH / "answers.json").read_text())["photos"]
    names = sorted(truth)
    print(f"reading the benchmark with {m.name}", flush=True)
    docs = B.read(m.build(), m.ncnn(), [B.BENCH / "photos" / n for n in names])
    return {n: (got, *pair(truth[n]["exercises"], got)) for n, got in zip(names, docs)}, truth


def fmt(rows, head):
    widths = [max(len(str(r[i])) for r in [head, *rows]) for i in range(len(head))]
    line = lambda r: "  ".join(str(c).ljust(widths[0]) if i == 0 else str(c).rjust(widths[i]) for i, c in enumerate(r))
    return "\n".join([line(head), *(line(r) for r in rows)])


def test_table(models):
    d = np.load(ROOT / "assets/dataset/synthetic/crops/test.npz")
    y, src, sources = d["labels"], d["sources"], list(d["source_names"])
    now = [NAME.get(c, c) for c in NOW]
    guesses = {m.name: m.guess(d["images"]) for m in models}
    common = set.intersection(*(set(m.classes) for m in models))
    shared = np.isin(y, [now.index(c) for c in common])
    pct = lambda right: f"{right.mean() * 100:.2f}" if right.size else "-"
    rows = [["all", *(pct(guesses[m.name] == y) if set(m.classes) >= set(now) else "-" for m in models)]]
    if not shared.all():
        rows.append([f"the {len(common)} classes all have", *(pct((guesses[m.name] == y)[shared]) for m in models)])
    rows.append([f"class average ({len(common)})", *(f"{np.mean([(guesses[m.name] == y)[y == c].mean() for c in np.unique(y[shared])]) * 100:.2f}" for m in models)])
    for i, c in enumerate(now):
        k = y == i
        rows.append([f"  {c}", *(pct((guesses[m.name] == y)[k]) if c in m.classes else "-" for m in models)])
    for i, s in enumerate(sources):
        k = (src == i) & shared
        if k.any():
            rows.append([f"  {s}", *(pct((guesses[m.name] == y)[k]) for m in models)])
    print(f"\nTest split: {len(y):,} symbols, accuracy in %. Classes, then sources.\n" + fmt(rows, ["", *(m.name for m in models)]))


def bench_table(models, runs, truth):
    first = models[0].name
    counts = {m.name: defaultdict(lambda: defaultdict(float)) for m in models}
    extra, worse = defaultdict(int), defaultdict(int)
    for m in models:
        for photo, (_, result, n_extra) in runs[m.name].items():
            extra[m.name] += n_extra
            for k, (want, (status, s, _)) in enumerate(zip(truth[photo]["exercises"], result)):
                was = runs[first][photo][1][k]
                worse[m.name] += B.RANK[status] < B.RANK[was[0]] or (status == was[0] == "partly" and s < was[1] - .005)
                for t in ["all", *B.types_of(want, truth[photo]["kind"])]:
                    c = counts[m.name][t]
                    c["n"] += 1
                    c["right"] += status == "right"
                    c["score"] += s
    types = counts[first]
    order = sorted(types, key=lambda t: (t != "all", -types[t]["n"], t))
    rows = [[t, int(types[t]["n"]), *(f"{counts[m.name][t]['right'] / types[t]['n']:.0%}" for m in models)] for t in order]
    rows.append(["score (how close)", "", *(f"{counts[m.name]['all']['score'] / types['all']['n']:.0%}" for m in models)])
    rows.append(["extra exercises", "", *(extra[m.name] for m in models)])
    rows.append([f"worse than {first}", "", *("-" if m.name == first else worse[m.name] for m in models)])  # or less close
    rows.append(["model size", "", *(f"{(m.ncnn() / 'symbols.bin').stat().st_size / 1024:.0f} KB" for m in models)])
    print(f"\nBenchmark: {len(truth)} photos, read right in %. \"Worse\" also counts an exercise read less close.\n"
          + fmt(rows, ["type", "exercises", *(m.name for m in models)]))


def main():
    ap = argparse.ArgumentParser(description="compare trained models on the test split and the benchmark")
    ap.add_argument("models", nargs="+", help="names in assets/models/, or paths to best.pt; the first is the one to beat")
    ap.add_argument("--no-test", action="store_true", help="only the benchmark")
    ap.add_argument("--no-bench", action="store_true", help="only the test split")
    a = ap.parse_args()
    models = [Model(m) for m in a.models]
    if not a.no_test:
        test_table(models)
    if not a.no_bench:
        runs, truth = {}, None
        for m in models:
            runs[m.name], truth = bench(m)
        bench_table(models, runs, truth)


if __name__ == "__main__":
    main()
