# ls-C games

## Mutatris 3D

[Mutatris 3D](Mutatris3D/mutatris3d.c) adapts Jared Bruni's MXVK
`examples/mutatris` to a perspective board with beveled cubes. Each color has
its own symbol. The mint border marks the active well and outlines show
where the three cubes will land. After each lock, play moves clockwise from
top to right to bottom to left. The upper right shows the next piece in
spawn-to-center order and the direction it will travel.

The compact board uses 14 lanes per side, 13 cells deep at the top and
bottom and 15 at the sides. Match three or more identical cubes horizontally,
vertically or diagonally, including across wells. A triple earns 10 points
and each extra cube adds 10. A run of four or more across the gold center
seam earns another 100. Intersecting lines score together. Each well settles
inward independently, and consecutive waves multiply their points by 2, 3
and so on. Every eight lines the drop interval decreases by 100 ms to a
minimum of 125 ms. A blocked spawn ends the game.

### Controls

* Select a pace with Left/Right and press Enter, click a pace, or press 1–3.
* Use the arrows across gravity to move. Press toward the center to step
  inward or away from it to cycle colors. Space or A rotates, W cycles
  colors and S drops immediately.
* P pauses or resumes. R restarts from pause or game over. Backspace
  returns to the menu. Esc closes the desktop game.
* Hold the left mouse button and drag, or swipe on the board with one
  finger. Drag sideways to spin the grid through 360 degrees or vertically
  to tilt it up to 70 degrees. Release to hold the angle. The score and
  next piece stay upright. The arrows still follow the original board axes.
* I/K tilt, J/L turn and Q/E roll. Use the wheel or Page Up/Down to zoom.
  Home resets the view. V returns to the selected preset after a drag or
  switches between tilted and front views when already at a preset.
  The browser has View and Reset touch buttons. The view also works
  while paused.
* B cycles between Runway, Radar and Quiet. M toggles the clear sound.
* A gamepad uses the D-pad or left stick for directions, South to confirm
  or rotate, East to drop or go back, West to cycle colors, North to
  change view and Start to play or pause. Use the right stick to turn and
  tilt, and the shoulder buttons to zoom.

### Desktop builds

Open **Launch > Games > Mutatris 3D** in a MasterX build with MXVK.
The original Pascal Mutatris remains a separate launcher. The desktop
build scripts enable `MASTERX_BUILD_MUTATRIS3D` with MXVK. A manual
configuration needs the MXParser SDK with `bin/data`, MXVM with ls-C and
MXVK, Python 3.10+ and `glslc`. Build `MasterXMutatris3DBytecode`, or
`MasterXMutatris3DNative` with `MASTERX_NATIVE_GAMES=ON`.
Use the `Mutatris3D` install component for the game and its data.

To run outside the Dashboard, set the working directory to
`examples/lsc/Mutatris3D` under the desktop resources. Run
`mxvmc --run Mutatris3D.mx` or the native `bin/Mutatris3D` executable
with the MXVK runtime available. Scores use `mutatris3d.score` in the
working directory. The game uses the existing Mutatris line sound and
the Hack font from Pong. [assets.py](Mutatris3D/assets.py) generates the
meshes and compiles the arena and block shaders.

### Browser build and rules checks

From the repository root, use a host build with `WITH_LSC=ON` and
`WITH_MXVK=ON`. Put `glslc` and `spirv-cross` on PATH. Run the last
command in an activated Emscripten environment with the SDL2,
SDL2_image (PNG) and SDL2_ttf ports and the same build directory.

```sh
python -B compiler/MXVM/examples/lsc/build_web.py check-mutatris3d --host build/lsc-frontend
python -B compiler/MXVM/examples/lsc/build_web.py --mutatris3d translate --host build/lsc-frontend
python3 -B compiler/MXVM/examples/lsc/build_web.py --mutatris3d wasm
```

Open `build/lsc-mutatris3d/Mutatris3D.html` directly in a WebGL 2 browser,
or serve the complete `build/lsc-mutatris3d/site/lsc-mutatris3d/` directory
with the `application/wasm` MIME type. Browser scores use local storage
when available. Private browsing and file URLs can limit persistence.

## 3D Pool

[pool.c](pool.c) ports the MXVK `examples/pool_demo` game to ls-C. It uses
the original table, ball meshes, cue, artwork and GLSL lighting. The build
converts the compressed triangle lists to OBJ and the shaders to SPIR-V
for Vulkan or GLSL ES 3.0 for WebGL. Matches use numbered balls with white stripe caps, faster cloth
deceleration and lower stroke speeds for positional play. Practice keeps
the demo's original colors, friction and power. Both use 60 Hz physics
with additional substeps for fast shots.

### MasterX desktop

