# Fits the paintings from make_menu_art.py to the menus: takes the paper away, so only the ink lies on the game's own
# paper, fades the edges, crops to what is painted and writes BoardSim/data/private/menu/<name>.png.
#   python Look/fit_menu_art.py powder=SourceArt/menu/powder-2.png title=SourceArt/menu/title-1.png ...
# Needs numpy and Pillow.
import os
import sys

import numpy as np
from PIL import Image, ImageFilter

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "BoardSim", "data", "private", "menu")
PAPER = np.array([0.905, 0.862, 0.785])  # as in core/Ui.h
SHAPE = 2.35  # a level's painting, width over height
WIDE = 1280  # px at most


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
    h, w = amount.shape
    if name == "title":
        ys, xs = np.where(amount > 0.25)
        x0, x1, y0, y1 = max(0, xs.min() - 12), min(w, xs.max() + 12), max(0, ys.min() - 12), min(h, ys.max() + 12)
        ink, amount = ink[y0:y1, x0:x1], amount[y0:y1, x0:x1]
    else:
        # The band with the most ink in it.
        tall = min(h, round(w / SHAPE))
        rows = np.concatenate([[0], np.cumsum(amount.sum(axis=1))])
        top = int(np.argmax(rows[tall:] - rows[:h - tall + 1]))
        ink, amount = ink[top:top + tall], amount[top:top + tall]
        h, w = amount.shape
        # Ragged edges: the fade starts nearer or further in from place to place.
        rough = Image.fromarray(np.random.default_rng(7).integers(0, 256, (h // 24 + 2, w // 24 + 2), np.uint8)).resize((w, h), Image.BICUBIC)
        y, x = np.mgrid[0:h, 0:w].astype(np.float32)
        inside = np.minimum(np.minimum(x, w - 1 - x) / (0.09 * w), np.minimum(y, h - 1 - y) / (0.13 * h))
        amount = amount * np.clip((inside - 0.5 * np.asarray(rough, np.float32) / 255) / 0.5, 0, 1)
    os.makedirs(OUT, exist_ok=True)
    rgba = np.dstack([ink, amount])
    Image.fromarray((rgba * 255 + 0.5).astype(np.uint8), "RGBA").save(os.path.join(OUT, name + ".png"))
    print(name, amount.shape[1], "x", amount.shape[0], os.path.getsize(os.path.join(OUT, name + ".png")) // 1024, "KB")


for wish in sys.argv[1:]:
    fit(*wish.split("=", 1))
