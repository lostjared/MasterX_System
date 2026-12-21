# Mutatris for MXVM Pascal

This port uses the MXVM `mxvk` module and the original Mutatris images, font,
audio and shaders from the MXVK checkout. The Pascal code implements four
rotating playfields, matches across their visible boundaries, cascade gravity,
the center-seam bonus and the three difficulty levels.

Build MXVM with `WITH_MXVK=ON` and put the matching `mxx` and `mxvmc` on your
PATH. The asset build takes the original MXVK checkout path and uses
`glslc` from the Vulkan SDK to compile the background effects and CRT shader.
The asset build also needs a C compiler, SDL 3.4 or newer and SDL3_ttf.
It renders the static menu labels from the original font into two transparent
overlays so multiple type sizes can appear in the same frame. Keep the SDL
libraries on PATH when building on Windows. From the MasterX_System root:

```powershell
cmake -S compiler/MXVM/examples/mxvk/mutatris -B build/mutatris-pascal -G Ninja -DMXVK_SOURCE_DIR=C:/acmx/MXVK
cmake --build build/mutatris-pascal
cd build/mutatris-pascal
mxx -c MutatrisAssets.pas mutatris.pas
mxvmc Mutatris.mxvm
```

Run from this directory so the game can find `data/` and `shaders/`.
Use `MXVM_MXVK_LIBRARY` to specify the full path to the ls-MXVK shared library
if the loader cannot find it. Music and sound effects require an ls-MXVK runtime
built with mixer support.

To package the Pascal IR into a single file:

```powershell
mxvmc Mutatris.mxvm --action translate --target bytecode
mxvmc --run Mutatris.mx
```

To build a native executable through the generic C backend, use
`mxvmc Mutatris.mxvm --action compile --target generic`. Add `--vc` for an
MSVC build in a Visual Studio developer shell.

Enter or Space advances the menus. On the difficulty screen, Left and Right
select difficulty. The mouse highlights Easy, Medium, or Hard when it moves
over the choices. Click a choice to select it, then click Press Space to start.
Enter or Space also starts the selected difficulty. In play,
the arrows move relative to the highlighted board. W cycles colors, A or Space
rotates the piece, and S hard-drops it. Escape returns to difficulty selection
or exits from the menus. F3 opens the compact console, where `switch_shader` changes the
background. F8 toggles the CRT effect. A gamepad can also navigate the menus and
control the active piece.
