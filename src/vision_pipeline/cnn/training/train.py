"""Step 1 of training: train the CNN.

    uv run python src/vision_pipeline/cnn/training/train.py              width 16
    uv run python src/vision_pipeline/cnn/training/train.py --width 24   the bigger one, to compare

Saves the best round to assets/models/cnn<width>/best.pt, and every round's scores to log.csv.
"""
import argparse, csv, time
from pathlib import Path
import torch
from torch import nn
from data import Crops, distort
from model import CLASSES, SymbolNet

ROOT = Path(__file__).resolve().parents[4]


@torch.no_grad()
def accuracy(net, crops):
    """Plain accuracy, and the average of every class's accuracy."""
    net.eval()
    right, total = (torch.zeros(len(CLASSES), device=crops.labels.device) for _ in range(2))
    for x, y in crops.batches():
        right.index_add_(0, y, (net(x).argmax(1) == y).float())
        total.index_add_(0, y, torch.ones(len(y), device=y.device))
    seen = total > 0
    return (right.sum() / total.sum()).item(), (right[seen] / total[seen]).mean().item()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--width", type=int, default=16)
    ap.add_argument("--rounds", type=int, default=30)
    ap.add_argument("--images", type=int, default=30000, help="per round")
    ap.add_argument("--batch", type=int, default=256)
    ap.add_argument("--lr", type=float, default=3e-3, help="highest learning rate")
    ap.add_argument("--seed", type=int, default=0)
    ap.add_argument("--name", help="folder under assets/models/; default cnn<width>")
    a = ap.parse_args()
    device = "cuda" if torch.cuda.is_available() else "cpu"
    torch.manual_seed(a.seed)
    train, val = Crops("train", device), Crops("val", device)
    train.sampler()
    net = SymbolNet(a.width).to(device)
    steps = max(1, a.images // a.batch)
    opt = torch.optim.AdamW(net.parameters(), a.lr, weight_decay=.01)
    schedule = torch.optim.lr_scheduler.OneCycleLR(opt, a.lr, total_steps=a.rounds * steps)
    lossfn = nn.CrossEntropyLoss(label_smoothing=.05)
    out = ROOT / "assets/models" / (a.name or f"cnn{a.width}")
    out.mkdir(parents=True, exist_ok=True)
    print(f"{device}, width {a.width}, {sum(p.numel() for p in net.parameters()):,} parameters, "
          f"{len(train.labels):,} train and {len(val.labels):,} val symbols", flush=True)
    best = -1
    with open(out / "log.csv", "w", newline="") as f:
        log = csv.writer(f)
        log.writerow(["round", "loss", "val_accuracy", "val_class_average", "seconds"])
        for r in range(1, a.rounds + 1):
            start, total = time.time(), 0
            net.train()
            for _ in range(steps):
                x, y = train.sample(a.batch)
                loss = lossfn(net(distort(x)), y)
                opt.zero_grad()
                loss.backward()
                opt.step()
                schedule.step()
                total += loss.detach()
            plain, average = accuracy(net, val)
            row = [r, f"{total.item() / steps:.4f}", f"{plain:.4f}", f"{average:.4f}", f"{time.time() - start:.1f}"]
            log.writerow(row)
            f.flush()
            mark = ""
            if average > best:
                best, mark = average, "  saved"
                torch.save({"width": a.width, "round": r, "weights": net.state_dict()}, out / "best.pt")
            print(f"round {row[0]}/{a.rounds}  loss {row[1]}  val {plain:.2%}  class average {average:.2%}  {row[4]}s{mark}", flush=True)
    print(f"best: {best:.2%} in {out / 'best.pt'}")


if __name__ == "__main__":
    main()
