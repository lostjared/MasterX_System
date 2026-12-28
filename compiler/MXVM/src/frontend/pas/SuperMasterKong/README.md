# SuperMasterKong for MXVM Pascal

SuperMasterKong is a platform game by Jared Bruni. The Pascal port uses the
original sprites and nine levels, with SDL3 for gameplay and SDL_ttf for text.

## Build and run

Build and install MXVM with `WITH_SDL=ON` and put `mxx` and `mxvmc` on your
PATH. From this example directory, run:

```sh
cmake -S . -B build
cmake --build build --target run
```

For an MXVM build tree, set the CMake cache entries `MXX_EXECUTABLE`,
`MXVMC_EXECUTABLE`, and `MXVM_MODULE_ROOT`. The module root contains the
`modules/` directory. On Windows, put the MXVM and SDL runtime DLL directories
on PATH.

CMake stages the assets in the build directory. The game starts from the
bundled score table and saves new high scores to `build/scores.dat` in the
original binary format.

## Controls

| Action | Key |
| --- | --- |
| Choose a menu item | Up / Down |
| Confirm or continue | Enter |
| Move | Left / Right |
| Jump | A |
| Shoot | S |
| Quit | Escape |

Use the D-pad or left stick for menus and movement. Start confirms, South
jumps, East shoots and Back erases the last character during name entry.

## Source units

- `SuperMasterKong.pas` runs the SDL event loop.
- `KongGame.pas` handles gameplay and level progression.
- `KongMenus.pas` handles the title, credits, and high-score screens.
- `KongVideo.pas` loads sprites and draws through the SDL and SDL_ttf bindings.
- `KongFiles.pas` reads the legacy level files and reads and writes high scores.

The game is distributed under the [GNU GPL version 3](LICENSE). The bundled
Hack font has [its own license](assets/Hack-LICENSE.txt).
