# Space Rox for MXVM Pascal

Space Rox is the MXVM Pascal port of the MXVK Asteroids example. It uses the
original font and sprite vertex shader. The 640 x 360 playfield scales to the
window. The driver is `asteroids.pas`. `SpaceRoxGame.pas` owns the simulation
and `SpaceRoxView.pas` draws the game and its screens through MXVK.

## Build and run

Build and install MXVM with `WITH_MXVK=ON` from this checkout so both the Pascal
compiler and the MXVK module include the required bridge calls. Put its
`mxx` and `mxvmc` on your PATH. From the MasterX_System root, stage the Pascal
sources and assets from your MXVK checkout. Put the Vulkan SDK `glslc` on
your PATH to build the fragment shader, then compile and run:

```powershell
cmake -S compiler/MXVM/src/frontend/pas/Asteroids -B build/asteroids-pascal -G Ninja -DMXVK_SOURCE_DIR=C:/acmx/MXVK
cmake --build build/asteroids-pascal
cd build/asteroids-pascal
mxx -c SpaceRoxGame.pas SpaceRoxView.pas asteroids.pas
mxvmc Asteroids.mxvm
```

Run from the staging directory so the game can find `data/`. The bridge loads
the ls-MXVK shared library at runtime. Set `MXVM_MXVK_LIBRARY` to the full path
to that library if it is outside the default loader paths. The runtime also
needs Vulkan and its SDL libraries.

To package the game as bytecode, run
`mxvmc Asteroids.mxvm --action translate --target bytecode`, then
`mxvmc --run Asteroids.mx` from the same directory.

## Controls

| Action | Keyboard | Gamepad |
| --- | --- | --- |
| Rotate | Left / Right | Left stick or D-pad left / right |
| Thrust | Up | Left stick or D-pad up |
| Fire | Space | South button or right trigger |
| Restart at game over | Space | South button or Start |
| Quit | Escape | Start during play |

Holding fire overheats the ship. Release fire for three uninterrupted seconds
to cool the cannon. Pressing fire while the ship is red resets the cooldown.
Clearing smaller rocks earns more points, and losing a ship starts a new
launch countdown until all three lives are gone.
