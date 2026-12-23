"""Packs a GLB prop into the file that Scenery::give reads.

    python3 BoardSim/tools/pack_prop.py signpost.glb BoardSim/data/private/signpost.shape

The GLB has one mesh, in metres, Y up, with its base at 0 and its tone in the red of COLOR_0.
"""
import json
import struct
import sys

raw = open(sys.argv[1], "rb").read()
length = struct.unpack_from("<I", raw, 12)[0]
head, body = json.loads(raw[20:20 + length]), raw[28 + length:]


def read(index):
    a = head["accessors"][index]
    view = head["bufferViews"][a["bufferView"]]
    wide, kind = {"SCALAR": 1, "VEC3": 3}[a["type"]], {5126: "f", 5125: "I", 5123: "H"}[a["componentType"]]
    at, size = view.get("byteOffset", 0) + a.get("byteOffset", 0), struct.calcsize(kind) * wide
    step = view.get("byteStride", size)
    return [struct.unpack_from(f"<{wide}{kind}", body, at + i * step) for i in range(a["count"])]


part = head["meshes"][0]["primitives"][0]
points, normals, tones = (read(part["attributes"][k]) for k in ("POSITION", "NORMAL", "COLOR_0"))
corners = [i[0] for i in read(part["indices"])]
with open(sys.argv[2], "wb") as out:
    out.write(b"SHP1" + struct.pack("<2I", len(points), len(corners)))
    for p, n, t in zip(points, normals, tones):
        out.write(struct.pack("<7f", -p[2], p[0], p[1], -n[2], n[0], n[1], t[0]))  # x ahead, y right, z up
    out.write(struct.pack(f"<{len(corners)}I", *corners))
print(len(points), "corners,", len(corners) // 3, "triangles")
