# MasterX System

<img width="2560" height="1440" alt="Screenshot From 2026-05-07 21-06-08" src="https://github.com/user-attachments/assets/cd6622f1-1bae-46d4-b758-4f102882591a" />
<img width="1922" height="1118" alt="image" src="https://github.com/user-attachments/assets/b4f10bec-30a0-46f8-be5f-ea471f0ff24c" />
<img width="3360" height="2100" alt="vlcsnap-2026-12-17-05h59m01s824" src="https://github.com/user-attachments/assets/73bdb16a-1d46-4b24-90a8-93e58020b976" />

[MasterX System/MXVM documentation PDF](https://lostsidedead.biz/MasterX/masterx-system-guide.pdf)

MasterX System is an experimental desktop and software development environment built in modern C++. It combines a graphical windowing system, terminal, embedded ls-C interpreter, custom virtual machine, and integrated development environment. Users can write, edit, and execute programs directly within MasterX, using its scripting API to create graphical applications, games, and interactive demonstrations.

MXVM is intended to replace the original ETL (Easy Toy Language). It includes a virtual machine, script bytecode, and a Pascal compiler frontend and backend. I've left the original ETL source code in the repository for anyone interested in seeing my first attempt at writing a compiler for MasterX.

## Combined documentation

Run `doxygen Doxyfile` from the repository root with Doxygen and Graphviz
installed. Open `build/doxygen-system/html/index.html` for the desktop guide,
scripting API and MXVM reference on one page. The search box covers both
the desktop and MXVM source code.

## Features

- Custom graphical desktop and windowing system
- Embedded ls-C interpreter
- Integrated development environment with syntax highlighting
- mXTerm terminal with multiple tabs
- Scriptable GUI and graphics API
- MXVM bytecode virtual machine and compiler
- OpenGL shader effects and animated transitions
- Multiple independent desktop workspaces
- Native Windows, Linux, and macOS builds

## MXVM games on the desktop and in the browser

Open a game from the Dashboard or **Launch > Games**. Each guide below
covers controls and how to build the example separately from MasterX.

| Game guide | What to explore | Desktop CMake option |
| --- | --- | --- |
| [3D Pool (ls-C)](compiler/MXVM/examples/lsc/README.md#3d-pool) | Computer matches, local 8-ball and solo practice | `MASTERX_BUILD_POOL` |
| [Mutatris 3D (ls-C)](compiler/MXVM/examples/lsc/README.md#mutatris-3d) | Four-way gravity, cross-board matches and chain bonuses | `MASTERX_BUILD_MUTATRIS3D` |
| [Asteroids 3D](compiler/MXVM/examples/pascal/Asteroids3D/README.md) | Chase and cockpit cameras | `MASTERX_BUILD_ASTEROIDS3D` |
| [Defender](compiler/MXVM/examples/pascal/Defender/README.md) | Wraparound scrolling and enemy waves | `MASTERX_BUILD_DEFENDER` |
| [Breakout 3D](compiler/MXVM/examples/pascal/Breakout3D/README.md) | Brick collisions and scoring | `MASTERX_BUILD_BREAKOUT3D` |
| [Tetris 3D](compiler/MXVM/examples/pascal/Tetris3D/README.md) | Board logic, menus and piece previews | `MASTERX_BUILD_TETRIS3D` |
| [Pong](compiler/MXVM/examples/pascal/Pong/README.md) | Computer opponent and particle effects | `MASTERX_BUILD_PONG` |

The desktop builds use `mxvmc` and `glslc` to generate bytecode and shaders.
The Pascal games use `mxx`. Both ls-C games use `lsc2mxvm` and Python 3.10 or newer.
3D Pool also uses the assets in the sibling `MXVK/examples/pool_demo` directory.
To omit an example, pass its option to CMake, such as `-DMASTERX_BUILD_PONG=OFF`.
The Windows release ZIP checks for these games and their assets.

### Native desktop games

The build scripts use MXVM bytecode by default. To build native games,
run the command for your platform from the repository root.

| Build | Command |
| --- | --- |
| Linux | `./build-linux.sh --native` |
| macOS | `./build-macos.sh --native` |
| Windows install | `.\build-windows.ps1 "C:\path\to\MasterX-install" -Native` |
| Windows release ZIP | `py -3 .\build-windows-release.py --native` |

MXVM translates the same Pascal and ls-C programs to C with
`mxvmc --action translate --target generic`. CMake compiles and links the
generated C against MXVM's static modules using the platform toolchain.
The Dashboard launches the executables in `bin` directly, keeping each
game's working directory under `examples`. Keep the installed assets and
runtime libraries with the executables.

On Windows each native game embeds the Dashboard icon specified in
`system/assets/mx.cfg`. The build generates the Windows icon from the PNG
at sizes from 16 to 256 pixels. Rebuild after changing the artwork.

This covers the games above, Mutatris, SpaceRox, SuperMasterKong, Breakout,
MasterPiece and LostMasterPiece2. The standalone ls-C scripts and the
MXVM tools remain available. On Linux, `--native --no-install` stages
the desktop, tools and game assets under `build/linux-native-stage`.
Use `--native --without-mxvk` for just the three SDL games.
Omit the native switch on the next
build to return to bytecode. For a manual desktop CMake build, use
`-DMASTERX_NATIVE_GAMES=ON` and build the `MasterXGames` target.

The **Games > Mutatris 3D** launcher in `assets/mx.cfg` runs
`examples/lsc/Mutatris3D/Mutatris3D.mx` by default or `bin/Mutatris3D`
(`bin/Mutatris3D.exe` on Windows) in native mode. Both use
`examples/lsc/Mutatris3D` for game data. Reconfiguring the build updates
the build tree's launchers. Run the install step to update an existing desktop.

For WebGL 2, follow the [mxvk_gl build guide](compiler/MXVM/modules/mxvk_gl/README.md).
The browser build compiles the Pascal programs to C and then WebAssembly.
It uses the staged game assets from the individual guides.

## Build on Linux

The native desktop uses SDL 3.2 or newer, SDL3_ttf 3.2 or newer, OpenGL ES 2,
and libpng. Build with CMake, Ninja and a recent C++ compiler. The ls-C SDK
requires C++23, libffi, and PCRE2. On Arch, install the desktop dependencies
listed above along with `ninja`, `libffi`, and `pcre2`.

With MXLex and MXParser checked out beside MasterX_System, run
`./build-linux.sh` to build the SDL3 desktop, its ls-C SDK, MXVM, and MXCMD.
The script installs MasterX under `~/.local` by default. Set
`MASTERX_INSTALL_PREFIX` to select a different install directory.

With MXVK also checked out beside MasterX_System, the helper builds Vulkan
support and installs the SpaceRox (Pascal Asteroids), Mutatris, Darkside, and
Circuit Stack Dashboard games with their data. Use `--with-mxvk` to require
this support or `--without-mxvk` to skip it. The MXVK build requires Vulkan
development files and `glslc`, and the games require a Vulkan-capable driver.

In bytecode mode the Linux helper sets the 3D Pool, Asteroids 3D, Defender and Breakout 3D build
options to match MXVK availability. It leaves Tetris 3D and Pong at their
CMake defaults or cached values. If you use `--without-mxvk` and have
`glslc` installed, those two games can still be selected for compilation.

Build MXLex and MXParser into the same Linux SDK prefix. Run these commands
from the MasterX_System repository root with both repositories checked out
beside it.

```bash
cmake -S ../MXLex -B build/linux-mxlex -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$PWD/build/linux-sdk" -DBUILD_TESTING=OFF &&
cmake --build build/linux-mxlex &&
cmake --install build/linux-mxlex &&
cmake -S ../MXParser -B build/linux-mxparser -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$PWD/build/linux-sdk" \
  -DMXLex_DIR="$PWD/build/linux-sdk/lib/cmake/MXLex" \
  -DBUILD_TESTING=OFF -DWITH_NATIVE_MODULES=ON -DWITH_SDL3_DEMO=ON &&
cmake --build build/linux-mxparser &&
cmake --install build/linux-mxparser &&
cmake -S system -B build/linux -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$HOME/.local" -DMASTERX_LSC=ON \
  -DMASTERX_MXPARSER_ROOT="$PWD/build/linux-sdk" \
  -DMASTERX_LSC_EXAMPLES_DIR="$PWD/../MXParser/examples" &&
cmake --build build/linux &&
./build/linux/MasterX --terminal
```

### MXCMD and bundled fonts

The Linux, macOS and Windows build helpers enable the [MXCMD shell](https://github.com/lostjared/MasterX_System/blob/main/cmd/README.md)
and its SDL3 app module. Direct CMake builds of `system` default to
`WITH_MXCMD=OFF`. Add `-DWITH_MXCMD=ON` to include them. This requires SDL3 and
SDL3_ttf 3.2 or later. The optional 8-bit PCRE2 development package enables
Perl-compatible regular expressions.

MasterX makes `mxcmd-cli` available on its process `PATH`. In the mXTerm
ls-C prompt, type `mxcmd` to open the interpreter or `sh mxcmd-cli --version`
to check its version. From a shell, run
`mxcmd-cli scripts/def.mxcmd` in the installation directory. The CLI
installs in `bin/` beside the MXVM tools. Find shell examples in `scripts/`,
SDL apps and assets in `scripts/sdl/`, and the [font notices](https://github.com/lostjared/MasterX_System/blob/main/system/font-licenses/Fonts.md)
under `licenses/`. Run `ctest --test-dir build/linux --output-on-failure`
to check the shell and module after a Linux build.

For a manual build, build MXParser with `-DWITH_MXVK_DEMO=ON` and a sibling
MXVK checkout to include the MXVK module. The MasterX build picks up
`cstd`, `graphics`, and `mxvk` from the SDK when present.
Run `cmake --install build/linux` to install the desktop in `~/.local`, then
launch it with `~/.local/bin/MasterX --terminal`. The installed
ls-C examples live under `share/applications/MasterX/examples` in the
install prefix. To use the Bash terminal on startup, build with
`-DMASTERX_LSC=OFF`. The default `AUTO` enables ls-C when CMake finds the
Linux SDK and its `cstd` module.

In the Linux ls-C REPL, `sh <command>` (or `sh --bash <command>`) runs Bash
and captures stdout and stderr. A standalone `sh cd <directory>` changes
the working directory for that tab. Use `sh --color <command>` for programs
that need a TTY to print colors, and `sh --interactive bash` for an
interactive Bash session. `sh vim`, `sh nano`, and `sh edit` open a terminal
editor. `sh edit` uses `$EDITOR` or Nano. Ctrl+C interrupts the foreground
command or ls-C script. Existing `sh --wsl` commands run in local Bash on Linux.
`sh --ps` and `sh --powershell` use `pwsh` when it
is installed. The same command options work through `cstd_shell()` in mXTerm.

Use `using graphics;` or `using mxvk;` to import installed modules. Linux
module libraries use `libname.so` or `libls-name.so`, with a matching
`name.ls-h` in `modules` beside the build executable or under the installed
MasterX data directory. The Dashboard launches native Linux executables
and, with ls-C enabled, both `.c` scripts and MXVM `.mx` bytecode. For an installed build, resolve relative launcher
paths under `share/applications/MasterX` in the install prefix. The shipped
Notepad, File Browser, and Columns launchers work from the Dashboard with ls-C enabled.

## Build on macOS

The macOS desktop uses SDL3, SDL3_ttf, Apple’s system OpenGL framework, and
libpng. MasterX requires C++23 `std::generator`, which is not available in
Apple Clang, so macOS builds must use GCC 16 from Homebrew. Install Xcode
Command Line Tools and the native dependencies with
[Homebrew](https://brew.sh/), then run the helper from the `MasterX_System`
directory:

```bash
xcode-select --install
brew install cmake ninja gcc@16 sdl3 sdl3_ttf libpng pkgconf libffi pcre2 shaderc molten-vk python
export CC="$(brew --prefix gcc@16)/bin/gcc-16"
export CXX="$(brew --prefix gcc@16)/bin/g++-16"
bash build-macos.sh
open macos/build/macos-full/MasterX.app
```

The root helper calls `macos/build-macos.sh`. It requires sibling MXLex,
MXParser and MXVK checkouts. Use `MASTERX_SOURCE_ROOT` to select their
parent directory. The default build directory is `macos/build/macos-full`.
Set `MASTERX_BUILD_ROOT` to change it. Run `bash build-macos.sh --install`
to also install under `macos/build/macos-install` or `MASTERX_INSTALL_PREFIX`.

In `MasterX.app/Contents/Resources`, the launcher adds `modules` and
`mxvm/bin` to the process `PATH`. mXTerm can run `ls-c`, `mxcmd-cli`,
`mxvmc`, `mxx`, `mxvm-html` and `lsc2mxvm` without changing your shell profile.
The bundle stores examples in `Resources/scripts`, font notices in
`Resources/licenses` and system shaders in `Resources/assets/system_shaders`.

## Build on Windows

Build the MasterX desktop program from an x64 Visual Studio Developer
PowerShell with the C++ desktop workload, CMake 3.21 or newer, Ninja, and vcpkg.
The program requires a graphics driver with desktop OpenGL 3.0 support. The
Windows terminal links the MXParser and MXLex static libraries into MasterX
and runs a separate interpreter in each tab. Use an x64 Release installation
of MXParser and MXLex built with the same MSVC toolchain. MXParser must provide
`Interpreter::set_console_io` and `Interpreter::register_variadic_function`.
Build and install MXParser's `cstd`, `mxvk`, and `graphics` modules in that SDK.
When configuring MXParser manually, point `CMAKE_PROJECT_INCLUDE` to the
absolute path of `system/windows/ls-c-icon.cmake` to give its `ls-c.exe`
the MasterX icon. The Windows release script sets this automatically.
By default CMake looks
for the sibling `MXParser/build_release/install` directory.

From the repository root, set these paths for your machine. The examples below
use sibling source checkouts and a per-user installation directory:

```powershell
$vcpkgRoot = "C:\path\to\vcpkg"
$mxparserRoot = (Resolve-Path "../MXParser/build_release/install").Path
$installRoot = Join-Path $env:LOCALAPPDATA "MasterX"
& "$vcpkgRoot\vcpkg.exe" install sdl3:x64-windows sdl3-ttf:x64-windows libpng:x64-windows libffi:x64-windows
cmake -S system -B build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_TOOLCHAIN_FILE=$vcpkgRoot/scripts/buildsystems/vcpkg.cmake" -DVCPKG_TARGET_TRIPLET=x64-windows "-DMASTERX_MXPARSER_ROOT=$mxparserRoot" "-DCMAKE_INSTALL_PREFIX=$installRoot"
cmake --build build --config Release
cmake --install build --config Release
```

Build the bundled MXVM and its SDL3 module from the same x64 MSVC
developer PowerShell session.

```powershell
& "$vcpkgRoot/vcpkg.exe" install sdl3:x64-windows sdl3-ttf:x64-windows libffi:x64-windows
cmake -S compiler/MXVM -B build/mxvm-msvc -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_TOOLCHAIN_FILE=$vcpkgRoot/scripts/buildsystems/vcpkg.cmake" -DVCPKG_TARGET_TRIPLET=x64-windows "-DCMAKE_INSTALL_PREFIX=$installRoot" -DWITH_SDL=ON
cmake --build build/mxvm-msvc --config Release
cmake --install build/mxvm-msvc --config Release
```

MXVM installs `mxvmc.exe`, `mxx.exe`, and `mxvm-html.exe` under `$installRoot\bin`.
MXVM automatically builds [`lsc2mxvm`](compiler/MXVM/README.md#ls-c-frontend)
when it finds MXParser and MXLex in the system or a sibling SDK. Use
`-DWITH_LSC=ON "-DCMAKE_PREFIX_PATH=$mxparserRoot"` to require the frontend
and specify an SDK prefix, or `-DWITH_LSC=OFF` to skip it. The full build helpers
enable it using their installed SDK.
Run `lsc2mxvm program.c` and then `mxvmc program.mxvm` to execute ls-C through MXVM.

The VM finds its modules in the adjacent install tree. Import `sdl`
from MXVM bytecode with `section module { sdl }`.

The MXVM Windows install also includes `setup-msvc-x64.bat` and
`setup-msvc-x64.ps1` in `$installRoot\bin`. From Command Prompt, run
`call "$installRoot\bin\setup-msvc-x64.bat"`. From PowerShell, run
`Set-ExecutionPolicy -Scope Process Bypass` if needed, then dot-source
`. "$installRoot\bin\setup-msvc-x64.ps1"` so `cl.exe` is available in the
current session. The batch file cannot modify its parent PowerShell process.

For MSYS2 UCRT64, the Windows build and release ZIP install
`init-mx.ps1` beside `mxvmc.exe`. Run it directly in PowerShell:

```powershell
& "$installRoot\bin\init-mx.ps1"
```

This puts the installed tools and `C:\msys64\ucrt64\bin` (on the system drive)
first on the current session's `PATH`. Use `-UcrtBin 'D:\msys64\ucrt64\bin'`
for another MSYS2 installation. Once the install's `bin` is on `PATH`, you can
call `init-mx.ps1` by name. MSYS2 is a separate installation. For native GNU
builds using MXVM modules, install matching MinGW static archives under
`$installRoot\lib\modules`. The MSVC release ZIP excludes these archives.

MasterX adds its adjacent `bin` folder to its process `PATH` at startup.
In mXTerm, run `sh where mxvmc` to check which executable it finds.

To build and install the full project, including MXLex, MXParser, the MasterX
desktop, MXVM, MXCMD, and the Pascal Asteroids and Mutatris examples, use the helper
from an x64 Visual Studio Developer PowerShell:

```powershell
.\build-windows.ps1 "C:\path\to\MasterX-install"
```

The script needs Python 3.10+, CMake, Ninja, vcpkg, the Vulkan SDK (`VULKAN_SDK`), and sibling
`MXLex`, `MXParser`, and `MXVK` checkouts. It installs the required vcpkg
packages, builds MXLex and MXParser into a temporary SDK, then installs the
libraries, desktop, compiler, modules, and games including 3D Pool to the
directory passed as the first argument. Use `-VcpkgRoot` or `-MxvkSource` to
override default dependency locations, or `-Jobs` to change parallelism.

Launch the installed desktop with `& "$installRoot\MasterX.exe"`.
To move the app to another x64 Windows PC,
copy the entire install folder. It includes the ls-C module DLLs, their
declarations and SDK dependencies in `modules`, and the Visual C++ runtime
DLLs beside `MasterX.exe`. MXVK graphics examples require a Vulkan-capable
graphics driver. Pass `--terminal` to skip the intro or `--path <directory>`
to use a different assets folder or its parent.

### Build the Windows release ZIP

Run from an x64 Visual Studio Developer PowerShell with Python 3.11 or newer,
CMake, Ninja, vcpkg, and the Vulkan SDK. Keep the `MXLex`, `MXParser`, and `MXVK`
checkouts beside this repository. The release build uses the `x64-windows`
vcpkg triplet, SDL2/SDL2_ttf for MXVM, and the SDL3, PNG, libffi, PCRE2, GLM,
and GPL-enabled FFmpeg dependencies for the desktop and scripting modules.
Use the FFmpeg features recorded in the source bundle's `provenance.json`.

```powershell
$vcpkgRoot = "C:\path\to\vcpkg"
$env:VULKAN_SDK = 'C:\path\to\VulkanSDK'
$licenseRoot = "C:\path\to\release-licenses"
py -3 .\build-windows-release.py --vcpkg "$vcpkgRoot" --licenses "$licenseRoot"
```

The script rebuilds the current checkouts and installs into a clean staging
directory. It includes source snapshots, the verified FFmpeg/x264 source
bundle, and license notices. It checks the archive and runs the extracted
desktop help, an MXCMD example, the SDL3 module and the MXVM tools before replacing the output. Upload
`build/release/MasterX-Windows-x64-MSVC.zip` and its `.sha256` file.
Add new top-level source files or directories to Git before packaging so the
source snapshot can distinguish them from local build outputs.

The default license input is `../masterx/licenses`, and the FFmpeg source input
is `build/release/MasterX-FFmpeg-x264-source.zip`. Keep both for future releases.
Use `--licenses`, `--ffmpeg-source`, `--projects-root`, `--vcpkg`, or `--output`
to use other locations. If the FFmpeg DLLs change, supply a matching source
bundle with its upstream archives, build recipes, and DLL checksums. Update the
license input when the shipped dependencies or assets change. Run
`py -3 .\build-windows-release.py --help` for the full options.

The ls-C scripts and their assets are installed under `examples`. CMake uses
the SDK's `share/ls-c/examples` folder if available, then the sibling
`MXParser/examples` checkout. Set `MASTERX_LSC_EXAMPLES_DIR` to select another
examples directory. In mXTerm, change to your installation's
`examples/graphics` directory, then run `using graphics;` and
`run("tetris.c");`. On Windows, use `sh cd /d "C:\path\to\MasterX\examples\graphics"`.
On Linux, use `sh cd "/path/to/MasterX/examples/graphics"`, substituting the
installed data directory described above.

## Desktop configuration

### Desktop resolution

Set the startup window size in the `[desktop]` section of `assets/mx.cfg`.

```ini
[desktop]
resolution=1920x1080
```

MasterX defaults to `1280x720` if the setting is missing or invalid.
Use `-r 1280x720` or `--resolution 1280x720` to override the setting for one launch.

### Dimension transitions

Set `rotate=on` in the `[desktop]` section of `assets/mx.cfg` to rotate
workspaces as faces of a 3D cube. Set `rotate=off` for a flat fade.
Opening a new dimension turns the cube to the right.
When you click a System Bar button, the cube turns toward that button's
side of the current dimension. Rotation is enabled by default. Restart
MasterX to apply changes to the setting.

### Dashboard and Launch menu entries

MasterX creates a Dashboard icon for each section in `assets/mx.cfg` with
a `program` entry. Use one key per line.

```ini
[My Tool]
program=tools/my-tool/my-tool.exe
path=tools/my-tool/resources
icon=launcher.png
```

The section name is the label. MasterX resolves `program` and `path`
relative to the installation data directory: the folder containing
`MasterX.exe` on Windows, or `share/applications/MasterX` under the
installation prefix on Linux. Absolute paths also work.
`path` sets the program's working directory and defaults to the install
data directory. A relative `icon` names a PNG inside that directory. MasterX uses
its default icon when the PNG is missing.

For MXVM bytecode, set `path` to the folder containing the `.mx` file.
MasterX checks the full `program` path, then runs `mxvmc --run` with the file
name in that working directory. Keep the game's `data` folder there too.
For example, the shipped Defender entry uses these settings.

```ini
[Defender]
program=examples/pascal/Defender/Defender.mx
path=examples/pascal/Defender
icon=../../../assets/images/defender.png
category=games
```

Embedded ls-C scripts and MXVM bytecode start a new run by default
(`dimension=new`). Set `dimension=restore` to reuse a running instance
of the same program. MasterX switches to its dimension if available and
avoids starting a duplicate even before the first dimension appears.
This setting does not apply to external `runner=ls-c` processes.
Other values for `dimension` cause MasterX to skip the launcher.

Icons appear in config order, from the top down, then in the next column.
Click an icon to launch it. Scroll over the desktop
if the icons span several pages. A `.exe` launches as a Windows process.
An ls-C `.c` launcher runs inside MasterX independently of mXTerm. The
shipped Notepad, File Browser, and Columns entries use this mode. When shown, their dimensions
appear in the taskbar without adding Dashboard icons. MasterX releases the
dimensions when the scripts exit.

Set `runner=ls-c` on an ls-C launcher to run it in a separate process with
the bundled interpreter. MasterX passes `--instructions 0` so the interpreter
does not stop a long-running script at its default instruction budget.
Darkside, Circuit Stack, Puzzle Drop, and Tetris
use this mode. The interpreter lives in the desktop's `modules` directory
alongside its native libraries. On macOS this is
`MasterX.app/Contents/Resources/modules`.

The Launch menu uses the same entries and icons as the Dashboard. The built-in
MasterPiece, Asteroids, Tetris, PacAttack, and Pong are under Games.
Dashboard, Welcome, and About are under Programs, and Terminal has its own
shortcut. For scripted launchers, set
`category=programs`, `category=editors`, or `category=games` in a launcher
section in `assets/mx.cfg` to choose its submenu. Entries without a category
appear under Programs.
The section name is the menu label, and items appear in file order before
Shutdown. Restart MasterX to load changes. If a menu overflows, use the mouse wheel
over that menu or click its top or bottom arrow to move one row at a time.
A gray arrow indicates that you have reached that end of the list.

For a script started in mXTerm, press Ctrl+C in the terminal or in a
dimension created by the running script. MasterX interrupts the script
and closes its dimensions.

Native builds use SDL3 by default. The existing WebAssembly and Flatpak
recipes use SDL2 for compatibility with their toolchains. Desktop builds can
select that backend with `-DMASTERX_USE_SDL2=ON`.

Open **Fractal Studio** from the Dashboard or run
`run("examples/masterx/fractal-studio.c");` in mXTerm. Use the Fractal,
Palette, and Presets menus to build a scene. Scroll to zoom, click to zoom at a
point, or enable **Drag to pan**. **Parameters** accepts exact coordinates,
Julia constants, and custom PNG dimensions. **File > Save PNG** exports the
shader output at the selected size. Animation starts at 3x speed when enabled,
and the speed slider reaches 8x.

In the Dashboard, **Settings > Font Size** offers 100%, 115%, and 130%.
MasterX applies the change immediately to menus, window titles, controls,
Terminal, and editor text. It saves the choice as `[desktop] font_scale` in
`assets/mx.cfg`. The top menu bar grows with the selected font size.

## Terminal and scripting

Enter `:help` for REPL commands, `1 + 2` to evaluate an expression, or
`printf("%d\n", 10);` to write to the terminal. After a multiline definition,
press Enter on a blank line to submit it. Use `:edit filename` to open the
editor, or type `clear`, `cls`, or `:clear` to clear the terminal display.

Run `setshader("shader.frag");` at the ls-C prompt to change the Terminal
dimension's background across all tabs. Relative paths use the current tab's
working directory. Existing shaders can use GLSL ES 1.00 syntax and omit
`#version`. Modern shaders can declare `#version 330 core` on desktop
OpenGL 3.3 or `#version 300 es` on OpenGL ES 3.0. For modern shaders, declare
`in vec2 vUV;` and your own fragment output, such as `out vec4 fragColor;`.
The renderer supplies `vUV` (top-left origin) and the optional uniforms
`uTime` (seconds), `uResolution` (pixels), and `uTex` (wallpaper sampler).
Use the Effects menu to select a built-in effect or turn the shader off.
In the Terminal window, choose **File > Classic** to toggle green phosphor
text, a block cursor, and scanlines over the current wallpaper or shader.
Matrix Mode can stay on with Classic, a built-in effect, or a custom shader:
the rain appears over the background while terminal text remains readable.

In `assets/mx.cfg`, `[desktop]` accepts `wallpaper=default` to choose randomly
from `backgrounds`, or an assets-relative path such as `wallpaper=images/bg2.png`
for the Dashboard. Set `shader=default` for random selection, or a filename
such as `shader=example.glsl` (optionally prefixed with `system_shaders/`) inside
`assets/system_shaders`. The desktop shader setting applies to startup and the
Dashboard. Welcome and About use it when they have no section shader override.
Each Dashboard launcher section also accepts its own `wallpaper` and
`shader` keys, with the same asset-relative paths and `default` random selection:

```ini
[Notepad]
program=examples/masterx/notepad.c
path=examples/masterx
icon=notepad.png
wallpaper=images/bg2.png
shader=aurora_vortex.glsl
```

Launcher settings override script background arguments for every MasterX
dimension created by that launch. Omitting either key preserves the script's
behavior for that option. They do not change standalone native graphics windows.
Built-in workspaces accept the same keys in `[Welcome]`, `[About]`, `[terminal]`,
`[MasterPiece]`, `[Asteroids]`, `[Tetris]`, `[PacAttack]`, and `[Pong]`.
Omitting the desktop shader setting preserves random selection. Invalid filenames
restore a valid backup setting when available, otherwise configuration loading reports
an error. Compilation failures leave the background image visible.

With `shader=default`, MasterX picks a shader at random from `assets/system_shaders`
and animates it behind the progress bar. Welcome and About also each pick
a random shader at launch when configured with `default`.
Set `shader=off` in a workspace or launcher section to show its wallpaper
without a shader. In **Settings** under **Set Wallpaper**, **Disable Shaders**
turns off wallpaper effects across MasterX. **Enable
Shaders** restores configured effects and respects `shader=off` in each section.
**Disable Random Wallpapers** in the same menu switches `wallpaper=default`
to the built-in image for each workspace. Launcher dimensions use their script
wallpaper when available and fall back to the Dashboard image. **Enable Random
Wallpapers** brings back the random images. Explicit wallpaper paths stay in effect.
The Dashboard saves both toggles in `[desktop]` as `wallpaper_shaders=on/off`
and `random_wallpapers=on/off`. Older configurations default both to `on`.
**Set Shader Speed** offers 10%, 50%, 100%, 200%, 300%, and 400% for workspace
wallpaper animations. The Dashboard saves the selection as `wallpaper_shader_speed`
in `[desktop]`. The default is 100%.

The bundled shaders are in `system/system_shaders` in the source tree.

Save one of these examples as `shader.frag`, then run
`setshader("shader.frag");`. Each example draws the same animated gradient.

**Legacy GLSL ES 1.00 syntax**

```glsl
#ifdef GL_ES
precision mediump float;
#endif

varying vec2 vUV;
uniform float uTime;

void main() {
    float wave = 0.5 + 0.5 * sin(uTime + vUV.x * 6.28318);
    vec3 top = vec3(0.04, 0.08, 0.16);
    vec3 bottom = vec3(0.08, 0.20 + 0.10 * wave, 0.28);
    gl_FragColor = vec4(mix(top, bottom, vUV.y), 1.0);
}
```

**Desktop GLSL 3.30 Core**

```glsl
#version 330 core

in vec2 vUV;
uniform float uTime;
out vec4 fragColor;

void main() {
    float wave = 0.5 + 0.5 * sin(uTime + vUV.x * 6.28318);
    vec3 top = vec3(0.04, 0.08, 0.16);
    vec3 bottom = vec3(0.08, 0.20 + 0.10 * wave, 0.28);
    fragColor = vec4(mix(top, bottom, vUV.y), 1.0);
}
```

**GLSL ES 3.00**

```glsl
#version 300 es
precision mediump float;

in vec2 vUV;
uniform float uTime;
out vec4 fragColor;

void main() {
    float wave = 0.5 + 0.5 * sin(uTime + vUV.x * 6.28318);
    vec3 top = vec3(0.04, 0.08, 0.16);
    vec3 bottom = vec3(0.08, 0.20 + 0.10 * wave, 0.28);
    fragColor = vec4(mix(top, bottom, vUV.y), 1.0);
}
```

Run `setbackground("image.png");` to show a PNG as the Terminal wallpaper
across all tabs. Relative paths use the current tab's working directory.
Loading an image turns off the active terminal shader. Matrix Mode stays on
and shows its rain over the new wallpaper if enabled.

In the Windows REPL, enter `using cstd;` or `using mxvk;` to import a module
for the current tab. To use another module, place `name.dll` (or `ls-name.dll`),
`name.ls-h`, and any dependent DLLs in the `modules` folder beside
`MasterX.exe`, then enter `using name;`. Use `:import "library" "declarations"`
when working with explicit paths.

The mXTerm REPL loads `cstd` at startup. Programs can read from the terminal
with `scanf`, `fgets`, `getchar`, `getc`, `fgetc`, `fscanf`, or `fread` on `stdin`.
Type an input line and press Enter. Press Ctrl+D on an empty line to send EOF,
or Ctrl+C to interrupt the running code.

Type `sh dir` at the mXTerm prompt to run a command through Windows Command
Prompt. In ls-C code, use `cstd_shell("dir")` and assign its result to an
`int` to capture the exit status. Each tab shows its working directory in
the prompt. A standalone command such as `sh cd ..` changes that tab's
directory. Later shell commands start there. Ordinary commands capture
output with standard input closed. mXTerm displays ANSI foreground and
background colors emitted by commands or ls-C scripts, including indexed
colors and RGB values.

Use `sh --color <command>` for Windows console programs that only use color
when attached to a console. For example, `sh --color powershell -NoProfile
-Command "Write-Host 'Color test' -ForegroundColor Magenta"` displays the
message in magenta.

Use `sh --wsl <command>` to run one Bash command in the default WSL
distribution. It starts in the tab's working directory as mapped by WSL.
Bash handles the quotes, pipes, and redirects. For example, run
`sh --wsl grep --color=always -n 'MasterX' README.md | head -n 5`.
The command runs with standard input closed and changes to its working
directory apply to that invocation. In ls-C, use
`cstd_shell("--wsl pwd")` to run a Bash command and retrieve its exit status.

Use `sh --ps <command>` or `sh --powershell <command>` to run one PowerShell
command in the tab's working directory. For example, run
`sh --ps Get-ChildItem | Select-Object -First 5` or
`sh --ps Write-Host 'Color test' -ForegroundColor Cyan`.
MasterX uses `pwsh.exe` when it is available on PATH and otherwise uses
Windows PowerShell. Each command starts a noninteractive session without
loading a profile. In ls-C, use `cstd_shell("--powershell Get-Date")`.

Type `shell` at the ls-C prompt to open an interactive PowerShell session on
Windows, or an interactive bash/zsh session on Linux and macOS. Type `exit` in
that child shell to return to the ls-C prompt.

Type `mxcmd` at the ls-C prompt to launch `mxcmd-cli` directly in the
same tab and working directory. Type `exit` to return to ls-C. The shortcut
uses the bundled CLI or an installation on `PATH`.

Use `sh vim` or `sh edit` to open an installed editor inside mXTerm. Pass a
filename to open or create it in the tab's working directory, for example
`sh vim notes.txt` or `sh edit "my notes.txt"`. Use the editor's normal keyboard
shortcuts to edit, save, and quit. Quitting returns to the REPL.

Use `run("script.c");` to execute an ls-C source file. Relative script paths use
the tab's working directory. The script inherits the tab's modules and
terminal input and output. Its variables stay local to that run. A script
with `main` returns its exit status, and a file of statements returns zero
on success.

Put `using graphics;` or another `using name;` directive at the top of a
script to load that installed native module before the script compiles. The
directive also works when running from the IDE or a MasterX desktop launcher.
Try `run("examples/masterx/graphics-window.c");` from the install directory.

`run("script.c", "--path", "path/to/data");` passes the resolved absolute source path as `argv[0]`
and the extra strings as `argv[1]` and `argv[2]`. Use
`int main(int argc, char **argv)` to read them in a C program.

### Scripted MasterX windows

The ls-C REPL on Windows and Linux can create MasterX dimensions, windows,
controls, and canvases directly or through scripts launched with `run()`. From the install
directory, run `run("examples/masterx/masterx-desktop.c");` for the click
counter or `run("examples/masterx/columns.c");` to play Columns inside
MasterX. Run `run("examples/masterx/notepad.c");` for a multi-document editor
with a TextView in each window and menus for the focused document.
Open **Launch > Editors > IDE** for console and window app templates, source
editing tools, and **Run > Run** to execute the active file in mXTerm.
**Run > Launch Settings** sets the working directory and arguments passed
to the active script. Leave the directory blank to use the script's directory.
Use quotes around arguments containing spaces. Settings last for the current
IDE session. Installed `examples/` and `assets/` paths fall back to the
installation data directory when absent in the working directory.
The [MasterX API reference](https://github.com/lostjared/MasterX_System/blob/main/MasterX_API.md) covers the functions,
their arguments, and the installed examples.

## Build with Flatpak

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
