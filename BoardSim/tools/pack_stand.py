"""Packs a GLB with pictures on it into the files that both hosts draw by Look/real.hlsl.

    python3 -I BoardSim/tools/pack_stand.py stand.glb BoardSim/data/private/stand [tall in metres]

Makes stand.shape ("SHP2", the numbers of corners and indices, 8 floats a corner: place, normal, place on the pictures, and the
indices) and stand-color.jpg, stand-normal.jpg and stand-rough.jpg. The GLB is Y up with its base at 0.
"""
import json
import struct
import sys

import numpy as np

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
p, n, uv = (read(part["attributes"][k]).astype("<f4") for k in ("POSITION", "NORMAL", "TEXCOORD_0"))
corners = read(part["indices"]).astype("<u4").ravel()
p = p * (float(sys.argv[3]) / p[:, 1].max() if len(sys.argv) > 3 else 1)
turn = lambda v: np.stack([-v[:, 2], v[:, 0], v[:, 1]], 1)  # x ahead, y right, z up
with open(sys.argv[2] + ".shape", "wb") as out:
    out.write(b"SHP2" + struct.pack("<2I", len(p), len(corners)))
    out.write(np.hstack([turn(p), turn(n), uv]).astype("<f4").tobytes())
    out.write(corners.tobytes())
look = head["materials"][part["material"]]
image = lambda t: view(head["images"][head["textures"][t["index"]]["source"]]["bufferView"])
for name, t in (("color", look["pbrMetallicRoughness"]["baseColorTexture"]), ("normal", look["normalTexture"]), ("rough", look["pbrMetallicRoughness"]["metallicRoughnessTexture"])):
    open(f"{sys.argv[2]}-{name}.jpg", "wb").write(image(t))
print(len(p), "corners,", len(corners) // 3, "triangles, top at", p[:, 1].max())
