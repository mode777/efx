#!/usr/bin/env python3
"""Prepare the Olympian Throne AO showcase GLB.

The supplied Polyfork asset is six glTF meshes (one primitive each) with node
translations and a TEXCOORD_1-only baked-AO map. EFX imports one glTF mesh per
loadMeshData call and does not apply node transforms, so this script flattens
the six authored parts into one mesh with six primitives, bakes the world
transforms into positions/normals, and downscales the shared AO image.

Usage:
    python3 gallery/scripts/prepare-ao-showcase.py <input.glb> <output.glb>

Requires Pillow (the gallery's existing asset recipes already use it).
"""
import io
import json
import math
import os
import struct
import sys

from PIL import Image

COMP_FLOAT = 5126
COMP_U8 = 5121
COMP_U16 = 5123
COMP_U32 = 5125
COMP_I8 = 5120
COMP_I16 = 5122
COMP_I32 = 5125

ARRAY_BUFFER = 34962
ELEMENT_ARRAY_BUFFER = 34963

COMPONENT = {
    5120: ("b", 1),
    5121: ("B", 1),
    5122: ("h", 2),
    5123: ("H", 2),
    5125: ("I", 4),
    5126: ("f", 4),
}
NCOMP = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4,
         "MAT2": 4, "MAT3": 9, "MAT4": 16}


def fail(msg):
    raise SystemExit("prepare-ao-showcase: " + msg)


def read_glb(path):
    with open(path, "rb") as f:
        magic, version, length = struct.unpack("<III", f.read(12))
        if magic != 0x46546C67 or version != 2:
            fail("input is not a glTF 2.0 GLB")
        chunks = []
        while f.tell() < length:
            clen, ctype = struct.unpack("<II", f.read(8))
            chunks.append((ctype, f.read(clen)))
    if not chunks or chunks[0][0] != 0x4E4F534A:
        fail("missing JSON chunk")
    gltf = json.loads(chunks[0][1].decode("utf-8").rstrip("\x00 "))
    binary = chunks[1][1] if len(chunks) > 1 and chunks[1][0] == 0x004E4942 else b""
    return gltf, binary


def write_glb(path, gltf, binary):
    jsonb = json.dumps(gltf, separators=(",", ":")).encode("utf-8")
    while len(jsonb) % 4:
        jsonb += b" "
    binb = bytearray(binary)
    while len(binb) % 4:
        binb.append(0)
    total = 12 + 8 + len(jsonb) + (8 + len(binb) if binb else 0)
    out = bytearray()
    out += struct.pack("<4sII", b"glTF", 2, total)
    out += struct.pack("<II", len(jsonb), 0x4E4F534A) + jsonb
    if binb:
        out += struct.pack("<II", len(binb), 0x004E4942) + bytes(binb)
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    with open(path, "wb") as f:
        f.write(out)


class Bin:
    def __init__(self):
        self.data = bytearray()

    def add(self, blob, align=4):
        while len(self.data) % align:
            self.data.append(0)
        off = len(self.data)
        self.data += blob
        return off

    def view(self, blob, target=None, align=4):
        off = self.add(blob, align)
        view = {"buffer": 0, "byteOffset": off, "byteLength": len(blob)}
        if target is not None:
            view["target"] = target
        return view


def accessor_values(gltf, binary, index):
    acc = gltf["accessors"][index]
    view = gltf["bufferViews"][acc["bufferView"]]
    n = NCOMP[acc["type"]]
    code, size = COMPONENT[acc["componentType"]]
    base = view.get("byteOffset", 0) + acc.get("byteOffset", 0)
    stride = view.get("byteStride") or n * size
    values = []
    for i in range(acc["count"]):
        vals = struct.unpack_from("<" + code * n, binary, base + i * stride)
        values.append(vals if n > 1 else vals[0])
    return values


def node_matrix(node):
    if "matrix" in node:
        return list(node["matrix"])
    t = node.get("translation", [0.0, 0.0, 0.0])
    r = node.get("rotation", [0.0, 0.0, 0.0, 1.0])
    s = node.get("scale", [1.0, 1.0, 1.0])
    x, y, z, w = r
    xx, yy, zz = x * x, y * y, z * z
    xy, xz, yz = x * y, x * z, y * z
    wx, wy, wz = w * x, w * y, w * z
    return [
        (1 - 2 * (yy + zz)) * s[0], (2 * (xy + wz)) * s[0], (2 * (xz - wy)) * s[0], 0.0,
        (2 * (xy - wz)) * s[1], (1 - 2 * (xx + zz)) * s[1], (2 * (yz + wx)) * s[1], 0.0,
        (2 * (xz + wy)) * s[2], (2 * (yz - wx)) * s[2], (1 - 2 * (xx + yy)) * s[2], 0.0,
        t[0], t[1], t[2], 1.0,
    ]


