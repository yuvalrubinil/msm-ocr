"""Training data: loading, balanced sampling and random distortions."""
import math
from pathlib import Path
import numpy as np
import torch
import torch.nn.functional as F
from model import CLASSES

CROPS = Path(__file__).resolve().parents[4] / "assets/dataset/synthetic/crops"

# How often to pick each source, next to the others. 0 turns it off. Fonts are over half of the symbols, and real
# handwriting is harder, so fonts count half.
SOURCE_WEIGHTS = {"emnistdigits": 1, "HASY": 1, "mathwriting": 1, "synthetic_font": .5, "synthetic_stroke": 1, "reject": 1}
# How often to pick each class, next to the others (1 if not listed). Brackets are rare on worksheets, and a "(" or ")"
# looks much like a 1: at full weight the CNN would guess them too readily.
CLASS_WEIGHTS = {"(": .5, ")": .5}


class Crops:
    def __init__(self, split, device):
        path = CROPS / f"{split}.npz"
        if not path.exists():
            raise SystemExit(f"{path} is missing; run src/vision_pipeline/cnn/dataset/generate_dataset.py first")
        with np.load(path) as d:
            self.images, labels, sources = (torch.from_numpy(d[k]).to(device) for k in ("images", "labels", "sources"))
            assert d["class_names"].tolist() == CLASSES, "the crops and the model have different classes"
            self.source_names = d["source_names"].tolist()
        self.labels, self.sources = labels.long(), sources.long()

    def batches(self, size=4096):
        for i in range(0, len(self.labels), size):
            yield self.images[i:i + size, None].float() / 255, self.labels[i:i + size]

    def sampler(self):
        """Every class equally often (see CLASS_WEIGHTS), so that rare symbols such as "/" count as much as digits."""
        d = self.labels.device
        source = torch.tensor([float(SOURCE_WEIGHTS[s]) for s in self.source_names], device=d)[self.sources]
        per_class = torch.zeros(len(CLASSES), device=d).index_add_(0, self.labels, source)
        share = torch.tensor([float(CLASS_WEIGHTS.get(c, 1)) for c in CLASSES], device=d)
        self.cumulative = (source * share[self.labels] / per_class[self.labels]).double().cumsum(0)

    def sample(self, n):
        at = torch.rand(n, device=self.labels.device, dtype=torch.double) * self.cumulative[-1]
        i = torch.searchsorted(self.cumulative, at, right=True).clamp_max(len(self.labels) - 1)
        return self.images[i, None].float() / 255, self.labels[i]


def distort(x):
    """Random tilt, slant, stretch, shift, pen thickness, ink strength and noise."""
    n, d = len(x), x.device
    u = lambda lo, hi: torch.rand(n, device=d) * (hi - lo) + lo
    tilt, slant, sx, sy = u(-7, 7) * math.pi / 180, u(-.15, .15), u(.87, 1.15), u(.87, 1.15)
    c, s = tilt.cos(), tilt.sin()
    grid = torch.stack([torch.stack([c * sx, (slant * c - s) * sy, u(-.1, .1)], 1),
                        torch.stack([s * sx, (slant * s + c) * sy, u(-.1, .1)], 1)], 1)
    x = F.grid_sample(x, F.affine_grid(grid, x.shape, align_corners=False), align_corners=False)
    thick, thin = F.max_pool2d(x, 3, 1, 1), -F.max_pool2d(-x, 3, 1, 1)
    pen = u(-.5, .6)[:, None, None, None]
    x = x + pen.clamp_min(0) * (thick - x) - pen.clamp_max(0) * (thin - x)
    x = x * u(.7, 1.1)[:, None, None, None] + torch.randn_like(x) * u(0, .06)[:, None, None, None]
    return x.clamp(0, 1)
