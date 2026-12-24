# Fits the paintings from make_menu_art.py to the menus: takes the paper away, so only the ink lies on the game's own
# paper, fades the edges, crops to what is painted and writes BoardSim/data/private/menu/<name>.png.
#   python Look/fit_menu_art.py powder=SourceArt/menu/powder-2.png title=SourceArt/menu/title-1.png ...
# With no names it fits the ones chosen below. Needs numpy and Pillow.
import os
import sys

import numpy as np
from PIL import Image, ImageFilter

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "BoardSim", "data", "private", "menu")
MADE = os.environ.get("MADE", os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "SourceArt", "menu"))
PAPER = np.array([0.905, 0.862, 0.785])  # as in core/Ui.h
RUST = np.array([0.74, 0.23, 0.12])
WIDE = 1280  # px at most
CHOSEN = {"title": 2, "bunny-hill": 1, "falling-leaf": 1, "long-carve": 1, "frost": 1, "cat-track": 3, "gully": 2, "boarder-cross": 1, "tree-run": 1,
          "powder": 3, "park": 1, "wall": 2, "big-park": 2, "top-to-bottom": 2, "mountain": 2, "impossible": 3}  # of what Recraft made on 2026-12-23


def fit(name, path):
    image = Image.open(path).convert("RGB")
    if image.width > WIDE:
        image = image.resize((WIDE, round(image.height * WIDE / image.width)), Image.LANCZOS)
    # The paper is the brightest there is around each place, smoothed, and never darker than most of the picture's border.
    small = image.resize((image.width // 8, image.height // 8), Image.BOX)
    around = small.filter(ImageFilter.MaxFilter(9)).filter(ImageFilter.GaussianBlur(6))
    rgb = np.asarray(image, np.float32) / 255
    edge = np.concatenate([rgb[:8].reshape(-1, 3), rgb[-8:].reshape(-1, 3)])
    base = np.percentile(edge, 60, axis=0)
    paper = np.maximum(np.asarray(around.resize(image.size, Image.BICUBIC), np.float32) / 255, base * 0.94)
    seen = np.clip(rgb / paper, 0, 1)
    # The least ink that gives this colour on paper, and what colour that ink then has.
    amount = np.clip((1 - seen.min(axis=2) - 0.05) / 0.80, 0, 1)
    ink = np.clip((seen - (1 - amount[..., None])) / np.maximum(amount[..., None], 0.02), 0, 1) * PAPER
    ink = np.where(amount[..., None] > 0.02, ink, 0.1)
    if name == "title":  # its red is not from the film, so it takes the menus' own
        red = np.clip((seen[..., 0] - seen[..., 1] - 0.1) / 0.2, 0, 1)[..., None]
        ink = ink + (RUST - ink) * red
    h, w = amount.shape
    # What runs off the picture fades out raggedly: the fade starts nearer or further in from place to place.
    rough = Image.fromarray(np.random.default_rng(7).integers(0, 256, (h // 24 + 2, w // 24 + 2), np.uint8)).resize((w, h), Image.BICUBIC)
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    inside = np.minimum(np.minimum(x, w - 1 - x) / (0.07 * w), np.minimum(y, h - 1 - y) / (0.07 * h))
    amount = amount * np.clip((inside - 0.5 * np.asarray(rough, np.float32) / 255) / 0.5, 0, 1)
    # Only as much as is painted, leaving out specks in the paper, which blurring thins out.
    dark = np.asarray(Image.fromarray((amount * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(8))) > 14
    ys, xs = np.where(dark.any(axis=1))[0], np.where(dark.any(axis=0))[0]
    x0, x1, y0, y1 = max(0, xs[0] - 16), min(w, xs[-1] + 17), max(0, ys[0] - 16), min(h, ys[-1] + 17)
    ink, amount = ink[y0:y1, x0:x1], amount[y0:y1, x0:x1]
    os.makedirs(OUT, exist_ok=True)
    rgba = np.dstack([ink, amount])
    Image.fromarray((rgba * 255 + 0.5).astype(np.uint8), "RGBA").save(os.path.join(OUT, name + ".png"))
    print(name, amount.shape[1], "x", amount.shape[0], os.path.getsize(os.path.join(OUT, name + ".png")) // 1024, "KB")


for wish in sys.argv[1:] or [f"{n}={os.path.join(MADE, f'{n}-{i}.png')}" for n, i in CHOSEN.items()]:
    fit(*wish.split("=", 1))
