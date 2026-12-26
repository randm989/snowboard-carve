# Cuts a painted sheet of one person's faces into the portraits for the scenes (BoardSim/data/scenes/README.md), and
# writes them to BoardSim/data/private/menu as face-<person>.png, face-<person>-<mood>.png, and the same with -open.
#   python Look/fit_faces.py rook=rook.png:grin,annoyed patrol=patrol.png:happy,worried
# A sheet has three columns, the plain face and two moods, and two rows, the mouth closed and open, with the head in the
# same place in every cell. The words that ask for one are at the end. Needs numpy and Pillow.
import os
import sys

import numpy as np
from PIL import Image

OUT = os.environ.get("FACES") or os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "BoardSim", "data", "private", "menu")
PAPER = np.array([0.905, 0.862, 0.785], np.float32)  # as in core/Ui.h
SIZE = 400  # px, enough for a 1440-high screen
AS_PAINTED = "rook", "isa", "bram", "patrol", "sam"  # known in the colours of their sheets; one_scarf would grey Isa's skin
MOUTH = 237, 187, 38, 25  # px: its middle, and how far it reaches to the sides and up and down


def shift(a, dx, dy):
    return np.roll(a, (dy, dx), (0, 1))


def vivid(seen):
    """How much of each pixel is the scarf's coloured ink, and that ink's mean colour, or none where nobody wears one."""
    top, spread = seen.max(axis=2), np.ptp(seen, axis=2)
    much = (np.clip((spread / np.maximum(top, 0.02) - 0.25) / 0.12, 0, 1) * np.clip((spread - 0.02) / 0.05, 0, 1))[..., None]
    return much, (seen * much).sum((0, 1)) / much.sum() if (much > 0.9).mean() > 0.01 else None


def one_scarf(seen, scarf):
    """The scarf in this colour, or it would flicker from cell to cell as the mouth moves, and all the rest in grey ink."""
    much, tint = vivid(seen)
    grey = (seen @ np.array([0.3, 0.59, 0.11], np.float32))[..., None]
    return (seen if tint is None else np.clip(seen * scarf / tint, 0, 1)) * much + grey * (1 - much)


def offset(cell, like):
    """How far to move a cell so that hair and shoulders lie on those of the plain face: the talking mouth must not shake the head."""
    small = [1 - np.asarray(Image.fromarray(c).convert("L").resize((208, 208), Image.BOX), np.float32) / 255 for c in (cell, like)]
    for s in small:
        s[80:135, 105:165] = 0  # not the face, which differs
    f = np.fft.irfft2(np.fft.rfft2(small[1]) * np.conj(np.fft.rfft2(small[0])))
    near = [(f[dy, dx], dx, dy) for dx in range(-10, 11) for dy in range(-10, 11)]
    _, dx, dy = max(near)
    k = cell.shape[0] // 208
    full = [1 - np.asarray(Image.fromarray(c).convert("L"), np.float32) / 255 for c in (cell, like)]
    for s in full:
        s[80 * k:135 * k, 105 * k:165 * k] = 0
    near = [(-np.abs(shift(full[0], x, y) - full[1])[::3, ::3].mean(), x, y) for x in range(dx * k - k, dx * k + k + 1) for y in range(dy * k - k, dy * k + k + 1)]
    return max(near)[1:]


def mouth_on(shut, talking):
    """The shut face with only the mouth of the talking one. The eyes were painted anew in every cell, some looking elsewhere, and
    would dart about as the mouth opens and closes. Laid by the nose and the jaw, which stay where they are."""
    y, x = np.mgrid[0:SIZE, 0:SIZE].astype(np.float32)
    still = ((x > 222) & (x < 278) & (y > 142) & (y < 166)) | ((x > 190) & (x < 262) & (y > 208) & (y < 232))
    a, b = shut.mean(axis=2), talking.mean(axis=2)
    dx, dy = min(((dx, dy) for dx in range(-7, 8) for dy in range(-7, 8)), key=lambda d: np.abs(shift(b, *d) - a)[still].mean() + 0.0005 * (abs(d[0]) + abs(d[1])))
    talking = shift(talking, dx, dy)
    # The mouth, from under the nose to over the chin.
    far = np.hypot((x - MOUTH[0]) / MOUTH[2], (y - MOUTH[1]) / MOUTH[3])
    part = np.clip((1 - far) / 0.16, 0, 1)[..., None]
    return shut + (talking - shut) * part * part * (3 - 2 * part), (dx, dy)


