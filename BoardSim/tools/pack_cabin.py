"""Packs a GLB of a building with its picture into "SHP1", the file core/Cabin.h reads: the tones of ink come from the picture.

    python3 -I BoardSim/tools/pack_cabin.py cabin.glb BoardSim/data/private/cabin.shape 6.4 1

The first number is how many metres one unit of the model is. The second, which may be left out, is how many quarter
turns it takes until the door looks toward +X. The model is Y up, with its base at 0.
"""
import io
import json
import struct
import sys

import numpy as np
from PIL import Image

raw = open(sys.argv[1], "rb").read()
length = struct.unpack_from("<I", raw, 12)[0]
head, body = json.loads(raw[20:20 + length]), raw[28 + length:]


def view(index):
    v = head["bufferViews"][index]
    return body[v.get("byteOffset", 0):v.get("byteOffset", 0) + v["byteLength"]]


def read(index):
    a = head["accessors"][index]
    kind = {5126: "<f4", 5125: "<u4", 5123: "<u2"}[a["componentType"]]
    wide = {"SCALAR": 1, "VEC2": 2, "VEC3": 3}[a["type"]]
    return np.frombuffer(view(a["bufferView"]), kind, a["count"] * wide, a.get("byteOffset", 0)).reshape(-1, wide)


part = head["meshes"][0]["primitives"][0]
p, n, uv = (read(part["attributes"][k]).astype(float) for k in ("POSITION", "NORMAL", "TEXCOORD_0"))
corners = read(part["indices"]).astype("<u4").ravel()
paint = head["materials"][part["material"]]["pbrMetallicRoughness"]["baseColorTexture"]["index"]
image = Image.open(io.BytesIO(view(head["images"][head["textures"][paint]["source"]]["bufferView"]))).convert("L")
small = np.asarray(image.resize((image.width // 4, image.height // 4), Image.BOX)) / 255
light = small[np.clip((uv[:, 1] % 1 * small.shape[0]).astype(int), 0, small.shape[0] - 1), np.clip((uv[:, 0] % 1 * small.shape[1]).astype(int), 0, small.shape[1] - 1)]
snow = np.clip((light - 0.62) / 0.12, 0, 1)
tone = np.clip(0.05 + 0.62 * light, 0, 0.42) * (1 - snow) + 0.8 * snow
quarters = int(sys.argv[4]) if len(sys.argv) > 4 else 0


def turn(v):
    x, y = v[:, 0], v[:, 2]
    for _ in range(quarters):
        x, y = y, -x
    return np.stack([x, y, v[:, 1]], 1)


p = p * float(sys.argv[3])
with open(sys.argv[2], "wb") as out:
    out.write(b"SHP1" + struct.pack("<2I", len(p), len(corners)))
    out.write(np.hstack([turn(p), turn(n), tone[:, None]]).astype("<f4").tobytes())
    out.write(corners.tobytes())
print(len(p), "corners,", len(corners) // 3, "triangles", p.min(0), p.max(0), "snow", snow.mean())
