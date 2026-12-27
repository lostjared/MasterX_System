# Breakout 3D for MXVM Pascal

Port of the MXVK Vulkan demo. It includes the rotating intro cube, animated
backgrounds, 55 textured bricks, three tries, and the sample's music and
sound effects. Clear the board to return to the intro.

- `BreakoutBoard.pas` handles collisions, score, and round state.
- `BreakoutDisplay.pas` loads the assets and renders the intro, board, and HUD.
- `breakout3d.pas` runs the game loop, reads input, and plays audio.

The assets and their license notices are bundled. The cube and brick OBJ files
use the geometry from the sample's cube model. The board shader uses orthographic
projection during play and the original perspective for the intro.

## Controls

| Action | Keyboard and pointer | Gamepad |
| --- | --- | --- |
| Start or launch | Enter, Space, or left click | South or Start |
| Move paddle | Left/Right, H/L, or drag | Left stick or D-pad |
| Rotate board | W/A/S/D | Right stick |
| Zoom | Page Up/Down | Right/left shoulder |
| Reset view | Q | North |
| View presets | 1/2/3 | |
| Restart round | R | East |
| Return to intro | Backspace | Back |
| Quit | Escape | |

On the game-over screen, press Enter to return to the intro. The WebAssembly
version offers on-screen paddle, launch, tilt, turn, and view reset controls in landscape on touch
devices, plus a fullscreen button.

## Windows

Build in an MSVC developer shell with Ninja, the Vulkan SDK, and matching MXVM
tools on PATH. Set `MXVM_HOST_LIBRARY_DIR` to the MXVM library directory that
contains `modules/`.

```powershell
$game = 'compiler/MXVM/examples/pascal/Breakout3D'
cmake -S $game -B "$game/build/native" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBREAKOUT3D_BUILD_WINDOWS=ON "-DMXVM_HOST_LIBRARY_DIR=C:/path/to/mxvm/lib" "-DBREAKOUT3D_MXVK_RUNTIME=C:/path/to/installed/ls-mxvk.dll"
cmake --build "$game/build/native"
```

Use `BREAKOUT3D_MXVK_RUNTIME` to deploy ls-MXVK and its DLL dependencies beside
the executable for Explorer launches. Choose the DLL from an installation
that already includes its dependencies. Keep the deployed DLLs and `data/`
beside `Breakout3D.exe`. When building MasterX, the desktop build packages
`Breakout3D.mx` and its assets. Open
**Games → Breakout 3D** on the dashboard.

## WebAssembly

Build the assets once with the CMake project above. A Linux or WebAssembly-only
build can omit `BREAKOUT3D_BUILD_WINDOWS`. In an Emscripten shell with
SPIRV-Cross and the host MXVM tools available, run:

```sh
game=compiler/MXVM/examples/pascal/Breakout3D
emcmake cmake -S compiler/MXVM/modules/mxvk_gl -B build/mxvk-gl -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DMXVK_GL_BREAKOUT3D_ASSETS="$PWD/$game/build/native"
cmake --build build/mxvk-gl --target breakout3d
python3 -m http.server 8000 --bind 127.0.0.1 --directory build/mxvk-gl/breakout3d
```

Open [Breakout 3D](http://127.0.0.1:8000/breakout3d.html). Keep the HTML, JS,
WASM, DATA, and license files together when deploying.
