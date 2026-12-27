# mxvk_gl

`mxvk_gl` implements the MXVM `mxvk_*` C ABI using OpenGL ES 3.0 through
Emscripten and WebGL 2. Link it with C applications or with portable C emitted
by MXVM. Pascal programs keep their existing MXVK calls and asset paths.

## Browser examples {#mxvk_gl_build}

Activate the Emscripten SDK and put the host `mxx`, `mxvmc` and
`spirv-cross` tools on your PATH. The host MXVM build needs the MXVK module
declarations. Configure it with `-DWITH_MXVK=ON` when building the host tools
from this checkout. SPIRV-Cross is available in the Vulkan SDK and as a
standalone host tool. From the repository root, run

```sh
emcmake cmake -S compiler/MXVM/modules/mxvk_gl -B build/mxvk-gl -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/mxvk-gl
python -m http.server 8000 --bind 127.0.0.1 --directory build/mxvk-gl
```

For tools in an uninstalled host build, set `MXX_EXECUTABLE` and
`MXVMC_EXECUTABLE` to their paths and `MXVM_HOST_LIBRARY_DIR` to the host
build directory containing `modules/`. Set `SPIRV_CROSS_EXECUTABLE` if
CMake needs the full path to the converter. Use tools for the same host as
Emscripten, for example Linux tools when building in WSL.

Open [Dark Side](http://127.0.0.1:8000/darkside/darkside.html) or
[Mutatris](http://127.0.0.1:8000/mutatris/mutatris.html). Each page starts
automatically and fits the game to the viewport with black bars as needed.
Touch devices show a D-pad and action buttons. Select **Fullscreen** to
expand the game and controller together. Browsers may wait for your first
interaction before playing sound. Keep each page with its `.js`, `.wasm`,
and `.data` files when deploying it.

In Dark Side, drag or use the arrows to orbit the prism and use the mouse
wheel or the minus and equals keys to zoom. The touch controller provides
the same orbit and zoom controls.

To also build Space Rox, stage its assets using the
[Asteroids instructions](../../src/frontend/pas/Asteroids/README.md) and
pass `-DMXVK_GL_ASTEROIDS_ASSETS=/path/to/asteroids-pascal` to the browser
configure command. Open [Space Rox](http://127.0.0.1:8000/asteroids/asteroids.html).

For each additional game, follow its guide to stage the assets. Pass
`-D<option>=<absolute path>` to `emcmake cmake`, pointing to the build
directory **containing** `data/`. You can enable several games together.

| Asset guide | CMake option | Browser page |
| --- | --- | --- |
| [Asteroids 3D](../../examples/pascal/Asteroids3D/README.md) | `MXVK_GL_ASTEROIDS3D_ASSETS` | [Open Asteroids 3D](http://127.0.0.1:8000/asteroids3d/asteroids3d.html) |
| [Defender](../../examples/pascal/Defender/README.md) | `MXVK_GL_DEFENDER_ASSETS` | [Open Defender](http://127.0.0.1:8000/defender/defender.html) |
| [Breakout 3D](../../examples/pascal/Breakout3D/README.md) | `MXVK_GL_BREAKOUT3D_ASSETS` | [Open Breakout 3D](http://127.0.0.1:8000/breakout3d/breakout3d.html) |
| [Tetris 3D](../../examples/pascal/Tetris3D/README.md) | `MXVK_GL_TETRIS3D_ASSETS` | [Open Tetris 3D](http://127.0.0.1:8000/tetris3d/tetris3d.html) |
| [Pong](../../examples/pascal/Pong/README.md) | `MXVK_GL_PONG_ASSETS` | [Open Pong](http://127.0.0.1:8000/pong/pong.html) |

## Link another app

Add this directory to an Emscripten CMake project and link the `mxvk_gl`
target. It exposes the shared `mxvk.h` and carries the Emscripten SDL2,
WebGL 2, and Asyncify link flags. For MXVM-generated C, also link
`mxvk_gl_mxvm_runtime` for the `std`, `io`, and `string` functions and
compile the generated C for each Pascal unit.

```cmake
add_subdirectory(path/to/compiler/MXVM/modules/mxvk_gl mxvk_gl)
add_executable(my_app my_app.c)
target_link_libraries(my_app PRIVATE mxvk_gl mxvk_gl_mxvm_runtime)
set_target_properties(my_app PROPERTIES SUFFIX ".html" LINKER_LANGUAGE CXX)
target_link_options(my_app PRIVATE "SHELL:--preload-file \"${CMAKE_CURRENT_SOURCE_DIR}/data@/data\"")
```

In a standalone configure, use `-DMXVK_GL_BUILD_EXAMPLES=OFF` to build just
the libraries. Use an HTML shell with an Emscripten canvas with ID `canvas`.
`mxvk_present` and `mxvk_delay` yield through Asyncify so existing blocking
game loops can let the browser display frames and process input.

For native GLSL ES shaders, pass the source path directly. For an existing
`example.frag.spv` path, package an `example.frag.spv.gles` sidecar created
at build time. For example

```sh
spirv-cross example.frag.spv --es --version 300 --glsl-emit-push-constant-as-ubo --output example.frag.spv.gles
```

Use `--flip-vert-y` when converting a Vulkan 2D sprite vertex shader that
maps top-left pixel coordinates to clip space. Match varying names between
stages with `--rename-interface-variable` if the Vulkan stages were linked
only by location. Sprites and post-processing shaders receive eight floats
for screen size, sprite rectangle, effects enable, and rotation, followed by
a four-float parameter vector. Models receive model, view, and projection
matrices followed by four parameters. The backend binds the image or scene
texture on unit zero. Custom 3D billboard shaders receive the view and
projection matrices in `CameraUBO` and the MXVK billboard push constants in
`Sprite3DPushConstants`. Convert the billboard shaders with
`--glsl-emit-push-constant-as-ubo`.

The browser backend supports sprites, PNG, TrueType text, single-pass
post-processing, 3D billboards, OBJ meshes, keyboard, mouse, SDL gamepads,
OGG/WAV audio through Web Audio, and the in-app command console. Audio
format support depends on the browser. Browsers that block autoplay start
sound after a keyboard or pointer gesture. OBJ models can use a plain
texture manifest with one PNG path per line. The OBJ's MTL material order
selects the corresponding texture. Drawing follows call order.
Native capture and recording, CUDA, texture layers and video history,
and console evaluation are unsupported. Reload the page to recover from
WebGL context loss.
