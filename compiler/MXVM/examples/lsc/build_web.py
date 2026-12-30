"""Translate installed ls-C examples on the host, then link them with Emscripten."""
import argparse
import hashlib
import html
import os
from pathlib import Path
import shutil
import subprocess

HERE = Path(__file__).resolve().parent
MODULES = HERE.parents[1] / "modules"
GL = MODULES / "mxvk_gl"
GAMES = {"circuit-stack": ("mxvk", "Circuit Stack"), "puzzle-drop": ("graphics", "Puzzle Drop")}


def run(*command):
    subprocess.run(command, check=True)


def check_game(args):
    """Run the ls-C rules against the host VM without opening a window."""
    host = args.host.resolve()
    os.environ["PATH"] = str(host) + os.pathsep + os.environ["PATH"]
    base = HERE / "Mutatris3D" if args.mutatris3d else HERE
    name = "mutatris3d" if args.mutatris3d else "pool"
    game = (base / (name + ".c")).read_text(encoding="utf-8")
    tests = (base / ("checks.c" if args.mutatris3d else "pool_checks.c")).read_text(encoding="utf-8")
    source = args.build / ("check_" + name + ".c")
    ir = source.with_suffix(".mxvm")
    source.write_text(game[:game.index("int main(void)")] + tests, encoding="utf-8")
    run(host / "src/cfrontend/lsc2mxvm", source, "-o", ir)
    result = subprocess.run([host / "src/vm/mxvmc", ir, "--action", "interpret", "--path", host],
                            check=True, text=True, stdout=subprocess.PIPE)
    print(result.stdout, end="")
    expected = "Mutatris 3D" if args.mutatris3d else "8-ball"
    if expected + " checks passed" not in result.stdout:
        raise SystemExit(expected + " checks failed")


def translate(args):
    host = args.host.resolve()
    os.environ["PATH"] = str(host) + os.pathsep + os.environ["PATH"]
    for name, (module, _) in args.games.items():
        if args.mutatris3d:
            source = HERE / "Mutatris3D/mutatris3d.c"
        else:
            source = HERE / "pool.c" if args.pool else args.examples / module / (name + ".c")
        ir = args.build / (name + ".mxvm")
        run(host / "src/cfrontend/lsc2mxvm", source, "-o", ir)
        run(host / "src/vm/mxvmc", ir, "--action", "translate", "--target", "generic",
            "--path", host, "-o", args.build / (name + ".gen.c"))
        shutil.copyfile(source, args.build / source.name)

    assets = args.build / "assets"
    if args.mutatris3d:
        from Mutatris3D.assets import prepare
        prepare(assets, web=True)
        return
    fonts = HERE.parent / "pascal/Pong"
    (assets / "data").mkdir(parents=True, exist_ok=True)
    for file in ("data/font.ttf", "Hack-LICENSE.txt"):
        shutil.copyfile(fonts / file, assets / file)
    if args.pool:
        import pool_assets
        pool_assets.prepare(args.demo.resolve(), args.build)
        return

    field = assets / "circuit-stack"
    field.mkdir(parents=True, exist_ok=True)
    original = args.examples / "mxvk/circuit-stack"
    for image in [*original.glob("block_*.png"), original / "psychedelic_background.png",
                  original / "field.frag.spv", original / "MXVK-LICENSE.txt"]:
        shutil.copyfile(image, field / image.name)
    shader = field / "field.frag.spv"
    gles = shader.with_suffix(".spv.gles")
    run("spirv-cross", shader, "--es", "--version", "300",
        "--flatten-ubo", "--rename-interface-variable", "in", "0", "out_uv", "--output", gles)
    # The Vulkan View block skips bytes 8..31. Flatten it to preserve the
    # offsets, then bind the three vec4s to mxvk_gl's existing sprite UBO.
    code = gles.read_text(encoding="utf-8")
    uniform = "uniform highp vec4 View[3];"
    if uniform not in code:
        raise ValueError("Unexpected Circuit Stack shader layout")
    gles.write_text(code.replace(uniform, "layout(std140) uniform Camera { highp vec4 View[3]; };"),
                    encoding="utf-8")


