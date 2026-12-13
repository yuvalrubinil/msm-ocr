"""The CNN that names one symbol."""
import torch
from torch import nn

CLASSES = [*"0123456789", "+", "×", "/", "?", "(", ")", "<", ">", "≈", "reject"]  # "reject" stays last


def block(i, o):
    return nn.Sequential(nn.Conv2d(i, o, 3, padding=1, bias=False), nn.BatchNorm2d(o), nn.ReLU(),
                         nn.Conv2d(o, o, 3, padding=1, bias=False), nn.BatchNorm2d(o), nn.ReLU(), nn.MaxPool2d(2))


class SymbolNet(nn.Module):
    """Input: N x 1 x 32 x 32, 0 = paper, 1 = ink. Output: N x len(CLASSES) scores (classes: another count, for an old model)."""

    def __init__(self, width=16, classes=len(CLASSES)):
        super().__init__()
        w = width
        self.blocks = nn.Sequential(block(1, w), block(w, 2 * w), block(2 * w, 4 * w))
        self.head = nn.Sequential(nn.AvgPool2d(2), nn.Flatten(), nn.Dropout(.3), nn.Linear(4 * w * 4, classes))

    def forward(self, x):
        return self.head(self.blocks(x))


def load(path, device="cpu"):
    saved = torch.load(path, map_location=device, weights_only=True)
    net = SymbolNet(saved["width"], saved["weights"]["head.3.weight"].shape[0])  # an old model may have other classes
    net.load_state_dict(saved["weights"])
    return net.to(device).eval()


if __name__ == "__main__":
    for w in (16, 24):
        print(f"width {w}: {sum(p.numel() for p in SymbolNet(w).parameters()):,} parameters")