def mat_mul(a, b):
    out = [0.0] * 16
    for c in range(4):
        for r in range(4):
            out[c * 4 + r] = sum(a[k * 4 + r] * b[c * 4 + k] for k in range(4))
    return out


def transform_point(m, p):
    x, y, z = p
    return [
        m[0] * x + m[4] * y + m[8] * z + m[12],
        m[1] * x + m[5] * y + m[9] * z + m[13],
        m[2] * x + m[6] * y + m[10] * z + m[14],
    ]


def normal_matrix(m):
    # inverse-transpose of the upper-left 3x3 (column-major input/output)
    a = [[m[0], m[4], m[8]], [m[1], m[5], m[9]], [m[2], m[6], m[10]]]
    det = (a[0][0] * (a[1][1] * a[2][2] - a[1][2] * a[2][1])
           - a[0][1] * (a[1][0] * a[2][2] - a[1][2] * a[2][0])
           + a[0][2] * (a[1][0] * a[2][1] - a[1][1] * a[2][0]))
    if abs(det) < 1e-12:
        return [1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0]
    inv = [
        [(a[1][1] * a[2][2] - a[1][2] * a[2][1]) / det,
         (a[0][2] * a[2][1] - a[0][1] * a[2][2]) / det,
         (a[0][1] * a[1][2] - a[0][2] * a[1][1]) / det],
        [(a[1][2] * a[2][0] - a[1][0] * a[2][2]) / det,
         (a[0][0] * a[2][2] - a[0][2] * a[2][0]) / det,
         (a[0][2] * a[1][0] - a[0][0] * a[1][2]) / det],
        [(a[1][0] * a[2][1] - a[1][1] * a[2][0]) / det,
         (a[0][1] * a[2][0] - a[0][0] * a[2][1]) / det,
         (a[0][0] * a[1][1] - a[0][1] * a[1][0]) / det],
    ]
    # transpose the inverse to get the normal matrix, column-major
    return [
        inv[0][0], inv[1][0], inv[2][0],
        inv[0][1], inv[1][1], inv[2][1],
        inv[0][2], inv[1][2], inv[2][2],
    ]


def transform_normal(matrix, normal):
    return [
        normal[0] * matrix[0] + normal[1] * matrix[3] + normal[2] * matrix[6],
        normal[0] * matrix[1] + normal[1] * matrix[4] + normal[2] * matrix[7],
        normal[0] * matrix[2] + normal[1] * matrix[5] + normal[2] * matrix[8],
    ]


def f32(values):
    return struct.pack("<%df" % len(values), *values)


def u16(values):
    return struct.pack("<%dH" % len(values), *values)


def u32(values):
    return struct.pack("<%dI" % len(values), *values)


