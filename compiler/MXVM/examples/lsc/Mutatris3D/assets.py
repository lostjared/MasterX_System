"""Build the Mutatris meshes and compile the same GLSL for both renderers."""
import argparse
from itertools import product
from math import sqrt
from pathlib import Path
import shutil
import subprocess

HERE = Path(__file__).resolve().parent
SHADERS = ("arena.vert", "arena.frag", "blocks.vert", "blocks.frag")


def strip(path):
    # Each face of the chamfered cube has a constant normal. Keep the
    # centres at integer x so the vertex shader can recover the cell ID.
    with path.open("w", encoding="ascii") as obj:
        index = 1

        def face(normal, points):
            nonlocal index
            a, b, c = points[:3]
            u = [b[i] - a[i] for i in range(3)]
            v = [c[i] - a[i] for i in range(3)]
            if sum(normal[i] * (u[i-2] * v[i-1] - u[i-1] * v[i-2]) for i in range(3)) < 0:
                points.reverse()
            length = sqrt(sum(n*n for n in normal))
            for x, y, z in points:
                print("v", x + slot, y, z, file=obj)
                print("vt 0 0", file=obj)
                print("vn", *(n / length for n in normal), file=obj)
            for j in range(2, len(points)):
                print("f", *(f"{i}/{i}/{i}" for i in (index, index+j-1, index+j)), file=obj)
            index += len(points)

        for slot in range(16):
            for n in product((-1, 0, 1), repeat=3):
                axes = [i for i in range(3) if n[i]]
                if not axes:
                    continue
                points = []
                if len(axes) == 1:
                    for s, t in ((1, 1), (1, -1), (-1, -1), (-1, 1)):
                        p = [s * .38, t * .38]
                        p.insert(axes[0], n[axes[0]] * .475)
                        points.append(p)
                else:
                    for axis in axes:
                        p = [n[i] * (.475 if axis == i else .38) for i in range(3)]
                        if len(axes) == 3:
                            points.append(p)
                        else:
                            for sign in (1, -1):
                                q = p.copy()
                                q[n.index(0)] = sign * (.38 if axis == axes[0] else -.38)
                                points.append(q)
                face(n, points)


def prepare(dest, web=False, glslc="glslc"):
    data = dest / "data"
    data.mkdir(parents=True, exist_ok=True)
    shared = HERE.parents[1]
    for notice in ("MXVK-LICENSE.txt", "Hack-LICENSE.txt"):
        shutil.copy(shared / "pascal/Pong" / notice, dest)
    shutil.copy(shared / "pascal/Pong/data/font.ttf", data)
    shutil.copy(shared / "mxvk/mutatris/data/line.wav", data)
    strip(data / "strip.obj")
    (data / "plane.obj").write_text(
        "v -1 -1 0\nv 1 -1 0\nv 1 1 0\nv -1 1 0\nf 1 2 3\nf 1 3 4\n", encoding="ascii")
    for name in SHADERS:
        spv = (dest.parent if web else data) / (name + ".spv")
        subprocess.run([glslc, HERE / name, "-o", spv], check=True)
        if web:
            subprocess.run(["spirv-cross", spv, "--es", "--version", "300",
                            "--output", data / (spv.name + ".gles")], check=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("dest", type=Path)
    parser.add_argument("--glslc", default="glslc")
    args = parser.parse_args()
    prepare(args.dest, glslc=args.glslc)
