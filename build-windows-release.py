#!/usr/bin/env python3
"""Build and package the MSVC Windows release without using a previous binary ZIP."""

import argparse
import configparser
import ctypes
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import time
from zipfile import ZIP_DEFLATED, ZIP_STORED, ZipFile


REPO = Path(__file__).resolve().parent
VIDEO_DLL = re.compile(r"(avcodec|avdevice|avfilter|avformat|avutil|swresample|swscale|libx264)-\d+\.dll")
VIDEO_COMPONENTS = {"avcodec", "avformat", "avutil", "swresample", "swscale", "libx264"}
WINLIBS_DLLS = {"libgcc_s_seh-1.dll", "libstdc++-6.dll", "libwinpthread-1.dll"}
RETIRED_NOTICES = {
    "gcc-gpl-3.txt", "gcc-runtime-library-exception.txt",
    "mingw-w64-libwinpthread.txt", "mingw-w64-runtime.txt",
}
REQUIRED_NOTICES = {
    "ffmpeg.txt", "ffnvcodec.txt", "x264.txt", "pcre2.txt", "freetype.txt",
    "sdl3.txt", "sdl3-ttf.txt", "sdl3-mixer.txt", "sdl3-mixer-stb-vorbis.txt",
    "mxlex.txt", "mxparser.txt", "mxvk.txt", "mxwrite.txt", "mxvm.txt",
    "brotli.txt", "bzip2.txt", "libffi.txt", "libpng.txt", "zlib.txt", "glm.txt", "sljit.txt",
    "microsoft-visual-studio-redist.txt", "microsoft-vc14-runtime-terms.docx",
}