Open **Launch > Games > 3D Pool** or click the 8-ball icon on the Dashboard.
The window opens at 1280 × 720. Resizing scales the menus and controls
and adjusts the camera to keep the table in view at the current zoom.

The [MasterX build scripts](../../../../README.md#mxvm-games-on-the-desktop-and-in-the-browser)
include Pool on Windows, macOS and Linux with MXVK enabled. Use Python 3.10+
and `glslc`. The game uses the artwork and icon from MXVK's `examples/pool_demo`.
For a manual desktop CMake configuration, enable `MASTERX_BUILD_POOL`, set
`MASTERX_POOL_DEMO_DIR` to that directory and `MASTERX_MXPARSER_ROOT` to the
MXParser SDK. Build the `MasterXPoolBytecode` target to rebuild only Pool.

The build runs `lsc2mxvm pool.c -o Pool.mxvm` followed by
`mxvmc Pool.mxvm --action translate --target bytecode -o Pool.mx`.
To play without the Dashboard, run `mxvmc --run Pool.mx` in
`examples/lsc/Pool` under the desktop build or installed resource directory.
Keep the adjacent `data` directory with the bytecode. The installed MXVM
needs its `cstd`, `lsc`, `std` and `mxvk` modules and the MXVK runtime.

For a [native desktop build](../../../../README.md#native-desktop-games),
the `MasterXPoolNative` target compiles the same IR through MXVM's C backend.
The Dashboard runs `bin/Pool` (`bin/Pool.exe` on Windows) with the same
`examples/lsc/Pool` working directory.

### WebAssembly

From the repository root, use a host MXVM build with `WITH_LSC=ON` and
`WITH_MXVK=ON`. Put `glslc` and `spirv-cross` on PATH. The first command uses
Python 3.10+ and reads the MXVK checkout without writing to it. Run the
second in an activated Emscripten environment with access to the same build
directory and the SDL2, SDL2_image (PNG) and SDL2_ttf ports.

```sh
python -B compiler/MXVM/examples/lsc/build_web.py --pool translate --host build/lsc-frontend --demo ../MXVK/examples/pool_demo
python3 -B compiler/MXVM/examples/lsc/build_web.py --pool wasm
```

Open `build/lsc-pool/3D-Pool.html` directly in a WebGL 2 browser. For hosting,
serve the entire `build/lsc-pool/site/lsc-pool/` directory with the
`application/wasm` MIME type for `.wasm`. It includes the ls-C source,
MXVM IR and license notices. For a local server, run
`python -m http.server 8000 --bind 127.0.0.1 --directory build/lsc-pool/site`
and open [3D Pool](http://127.0.0.1:8000/lsc-pool/).

Run the [resize, rules and computer checks](pool_checks.c) on the host with
`python -B compiler/MXVM/examples/lsc/build_web.py check-pool --host build/lsc-frontend`.
This compiles the game with a test entry point and runs it in the MXVM interpreter.

### Play an 8-ball match

* Click or press Enter to skip the intro. Choose 1 for the computer, 2 for
  two local players or 3 for solo practice. Start or Enter gives player
  one the first break. L starts an optional lag. Set power for each player
  in turn, then both balls roll together in straight lanes. Hit the far
  cushion once and stop closest to the starting cushion. The winner
  chooses who breaks. Subsequent racks alternate breaks.
* Drag or use the arrows to place the cue ball. Enter confirms. Start
  behind the yellow line on the break. G returns to placement before
  shooting when you have ball in hand.
* After the break, tap a ball and a pocket or use B to cycle eligible balls
  and 1–6 to select the numbered pocket. P cycles pockets. Enter accepts
  the displayed suggestion or your selection. F declares safety instead.
  C changes the call before charging.
* Move the mouse horizontally or use Left/Right to aim. Hold Space or the
  left mouse button to charge, then release to shoot. Up/Down fine-tune
  the angle. H lines up the direct contact point for the call, even if a
  ball blocks the path. The short green or red line predicts the first
  object's direction and warns about illegal first contact. On touchscreens,
  hold and drag toward a target, then lift to shoot. Pinch cancels a
  touch shot and adjusts zoom. Hold the Shoot button to keep the current aim.
* Right-drag to orbit and tilt. A/S orbit and W/E or the wheel zoom.
  Tap Rules or press I to pause and review the rules during a match.
  Click Menu to return to the menu. Esc quits on desktop and returns to
  the menu in the browser. Enter after a win continues the match.
  Rack wins are counted until you return to the menu.
* With a standard gamepad, South or Start advances menus. North opens scores.
  West/East change mode. On the call screen, West cycles balls, North cycles
  pockets, South confirms and East declares safety. The left stick aims or
  places, the right stick orbits and zooms, and South or East charges a
  shot or confirms placement.

### Match rules

The game follows [WPA Rules of Play, section 4](https://www.wpapool.com/wp-content/uploads/2026/01/2026.01.02-WPA-Rules.pdf#page=18)
for play on the table. Pocket a ball or drive four different object balls
to rails on the break. For an illegal break the opponent can accept the
layout, take the break or give it back. For an 8 on the break, the breaker
can spot it or re-break. A foul transfers that choice to the opponent
with placement behind the head string when spotting. Use the displayed
numbers or click to choose.

The table stays open after the break. A legal called pot assigns solids
or stripes and keeps the turn. Hit your group first, then pocket a ball
or reach a rail. Missed calls and safeties pass the turn. Scratches,
wrong first contact and other standard shot fouls give the opponent ball
in hand. If placement is restricted behind the line, cross the line before
hitting a ball behind it. T spots the nearest legal ball when all are behind it.
Clear your group before calling the 8. An early 8, an uncalled 8 or a foul
while sinking the 8 loses the rack. A scratch without sinking the 8 is a
standard foul.

The simulation keeps balls on the table and prevents out-of-turn play.
It does not model jump shots, cue-tip fouls, physical player conduct or
referee decisions. Six consecutive turns without a pot trigger a stalemate
warning. After six more such turns the original breaker re-breaks.

### Practice

* R racks the balls again. After a scratch, position the cue ball with the
  mouse or arrows and confirm with a click or Enter.
* Space at the menu shows the ten lowest practice shot counts.
  Clear the table to qualify for a score. Type up to 15 letters, digits,
  spaces, hyphens or underscores, or tap the on-screen keys. Enter saves,
  Backspace deletes and Esc cancels. Scores use local browser storage.
  File URLs and private browsing may limit persistence.

## Circuit Stack and Puzzle Drop

Circuit Stack and Puzzle Drop use the installed ls-C sources unchanged.
`lsc2mxvm` emits MXVM IR, `mxvmc --target generic` translates that IR to C,
and Emscripten links the generated code with the checked ls-C runtime.
The games run on a static HTTP server. Scores are local to the browser
and origin. Private browsing or disabled storage can limit them to one session.

### Build

Run from the MasterX_System root. Use a host build of this checkout with
`WITH_LSC=ON`, `WITH_MXVK=ON` and `WITH_GFX=ON`. Put SPIRV-Cross on PATH.
Pass the installed MasterX examples directory containing `graphics/puzzle-drop.c`,
`mxvk/circuit-stack.c` and the matching `mxvk/circuit-stack/` assets.

```sh
python compiler/MXVM/examples/lsc/build_web.py translate --host build/lsc-frontend --examples ../MasterX/examples
```

In an activated Emscripten environment, use the same working tree and build
directory. The two phases can run on Windows and WSL respectively. Set
`SDL3_WASM_PREFIX` to the SDL3 installation built for Emscripten, with
`include/SDL3` and `lib/libSDL3.a`. The Emscripten ports cache must contain
the required ports or be able to download them on first use.

```sh
python3 compiler/MXVM/examples/lsc/build_web.py wasm --parser ../MXParser --sdk "$SDL3_WASM_PREFIX"
python3 -m http.server 8000 --bind 127.0.0.1 --directory build/lsc-web/site
```

* [Circuit Stack](http://127.0.0.1:8000/lsc-circuit-stack/) uses WebGL 2,
  the MXVK browser backend, SDL2 image and font ports, the original texture
  layers and the SPIRV-Cross conversion of the field shader. Press Enter,
  then C to hold, Space to drop, and P to pause. Check the board, previews,
  landing guide and score. Esc saves a new best and exits.
* [Puzzle Drop](http://127.0.0.1:8000/lsc-puzzle-drop/) compiles
  `examples/graphics/graphics.cpp` directly from the external MXParser tree.
  The linker wraps `gfx_delay` to yield to the browser. Press 2 and Enter,
  then try A/S, Z/X and the arrows. At game over enter a name and press
  Enter. Reload and press H to verify the score.

The web adapter supplies only the fixed-signature cstd functions used here.
Both games have keyboard, touch and standard gamepad controls. The source
pages include downloadable copies of the original game and its MXVM IR.

## Update an existing gallery

Capture gameplay previews as `build/lsc-web/circuit-stack-play.png` and
`build/lsc-web/puzzle-drop-play.png`. Generate the gallery against an existing
MXVM demos index containing `<main class="grid">`.

```sh
python compiler/MXVM/examples/lsc/build_web.py gallery --index ../WASM_PORTS/index.html
```

This stages the new index and previews under `build/lsc-web/site`. Repeating
the step replaces the marked ls-C cards. Copy the two `lsc-*` directories
and the staged index into the gallery. Keep its other game directories.
Serve the gallery over HTTP with the `application/wasm` MIME type for Wasm.
Pass `--build DIR` before each subcommand to change the staging directory.
