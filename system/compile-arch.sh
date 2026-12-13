#!/bin/bash

sudo pacman -S --noconfirm --needed base-devel make cmake ninja git gdb sdl3 sdl3_ttf zlib libpng libglvnd
mkdir -p build && cd build
cmake .. -G "Ninja" && ninja && sudo ninja install



