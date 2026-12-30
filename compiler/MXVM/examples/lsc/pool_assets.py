"""Prepare the MXVK pool_demo assets for desktop Vulkan and browser WebGL."""
import argparse
import base64
import html
from pathlib import Path
import shutil
import subprocess
import zlib


def mesh(source, output, scale=(1, 1, 1)):
    # pool_demo uses one non-indexed triangle list per compressed MXMOD.
    text = zlib.decompress(source.read_bytes()).decode("ascii")
    lines = (line for line in text.splitlines() if line.strip() and not line.startswith("#"))
    if next(lines).split() != ["tri", "0", "0"]:
        raise ValueError(f"Expected a triangle list in {source}")
    with output.open("w", encoding="ascii") as obj:
        count = 0
        for name, tag in (("vert", "v"), ("tex", "vt"), ("norm", "vn")):
            kind, size = next(lines).split()
            if kind != name or int(size) % 3 or (count and int(size) != count):
                raise ValueError(f"Invalid {name} section in {source}")
            count = int(size)
            for _ in range(count):
                values = list(map(float, next(lines).split()))
                if tag == "v":
                    values = [v * factor for v, factor in zip(values, scale, strict=True)]
                elif tag == "vt":
                    # The OBJ reader flips V. MXMOD already uses the texture's origin.
                    values[1] = 1 - values[1]
                print(tag, *values, file=obj)
        for i in range(1, count + 1, 3):
            print("f", *(f"{j}/{j}/{j}" for j in range(i, i + 3)), file=obj)


def prepare(demo: Path, build: Path, *, desktop=False, glslc="glslc"):
    data = demo / "data"
    dest = build / ("data" if desktop else "assets/data")
    dest.mkdir(parents=True, exist_ok=True)
    for image in ("background", "logo", "scores", "start", "table"):
        shutil.copy(data / (image + ".png"), dest)
    (dest / "felt.txt").write_text("table.png\n", encoding="ascii")
    (dest / "background.txt").write_text("background.png\n", encoding="ascii")
    # A single oversized triangle covers the viewport behind the table.
    (dest / "background.obj").write_text(
        "v -1 -1 0\nv 3 -1 0\nv -1 3 0\nf 1 2 3\n", encoding="ascii")
    shutil.copy(demo.parents[1] / "LICENSE", build / "MXVK-LICENSE.txt")
    for model in ("pooltable_felt", "pooltable_wood", "pooltable_pocket", "geosphere"):
        mesh(data / (model + ".mxmod.z"), dest / (model + ".obj"))
    # mxvk_model_draw scales uniformly. Bake the two box dimensions into the mesh.
    mesh(data / "cube.mxmod.z", dest / "cue.obj", (2.5, 0.06, 0.06))
    mesh(data / "cube.mxmod.z", dest / "guide.obj", (2, 0.016, 0.03))

    # Rebuild the model shaders as in pool_demo/CMakeLists.txt. The legacy
    # vert.spv has a different uniform layout. Keep intermediates out of MEMFS.
    local = Path(__file__).parent
    for source, target in ((data / "vertex.vert", "model.vert"), (data / "fragment.frag", "model.frag"),
                           (data / "bend_dir.frag", "bend.frag"), (local / "ball.vert", "ball.vert"),
                           (local / "ball.frag", "ball.frag"),
                           (local / "background.vert", "background.vert"),
                           (local / "background.frag", "background.frag")):
        spv = (dest if desktop else build) / (target + ".spv")
        subprocess.run([glslc, source, "-o", spv], check=True)
        if desktop:
            continue
        # mxvk_gl appends .gles to the same .spv paths used by desktop MXVK.
        options = []
        if source.name == "bend_dir.frag":
            options = ["--glsl-emit-push-constant-as-ubo",
                       "--rename-interface-variable", "in", "0", "out_uv"]
        subprocess.run(["spirv-cross", spv, "--es", "--version", "300", *options,
                        "--output", dest / (spv.name + ".gles")], check=True)


def standalone(site: Path, page: str, output: Path, name="pool"):
    """Use the same Wasm and data as the hosted game, without file:// fetches."""
    def encoded(name):
        return base64.b64encode((site / name).read_bytes()).decode("ascii")

    notices = "\n".join(html.escape((site / name).read_text(encoding="utf-8"))
                        for name in ("MXVK-LICENSE.txt", "Hack-LICENSE.txt"))
    loader = (site / (name + ".js")).read_text(encoding="utf-8").replace("</script", r"<\/script")
    scripts = f"""<template id="licenses"><pre>{notices}</pre></template>
<script>
function gameBytes(data) {{
    return Uint8Array.from(atob(data), char => char.charCodeAt(0));
}}
Module.getPreloadedPackage = () => gameBytes("{encoded(name + '.data')}").buffer;
Module.instantiateWasm = (imports, ready) => {{
    WebAssembly.instantiate(gameBytes("{encoded(name + '.wasm')}"), imports)
        .then(result => ready(result.instance, result.module)).catch(Module.onAbort);
    return {{}};
}};
</script>
<script>{loader}</script>"""
    output.write_text(page.replace("{{{ SCRIPT }}}", scripts), encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Prepare desktop 3D Pool assets")
    parser.add_argument("demo", type=Path)
    parser.add_argument("build", type=Path)
    parser.add_argument("--glslc", default="glslc")
    args = parser.parse_args()
    prepare(args.demo.resolve(), args.build, desktop=True, glslc=args.glslc)
