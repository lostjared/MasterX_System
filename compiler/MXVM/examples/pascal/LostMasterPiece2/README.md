# LostMasterPiece2 for MXVM Pascal

Line up three like blocks vertically, horizontally or diagonally. Each group
counts as one clear and scores one point. A fourth block adds ten points.
Every five clears the background switches to another of 25 effects.

The Pascal port uses artwork, converted cube geometry and adapted
GLSL effects from the LostMasterPiece2 project. The source shader name is
listed at the top of each effect file. The interface uses Hack from
`data/font.ttf`. The build includes its license in `Hack-LICENSE.txt`.

## Playing

Press a key or tap to skip the intro and again to start. Move left, right
or down with the arrows. Up cycles colors, Space turns the piece, and
Enter drops it. Swipe left or right to move, up to cycle, down to turn,
or double tap to drop. The browser adds landscape controls and fullscreen.
Use the D-pad, South to drop and East to turn on a connected controller.

W/S tilt, A/D turn, Z/X roll, +/- zoom and Q resets the view.
Escape returns to the title during play and exits from the title.

## Building

Run these commands in this directory with CMake, Ninja, glslc, mxx and
mxvmc on PATH. For the Windows GUI build use an MSVC developer shell and
set MXVM_HOST_LIBRARY_DIR to the MXVM build containing modules/ and
MXVK_RUNTIME to the full path to ls-mxvk.dll.

```powershell
cmake -S . -B build/native -G Ninja -DCMAKE_BUILD_TYPE=Release -DLOSTMASTERPIECE2_BUILD_WINDOWS=ON "-DMXVM_HOST_LIBRARY_DIR=$env:MXVM_HOST_LIBRARY_DIR" "-DLOSTMASTERPIECE2_MXVK_RUNTIME=$env:MXVK_RUNTIME"
cmake --build build/native
```

For the browser, activate Emscripten with host tools and spirv-cross on PATH.

```sh
cmake -S . -B build/assets -G Ninja
cmake --build build/assets
emcmake cmake -S ../../../modules/mxvk_gl -B build/webgl -G Ninja -DMXVK_GL_LOSTMASTERPIECE2_ASSETS="$PWD/build/assets"
cmake --build build/webgl --target lostmasterpiece2
```

Serve build/webgl/lostmasterpiece2 over HTTP and open lostmasterpiece2.html.
Keep its JS, WASM and data files together.

The MasterX target MasterXLostMasterPiece2Bytecode builds the Games menu
program. The desktop installation includes its data directory. Run the
following in a scratch copy of the board unit and test to check game rules.

```sh
mxx -c LostBoard.pas LostCheck.pas
mxvmc LostCheck.mxvm --action translate --target bytecode -o LostCheck.mx
mxvmc --run LostCheck.mx
```