def fit(name, path, moods):
    sheet = np.asarray(Image.open(path).convert("RGB"))
    h, w = sheet.shape[0] // 2, sheet.shape[1] // 3
    side = min(h, w)
    cells = [[sheet[r * h:r * h + side, c * w:c * w + side] for c in range(3)] for r in range(2)]
    # The liveliest of the six shades it was painted in.
    tints = [t for t in (vivid(cell[::4, ::4] / np.percentile(cell[:12].reshape(-1, 3), 60, axis=0))[1] for row in cells for cell in row) if t is not None]
    scarf = max(tints, key=np.ptp, default=None)

    def seen_in(r, c):
        cell, (dx, dy) = cells[r][c], (0, 0) if r == c == 0 else offset(cells[r][c], cells[0][0])
        paper = np.percentile(cell[:12].reshape(-1, 3), 60, axis=0)
        cell = np.roll(cell, (dy, dx), (0, 1)).copy()
        if dy > 0: cell[:dy] = paper
        if dy < 0: cell[dy:] = paper
        if dx > 0: cell[:, :dx] = paper
        if dx < 0: cell[:, dx:] = paper
        rgb = np.asarray(Image.fromarray(cell).resize((SIZE, SIZE), Image.LANCZOS), np.float32) / 255
        seen = np.clip(rgb / (paper.astype(np.float32) / 255), 0, 1)
        return seen if name in AS_PAINTED else one_scarf(seen, scarf)

    def save(seen, file):
        # The least ink that gives this colour on paper, and what colour that ink then has.
        amount = np.clip((1 - seen.min(axis=2) - 0.04) / 0.82, 0, 1)
        ink = np.clip((seen - (1 - amount[..., None])) / np.maximum(amount[..., None], 0.02), 0, 1) * PAPER
        ink = np.where(amount[..., None] > 0.02, ink, 0.1)
        y, x = np.mgrid[0:SIZE, 0:SIZE].astype(np.float32)
        amount *= np.clip(np.minimum(np.minimum(x, SIZE - 1 - x), np.minimum(y, SIZE - 1 - y)) / 14, 0, 1)
        os.makedirs(OUT, exist_ok=True)
        Image.fromarray((np.dstack([ink, amount]) * 255 + 0.5).astype(np.uint8), "RGBA").save(os.path.join(OUT, file))

    for c, mood in enumerate([""] + moods):
        shut, file = seen_in(0, c), f"face-{name}{'-' + mood if mood else ''}"
        talking, moved = mouth_on(shut, seen_in(1, c))
        save(shut, file + ".png")
        save(talking, file + "-open.png")
        print(file, "mouth moved", *moved)


for wish in sys.argv[1:]:
    person, rest = wish.split("=", 1)
    file, moods = rest.rsplit(":", 1)
    fit(person, file, moods.split(","))

# How the first five were asked for, with GPT-Image-2.5 on Kling, 2k, 3:2, 5 credits a sheet. The style came from the menu
# paintings, and from the second person on from the first one's sheet, which kept heads and brushes alike:
#   "The reference image is a finished portrait sheet of one character for a video game dialogue box. Paint the matching sheet for a
#   DIFFERENT character, in exactly the same ink style, the same warm beige paper, the same strict grid of 3 columns and 2 rows, the same
#   head size, position and three-quarter angle facing right in every cell, cut off at the chest with a loose fading brush edge. Character:
#   <age, build, hair, headgear, jacket, scarf in strong <colour> ink. The scarf is the only colour in the picture.> Top row, mouth closed,
#   left to right: calm; <mood>; <mood>. Bottom row, the very same three faces with the mouth open, talking: calm talking; <mood> talking;
#   <mood> talking. No text, no lettering, no signature, no seal, no frames."
