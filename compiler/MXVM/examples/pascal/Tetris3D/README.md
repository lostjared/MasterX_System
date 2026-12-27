# MXVK Tetris 3D for MXVM Pascal

This single-player port of the MXVK example uses separate units for game rules
(`TetrisBoard.pas`) and rendering (`TetrisView.pas`). The main program handles
input, screens, and the best score. The source folder contains the models,
textures, shaders, font, and license notices. The animated intro runs once at startup and fades to the menu after five seconds.
Press Enter or Space to skip it. New Game and restart go straight to the board.
The sample music loops during play. Browsers may need a tap or keypress to start audio.

Use the arrow keys to move or rotate, **Z** to hard drop, **R** to restart,
and **Esc** to return to the menu. **W/A/S/D** tilt and turn, **Q/E** roll,
and **Page Up/Down** zoom. A gamepad can use the left stick or D-pad to
move, South to rotate, East to drop, and the right stick to turn the view.
The browser page offers landscape touch controls and a fullscreen button.

The port currently saves one best score in `tetris-score.dat`. The browser
uses Emscripten's session filesystem. The port supports single-player games.

## MasterX System

Build MasterX with the MXVM tools and Vulkan shader compiler available.
The `MasterXTetris3DBytecode` target generates the game. The installation
places it under `examples/pascal/Tetris3D`. Open **Games â†’ Tetris 3D**.

## Native Windows

From an MSVC developer shell with Ninja, the Vulkan SDK and matching MXVM
tools available:

```powershell
$game = "compiler/MXVM/examples/pascal/Tetris3D"
cmake -S $game -B "$game/build/native" -G Ninja -DCMAKE_BUILD_TYPE=Release -DTETRIS3D_BUILD_WINDOWS=ON "-DMXVM_HOST_LIBRARY_DIR=C:/path/to/mxvm/lib" "-DTETRIS3D_MXVK_RUNTIME=C:/path/to/ls-mxvk.dll"
cmake --build "$game/build/native"
```

Keep the deployed DLLs and `data/` beside `Tetris3D.exe`. The launcher
uses its own directory for assets and saves.

## WebAssembly

Stage the assets with CMake, then build in an Emscripten shell with
SPIRV-Cross and the host MXVM tools available:

```sh
game=compiler/MXVM/examples/pascal/Tetris3D
cmake -S "$game" -B build/tetris3d-assets -G Ninja
cmake --build build/tetris3d-assets
emcmake cmake -S compiler/MXVM/modules/mxvk_gl -B build/mxvk-gl -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DMXVK_GL_TETRIS3D_ASSETS="$PWD/build/tetris3d-assets"
cmake --build build/mxvk-gl --target tetris3d
python3 -m http.server 8000 --bind 127.0.0.1 --directory build/mxvk-gl/tetris3d
```

Open [Tetris 3D](http://127.0.0.1:8000/tetris3d.html). Deploy the HTML, JS,
WASM, DATA, and license files together.
