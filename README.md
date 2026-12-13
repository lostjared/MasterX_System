# MasterX System

<img width="2560" height="1440" alt="Screenshot From 2026-05-07 21-06-08" src="https://github.com/user-attachments/assets/cd6622f1-1bae-46d4-b758-4f102882591a" />

<img width="2560" height="1440" alt="Screenshot From 2026-05-07 21-06-44" src="https://github.com/user-attachments/assets/8e62d7f4-8930-403d-8ca5-40d9574ef1eb" />



MasterX System is an application prototype featuring a custom-built compiler designed for Linux/macOS for ETL (deprecated) , accompanied by a virtual playground for testing and exploration. This project is a personal endeavor in its early stages, aimed at enhancing my learning through practical application. 
For a demonstration of the WebAssembly version, which runs MXCMD as the shell and serves as a demo, please visit https://lostsidedead.biz/MasterX

Video Walkthrough for compiling this program: https://youtu.be/z5zznskYwns

MXVM is meant as a replacement for the old ETL (Easy Toy Language) it contains a full virtual machine/script bytecode and pascal frontend/backend compiler I have left the ETL source code in the project just incase you want to see my first attempt at writing the compiler for this application.

The Dependencies are:

SDL3/OpenGL ES2

SDL3_ttf

libpng

zlib

on Arch install required dependencies:

sudo pacman -S base-devel make cmake git gdb sdl3 sdl3_ttf zlib libpng libglvnd

or run

```bash

./compile-arch.sh

```

## Windows build

Build the MasterX desktop program from an x64 Visual Studio Developer
PowerShell with the C++ desktop workload, CMake 3.21 or newer, Ninja, and vcpkg.
The program requires a graphics driver with desktop OpenGL 3.0 support. The
Windows terminal links the MXParser and MXLex static libraries into MasterX
and runs a separate interpreter in each tab. Use an x64 Release installation
of MXParser and MXLex built with the same MSVC toolchain. MXParser must provide
`Interpreter::set_console_io` and `Interpreter::register_variadic_function`.
By default CMake looks
for the sibling `MXParser/build_release/install` directory.

From the repository root, set the two installation paths and run:

```powershell
$vcpkgRoot = "C:\vcpkg"
$mxparserRoot = "C:\acmx\MXParser\build_release\install"
& "$vcpkgRoot\vcpkg.exe" install sdl3:x64-windows sdl3-ttf:x64-windows libpng:x64-windows libffi:x64-windows
cmake -S system -B build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_TOOLCHAIN_FILE=$vcpkgRoot/scripts/buildsystems/vcpkg.cmake" -DVCPKG_TARGET_TRIPLET=x64-windows "-DMASTERX_MXPARSER_ROOT=$mxparserRoot"
cmake --build build --config Release
cmake --install build --config Release --prefix build/sdl3-release
```

Launch `build\sdl3-release\MasterX.exe`. Keep the DLLs, `assets`, and `modules` folder
beside the executable when moving the app. Another PC may need the x64
Microsoft Visual C++ Redistributable. Pass `--terminal` to skip the intro or
`--path <directory>` to use a different assets folder or its parent.

Native builds use SDL3 by default. The existing WebAssembly and Flatpak
recipes use SDL2 for compatibility with their toolchains. Desktop builds can
select that backend with `-DMASTERX_USE_SDL2=ON`.

Enter `:help` for REPL commands, `1 + 2` to evaluate an expression, or
`printf("%d\n", 10);` to write to the terminal. After a multiline definition,
press Enter on a blank line to submit it. MasterX terminal commands use a
colon, for example `:edit filename` and `:clear`.

In the Windows REPL, enter `using cstd;` or `using mxvk;` to import a module
for the current tab. To use another module, place `name.dll` (or `ls-name.dll`),
`name.ls-h`, and any dependent DLLs in the `modules` folder beside
`MasterX.exe`, then enter `using name;`. Use `:import "library" "declarations"`
when working with explicit paths.

The Windows REPL loads `cstd` at startup. Programs can read from the terminal
with `scanf`, `fgets`, `getchar`, `getc`, `fgetc`, `fscanf`, or `fread` on `stdin`.
Type an input line and press Enter. Press Ctrl+D on an empty line to send EOF,
or Ctrl+C to interrupt the running code.

Use `cstd_shell("dir");` to run a command through Windows Command Prompt and
see its output in mXTerm. Assign the result to an `int` to capture the exit
status. Each tab shows its working directory in the prompt. A standalone
command such as `cstd_shell("cd ..");` changes that tab's directory. Later
shell commands start there. Ordinary commands capture output with standard
input closed.

Use `cstd_shell("vim");` or `cstd_shell("edit");` to open an installed editor
inside mXTerm. Pass a filename to open or create it in the tab's working
directory, for example `cstd_shell("vim notes.txt");` or
`cstd_shell("edit \"my notes.txt\"");`. Use the editor's normal keyboard
shortcuts to edit, save, and quit. Quitting returns to the REPL.

Use `run("script.c");` to execute an ls-c source file. Relative script paths use
the tab's working directory. The script inherits the tab's modules and
terminal input and output. Its variables stay local to that run. A script
with `main` returns its exit status, and a file of statements returns zero
on success.

`run("script.c", "--path", "C:/data");` passes the filename as `argv[0]`
and the extra strings as `argv[1]` and `argv[2]`. Use
`int main(int argc, char **argv)` to read them in a C program.

To launch the MXParser Tetris example from the embedded Windows REPL, switch
to its directory, enter `using graphics;`, then enter `run("tetris.c");`.

## Flatpak Build

To build the Flatpak reproducibly from this checkout, run:

```bash
./build-flatpak.sh
```

This uses `flatpak-builder` with a temporary work root under `/tmp`, exports a
local repo to `repo/`, and writes a bundle to `MasterX.flatpak`.

Useful options:

```bash
./build-flatpak.sh --no-bundle
./build-flatpak.sh --work-root /tmp/masterx-flatpak-custom
./build-flatpak.sh --repo-dir /path/to/repo --bundle /path/to/MasterX.flatpak
```

<img width="2560" height="1440" alt="vlcsnap-2026-05-07-21h03m56s040" src="https://github.com/user-attachments/assets/2f8f901c-f597-4b32-8c3c-46fc3ce5732e" />

<img width="2560" height="1440" alt="Screenshot From 2026-05-07 21-06-55" src="https://github.com/user-attachments/assets/367b67b1-e0fc-4cc2-a195-521f135a695f" />

<img width="2560" height="1440" alt="Screenshot From 2026-05-07 21-07-09" src="https://github.com/user-attachments/assets/a77b2961-1752-4979-a5f9-24254d86d081" />

<img width="2560" height="1440" alt="Screenshot From 2026-05-07 21-07-23" src="https://github.com/user-attachments/assets/cebbe990-8e67-4b68-a220-95699b290116" />

<img width="2560" height="1440" alt="vlcsnap-2026-05-07-17h29m20s916" src="https://github.com/user-attachments/assets/2efbc2ba-aa9e-4434-ae1c-8d7f0d36528b" />
