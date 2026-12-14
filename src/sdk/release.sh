#!/bin/sh
# Gets a version ready to publish:  npm run release 0.2.0
# Sets the version, turns CHANGELOG.md's [Unreleased] into it with the benchmark table, and keeps the benchmark's results.
# It doesn't commit or push: you do, on dev, then merge into main, where CI publishes it.
set -e
cd "$(dirname "$0")/../.."
v="$1"
echo "$v" | grep -qE '^[0-9]+\.[0-9]+\.[0-9]+(-rc\.[0-9]+)?$' || { echo "Which version? Now it's $(node -p 'require("./package.json").version'). For example: npm run release 0.2.0"; exit 1; }
grep -q "^## \[$v\]" CHANGELOG.md && { echo "CHANGELOG.md already has $v"; exit 1; }
awk '/^## \[Unreleased\]/{f=1;next} /^## \[|^\[Unreleased\]:/{f=0} f' CHANGELOG.md | grep -q '[^[:space:]]' \
  || { echo "Write the release notes first: in CHANGELOG.md, under ## [Unreleased]"; exit 1; }

echo "Building and running the benchmark..."
uvx cmake --build build -j 4 >/dev/null
table=$(python3 src/vision_pipeline/tools/benchmark.py --markdown)   # compared with the release before, run on the same photos
python3 src/vision_pipeline/tools/benchmark.py --release "$v" >/dev/null
npm pkg set "version=$v"
python3 src/vision_pipeline/tools/benchmark.py --check-release | sed -n '/^Worse than/,/^$/p'   # CI stops it too

V="$v" TABLE="$table" python3 - <<'PY'
import datetime, os, re
from pathlib import Path
v, table = os.environ["V"], os.environ["TABLE"]
p = Path("CHANGELOG.md"); s = p.read_text()
start = s.index("## [Unreleased]") + len("## [Unreleased]")
end = min(i for i in (s.find("\n## [", start), s.find("\n[Unreleased]:", start), len(s)) if i != -1)
notes = s[start:end].strip()
import json
photos = json.loads(Path("assets/benchmark/answers.json").read_text())["photos"]
count = f"{sum(len(p['exercises']) for p in photos.values())} exercises on {len(photos)} real photos"
section = f"\n\n## [{v}] - {datetime.date.today()}\n\n{notes}\n\n### Benchmark\n\n{count} ([how it's scored](docs/benchmark.md)), compared with the release before, both run on the same photos:\n\n{table}\n"
s = s[:start] + section + s[end:]
repo = "https://github.com/yuvalrubinil/msm-ocr"
s = re.sub(r"^\[Unreleased\]: .*$", f"[Unreleased]: {repo}/compare/v{v}...HEAD\n[{v}]: {repo}/releases/tag/v{v}", s, count=1, flags=re.M)
p.write_text(s)
PY
echo "Ready: $v. Read CHANGELOG.md, then commit it on dev and merge into main; CI publishes it. See docs/releasing.md"
