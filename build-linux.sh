#!/usr/bin/env bash
set -euo pipefail

usage() {
  printf '%s\n' \
    "Usage: ${0##*/} [--install|--no-install] [--with-mxvk|--without-mxvk] [--native]" \
    "Use --native to compile the MXVM desktop games into native executables." \
    "Build MasterX with SDL3, MXCMD and ls-C using sibling MXLex and MXParser checkouts." \
    "Include MXVK when a sibling MXVK checkout is present; --with-mxvk requires it." \
    "Install MasterX, MXVM, and examples under ${MASTERX_INSTALL_PREFIX:-$HOME/.local} by default." \
    "Set MASTERX_BUILD_JOBS to change the default of 4 parallel build jobs."
}

install_masterx=true
mxvk_mode=auto
native_games=OFF
for option in "$@"; do
  case "$option" in
    --install) install_masterx=true ;;
    --no-install) install_masterx=false ;;
    --with-mxvk) mxvk_mode=on ;;
    --without-mxvk) mxvk_mode=off ;;
    --native) native_games=ON ;;
    -h|--help) usage; exit 0 ;;
    *) usage >&2; exit 2 ;;
  esac
done

project_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
mxlex_source="$project_dir/../MXLex"
mxparser_source="$project_dir/../MXParser"
mxvk_source="$project_dir/../MXVK"
build_root="$project_dir/build"
sdk_prefix="$build_root/linux-sdk"
masterx_build="$build_root/linux"
mxvm_source="$project_dir/compiler/MXVM"
mxvm_build="$build_root/linux-mxvm"
mutatris_build="$build_root/linux-mutatris-assets"
asteroids_build="$build_root/linux-asteroids-assets"
install_prefix="${MASTERX_INSTALL_PREFIX:-$HOME/.local}"
jobs="${MASTERX_BUILD_JOBS:-4}"

# The native launchers need the installed layout for game data and modules.
if [[ "$native_games" == ON && "$install_masterx" == false ]]; then
  install_prefix="$build_root/linux-native-stage"
fi

add_install_bin_to_path() {
  local bin_dir="$1"
  local path_line="export PATH=\"${bin_dir}:\$PATH\""
  local profiles=("$HOME/.profile")

  case "${SHELL##*/}" in
    bash) profiles+=("$HOME/.bashrc") ;;
    zsh) profiles+=("$HOME/.zprofile" "$HOME/.zshrc") ;;
  esac

  for profile in "${profiles[@]}"; do
    if ! grep -Fqx "$path_line" "$profile" 2>/dev/null; then
      printf '\n%s\n' "$path_line" >> "$profile"
    fi
  done
  printf 'Added %q to PATH in %s\n' "$bin_dir" "${profiles[*]}"
  printf 'For this shell, run: export PATH=%q:\$PATH\n' "$bin_dir"
}

for source_dir in "$mxlex_source" "$mxparser_source"; do
  if [[ ! -f "$source_dir/CMakeLists.txt" ]]; then
    printf 'Missing source checkout at %s\n' "$source_dir" >&2
    exit 1
  fi
done

with_mxvk=OFF
if [[ "$mxvk_mode" != off && -f "$mxvk_source/mxvk/include/mxvk/mxvk.hpp" ]]; then
  with_mxvk=ON
elif [[ "$mxvk_mode" == on ]]; then
  printf 'Missing MXVK source checkout at %s\n' "$mxvk_source" >&2
  exit 1
fi
printf 'MXVK module: %s\n' "$with_mxvk"

cmake -S "$mxlex_source" -B "$build_root/linux-mxlex" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF \
  -DCMAKE_INSTALL_PREFIX="$sdk_prefix" -DCMAKE_INSTALL_LIBDIR=lib
cmake --build "$build_root/linux-mxlex" --parallel "$jobs"
cmake --install "$build_root/linux-mxlex"

cmake -S "$mxparser_source" -B "$build_root/linux-mxparser" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF \
  -DCMAKE_INSTALL_PREFIX="$sdk_prefix" -DCMAKE_INSTALL_LIBDIR=lib \
  -DMXLex_DIR="$sdk_prefix/lib/cmake/MXLex" \
  -DWITH_NATIVE_MODULES=ON -DWITH_SDL3_DEMO=ON \
  -DWITH_CUDA=OFF \
  -DWITH_MXVK_DEMO="$with_mxvk" -DMXVK_SOURCE_DIR="$mxvk_source"