def main(argv):
    if len(argv) != 3:
        fail("usage: prepare-ao-showcase.py <input.glb> <output.glb>")
    src, dst = argv[1], argv[2]
    gltf, binary = read_glb(src)
    nodes = gltf.get("nodes", [])
    meshes = gltf.get("meshes", [])
    materials = gltf.get("materials", [])
    materials = [dict(m) for m in materials]
    # Bake node world transforms into the primitive data we will copy.
    root_nodes = gltf.get("scenes", [{}])[gltf.get("scene", 0)].get("nodes", [])
    world = {}

    def visit(index, parent):
        m = mat_mul(parent, node_matrix(nodes[index]))
        world[index] = m
        for child in nodes[index].get("children", []):
            visit(child, m)

    for index in root_nodes:
        visit(index, [1.0, 0.0, 0.0, 0.0,
                      0.0, 1.0, 0.0, 0.0,
                      0.0, 0.0, 1.0, 0.0,
                      0.0, 0.0, 0.0, 1.0])

    # Source image (bufferView or data URI). The curated assets are embedded.
    image_index = 0
    image = gltf.get("images", [])[image_index]
    if "bufferView" in image:
        view = gltf["bufferViews"][image["bufferView"]]
        start = view.get("byteOffset", 0)
        blob = binary[start:start + view["byteLength"]]
    elif "uri" in image and image["uri"].startswith("data:"):
        import base64
        blob = base64.b64decode(image["uri"].split(",", 1)[1])
    else:
        fail("the source AO image must be embedded")
    im = Image.open(io.BytesIO(blob)).convert("L")
    im = im.resize((512, 512), Image.LANCZOS)
    ao = io.BytesIO()
    im.save(ao, format="PNG", optimize=True)
    ao = ao.getvalue()

    bin = Bin()
    bin.views = []
    bin.accessors = []

    def add_view(blob, target=None, align=4):
        off = bin.add(blob, align)
        bin.views.append({"buffer": 0, "byteOffset": off,
                          "byteLength": len(blob), **({"target": target} if target else {})})
        return len(bin.views) - 1

    def add_acc(values, component, type_name, target, minmax=False):
        n = NCOMP[type_name]
        code, size = COMPONENT[component]
        flat = []
        for v in values:
            flat.extend(v if n > 1 else [v])
        view = add_view(struct.pack("<" + code * len(flat), *flat), target, size)
        acc = {"bufferView": view, "componentType": component,
               "count": len(values), "type": type_name}
        if minmax:
            acc["min"] = [min(v[i] for v in values) for i in range(n)]
            acc["max"] = [max(v[i] for v in values) for i in range(n)]
        bin.accessors.append(acc)
        return len(bin.accessors) - 1

    primitives = []
    for node_index, matrix in world.items():
        mesh_index = nodes[node_index].get("mesh")
        if mesh_index is None:
            continue
        nm = normal_matrix(matrix)
        for prim in meshes[mesh_index].get("primitives", []):
            attrs = prim.get("attributes", {})
            if "POSITION" not in attrs:
                continue
            pos = [transform_point(matrix, p)
                   for p in accessor_values(gltf, binary, attrs["POSITION"])]
            normals = []
            if "NORMAL" in attrs:
                for n in accessor_values(gltf, binary, attrs["NORMAL"]):
                    q = transform_normal(nm, n)
                    ln = math.sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2])
                    normals.append([q[0] / ln, q[1] / ln, q[2] / ln]
                                   if ln > 1e-12 else [0.0, 0.0, 1.0])
            uv1 = accessor_values(gltf, binary, attrs["TEXCOORD_1"])
            colors = accessor_values(gltf, binary, attrs["COLOR_0"])
            indices = accessor_values(gltf, binary, prim["indices"])
            out_attrs = {}
            out_attrs["POSITION"] = add_acc(pos, COMP_FLOAT, "VEC3",
                                            ARRAY_BUFFER, minmax=True)
            if normals:
                out_attrs["NORMAL"] = add_acc(normals, COMP_FLOAT, "VEC3",
                                              ARRAY_BUFFER)
            out_attrs["TEXCOORD_1"] = add_acc(uv1, COMP_FLOAT, "VEC2",
                                              ARRAY_BUFFER)
            out_attrs["COLOR_0"] = add_acc(colors, COMP_FLOAT, "VEC3",
                                           ARRAY_BUFFER)
            use_u32 = max(indices) >= 65536
            idx_acc = add_acc(indices, COMP_U32 if use_u32 else COMP_U16,
                              "SCALAR", ELEMENT_ARRAY_BUFFER)
            primitives.append({
                "attributes": out_attrs,
                "indices": idx_acc,
                "material": prim.get("material", 0),
            })

    image_view = add_view(ao)
    out = {
        "asset": {
            "version": "2.0",
            "generator": "efx prepare-ao-showcase.py",
            "extras": {
                "source": "Polyfork (polyfork.dev)",
                "note": "Binary distribution permitted; see CREDITS.md",
            },
        },
        "scene": 0,
        "scenes": [{"nodes": [0]}],
        "nodes": [{"name": "olympian-throne", "mesh": 0}],
        "meshes": [{"name": "olympian-throne", "primitives": primitives}],
        "materials": materials,
        "textures": gltf.get("textures", [{"source": 0, "sampler": 0}]),
        "samplers": gltf.get("samplers", [{}]),
        "images": [{"name": "Baked ambient occlusion",
                    "bufferView": image_view, "mimeType": "image/png"}],
        "accessors": bin.accessors,
        "bufferViews": bin.views,
        "buffers": [{"byteLength": len(bin.data)}],
    }
    write_glb(dst, out, bytes(bin.data))
    print("wrote", dst, "primitives", len(primitives), "bytes", len(bin.data))


if __name__ == "__main__":
    main(sys.argv)
