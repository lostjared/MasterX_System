# ls-C browser games

Circuit Stack and Puzzle Drop use the installed ls-C sources unchanged.
`lsc2mxvm` emits MXVM IR, `mxvmc --target generic` translates that IR to C,
and Emscripten links the generated code with the checked ls-C runtime.
The games run on a static HTTP server. Scores are local to the browser
and origin. Private browsing or disabled storage can limit them to one session.

## Build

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
