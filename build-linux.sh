#!/usr/bin/env bash
set -euo pipefail

usage() {
  printf '%s\n' \
    "Usage: ${0##*/} [--install]" \
    "Build MasterX with SDL3 and ls-C using sibling MXLex and MXParser checkouts." \
    "Pass --install to install MasterX under ${MASTERX_INSTALL_PREFIX:-$HOME/.local}." \
    "Set MASTERX_BUILD_JOBS to change the default of 4 parallel build jobs."
}

install_masterx=false
for option in "$@"; do
  case "$option" in
    --install) install_masterx=true ;;
    -h|--help) usage; exit 0 ;;
    *) usage >&2; exit 2 ;;
  esac
done

project_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
mxlex_source="$project_dir/../MXLex"
mxparser_source="$project_dir/../MXParser"
build_root="$project_dir/build"
sdk_prefix="$build_root/linux-sdk"
masterx_build="$build_root/linux"
install_prefix="${MASTERX_INSTALL_PREFIX:-$HOME/.local}"
jobs="${MASTERX_BUILD_JOBS:-4}"

for source_dir in "$mxlex_source" "$mxparser_source"; do
  if [[ ! -f "$source_dir/CMakeLists.txt" ]]; then
    printf 'Missing source checkout at %s\n' "$source_dir" >&2
    exit 1
  fi
done

cmake -S "$mxlex_source" -B "$build_root/linux-mxlex" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF \
  -DCMAKE_INSTALL_PREFIX="$sdk_prefix" -DCMAKE_INSTALL_LIBDIR=lib
cmake --build "$build_root/linux-mxlex" --parallel "$jobs"
cmake --install "$build_root/linux-mxlex"

cmake -S "$mxparser_source" -B "$build_root/linux-mxparser" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF \
  -DCMAKE_INSTALL_PREFIX="$sdk_prefix" -DCMAKE_INSTALL_LIBDIR=lib \
  -DMXLex_DIR="$sdk_prefix/lib/cmake/MXLex" \
  -DWITH_NATIVE_MODULES=ON -DWITH_SDL3_DEMO=ON
cmake --build "$build_root/linux-mxparser" --parallel "$jobs"
cmake --install "$build_root/linux-mxparser"

cmake -S "$project_dir/system" -B "$masterx_build" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$install_prefix" \
  -DMASTERX_USE_SDL2=OFF -DMASTERX_LSC=ON \
  -DMASTERX_MXPARSER_ROOT="$sdk_prefix" \
  -DMASTERX_LSC_EXAMPLES_DIR="$mxparser_source/examples"
cmake --build "$masterx_build" --parallel "$jobs"

if "$install_masterx"; then
  cmake --install "$masterx_build"
  printf 'Launch with %q --terminal\n' "$install_prefix/bin/MasterX"
else
  printf 'Launch with %q --terminal\n' "$masterx_build/MasterX"
fi
