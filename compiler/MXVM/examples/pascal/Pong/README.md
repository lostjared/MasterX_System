# Pong for MXVM Pascal

This port of the MXVK Pong example plays a continuous match against a computer
opponent. It uses the original paddle and ball geometry, textures, font, and
hit sound. Vulkan and WebGL share the Pascal match logic and shaders.

- `PongBoard.pas` handles ball physics, paddle collisions, the opponent, and scoring.
- `PongView.pas` renders the 3D court, stars, wireframes, HUD, and 35-spark hit bursts.
- `pong.pas` runs the main loop and handles input and audio.

| Input | Action |
| --- | --- |
| Up / Down, pointer motion, or left stick and D-pad | Move the blue paddle |
| W / A / S / D, pointer drag, or right stick | Rotate the view |
| Page Up / Page Down, wheel, shoulders, or triggers | Zoom |
| Q / Enter | Reset rotation / reset rotation and zoom (gamepad South) |
| Space or gamepad West | Toggle wireframe |
| R or gamepad Start | Reset scores and restart the match |
| Escape or gamepad Back | Quit |

The browser page adds touch buttons for the paddle, match reset, camera reset,
wireframe, and quit, plus a fullscreen button. Tap or press a key to enable
browser audio.

## Build

All asset paths are relative to the game directory. Use the included `data/`
and Vulkan shader sources. The original `cube.mxmod` is included alongside its
OBJ conversion.
The asset build generates billboard meshes for 30,000 twinkling stars and
35 particles per paddle hit. Both renderers use the same meshes.

### Match regression test

From this directory with the MXVM tools on PATH, run the following in a
scratch copy of the two Pascal files to keep generated files out of the source tree.

```sh
mxx -c PongBoard.pas PongCheck.pas
mxvmc PongCheck.mxvm --action translate --target bytecode -o PongCheck.mx
mxvmc --run PongCheck.mx
```

The test follows the ball for 3,000 frames with frame times up to 100 ms,
checks rebounds at both paddle faces, then verifies a miss and a match reset.

### Windows native

From a Visual Studio developer shell in this directory, put `mxx`, `mxvmc`, and
`glslc` on PATH. Set `MXVM_HOST_LIBRARY_DIR` to the MSVC MXVM library directory
that contains `modules/`. Supply a working Vulkan MXVK runtime with
`PONG_MXVK_RUNTIME` to copy the DLL and its dependencies alongside the executable.

```powershell
cmake -S . -B build/native -G Ninja -DCMAKE_BUILD_TYPE=Release -DPONG_BUILD_WINDOWS=ON `
  "-DMXVM_HOST_LIBRARY_DIR=$env:MXVM_HOST_LIBRARY_DIR" "-DPONG_MXVK_RUNTIME=$env:PONG_MXVK_RUNTIME"
cmake --build build/native
```

Run `build/native/Pong.exe`. The application finds its assets next to the executable.

### WebAssembly

Build the assets with the host Vulkan SDK, then configure `mxvk_gl` with a
sourced Emscripten environment and host builds of `mxx`, `mxvmc`, and
`spirv-cross`. Run these commands from the Pong directory.

```sh
cmake -S . -B build/assets -G Ninja
cmake --build build/assets
emcmake cmake -S ../../../modules/mxvk_gl -B build/webgl -G Ninja \
  -DMXVK_GL_PONG_ASSETS="$PWD/build/assets"
cmake --build build/webgl --target pong
```

Serve `build/webgl/pong` over HTTP and open `pong.html`. Keep the HTML,
JavaScript, Wasm, and data files in the same directory.

### MasterX desktop

Build `MasterXPongBytecode` from the configured MasterX build. A full MasterX
install packages `Pong.mx`, game data, and the Games menu entry. A staging install
of the `Pong` component is also available for testing the bytecode and assets.
