#!/usr/bin/env python3
"""Hangs a string of Christmas lights on each tree model and writes where the bulbs are to core/BulbSpots.h.

    python3 BoardSim/tools/hang_lights.py <models.json>

models.json is the packed models the browser page is built from, which are not in this repository. Run it
again when a tree's shape changes. The string winds up the tree, and each bulb sits on the tip of whatever
branch reaches out furthest there.
"""
import base64
import json
import math
import os
import sys

import numpy as np

KINDS = ["SM_Fir_Tall", "SM_Fir_Slim", "SM_Fir_Wide", "SM_Fir_Young", "SM_Pine_Twisted"]  # as in TreePlace::kind
APART = 0.42    # m of string from one bulb to the next
RISE = 0.80     # m the string climbs in a turn
NUDGE = 0.02    # m out from the branch


def surface(model):
    """Points all over a model."""
    corners = np.frombuffer(base64.b64decode(model["position"]), dtype=np.int16).reshape(-1, 3) / 3000
    a, b, c = (corners[k] for k in np.frombuffer(base64.b64decode(model["index"]), dtype=np.uint32).reshape(-1, 3).T)
    luck = np.random.default_rng(1).random((40, 2))
    luck = np.where(luck.sum(1, keepdims=True) > 1, 1 - luck, luck)
    return np.concatenate([a + u * (b - a) + v * (c - a) for u, v in luck] + [corners])


def gaps(points, simpler):
    """How far each point is from the worst of the simpler shapes the tree takes further off, where a bulb would hang in the air."""
    return np.array([max(np.sqrt(((s - p) ** 2).sum(1).min()) for s in simpler) for p in points])


def bulbs(points, bare):
    top = points[:, 2].max()
    rise, apart = RISE * min(1.0, top / 6), APART * max(0.6, min(1.0, top / 6))
    around, out = np.arctan2(points[:, 1], points[:, 0]), np.hypot(points[:, 0], points[:, 1])
    found, z, turn = [], 0.17 * top, 0.0
    while z < 0.95 * top:
        off = np.abs((around - turn + math.pi) % (2 * math.pi) - math.pi)
        near = np.flatnonzero((off < 0.32) & (np.abs(points[:, 2] - z) < 0.45 * rise))
        reach = 0.25
        if len(near):
            tip = near[np.argmax(out[near] - 0.6 * np.abs(points[near, 2] - z) - 4 * bare[near])]
            x, y, h = points[tip]
            reach = max(0.12, out[tip])
            grow = (reach + NUDGE) / reach
            spot = (x * grow, y * grow, h + 0.01)
            if all(math.dist(spot, other) > 0.4 * apart for other in found):
                found.append(spot)
        turn += min(0.9, apart / reach)
        z += rise * min(0.9, apart / reach) / (2 * math.pi)
    return found


here = os.path.dirname(os.path.abspath(__file__))
trees = json.load(open(sys.argv[1]))["trees"]
lines = []
for kind, name in enumerate(KINDS):
    points = np.frombuffer(base64.b64decode(trees[f"{name}_0"]["position"]), dtype=np.int16).reshape(-1, 3) / 3000
    spots = bulbs(points, gaps(points, [surface(trees[f"{name}_{level}"]) for level in (1, 2)]))
    print(name, len(spots))
    text = ", ".join("{%d, %d, %d}" % tuple(round(100 * v) for v in spot) for spot in spots)
    lines.append(f"inline constexpr BulbSpot onTree{kind}[] = {{{text}}};  // {name}")
with open(os.path.join(here, "..", "core", "BulbSpots.h"), "w", encoding="utf-8", newline="\n") as f:
    f.write("// Where the bulbs of a string of lights sit on each tree model, in cm from its foot, up the string.\n"
            "// Made by tools/hang_lights.py from the models. Don't edit it by hand.\n#pragma once\n#include <cstdint>\n\nnamespace board {\n\n"
            "struct BulbSpot { int16_t x, y, z; };\n" + "\n".join(lines) + "\n\n}  // namespace board\n")
