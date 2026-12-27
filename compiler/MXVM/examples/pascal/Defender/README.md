# Defender for MXVM Pascal

Port of the MXVK Defender sample. The game has a scrolling, wraparound
playfield, a 3D ship and asteroids, three animated enemy sets, level waves,
a scanner, and the original intro artwork and audio.

- `DefenderWorld.pas` owns the fixed-step simulation, combat, and wave progression.
- `DefenderView.pas` draws the camera, models, rain, effects, and HUD through MXVK.
- `defender.pas` handles the game states, controls, console, and audio.

The effect shaders draw the starfield and particle bursts in batches. The
terrain and collision routines are adapted for the Pascal port. The intro
rain uses the bundled glyph atlas and a shader. The sample assets and their
licenses are included in this folder.

## Windows

The MasterX desktop build compiles and installs `Defender.mx` with its
assets when the MXVM tools and `glslc` are available. Launch it from
**Games → Defender** on the dashboard.

Build in a Visual Studio developer shell with the Vulkan SDK, Ninja, and
matching MXVM tools. Set `MXVM_HOST_LIBRARY_DIR` to the library directory
that contains MXVM's `modules/` folder.

```powershell
$source = 'compiler/MXVM/examples/pascal/Defender'
cmake -S $source -B "$source/build/native" -G Ninja -DCMAKE_BUILD_TYPE=Release -DDEFENDER_BUILD_WINDOWS=ON "-DMXVM_HOST_LIBRARY_DIR=C:/path/to/mxvm/lib"
cmake --build "$source/build/native"
```

To point at tools that are outside your PATH, set `MXX_EXECUTABLE` and
`MXVMC_EXECUTABLE` at configure time. Keep `data/` next to `Defender.exe`.
The game requires a Vulkan-capable GPU and the matching ls-MXVK runtime.
If necessary, set `MXVM_MXVK_LIBRARY` to the full runtime library path.

## WebAssembly

Build the assets with the same CMake source directory and
`DEFENDER_BUILD_WINDOWS=OFF` if you only need the web build. In an
Emscripten shell, use Linux MXVM tools if building in WSL and make
SPIRV-Cross available.

```sh
emcmake cmake -S compiler/MXVM/modules/mxvk_gl -B build/mxvk-gl -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DMXVK_GL_DEFENDER_ASSETS="$PWD/compiler/MXVM/examples/pascal/Defender/build/native"
cmake --build build/mxvk-gl --target defender
python3 -m http.server 8000 --bind 127.0.0.1 --directory build/mxvk-gl/defender
```

Open [Defender](http://127.0.0.1:8000/defender.html). Keep the HTML, JS,
WASM, and DATA files together when deploying. Touch devices show a D-pad
and action buttons in landscape. Fullscreen includes the controls.
Tap a control to unlock audio if the browser blocks autoplay.

## Controls

| Action | Keyboard | Gamepad |
| --- | --- | --- |
| Skip intro or restart | Enter or Space | South or Start |
| Thrust | Z | South or right trigger |
| Boost | D | North |
| Reverse | X | East |
| Move up or down | W or Up and Down | Left stick or D-pad up and down |
| Roll | A and S or Left and Right | Shoulder buttons |
| Fire | Space | West |
| Console, FPS, CRT | F3, F4, F8 | |
| Quit | Escape | Back |

The console accepts `restart`, `status`, `fps`, `crt`, and `quit`.

## Smoke check

In the staged asset directory, compile and run the headless simulation
and rendering check with the matching MXVM tools.

```sh
mxx -c DefenderWorld.pas DefenderView.pas DefenderCheck.pas
mxvmc DefenderCheck.mxvm
```