def sha256(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def run(*args, **kwargs):
    return subprocess.run(args, check=True, **kwargs)


def configure_install(source, build, destination, settings, jobs, env):
    print(f"Building {source.name}", flush=True)
    # CMake writes several cache values directly into generated install scripts.
    # Forward slashes keep Windows paths valid there (a path such as C:\\acmx is
    # otherwise parsed as a CMake escape sequence when it appears in a string).
    def cmake_value(value):
        return value.as_posix() if isinstance(value, Path) else str(value)

    run("cmake", "-S", source, "-B", build, "-G", "Ninja",
        "-DCMAKE_BUILD_TYPE=Release", "-DCMAKE_C_COMPILER=cl", "-DCMAKE_CXX_COMPILER=cl",
        *[f"-D{key}={cmake_value(value)}" for key, value in settings.items()], env=env)
    run("cmake", "--build", build, "--parallel", str(jobs), env=env)
    run("cmake", "--install", build, "--prefix", destination, env=env)


def stage_builds(options, projects, sdk, package):
    env = os.environ.copy()
    env["VULKAN_SDK"] = str(options.vulkan_sdk)
    env["PATH"] = os.pathsep.join(map(str, (
        options.vulkan_sdk / "Bin", options.vcpkg / "installed/x64-windows/tools/pkgconf",
        env["PATH"],
    )))
    common = {
        "CMAKE_TOOLCHAIN_FILE": options.vcpkg / "scripts/buildsystems/vcpkg.cmake",
        "VCPKG_TARGET_TRIPLET": "x64-windows",
    }
    mutatris_assets = options.work_dir / "mutatris-assets"
    asteroids_assets = options.work_dir / "asteroids-assets"
    builds = (
        (projects["MXLex"], "mxlex", sdk, {"BUILD_TESTING": "OFF"}),
        (projects["MXParser"], "mxparser", sdk, {
            "MXLex_DIR": sdk / "lib/cmake/MXLex", "MXVK_SOURCE_DIR": projects["MXVK"],
            "CMAKE_PROJECT_INCLUDE": REPO / "system/windows/ls-c-icon.cmake",
            "BUILD_TESTING": "OFF", "WITH_NATIVE_MODULES": "ON", "WITH_SDL3_DEMO": "ON",
            "WITH_MXVK_DEMO": "ON", "WITH_CUDA": "OFF", "CV": "OFF", "WITH_EIGEN": "OFF",
            "CMAKE_DISABLE_FIND_PACKAGE_CUDAToolkit": "TRUE", "WITH_MXWRITE": "ON", "WITH_MIXER": "ON",
        }),
        (REPO / "compiler/MXVM", "mxvm", package, {
            "WITH_SDL": "ON", "WITH_LSC": "ON", "CMAKE_PREFIX_PATH": sdk,
            "WITH_MXVK": "ON", "WITH_MUTATRIS": "ON", "MXVM_MUTATRIS_ASSET_DIR": mutatris_assets,
            "WITH_ASTEROIDS": "OFF" if options.native else "ON",
            "MXVM_ASTEROIDS_ASSET_DIR": asteroids_assets,
        }),
        (REPO / "system", "desktop", package, {
            "MASTERX_MXPARSER_ROOT": sdk, "MXParser_DIR": sdk / "lib/cmake/mxparser",
            "MASTERX_LSC_EXAMPLES_DIR": projects["MXParser"] / "examples",
            "MASTERX_NATIVE_GAMES": "ON" if options.native else "OFF",
            "MASTERX_MUTATRIS_RESOURCE_DIR": mutatris_assets, "MASTERX_ASTEROIDS_ASSET_DIR": asteroids_assets,
            "MASTERX_MXX_EXECUTABLE": package / "bin/mxx.exe",
            "MASTERX_MXVMC_EXECUTABLE": package / "bin/mxvmc.exe",
            "MASTERX_LSC2MXVM_EXECUTABLE": package / "bin/lsc2mxvm.exe",
            "MASTERX_BUILD_POOL": "ON", "MASTERX_POOL_DEMO_DIR": projects["MXVK"] / "examples/pool_demo",
            "MASTERX_BUILD_MUTATRIS3D": "ON",
            "MASTERX_USE_SDL2": "OFF", "WITH_MXCMD": "ON",
        }),
    )
    run("cmake", "-S", REPO / "compiler/MXVM/src/frontend/pas/Asteroids",
        "-B", asteroids_assets, "-G", "Ninja", f"-DMXVK_SOURCE_DIR={projects['MXVK'].as_posix()}", env=env)
    run("cmake", "--build", asteroids_assets, "--parallel", str(options.jobs), env=env)
    run("cmake", "-S", REPO / "compiler/MXVM/examples/mxvk/mutatris",
        "-B", mutatris_assets, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
        f"-DCMAKE_C_COMPILER=cl", f"-DCMAKE_CXX_COMPILER=cl",
        *[f"-D{key}={value.as_posix() if isinstance(value, Path) else value}"
          for key, value in (common | {"MXVK_SOURCE_DIR": projects["MXVK"]}).items()],
        env=env)
    run("cmake", "--build", mutatris_assets, "--parallel", str(options.jobs), env=env)
    # MXVM's install rules copy these generated files into examples/mxvk/mutatris.
    for source, name, destination, settings in builds:
        configure_install(source, options.work_dir / name, destination, common | settings, options.jobs, env)
        if name == "mxparser":
            # The SDK installs the modules themselves, while vcpkg deploys their DLLs to the build tree.
            dependency_bin = options.vcpkg / "installed/x64-windows/bin"
            for module in ("cstd.dll", "ls-graphics.dll", "ls-mxvk.dll"):
                run(options.vcpkg / "vcpkg.exe", "z-applocal",
                    f"--target-binary={sdk / 'bin' / module}", f"--installed-bin-dir={dependency_bin}", env=env)


def add_notices(package, options, projects):
    notices = package / "licenses"
    notices.mkdir(exist_ok=True)
    provided = {path.name.lower(): path for path in options.licenses.iterdir() if path.is_file()}
    missing = REQUIRED_NOTICES - provided.keys()
    if missing:
        raise ValueError("License input is missing " + ", ".join(sorted(missing)))
    for name, path in provided.items():
        if (name not in RETIRED_NOTICES and name not in {"readme.md", "sdl2.txt", "sdl2-ttf.txt"}
                and not (notices / path.name).exists()):
            shutil.copyfile(path, notices / path.name)
    for dependency in ("brotli", "bzip2", "freetype", "glm", "libffi", "libpng", "sdl2", "sdl2-ttf",
                       "sdl3", "sdl3-mixer", "sdl3-ttf", "zlib"):
        shutil.copyfile(options.vcpkg / "installed/x64-windows/share" / dependency / "copyright",
                        notices / f"{dependency}.txt")
    shutil.copyfile(REPO / "LICENSE", package / "LICENSE")
    shutil.copyfile(projects["MXVK"] / "MXNetwork/LICENSE", notices / "MXNetwork.txt")
    shutil.copyfile(options.vulkan_sdk / "Licenses/LICENSE.txt", notices / "Vulkan-SDK-notice.txt")


def verify_video_sources(source_zip, installed_modules):
    with ZipFile(source_zip) as archive:
        bad_member = archive.testzip()
        if bad_member:
            raise ValueError(f"Damaged FFmpeg source bundle entry {bad_member}")
        provenance = json.loads(archive.read("provenance.json"))
        fingerprints = provenance["dll_sha256"]
        video_dlls = {path.name: match[1] for path in installed_modules.iterdir()
                      if path.is_file() and (match := VIDEO_DLL.fullmatch(path.name))}
        if set(fingerprints) != video_dlls.keys() or not VIDEO_COMPONENTS <= set(video_dlls.values()):
            raise ValueError("The FFmpeg source bundle does not cover the packaged DLL set")
        for name, expected in fingerprints.items():
            binary = installed_modules / name
            if not binary.is_file() or sha256(binary) != expected.lower():
                raise ValueError(f"{name} does not match the verified FFmpeg source bundle")
        for record in provenance["source"].values():
            if isinstance(record, dict):
                with archive.open(f"upstream/{record['file']}") as stream:
                    if hashlib.file_digest(stream, "sha512").hexdigest() != record["sha512"].lower():
                        raise ValueError(f"FFmpeg bundle has a source checksum mismatch for {record['file']}")
        for port, recipe in provenance["vcpkg_recipes"].items():
            for name, expected in recipe["verified_inputs_sha256"].items():
                data = archive.read(f"vcpkg/ports/{port}/{name}")
                if hashlib.sha256(data).hexdigest() != expected.lower():
                    raise ValueError(f"FFmpeg bundle has a recipe checksum mismatch for {port}/{name}")


def release_file(path):
    name = path.name.lower()
    return not (name in {"thumbs.db", "desktop.ini", "credentials", "credentials.json", "secrets.json"}
                or name.endswith(("~", ".swp", ".swo", ".bak", ".log", ".log.txt", ".pem", ".key", ".pfx"))
                or any(part.lower() in {".git", ".agents", ".codex", ".aws", ".ssh", "__pycache__"}
                       or part.lower().startswith(".env") for part in path.parts))


def zip_sources(archive, projects):
    snapshots = {}
    for name, checkout in projects.items():
        git = ["git", "-C", str(checkout)]
        tracked = set(run(*git, "ls-files", "--cached", "-z", capture_output=True).stdout.split(b"\0"))
        source_roots = {item.split(b"/", 1)[0] for item in tracked if b"/" in item}
        available = run(*git, "ls-files", "--cached", "--others", "--exclude-standard", "-z",
                        capture_output=True).stdout.split(b"\0")
        files = set()
        untracked = []
        for item in sorted(set(available) - {b""}):
            relative = Path(item.decode("utf-8"))
            if name == "MXVK" and relative.parts[0] in {"examples", "models", "python-examples"}:
                continue
            if item not in tracked and item != b"build-windows-release.py":
                if b"/" not in item or item.split(b"/", 1)[0] not in source_roots:
                    continue
                if any(part.lower().startswith(("build", "cmakefiles")) for part in relative.parts[:-1]):
                    continue
                if relative.suffix.lower() in {".exe", ".dll", ".lib", ".a", ".zip", ".7z", ".pdb", ".obj"}:
                    continue
            path = checkout / relative
            if path.is_file() and release_file(relative):
                if path.is_symlink() or not path.resolve().is_relative_to(checkout):
                    raise ValueError(f"Source snapshot would follow a link outside its layout: {path}")
                archive.write(path, f"MasterX/source/{name}/{relative.as_posix()}")
                files.add(relative.as_posix())
                if item not in tracked:
                    untracked.append(relative.as_posix())
        modified = run(*git, "diff", "--name-only", "-z", "HEAD",
                       capture_output=True).stdout.decode("utf-8").split("\0")
        snapshots[name] = {
            "base_commit": run(*git, "rev-parse", "HEAD", capture_output=True, text=True).stdout.strip(),
            "files": len(files),
            "modified_files_in_snapshot": sorted(files.intersection(modified)),
            "new_files_in_snapshot": untracked,
        }
    archive.writestr("MasterX/source/project-snapshots.json", json.dumps(snapshots, indent=2) + "\n")


def check_desktop_games(package, installed, native):
    # Check every MXVM launcher against the extracted package, including
    # the working directory used to resolve game assets.
    def launchers(path):
        # MasterX merges repeated sections such as [Pong].
        config = configparser.ConfigParser(strict=False, interpolation=None)
        config.read_string(path.read_text(encoding="utf-8"))
        return config

    source = launchers(REPO / "system/assets/mx.cfg")
    config = launchers(package / "assets/mx.cfg")
    for section in source.sections():
        entry = source[section].get("program", "")
        if not entry.endswith(".mx"):
            continue
        bytecode = Path(entry)
        program = Path("bin") / (bytecode.stem + ".exe") if native else bytecode
        if program not in installed or config.get(section, "program", fallback="") != program.as_posix():
            raise ValueError(f"Missing game or incorrect launcher for [{section}]: {program}")
        if config.get(section, "path", fallback="") != bytecode.parent.as_posix():
            raise ValueError(f"Incorrect working directory for [{section}]: expected {bytecode.parent}")
        # Index -1 queries the number of icon groups without allocating HICONs.
        if native and ctypes.windll.shell32.ExtractIconExW(str(package / program), -1, None, None, 0) != 1:
            raise ValueError(f"Expected one embedded desktop icon in {program}")
        if not (package / bytecode.parent).is_dir():
            raise ValueError(f"Missing game directory: {bytecode.parent}")


def smoke_test(package, scratch, installed, native):
    helper = Path("bin/init-mx.ps1")
    source_helper = REPO / "compiler/MXVM/scripts/init-mx.ps1"
    if helper not in installed or (package / helper).read_bytes() != source_helper.read_bytes():
        raise ValueError(f"Missing or outdated PowerShell helper in the release ZIP: {helper}")

    for name in ("io", "sdl", "std", "string", "cstd", "lsc", "mxvk"):
        relative = Path(f"lib/modules/{name}/mxvm_{name}.dll")
        if relative not in installed:
            raise ValueError(f"Expected MSVC MXVM module is missing: {relative}")

    check_desktop_games(package, installed, native)
    pool = Path("examples/lsc/Pool")
    for relative in (pool / "data/pooltable_felt.obj", pool / "data/table.png",
                     pool / "data/ball.frag.spv", pool / "data/default.ttf", Path("assets/images/pool.png"),
                     pool / "MXVK-LICENSE.txt", pool / "Hack-LICENSE.txt"):
        if relative not in installed:
            raise ValueError(f"Expected 3D Pool desktop file is missing: {relative}")

    mutatris3d = Path("examples/lsc/Mutatris3D")
    for file in ("data/strip.obj", "data/plane.obj", "data/arena.frag.spv", "data/blocks.frag.spv",
                 "data/line.wav", "data/default.ttf", "MXVK-LICENSE.txt", "Hack-LICENSE.txt"):
        if mutatris3d / file not in installed:
            raise ValueError(f"Missing Mutatris 3D desktop file: {file}")

    asteroids3d = Path("examples/pascal/Asteroids3D")
    for relative in (asteroids3d / "data/starship.obj",
                     asteroids3d / "data/intro.frag.spv", Path("assets/images/asteroids3d.png")):
        if relative not in installed:
            raise ValueError(f"Expected Asteroids 3D desktop file is missing: {relative}")

    defender = Path("examples/pascal/Defender")
    for relative in (defender / "data/starship.obj",
                     defender / "data/stars.obj", defender / "data/intro.png",
                     defender / "data/rain.frag.spv", Path("assets/images/defender.png")):
        if relative not in installed:
            raise ValueError(f"Expected Defender desktop file is missing: {relative}")

    breakout3d = Path("examples/pascal/Breakout3D")
    for relative in (breakout3d / "data/brick.obj",
                     breakout3d / "data/intro.png", breakout3d / "data/model.vert.spv",
                     Path("assets/images/breakout3d.png")):
        if relative not in installed:
            raise ValueError(f"Expected Breakout 3D desktop file is missing: {relative}")

    tetris3d = Path("examples/pascal/Tetris3D")
    for relative in (tetris3d / "data/cube.obj",
                     tetris3d / "data/start_screen.png", tetris3d / "data/model.vert.spv",
                     Path("assets/images/tetris3d.png")):
        if relative not in installed:
            raise ValueError(f"Expected Tetris 3D desktop file is missing: {relative}")

    pong = Path("examples/pascal/Pong")
    for relative in (pong / "data/better_sphere.obj",
                     pong / "data/model.vert.spv", pong / "data/ping.wav",
                     Path("assets/images/pong.png")):
        if relative not in installed:
            raise ValueError(f"Expected Pong desktop file is missing: {relative}")

    lostmasterpiece2 = Path("examples/pascal/LostMasterPiece2")
    for relative in (lostmasterpiece2 / "data/cube.obj",
                     lostmasterpiece2 / "data/model.vert.spv",
                     *(lostmasterpiece2 / f"data/effect{i}.frag.spv" for i in range(25)),
                     Path("assets/images/lostmasterpiece2.png")):
        if relative not in installed:
            raise ValueError(f"Expected LostMasterPiece2 desktop file is missing: {relative}")

    windows = Path(os.environ["SystemRoot"])
    env = os.environ | {"PATH": os.pathsep.join(map(str, (windows / "System32", windows))),
                        "SDL_VIDEODRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}
    source = scratch / "release-smoke.pas"
    bytecode = scratch / "release-smoke.mxvm"
    source.write_text("program smoke;\nbegin\n writeln('MasterX release smoke');\nend.\n", encoding="ascii")
    run(package / "MasterX.exe", "-h", cwd=scratch, env=env, timeout=20)
    command = 'extern "sdl-mod" "sdl_quit" "sdl_quit"\nsdl_quit\necho "MXCMD ready"'
    result = run(package / "bin/mxcmd-cli.exe", "-c", command, cwd=scratch, env=env,
                 capture_output=True, text=True, timeout=20)
    if "MXCMD ready" not in result.stdout:
        raise ValueError("The packaged MXCMD shell or SDL3 module failed to load")
    result = run(package / "bin/mxcmd-cli.exe", package / "scripts/def.mxcmd",
                 cwd=scratch, env=env, capture_output=True, text=True, timeout=20)
    if "hello world" not in result.stdout:
        raise ValueError("The installed MXCMD example did not run")
    run(package / "bin/mxx.exe", "-i", source, "-o", bytecode, cwd=scratch, env=env, timeout=20)
    result = run(package / "bin/mxvmc.exe", "-a", "interpret", bytecode,
                 cwd=scratch, env=env, timeout=20, text=True, capture_output=True)
    if "MasterX release smoke" not in result.stdout:
        raise ValueError("The extracted MXVM interpreter did not produce the expected output")
    run(package / "bin/mxvm-html.exe", "-i", bytecode, "-o", scratch / "smoke.html",
        cwd=scratch, env=env, timeout=20)
    modules = scratch / "release-modules.mxvm"
    modules.write_text(MODULE_SMOKE, encoding="ascii")
    result = run(package / "bin/mxvmc.exe", "-a", "interpret", modules,
                 cwd=scratch, env=env, timeout=20, text=True, capture_output=True)
    if "MasterX modules loaded" not in result.stdout:
        raise ValueError("The packaged MXVM modules did not load or SDL text initialization failed")


MODULE_SMOKE = """program modules_smoke {
    section module { io, sdl, std, string }
    section data {
        int status = 0
        string success = "MasterX modules loaded"
    }
    section code {
        invoke init
        return status
        cmp status, 0
        jne fail
        invoke init_text
        return status
        cmp status, 1
        jne fail
        invoke quit_text
        print success
    fail:
        invoke quit
        done
    }
}
"""


def publish_file(source, destination):
    for delay in (0.25, 0.5, 1, 2, None):
        try:
            source.replace(destination)
            return
        except OSError as error:
            if delay is None or getattr(error, "winerror", None) not in (5, 32, 33):
                raise
            time.sleep(delay)


def verify_fonts(files):
    # Many examples call their font "font.ttf". Check the actual bytes.
    fonts = REPO / "system/assets/fonts"
    approved = {
        sha256(font): notices for font, notices in (
            (fonts / "Nunito-Regular.ttf", ("Nunito-OFL.txt",)),
            (fonts / "Nunito-ExtraBold.ttf", ("Nunito-OFL.txt",)),
            (fonts / "dejavusans.ttf", ("DejaVu-Sans.txt",)),
            (fonts / "jetbrainsmono.ttf", ("JetBrainsMono-NerdFont-OFL.txt", "Nerd-Fonts-LICENSE.txt")),
            (fonts / "keifont.ttf", ("KeiFont-Apache-2.0.txt", "KeiFont-Mplus-License-English.txt",
                                    "KeiFont-Original-Readme.txt")),
            (REPO / "cmd/modules/sdl/res/font.ttf", ("Hack.txt",)),
        )
    }
    for relative, source in files.items():
        if relative.suffix.lower() not in {".ttf", ".otf", ".ttc", ".woff", ".woff2"}:
            continue
        notices = approved.get(sha256(source))
        if not notices:
            raise ValueError(f"Unrecognized font in release: {relative}")
        for notice in notices:
            if Path("licenses", notice) not in files:
                raise ValueError(f"Missing {notice} for {relative}")


def package_release(options, projects, package, scratch):
    verify_video_sources(options.ffmpeg_source, package / "modules")
    add_notices(package, options, projects)
    files = {path.relative_to(package): path for path in package.rglob("*")
             if path.is_file() and release_file(path.relative_to(package))}
    verify_fonts(files)
    forbidden = WINLIBS_DLLS | {"arial.ttf", "consolas.ttf"}
    if any(path.name.lower() in forbidden or path.suffix.lower() == ".a" for path in files):
        raise ValueError("The release install contains a retired font or MinGW output")
    mxvk = (package / "modules/ls-mxvk.dll").read_bytes()
    if any(marker in mxvk for marker in (b"nvcudart_hybrid64.dll", b"cudart64_")):
        raise ValueError("The release graphics module still contains CUDA Toolkit runtime references")

    options.output.parent.mkdir(parents=True, exist_ok=True)
    # Write beside the destination so an existing release survives a failed build or verification.
    temp = Path(tempfile.mkdtemp(prefix="masterx-archive-", dir=options.output.parent))
    keep_archive = False
    try:
        pending = temp / options.output.name
        checksums = {relative.as_posix(): sha256(path) for relative, path in files.items()}
        with ZipFile(pending, "w", ZIP_DEFLATED, compresslevel=5) as archive:
            for relative, path in sorted(files.items()):
                archive.write(path, "MasterX/" + relative.as_posix())
            archive.writestr("MasterX/README-Windows.md", RELEASE_README)
            archive.writestr("MasterX/SHA256SUMS.txt", "".join(
                f"{digest}  {name}\n" for name, digest in sorted(checksums.items())
            ))
            zip_sources(archive, projects)
            archive.write(options.ffmpeg_source, "MasterX/source/MasterX-FFmpeg-x264-source.zip", ZIP_STORED)
            share = options.vcpkg / "installed/x64-windows/share"
            for dependency in ("sdl2", "sdl2-ttf", "sdl3", "sdl3-ttf", "sdl3-mixer", "zlib", "libpng",
                               "brotli", "bzip2", "freetype", "libffi", "glm", "pcre2", "ffmpeg", "x264"):
                for name in ("vcpkg_abi_info.txt", "vcpkg.spdx.json"):
                    record = share / dependency / name
                    if record.is_file():
                        archive.write(record, f"MasterX/source/build-metadata/{dependency}/{name}")
            archive.writestr("MasterX/source/README.md", SOURCE_README)
        with ZipFile(pending) as archive:
            names = archive.namelist()
            if len({name.casefold() for name in names}) != len(names):
                raise ValueError("The ZIP contains paths that collide on Windows")
            if bad_member := archive.testzip():
                raise ValueError(f"Damaged ZIP entry {bad_member}")
            extracted = scratch / "smoke"
            for name, expected in checksums.items():
                member = "MasterX/" + name
                extracted_file = Path(archive.extract(member, extracted))
                if sha256(extracted_file) != expected:
                    raise ValueError(f"ZIP payload checksum mismatch for {name}")
            smoke_test(extracted / "MasterX", scratch, files, options.native)
        checksum = sha256(pending)
        checksum_file = pending.with_suffix(pending.suffix + ".sha256")
        checksum_file.write_text(f"{checksum}  {options.output.name}\n", encoding="ascii")
        checksum_output = options.output.with_suffix(options.output.suffix + ".sha256")
        source, destination = pending, options.output
        try:
            publish_file(source, destination)
            source, destination = checksum_file, checksum_output
            publish_file(source, destination)
        except OSError as error:
            keep_archive = True
            raise OSError(
                f"The release ZIP passed verification, but publishing failed: {error}\n"
                "If the destination is open in another program, close it and check that "
                "you have permission to replace it.\n"
                f"Move the remaining verified release file(s) from '{temp}' to "
                f"'{options.output.parent}' to finish without rebuilding."
            ) from error
    finally:
        if not keep_archive:
            shutil.rmtree(temp)
    print(f"Verified release ZIP {options.output}\nSHA-256 {checksum}")


RELEASE_README = """# MasterX for Windows x64

Extract the entire MasterX folder and run MasterX.exe. The MXVM tools,
MXCMD shell (mxcmd-cli.exe) and its SDL3 module are in bin.
The scripts folder contains MXCMD examples, including SDL apps under scripts/sdl.
The examples folder contains ls-C programs and their assets.

For an optional MSYS2 UCRT64 session, run `./bin/init-mx.ps1` in PowerShell
from the extracted MasterX folder. Use -UcrtBin to select another UCRT64 bin
directory. Install MSYS2 separately. GNU native builds that use MXVM modules
also need matching MinGW static archives, which this MSVC ZIP excludes.

The licenses folder contains the third-party software and font notices.
Portions of this software are copyright The FreeType Project
(www.freetype.org). All rights reserved. FreeType is used under its FreeType License.

The source folder contains the project snapshots and the verified FFmpeg and
x264 source bundle. This release has Vulkan graphics, SDL audio, and GPL-enabled
FFmpeg. Direct CUDA device-frame ingestion and CUDA/OpenCV capture are disabled.
"""

SOURCE_README = """# Windows release source

The source snapshots include the working trees for MasterX (including MXVM),
MXLex, MXParser, and the MXVK module dependencies. MXVK's standalone and Python
examples and unrelated model collection are outside this module build.

See MasterX_System/README.md for Windows build requirements and the release
command. The script builds all four projects with MSVC, the vcpkg x64-windows
triplet, and the Vulkan SDK. See the FFmpeg ZIP's provenance.json for the video
library versions, build options, patches, and DLL checksums.
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--projects-root", type=Path, default=REPO.parent,
                        help="directory containing the MXLex, MXParser, and MXVK checkouts")
    parser.add_argument("--vcpkg", type=Path, default=Path("C:/vcpkg"),
                        help="vcpkg checkout with the x64-windows dependencies installed")
    parser.add_argument("--vulkan-sdk", type=Path,
                        default=Path(os.environ["VULKAN_SDK"]) if "VULKAN_SDK" in os.environ else None)
    parser.add_argument("--licenses", type=Path, default=REPO.parent / "masterx/licenses")
    parser.add_argument("--ffmpeg-source", type=Path, default=REPO / "build/release/MasterX-FFmpeg-x264-source.zip")
    parser.add_argument("--work-dir", type=Path, default=REPO / "build/windows-release-msvc")
    parser.add_argument("--output", type=Path, default=REPO / "build/release/MasterX-Windows-x64-MSVC.zip")
    parser.add_argument("--native", action="store_true", help="Compile MXVM desktop games to native executables")
    parser.add_argument("--jobs", type=int, default=min(os.cpu_count() or 1, 4))
    options = parser.parse_args()
    if sys.platform != "win32" or not shutil.which("cl") or os.getenv("VSCMD_ARG_TGT_ARCH") != "x64":
        parser.error("run from an x64 Visual Studio Developer PowerShell or Command Prompt")
    if options.vulkan_sdk is None:
        parser.error("set VULKAN_SDK or pass --vulkan-sdk")
    if options.jobs < 1 or options.output.suffix.lower() != ".zip":
        parser.error("--jobs must be positive and --output must end in .zip")
    for name, value in vars(options).items():
        if isinstance(value, Path):
            setattr(options, name, value.resolve())
    if options.output == options.ffmpeg_source:
        parser.error("--output must differ from --ffmpeg-source")
    projects = {"MasterX_System": REPO} | {
        name: (options.projects_root / name).resolve() for name in ("MXLex", "MXParser", "MXVK")
    }
    inputs = [options.licenses, options.ffmpeg_source, options.vulkan_sdk / "Bin/glslc.exe",
              options.vcpkg / "vcpkg.exe",
              options.vcpkg / "scripts/buildsystems/vcpkg.cmake"]
    inputs += [projects[name] / "CMakeLists.txt" for name in ("MXLex", "MXParser", "MXVK")]
    for path in inputs:
        if not path.exists():
            parser.error(f"required release input is missing: {path}")
    for checkout in projects.values():
        run("git", "-C", checkout, "rev-parse", "--verify", "HEAD", capture_output=True, text=True)
    options.work_dir.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="stage-", dir=options.work_dir) as temporary:
        scratch = Path(temporary)
        package = scratch / "package"
        stage_builds(options, projects, scratch / "sdk", package)
        package_release(options, projects, package, scratch)


if __name__ == "__main__":
    try:
        main()
    except subprocess.CalledProcessError as error:
        details = (error.stderr or error.stdout or "")
        if isinstance(details, bytes):
            details = details.decode(errors="replace")
        raise SystemExit(f"Windows release failed: {details.strip() or error}") from error
    except (OSError, ValueError, KeyError, subprocess.SubprocessError) as error:
        raise SystemExit(f"Windows release failed: {error}") from error
