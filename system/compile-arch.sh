#!/usr/bin/env bash
set -euo pipefail

source_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
build_dir="$source_dir/build"

sudo pacman -S --noconfirm --needed base-devel make cmake ninja git gdb sdl3 sdl3_ttf zlib libpng libglvnd
cmake -S "$source_dir" -B "$build_dir" -G Ninja "$@"
cmake --build "$build_dir"
sudo cmake --install "$build_dir"
