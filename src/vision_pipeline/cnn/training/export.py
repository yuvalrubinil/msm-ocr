"""Step 3 of training: turn the trained CNN into the file the phone loads, and check that both give the same answers.

    uv run --group export python src/vision_pipeline/cnn/training/export.py assets/models/cnn16/best.pt

Writes assets/model/symbols.param and symbols.bin.
"""
import argparse, shutil, subprocess, sys, tempfile
from pathlib import Path
import ncnn, numpy as np, torch
from data import Crops
from model import load

ROOT = Path(__file__).resolve().parents[4]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("model", type=Path)
    ap.add_argument("--count", type=int, default=2000, help="test symbols to compare on")
    ap.add_argument("--out", type=Path, default=ROOT / "assets/model")
    a = ap.parse_args()
    net = load(a.model)
    with tempfile.TemporaryDirectory() as tmp:
        torch.jit.trace(net, torch.zeros(1, 1, 32, 32)).save(f"{tmp}/symbols.pt")
        pnnx = shutil.which("pnnx", path=str(Path(sys.executable).parent))
        subprocess.run([pnnx, "symbols.pt", "inputshape=[1,1,32,32]"], cwd=tmp, check=True, stdout=subprocess.DEVNULL)
        a.out.mkdir(parents=True, exist_ok=True)
        for ext in ("param", "bin"):
            shutil.copy(f"{tmp}/symbols.ncnn.{ext}", a.out / f"symbols.{ext}")
    phone = ncnn.Net()
    phone.load_param(str(a.out / "symbols.param"))
    phone.load_model(str(a.out / "symbols.bin"))
    crops = Crops("test", "cpu")
    pick = torch.randperm(len(crops.labels), generator=torch.Generator().manual_seed(0))[:a.count]
    x = crops.images[pick, None].float() / 255
    with torch.no_grad():
        want = net(x).numpy()
    got = []
    for one in x.numpy():
        ex = phone.create_extractor()
        ex.input("in0", ncnn.Mat(one).clone())  # clone: ncnn doesn't keep the array alive
        got.append(np.array(ex.extract("out0")[1]).copy())
    got = np.stack(got)
    same = (got.argmax(1) == want.argmax(1)).mean()
    size = sum((a.out / f"symbols.{e}").stat().st_size for e in ("param", "bin")) / 1024
    print(f"same answer on {same:.2%} of {len(x)} symbols, biggest score difference {abs(got - want).max():.4f}, {size:.0f} KB")
    if same < .999:
        raise SystemExit("the exported model doesn't match")


if __name__ == "__main__":
    main()
