"""Build SDL3 Pascal games and collect the matching mxvk_gl examples."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
from pathlib import Path
import shutil
import subprocess

MXVM = Path(__file__).resolve().parents[2]
MODULES = MXVM / "modules"
SHELL = MODULES / "mxvk_gl/shell.html"
SDL = {
    # Directory, Pascal program, source stems in dependency order, assets
    "breakout": ("Breakout", ["breakout"], ["font.ttf"]),
    "Columns": ("Columns", ["Columns"], ["font.ttf"]),
    "MasterPiece": ("MasterPiece", ["BlockTypes", "PieceUnit", "GridUnit", "GameUI", "MasterPiece"], ["img"]),
    "PuzzleDrop": ("PuzzleDrop", ["BlockTypes", "PieceUnit", "GridUnit", "PuzzleDrop"], ["img", "font.ttf"]),
    "spaceshooter": ("SpaceShooter", ["space"], ["data"]),
    "SuperMasterKong": ("SuperMasterKong", ["KongFiles", "KongVideo", "KongGame", "KongMenus", "SuperMasterKong"], ["assets"]),
    "Tetris": ("Tetris", ["Tetris"], ["blocks.bmp", "font.ttf"]),
}
GL = ["asteroids", "asteroids3d", "breakout3d", "darkside", "defender",
      "LostMasterPiece2", "mutatris", "pong", "tetris3d"]


def build_sdl(name, args, objects):
    program, units, assets = SDL[name]
    src = MXVM / "src/frontend/pas" / name
    work = args.build / name
    work.mkdir(parents=True, exist_ok=True)
    subprocess.run([args.host / "src/frontend/mxx", "-c",
                    *(src / (unit + ".pas") for unit in units)], cwd=work, check=True)
    subprocess.run([args.host / "src/vm/mxvmc", program + ".mxvm", "--action", "translate",
                    "--target", "generic", "--object-path", work, "--path", args.host,
                    "-o", program + ".c"], cwd=work, check=True)
    files = [unit + ".c" for unit in units[:-1]] + [program + ".c"]
    flags = []
    for asset in assets:
        flags.extend(["--preload-file", f"{src / asset}@/{asset}"])
    for symbol in ("CreateWindow", "DestroyWindow", "RenderClear", "SetRenderTarget"):
        flags.append("-Wl,--wrap=SDL_" + symbol)
    subprocess.run(["emcc", "-O2", *files, *objects, *flags, "-L" + str(args.sdk / "lib"),
                    "-lSDL3_ttf", "-lSDL3", "--use-port=emdawnwebgpu", "-sDEFAULT_TO_CXX",
                    "-sASYNCIFY", "-sALLOW_MEMORY_GROWTH=1", "-sEXIT_RUNTIME=1",
                    "-o", name + ".js"], cwd=work, check=True)
    package(work, name, name, args.output)
    source = args.output / name / "source"
    (source / "sdl").mkdir(parents=True, exist_ok=True)
    for file in ("sdl.c", "mx_sdl.h", "web_viewport.c"):
        shutil.copy2(MODULES / "sdl" / file, source / "sdl")
    shutil.copy2(MODULES / "web_gamepad.h", source)
    for unit in units:
        shutil.copy2(src / (unit + ".pas"), source)
    for notice in [src / "LICENSE", *src.glob("assets/*LICENSE*.txt")]:
        if notice.is_file():
            shutil.copy2(notice, args.output / name / notice.name)


def write_index(dest, stem):
    script = dest / (stem + ".js")
    digest = hashlib.sha256(script.read_bytes())
    digest.update((dest / (stem + ".wasm")).read_bytes())
    version = digest.hexdigest()[:16]
    page = SHELL.read_text(encoding="utf-8").replace("@target@", stem.lower())
    page = page.replace("{{{ SCRIPT }}}", f'<script async src="{script.name}?v={version}"></script>')
    (dest / "index.html").write_text(page, encoding="utf-8")


def package(work, name, stem, output):
    dest = output / name
    dest.mkdir(parents=True, exist_ok=True)
    for ext in (".js", ".wasm", ".data"):
        shutil.copy2(work / (stem + ext), dest)
    for notice in work.glob("*LICENSE*.txt"):
        shutil.copy2(notice, dest)
    write_index(dest, stem)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("build", "host", "sdk", "output"):
        parser.add_argument("--" + arg, type=Path, required=True)
    parser.add_argument("--gl", type=Path, help="Configured mxvk_gl build with all nine targets")
    args = parser.parse_args()
    for key, value in vars(args).items():
        if isinstance(value, Path):
            setattr(args, key, value.resolve())
    args.build.mkdir(parents=True, exist_ok=True)
    objects = []
    for source in ("std/std.c", "string/cstring.c", "io/io.c", "sdl/sdl.c", "sdl/web_viewport.c"):
        obj = args.build / (Path(source).stem + ".o")
        subprocess.run(["emcc", "-O2", "-I", args.sdk / "include", "-c", MODULES / source,
                        "-o", obj], check=True)
        objects.append(obj)
    with ThreadPoolExecutor(max_workers=3) as pool:
        list(pool.map(lambda name: build_sdl(name, args, objects), SDL))
    if args.gl:
        subprocess.run(["cmake", "--build", args.gl, "-j", "6", "--target",
                        *(name.lower() for name in GL)], check=True)
        for name in GL:
            stem = name.lower()
            package(args.gl / stem, name, stem, args.output)


if __name__ == "__main__":
    main()
