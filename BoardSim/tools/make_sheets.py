"""Writes BoardSim/core/Sheets.h: where sheets of ice lie on ground that is only partly icy, from the picture that Look/snow.hlsl reads.
Run it again after Look/noise.png changes: python3 BoardSim/tools/make_sheets.py"""
import os
import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SIDE = 64
red = np.asarray(Image.open(os.path.join(ROOT, "Look", "noise.png")))[..., 0] / 255.0
step = red.shape[0] // SIDE
small = red.reshape(SIDE, step, SIDE, step).mean((1, 3))
rows = "\n".join('        "%s"' % "".join(chr(93 + int(round(v * 33))) for v in row) for row in small)
with open(os.path.join(ROOT, "BoardSim", "core", "Sheets.h"), "w", newline="\n") as f:
    f.write("""// Ground that is only partly icy is drawn as sheets of black ice with snow between them: `Glaze` in Look/snow.hlsl. This says which of the
// two a spot is, so that a board throws what it is seen to ride on. The ride itself is evenly slippery there. Keep the two alike.
// Written by BoardSim/tools/make_sheets.py from the red of Look/noise.png.
#pragma once
#include <algorithm>
#include <cmath>

namespace board {

struct Sheets {
    // x, y: metres, as on a course. ice: how icy it is there, 0 to 1.
    static bool at(double x, double y, double ice) {
        if (ice <= 0.06) return false;
        const double t = std::clamp((0.65 * blot(x * 0.075, y * 0.075) + 0.35 * blot(x * 0.16 + 0.4, y * 0.31 + 0.4) - 0.32) / 0.36, 0.0, 1.0);
        return ice - 0.06 - 0.48 * t * t * (3 - 2 * t) > 0;
    }

private:
    static constexpr int side = %d;
    // The picture's red at u, v, which go round after 1.
    static double blot(double u, double v) {
        u = (u - std::floor(u)) * side - 0.5; v = (v - std::floor(v)) * side - 0.5;
        const int i = int(std::floor(u)), k = int(std::floor(v));
        const double a = u - i, b = v - k;
        const auto red = [](int column, int row) { return (rows[row & (side - 1)][column & (side - 1)] - ']') / 33.0; };
        return (red(i, k) * (1 - a) + red(i + 1, k) * a) * (1 - b) + (red(i, k + 1) * (1 - a) + red(i + 1, k + 1) * a) * b;
    }
    static constexpr char rows[side][side + 1] = {
%s
    };
};

}  // namespace board
""" % (SIDE, rows.replace('"\n', '",\n')))