cmake --build "$build_root/linux-mxparser" --parallel "$jobs"
darkside_asset_dir=""
if [[ "$with_mxvk" == ON ]]; then
  cmake --build "$build_root/linux-mxparser" --parallel "$jobs" --target ls-mxvk-darkside-assets
  darkside_asset_dir="$build_root/linux-mxparser/darkside"
fi
cmake --install "$build_root/linux-mxparser"

mutatris_asset_dir=""
asteroids_asset_dir=""
if [[ "$with_mxvk" == ON ]]; then
  cmake -S "$mxvm_source/examples/mxvk/mutatris" -B "$mutatris_build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DMXVK_SOURCE_DIR="$mxvk_source" \
    -DCMAKE_PREFIX_PATH="$sdk_prefix"
  cmake --build "$mutatris_build" --parallel "$jobs"
  mutatris_asset_dir="$mutatris_build"

  cmake -S "$mxvm_source/src/frontend/pas/Asteroids" -B "$asteroids_build" -G Ninja \
    -DMXVK_SOURCE_DIR="$mxvk_source"
  cmake --build "$asteroids_build" --parallel "$jobs"
  asteroids_asset_dir="$asteroids_build"
fi

# In native mode the desktop builds SpaceRox from the staged Pascal units.
asteroids_bytecode="$with_mxvk"
if [[ "$native_games" == ON ]]; then
  asteroids_bytecode=OFF
fi
MXVK_ROOT="$sdk_prefix" cmake -S "$mxvm_source" -B "$mxvm_build" -G Ninja \
  -DWITH_LSC=ON -DCMAKE_PREFIX_PATH="$sdk_prefix" \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$install_prefix" \
  -DCMAKE_INSTALL_LIBDIR=lib -DWITH_SDL=ON -DBUILD_TESTING=OFF \
  -DWITH_MXVK="$with_mxvk" -DWITH_MUTATRIS="$with_mxvk" \
  -DWITH_ASTEROIDS="$asteroids_bytecode" \
  -DMXVM_MUTATRIS_ASSET_DIR="$mutatris_asset_dir" \
  -DMXVM_ASTEROIDS_ASSET_DIR="$asteroids_asset_dir"
cmake --build "$mxvm_build" --parallel "$jobs"
cmake --install "$mxvm_build"

cmake -S "$project_dir/system" -B "$masterx_build" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$install_prefix" \
  -DMASTERX_USE_SDL2=OFF -DMASTERX_LSC=ON -DWITH_MXCMD=ON \
  -DMASTERX_NATIVE_GAMES="$native_games" \
  -DMASTERX_NATIVE_MXVK="$with_mxvk" \
  -DMASTERX_MXPARSER_ROOT="$sdk_prefix" \
  -DMASTERX_LSC_EXECUTABLE="$sdk_prefix/bin/ls-c" \
  -DMASTERX_MXX_EXECUTABLE="$install_prefix/bin/mxx" \
  -DMASTERX_MXVMC_EXECUTABLE="$install_prefix/bin/mxvmc" \
  -DMASTERX_LSC2MXVM_EXECUTABLE="$install_prefix/bin/lsc2mxvm" \
  -DMASTERX_BUILD_POOL="$with_mxvk" -DMASTERX_POOL_DEMO_DIR="$mxvk_source/examples/pool_demo" \
  -DMASTERX_BUILD_MUTATRIS3D="$with_mxvk" \
  -DMASTERX_BUILD_ASTEROIDS3D="$with_mxvk" \
  -DMASTERX_BUILD_DEFENDER="$with_mxvk" \
  -DMASTERX_BUILD_BREAKOUT3D="$with_mxvk" \
  -DMASTERX_MUTATRIS_RESOURCE_DIR="$mutatris_asset_dir" \
  -DMASTERX_ASTEROIDS_ASSET_DIR="$asteroids_asset_dir" \
  -DMASTERX_DARKSIDE_ASSET_DIR="$darkside_asset_dir" \
  -DMASTERX_LSC_EXAMPLES_DIR="$mxparser_source/examples"
cmake --build "$masterx_build" --parallel "$jobs"

if "$install_masterx" || [[ "$native_games" == ON ]]; then
  cmake --install "$masterx_build"
  if "$install_masterx"; then
    desktop_file="$install_prefix/share/applications/MasterX_System.desktop"
    sed -i "s|^Exec=.*$|Exec=\"$install_prefix/bin/MasterX\"|" "$desktop_file"
    add_install_bin_to_path "$install_prefix/bin"
  fi
  printf 'Launch with %q --terminal\n' "$install_prefix/bin/MasterX"
else
  printf 'Launch with %q --terminal\n' "$masterx_build/MasterX"
fi