def wasm(args):
    build = args.build.resolve()
    flags = ["-O2", "-fexceptions"]
    common = []
    for source in [HERE / "web.c", MODULES / "lsc/runtime.cpp"]:
        obj = build / (source.stem + ".o")
        cpp = source.suffix == ".cpp"
        compiler = ["em++", "-std=c++20"] if cpp else ["emcc"]
        run(*compiler, *flags, "-c", source, "-o", obj)
        common.append(obj)
    for name, (module, title) in args.games.items():
        dest = build / "site" / ("lsc-" + name)
        dest.mkdir(parents=True, exist_ok=True)
        obj = build / (name + ".o")
        run("emcc", *flags, "-c", build / (name + ".gen.c"), "-o", obj)
        if module == "mxvk":
            run("emcc", *flags, "-I", MODULES / "std/include", "-c", MODULES / "std/std.c",
                "-o", build / "std.o")
            libs = [GL / "mxvk_gl.cpp", GL / "web_audio.cpp", build / "std.o",
                    "-I", MODULES / "mxvk", "-sUSE_SDL=2", "-sUSE_SDL_IMAGE=2",
                    "-sSDL2_IMAGE_FORMATS=png", "-sUSE_SDL_TTF=2",
                    "-sMIN_WEBGL_VERSION=2", "-sMAX_WEBGL_VERSION=2",
                    "--preload-file", str(build / "assets") + "@/"]
            shutil.copy(build / "assets/Hack-LICENSE.txt", dest)
            if args.mutatris3d:
                shutil.copy(build / "assets/MXVK-LICENSE.txt", dest)
            elif args.pool:
                shutil.copy(build / "MXVK-LICENSE.txt", dest)
                libs.extend(["--pre-js", HERE / "pool_input.js", "--js-library", HERE / "pool_bindings.js"])
                for func in ("key", "mouse_button", "mouse_button_down", "mouse_x", "mouse_y", "mouse_wheel_y"):
                    libs.append("-Wl,--wrap=mxvk_" + func)
            else:
                shutil.copy(build / "assets/circuit-stack/MXVK-LICENSE.txt", dest)
        else:
            libs = [args.parser / "examples/graphics/graphics.cpp", "-I", args.sdk / "include",
                    args.sdk / "lib/libSDL3.a", "--use-port=emdawnwebgpu", "-Wl,--wrap=gfx_delay"]
        run("em++", "-std=c++20", *flags, obj, *common, *libs, "-sASYNCIFY",
            "-sASYNCIFY_STACK_SIZE=131072", "-sSTACK_SIZE=2097152", "-sALLOW_MEMORY_GROWTH",
            "-sEXIT_RUNTIME", "--pre-js", HERE / "scores.js", "-o", dest / (name + ".js"))
        digest = hashlib.sha256()
        for ext in (".js", ".wasm", ".data"):
            file = dest / (name + ext)
            if file.exists():
                digest.update(file.read_bytes())
        loader = f'<script async src="{name}.js?v={digest.hexdigest()[:16]}"></script>'
        page = (GL / "shell.html").read_text(encoding="utf-8").replace("@target@", "lsc-" + name)
        page = page.replace("<title>lsc-" + name, "<title>" + title + " (ls-C)")
        (dest / "index.html").write_text(page.replace("{{{ SCRIPT }}}", loader), encoding="utf-8")
        if args.pool or args.mutatris3d:
            import pool_assets
            output = "3D-Pool.html" if args.pool else "Mutatris3D.html"
            pool_assets.standalone(dest, page, build / output, name)
        source = dest / "source"
        source.mkdir(exist_ok=True)
        for ext in (".c", ".mxvm"):
            shutil.copy(build / (name + ext), source)
        code = html.escape((source / (name + ".c")).read_text(encoding="utf-8"))
        gallery_link = '' if args.pool or args.mutatris3d else '<a href="../../">All games</a>'
        (source / "index.html").write_text(f"""<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width">
<title>{title} · ls-C source</title>
<style>body{{margin:2rem;background:#0b111b;color:#deebfc;font:16px system-ui}}
a{{color:#84dcff;margin-right:1rem}}pre{{line-height:1.5;overflow:auto}}</style>
{gallery_link}<a href="../">Play</a><h1>{title} · ls-C</h1>
<a href="{name}.c" download>Download {name}.c</a>
<a href="{name}.mxvm" download>Download MXVM IR</a><pre>{code}</pre></html>""", encoding="utf-8")


