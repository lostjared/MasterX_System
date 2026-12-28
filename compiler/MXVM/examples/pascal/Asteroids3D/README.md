# Asteroids 3D for MXVM Pascal

This port uses the ship, three asteroid meshes, textures, font, shaders, and
audio from the sibling MXVK Asteroids3D example. `AsteroidsFlight.pas` provides
vector math and shared types, `AsteroidsRound.pas` owns the 60 Hz simulation,
`AsteroidsCamera.pas` handles the chase and cockpit cameras and projects the
cannon sight, and `AsteroidsDisplay.pas` draws the scene and HUD. `asteroids3d.pas` handles
input, audio, and the console. The flight model includes automatic return
to the asteroid field, split rocks, a burst cannon, five lives, and
a 270-second round.

## Vulkan

Build MXVM from this checkout with `WITH_MXVK=ON` and put the matching
`mxx` and `mxvmc` on your PATH. Put the Vulkan SDK's `glslc` on your PATH,
then run these commands from the repository root.

```sh
cmake -S compiler/MXVM/examples/pascal/Asteroids3D -B build/asteroids3d-pascal -G Ninja
cmake --build build/asteroids3d-pascal
cd build/asteroids3d-pascal
mxx -c AsteroidsFlight.pas AsteroidsRound.pas AsteroidsCamera.pas AsteroidsDisplay.pas asteroids3d.pas
mxvmc Asteroids3D.mxvm
```

The example includes its game assets. CMake copies them from the source
`data/` directory and compiles the shaders into the build's `data/`
directory. You can stage the assets with just this example directory,
CMake, and `glslc`.

Run the interpreter from the build directory so it can find `data/`. For
Vulkan, install the matching ls-MXVK runtime and point `MXVM_MXVK_LIBRARY`
at its shared library if it is outside the loader's search paths. Audio
playback requires a runtime built with mixer support.

To check the camera, projection and rendering on a headless Vulkan device,
run the following commands in the staging directory after compiling the units.
The check writes `intro.png`, `chase.png`, `cockpit.png` and `turn.png` there.

```sh
mxx -c AsteroidsCheck.pas
mxvmc AsteroidsCheck.mxvm
```

### Windows desktop executable

In a Visual Studio developer shell with the MSVC builds of `mxx` and
`mxvmc` on your PATH, enable the Windows target. Set
`MXVM_HOST_LIBRARY_DIR` to the directory containing MXVM's `modules`
directory and its static libraries.

```powershell
cmake -S compiler/MXVM/examples/pascal/Asteroids3D -B build/asteroids3d-pascal -G Ninja -DASTEROIDS3D_BUILD_WINDOWS=ON "-DMXVM_HOST_LIBRARY_DIR=C:/path/to/mxvm/lib"
cmake --build build/asteroids3d-pascal --target Asteroids3D
```

Open `Asteroids3D.exe` from the build directory. It has an embedded asteroid
icon and starts without a console window. The in-game F3 console is available.
When copying the executable to another Windows computer, keep the built
`data/` directory beside it and provide the ls-MXVK runtime there.

On Linux or macOS, compile a native executable with
`mxvmc Asteroids3D.mxvm --action compile --target generic`.

### MasterX desktop

The MasterX desktop build uses `mxx`, `mxvmc`, and `glslc` to build and
install `examples/pascal/Asteroids3D/Asteroids3D.mx` and its `data/`
directory. Open **Asteroids 3D** in the desktop's Games category to run it
through MXVM. The game needs the ls-MXVK runtime, as does Space Rox.

## WebGL

Build the assets using the Vulkan instructions above. In a shell with the
Emscripten SDK activated and host MXVM tools and SPIRV-Cross on the PATH,
run these commands from the repository root.

```sh
emcmake cmake -S compiler/MXVM/modules/mxvk_gl -B build/mxvk-gl -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DMXVK_GL_ASTEROIDS3D_ASSETS="$PWD/build/asteroids3d-pascal"
cmake --build build/mxvk-gl --target asteroids3d
python3 -m http.server 8000 --bind 127.0.0.1 --directory build/mxvk-gl
```

Open [Asteroids 3D](http://127.0.0.1:8000/asteroids3d/asteroids3d.html) and
let the intro fade into the loading screen, or press Enter or Space to skip
the intro. Use tools built for the Emscripten host, for example Linux
`mxx` and `mxvmc` when running in WSL. For tools in an uninstalled build,
set `MXX_EXECUTABLE`, `MXVMC_EXECUTABLE`, and `MXVM_HOST_LIBRARY_DIR` at configure time.

## Controls

| Action | Keyboard and mouse | Gamepad |
| --- | --- | --- |
| Skip intro | Enter or Space | South |
| Restart from the end screen | Space, Enter or keypad Enter | South or Start |
| Restart during flight | Console command `restart` | East |
| Randomize the field during flight | Enter | |
| Steer | WASD or arrow keys | Left stick |
| Boost / brake | E / Q | Left / right shoulder or D-pad Up / Down |
| Fire | Space or left mouse button | South or right trigger |
| Toggle debug HUD | F1 | West |
| Invert pitch | F2 | North |
| Console | F3 | |
| Toggle mouse look | F5 | |
| Toggle chase and first-person views | F7 | |
| Toggle CRT filter | F8 | |
| Quit | Escape | Back |

Drag the left thumbstick to steer on touchscreens. Push farther for sharper
turns. Hold **Fire** with the other thumb to shoot while steering. Tap **Fire**
to skip the intro or restart from the end screen. **Boost** and **Brake**
change speed while held. Release them to return to cruising speed.

With a mouse, hold the left button to shoot and drag from the press point to
steer. The ship banks into turns and levels its wings when you let go. On a
gamepad, the right stick can also bank the ship and aim vertically. D-pad
Left and Right turn the ship.

In mouse-look mode, move the pointer over the game to steer, use W and S
for throttle, A and D to bank, and left-click to fire. Hold fire for continuous five-shot bursts.
Missed shots fade during their last half-second and expire after three seconds.

The console pauses flight. Use `status`, `intro`,
`play`, `restart`, `debug`, `controls` (invert pitch), `input` (mouse look),
`camera`, `crt`, `about`, or `quit`. The red sight turns blue when an
asteroid is in range along the firing line.

## Rendering and assets

The models, textures, intro, music, and cannon sound come from MXVK's
Asteroids 3D example. The impact and crash sounds come from its Defender
example. The intro uses the MXVK distortion shader and a GPU implementation
of the red rain. The `data/rain.png` atlas contains the 55 half-width
katakana glyphs from MXVK's Rain sample, rendered with Noto Sans CJK Bold
at 22 px. The asset build stages the MXVK, Hack, and Noto license notices.

The star and exhaust shaders use generated triangle meshes to draw the
22,000 stars and two 40-segment flame cones in one draw each. The star
field wraps around the camera. The rain and stars use different random
sequences from the C++ sample. Ship and asteroid explosions each use four waves of 300 particles, with up
to five bursts active at once. The GPU animates each wave from its spawn
position, age and seed.
The 14 asteroid model handles allow each of the seven rocks to split while
keeping a separate transform for every visible fragment.
