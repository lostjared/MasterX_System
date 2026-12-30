#!/usr/bin/env python3
"""Package the built desktop and its native modules into a signed macOS app."""
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile


def run(*args):
    return subprocess.check_output([str(a) for a in args], text=True).strip()


def copy_tree(src, dst):
    if src.is_dir():
        shutil.copytree(src, dst, dirs_exist_ok=True)


root, source_root, build, sdk = map(lambda s: Path(s).resolve(), sys.argv[1:5])
build.mkdir(parents=True, exist_ok=True)
with tempfile.TemporaryDirectory(prefix="bundle-", dir=build) as tmp:
    stage = Path(tmp) / "MasterX.app"
    contents = stage / "Contents"
    macos = contents / "MacOS"
    resources = contents / "Resources"
    frameworks = contents / "Frameworks"
    for directory in (macos, resources, frameworks):
        directory.mkdir(parents=True)
    icon = root / "macos/MasterX.icns"
    shutil.copy2(icon, resources / "MasterX.icns")
    system = root / "system"
    copy_tree(system / "assets", resources / "assets")
    copy_tree(system / "system_shaders", resources / "assets/system_shaders")
    # mx.cfg resolves application paths relative to the bundle resource root.
    copy_tree(source_root / "MXParser/examples", resources / "examples")
    copy_tree(system / "examples/masterx", resources / "examples/masterx")
    copy_tree(sdk / "bin/data", resources / "data")
    copy_tree(build / "mxparser/data", resources / "data")
    copy_tree(build / "mxparser/console-demo", resources / "console-demo")
    copy_tree(build / "mxparser/darkside", resources / "darkside")
    circuit_stack_assets = build / "mxparser/circuit-stack"
    if not (circuit_stack_assets / "field.frag.spv").is_file():
        raise RuntimeError(f"Missing Circuit Stack shader: {circuit_stack_assets / 'field.frag.spv'}")
    # The launcher runs from examples/mxvk, where circuit-stack.c opens this path.
    copy_tree(circuit_stack_assets, resources / "examples/mxvk/circuit-stack")
    copy_tree(circuit_stack_assets, resources / "circuit-stack")
    # Use the exact same game components and launcher config as the desktop
    # install. Stage outside the bundle so old builds cannot leak into it.
    config = build / "masterx/assets/mx.cfg"
    shutil.copy2(config, resources / "assets/mx.cfg")
    games = Path(tmp) / "games"
    game_root = games / "share/applications/MasterX"
    launchers = config.read_text(encoding="utf-8").splitlines()
    for line in launchers:
        if not line.startswith("program="):
            continue
        program = Path(line.removeprefix("program="))
        if program.suffix != ".mx" and program.parent != Path("bin"):
            continue
        subprocess.run(["cmake", "--install", build / "masterx", "--prefix", games,
                        "--component", program.stem], check=True)
        if not (game_root / program).is_file():
            raise RuntimeError(f"Missing desktop game: {program}")
    copy_tree(game_root / "examples", resources / "examples")
    modules = resources / "modules"
    modules.mkdir()
    originals = {}

    def add(src, dst):
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, dst)
        dst.chmod(dst.stat().st_mode | 0o200)
        originals[dst] = src.resolve()

    # Include native games in dependency relocation and code signing.
    for game in (game_root / "bin").glob("*"):
        if game.is_file():
            add(game, resources / "bin" / game.name)
    if (game_root / "bin").is_dir():
        copy_tree(sdk / "bin/data", resources / "bin/data")
    add(build / "masterx/MasterX", macos / "MasterX")
    add(sdk / "bin/ls-c", modules / "ls-c")
    copy_tree(sdk / "bin/data", modules / "data")
    # Preserve the layout used by MXVM for module libraries and declarations.
    vm_install = build / "mxvm-install"
    vm_bundle = resources / "mxvm"
    add(build / "masterx/bin/mxcmd-cli", vm_bundle / "bin/mxcmd-cli")
    # The shell loads the SDL module dynamically, so otool cannot discover it.
    add(build / "masterx/bin/libsdl-mod.dylib", frameworks / "libsdl-mod.dylib")
    for component in ("MXCMDScripts", "MasterXFonts"):
        subprocess.run(["cmake", "--install", build / "masterx", "--prefix", resources,
                        "--component", component], check=True)
    add(vm_install / "lib/libmxvm.dylib", vm_bundle / "lib/libmxvm.dylib")
    for tool in ("mxvmc", "mxx", "mxvm-html", "lsc2mxvm"):
        add(vm_install / "bin" / tool, vm_bundle / "bin" / tool)
    copy_tree(vm_install / "include/mxvm", vm_bundle / "include/mxvm")
    # Include module declarations even when the install keeps them under lib/modules.
    for declaration in (vm_install / "lib/modules").rglob("*.mxvm"):
        destination = vm_bundle / "include/mxvm/modules" / declaration.relative_to(vm_install / "lib/modules")
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(declaration, destination)
    for module_file in (vm_install / "lib/modules").rglob("*"):
        if not module_file.is_file():
            continue
        destination = vm_bundle / "lib/modules" / module_file.relative_to(vm_install / "lib/modules")
        if module_file.suffix == ".dylib":
            add(module_file, destination)
        else:
            destination.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(module_file, destination)
    for pattern in ("libcstd.dylib", "libls-graphics.dylib", "libls-mxvk.dylib"):
        candidates = list((sdk / "lib").rglob(pattern))
        if not candidates:
            raise RuntimeError(f"Missing installed module: {pattern}")
        add(candidates[0], modules / pattern)
        # The MXVM bridges search their own lib directory for SDK runtimes.
        add(candidates[0], vm_bundle / "lib" / pattern)
    for header in (sdk / "share/ls-c").glob("*.ls-h"):
        shutil.copy2(header, modules / header.name)

    # MoltenVK is loaded by the Vulkan loader through this ICD manifest.
    molten = Path(run("brew", "--prefix", "molten-vk")) / "lib/libMoltenVK.dylib"
    if not molten.exists():
        raise RuntimeError(f"Missing MoltenVK: {molten}")
    add(molten, frameworks / "libMoltenVK.dylib")
    (resources / "MoltenVK_icd.json").write_text(json.dumps({
        "file_format_version": "1.0.0",
        "ICD": {"library_path": "../Frameworks/libMoltenVK.dylib",
                "api_version": "1.4.0", "is_portability_driver": True}
    }, indent=2))

    # A native launcher supplies the bundled Vulkan driver manifest.
    launcher = Path(tmp) / "launcher.c"
    launcher.write_text(r'''
#include <mach-o/dyld.h>
#include <limits.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
int main(int argc, char **argv) {
    char path[PATH_MAX], dir[PATH_MAX], manifest[PATH_MAX], exe[PATH_MAX];
    uint32_t size = sizeof(path);
    if (_NSGetExecutablePath(path, &size) || !realpath(path, dir)) return 1;
    char *slash = strrchr(dir, '/');
    if (!slash) return 1;
    *slash = 0;
    if (snprintf(manifest, sizeof(manifest), "%s/../Resources/MoltenVK_icd.json", dir) >= sizeof(manifest) ||
        snprintf(exe, sizeof(exe), "%s/MasterX", dir) >= sizeof(exe)) return 1;
    setenv("VK_DRIVER_FILES", manifest, 1);
    setenv("VK_ICD_FILENAMES", manifest, 1);
    char vm_bin[PATH_MAX], modules[PATH_MAX];
    if (snprintf(vm_bin, sizeof(vm_bin), "%s/../Resources/mxvm/bin", dir) >= sizeof(vm_bin) ||
        snprintf(modules, sizeof(modules), "%s/../Resources/modules", dir) >= sizeof(modules)) return 1;
    const char *old_path = getenv("PATH");
    size_t path_size = strlen(modules) + strlen(vm_bin) + (old_path ? strlen(old_path) : 0) + 3;
    char *new_path = malloc(path_size);
    if (!new_path) return 1;
    snprintf(new_path, path_size, "%s:%s:%s", modules, vm_bin,
             old_path ? old_path : "/usr/bin:/bin");
    if (setenv("PATH", new_path, 1) != 0) return 1;
    free(new_path);
    argv[0] = exe;
    execv(exe, argv);
    perror("execv MasterX");
    return 1;
}
''')
    subprocess.run(["xcrun", "clang", str(launcher), "-o", str(macos / "MasterXLauncher")], check=True)
    import plistlib
    with (contents / "Info.plist").open("wb") as f:
        plistlib.dump({"CFBundleExecutable": "MasterXLauncher", "CFBundleIdentifier": "biz.lostsidedead.MasterX",
                       "CFBundleIconFile": "MasterX.icns",
                       "CFBundleName": "MasterX", "CFBundlePackageType": "APPL",
                       "CFBundleShortVersionString": "1.0", "CFBundleVersion": "1",
                       "NSHighResolutionCapable": True}, f)

    def system_lib(name):
        return name.startswith(("/usr/lib/", "/System/Library/"))

    def resolve(name, source):
        if name == "@rpath/libmxvm.dylib":
            return vm_install / "lib/libmxvm.dylib"
        if name.startswith("@loader_path/"):
            options = [source.parent / name.removeprefix("@loader_path/")]
        elif name.startswith("@rpath/"):
            tail = name.removeprefix("@rpath/")
            commands = run("otool", "-l", source)
            paths = re.findall(r"cmd LC_RPATH\s+cmdsize \d+\s+path (.*?) \(offset", commands)
            options = [Path(p.replace("@loader_path", str(source.parent)).replace("@executable_path", str(build / "masterx"))) / tail for p in paths]
            options += [source.parent / tail, vm_install / "lib" / tail, sdk / "lib" / tail, Path("/opt/homebrew/lib") / tail]
        else:
            options = [Path(name)]
        for option in options:
            if option.is_file():
                return option
        raise RuntimeError(f"Cannot resolve {name} from {source}")

    queue = list(originals)
    processed = set()
    while queue:
        dst = queue.pop(0)
        if dst in processed:
            continue
        processed.add(dst)
        source = originals[dst]
        ids = run("otool", "-D", source).splitlines()[1:]
        install_id = ids[0].strip() if ids else None
        if install_id:
            subprocess.run(["install_name_tool", "-id", "@rpath/" + dst.name, str(dst)], check=True)
        for line in run("otool", "-L", source).splitlines()[1:]:
            name = line.strip().split(" (compatibility version", 1)[0]
            if name == install_id or system_lib(name):
                continue
            dep = resolve(name, source)
            # Keep the VM library beside its tools so the bundle is relocatable.
            if dep.resolve() == (vm_install / "lib/libmxvm.dylib").resolve():
                target = vm_bundle / "lib/libmxvm.dylib"
            else:
                target = frameworks / dep.name
            if target not in originals:
                add(dep, target)
                queue.append(target)
            elif originals[target] != dep.resolve():
                raise RuntimeError(f"Conflicting library name: {dep.name}")
            relative = os.path.relpath(target, dst.parent)
            subprocess.run(["install_name_tool", "-change", name, "@loader_path/" + relative, str(dst)], check=True)

    for binary in [*processed, macos / "MasterXLauncher"]:
        subprocess.run(["codesign", "--force", "--sign", "-", str(binary)], check=True)
    subprocess.run(["codesign", "--force", "--sign", "-", str(stage)], check=True)
    output = build / "MasterX.app"
    backup = build / "MasterX.previous.app"
    if backup.exists():
        raise RuntimeError(f"Remove old backup before packaging: {backup}")
    if output.exists():
        output.rename(backup)
    try:
        stage.rename(output)
    except Exception:
        if backup.exists():
            backup.rename(output)
        raise
    if backup.exists():
        shutil.rmtree(backup)
