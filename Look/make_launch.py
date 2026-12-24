# Makes what the player sees before the game itself can draw, with the brushes of make_ui.py:
#   Build/Windows/Application.ico   the icon of the file, the window and the taskbar
#   Content/Splash/Splash.png       the picture while the game loads
#
#   python3 Look/make_launch.py [folder of make_ui.py's fonts]
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFont
import make_ui as ui

ROOT = os.path.dirname(ui.HERE)
PAPER, INK, RED = (231, 220, 200), (24, 21, 19), (196, 54, 28)


def lay(picture, ink, color):
    """Paints with `ink`, 0 to 1 for each pixel."""
    return picture + (np.array(color, float) - picture) * np.clip(ink, 0, 1)[..., None]


def icon(sizes, fat, dry, seed=5):
    """The H of the title over one red carve, in each of `sizes`."""
    side = 256  # brushes come out ui.SS times bigger
    rng = np.random.default_rng(seed)
    pull = lambda wide, *points: ui.brush(rng, side, side, ui.curve(points, 12), wide * fat, dry=dry)
    thinning = lambda s: 34 * fat * (1 - 0.78 * s ** 0.8)  # a carve that hooks round and runs out
    ink = pull(41, (92, 34), (84, 80), (60, 142))
    ink = np.maximum(ink, pull(43, (186, 24), (172, 80), (150, 148)))
    ink = np.maximum(ink, pull(29, (38, 106), (112, 90), (216, 74)))
    red = ui.brush(rng, side, side, ui.curve(((104, 236), (56, 226), (62, 200), (130, 186), (234, 176)), 12), thinning, dry=dry * 0.6)
    big = side * ui.SS
    picture = lay(lay(np.full((big, big, 3), PAPER, float), red, RED), ink, INK)
    mask = Image.new("L", (big, big), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, big - 1, big - 1), 130, fill=255)
    made = Image.fromarray(picture.round().astype(np.uint8)).convert("RGBA")
    made.putalpha(mask)
    return [made.resize((size, size), Image.LANCZOS) for size in sizes]


def splash(w=1280, h=720):
    rng = np.random.default_rng(3)
    grain = ui.noise(rng, h, w, 60, 3) * 5 + ui.noise(rng, h, w, 2, 2) * 4 - 4.5
    picture = np.full((h, w, 3), PAPER, float) + grain[..., None]
    words = Image.new("L", (w, h), 0)
    ImageDraw.Draw(words).text((w / 2, h * 0.43), "Heelside", 255, ImageFont.truetype(ui.font_path("Title"), 250), "mm")
    red = np.zeros((h, w))
    red[430:530, 300:1000] = ui.shrink(ui.brush(rng, 100, 700, ui.curve(((30, 40), (260, 62), (500, 40), (660, 14))), 15, dry=0.4))
    picture = lay(lay(picture, red, RED), np.asarray(words) / 255, INK)
    return Image.fromarray(np.clip(picture, 0, 255).round().astype(np.uint8))


if __name__ == "__main__":
    # Small ones get fatter strokes and no dry brush, or they turn grey.
    icons = icon([256], 1.0, 0.27) + icon([64, 48, 40, 32], 1.0, 0.0) + icon([24, 20, 16], 1.1, 0.0)
    path = os.path.join(ROOT, "Build", "Windows", "Application.ico")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    icons[0].save(path, sizes=[made.size for made in icons], append_images=icons[1:])
    path = os.path.join(ROOT, "Content", "Splash", "Splash.png")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    splash().save(path)