def gallery(args):
    """Stage a copy of the existing gallery with just the ls-C section updated."""
    site = args.build / "site"
    cards = (HERE / "cards.html").read_text(encoding="utf-8").strip()
    for name in GAMES:
        path = "lsc-" + name + "/preview.png"
        shutil.copyfile(args.build / (name + "-play.png"), site / path)
        digest = hashlib.sha256((site / path).read_bytes()).hexdigest()[:16]
        cards = cards.replace(path, path + "?v=" + digest)
    index = args.index.read_bytes()
    newline = b"\r\n" if b"\r\n" in index else b"\n"
    section = cards.encode().replace(b"\n", newline)
    start = b"<!-- ls-C games -->"
    end = b"<!-- end ls-C games -->"
    grid = b'<main class="grid">'
    if index.count(grid) != 1 or index.count(start) != index.count(end) or index.count(start) > 1:
        raise ValueError("Unexpected gallery layout")
    if start in index:
        first = index.index(start)
        last = index.index(end, first) + len(end)
        index = index[:first] + section + index[last:]
    else:
        index = index.replace(grid, grid + newline + b"        " + section)
    (site / "index.html").write_bytes(index)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path)
    games = parser.add_mutually_exclusive_group()
    games.add_argument("--pool", action="store_true", help="Build the standalone 3D Pool port")
    games.add_argument("--mutatris3d", action="store_true", help="Build standalone Mutatris 3D")
    steps = parser.add_subparsers(dest="step", required=True)
    host = steps.add_parser("translate")
    host.add_argument("--host", type=Path, required=True)
    host.add_argument("--examples", type=Path)
    host.add_argument("--demo", type=Path, default=Path("../MXVK/examples/pool_demo"))
    web = steps.add_parser("wasm")
    web.add_argument("--parser", type=Path)
    web.add_argument("--sdk", type=Path)
    checks = steps.add_parser("check-pool")
    checks.add_argument("--host", type=Path, required=True)
    checks = steps.add_parser("check-mutatris3d")
    checks.add_argument("--host", type=Path, required=True)
    page = steps.add_parser("gallery")
    page.add_argument("--index", type=Path, required=True)
    args = parser.parse_args()
    if args.step.startswith("check-"):
        args.pool = args.step == "check-pool"
        args.mutatris3d = not args.pool
    standalone = args.pool or args.mutatris3d
    if standalone and args.step == "gallery":
        parser.error("Standalone games do not use the gallery")
    if not standalone and args.step == "translate" and not args.examples:
        host.error("--examples is required")
    if not standalone and args.step == "wasm" and not (args.parser and args.sdk):
        web.error("--parser and --sdk are required")
    args.games = {"pool": ("mxvk", "3D Pool")} if args.pool else GAMES
    if args.mutatris3d:
        args.games = {"mutatris3d": ("mxvk", "Mutatris 3D")}
        args.build = args.build or Path("build/lsc-mutatris3d")
    args.build = args.build or Path("build/lsc-pool" if args.pool else "build/lsc-web")
    args.build.mkdir(parents=True, exist_ok=True)
    if args.step.startswith("check-"):
        check_game(args)
    else:
        {"translate": translate, "wasm": wasm, "gallery": gallery}[args.step](args)
