#!/usr/bin/env bash
set -euo pipefail

if [[ $(uname -s) != Darwin ]]; then
  echo 'This script requires macOS.' >&2; exit 1
fi
install_masterx=false
native_games=OFF
asteroids_bytecode=ON
for option in "$@"; do
  case "$option" in
    --install) install_masterx=true ;;
    --native) native_games=ON; asteroids_bytecode=OFF ;;
    -h|--help) echo "Usage: ${0##*/} [--install] [--native]"; exit 0 ;;
    *) echo "Unknown option: $option" >&2; exit 2 ;;
  esac
done
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
project_root="$(cd "$root/.." && pwd)"
siblings="${MASTERX_SOURCE_ROOT:-$(dirname "$project_root")}"
build="${MASTERX_BUILD_ROOT:-$root/build/macos-full}"
install_prefix="${MASTERX_INSTALL_PREFIX:-$root/build/macos-install}"
jobs="${MASTERX_BUILD_JOBS:-4}"
sdk="$build/sdk"
for repo in MXLex MXParser MXVK; do
  [[ -f "$siblings/$repo/CMakeLists.txt" ]] || {
    echo "Missing checkout: $siblings/$repo" >&2; exit 1;
  }
done
for tool in cmake ninja python3 xcrun codesign otool install_name_tool glslc brew; do
  command -v "$tool" >/dev/null || { echo "Missing tool: $tool" >&2; exit 1; }
done
mkdir -p "$build"
if [[ -z ${CXX:-} ]]; then
  if command -v g++-16 >/dev/null; then
    export CXX="$(command -v g++-16)" CC="$(command -v gcc-16)"
  else
    echo 'Set CXX to a C++23 compiler with <generator> (for example Homebrew GCC 16).' >&2
    exit 1
  fi
fi
common=(-G Ninja -DCMAKE_BUILD_TYPE="${CMAKE_BUILD_TYPE:-Release}"
  -DCMAKE_INSTALL_PREFIX="$sdk" -DCMAKE_INSTALL_LIBDIR=lib
  -DCMAKE_EXE_LINKER_FLAGS=-Wl,-headerpad_max_install_names
  -DCMAKE_SHARED_LINKER_FLAGS=-Wl,-headerpad_max_install_names)
cmake -S "$siblings/MXLex" -B "$build/mxlex" "${common[@]}" -DBUILD_TESTING=OFF
cmake --build "$build/mxlex" --parallel "$jobs"
cmake --install "$build/mxlex"

# Apple supplies libffi in its SDK; use Homebrew libffi if installed.
ffi=()
if command -v brew >/dev/null && [[ -d "$(brew --prefix)/opt/libffi" ]]; then
  ffi_prefix="$(brew --prefix libffi)"
  ffi=(-DLibFFI_INCLUDE_DIR="$ffi_prefix/include" -DLibFFI_LIBRARY="$ffi_prefix/lib/libffi.dylib")
else
  apple_sdk="$(xcrun --show-sdk-path)"
  ffi=(-DLibFFI_INCLUDE_DIR="$apple_sdk/usr/include/ffi" -DLibFFI_LIBRARY="$apple_sdk/usr/lib/libffi.tbd")
fi
readline=()
if command -v brew >/dev/null && [[ -d "$(brew --prefix)/opt/readline" ]]; then
  rl="$(brew --prefix readline)"
  readline=(-DREADLINE_INCLUDE_DIR="$rl/include" -DREADLINE_LIBRARY="$rl/lib/libreadline.dylib")
fi
cmake -S "$siblings/MXParser" -B "$build/mxparser" "${common[@]}" \
  -DBUILD_TESTING=OFF -DMXLex_DIR="$sdk/lib/cmake/MXLex" \
  -DWITH_NATIVE_MODULES=ON -DWITH_SDL3_DEMO=ON -DWITH_MXVK_DEMO=ON \
  -DMXVK_SOURCE_DIR="$siblings/MXVK" -DWITH_CUDA=OFF -DWITH_EIGEN=OFF \
  -DWITH_MXWRITE=OFF -DWITH_MIXER=ON "${ffi[@]}" "${readline[@]}"
cmake --build "$build/mxparser" --parallel "$jobs"
cmake --build "$build/mxparser" --parallel "$jobs" --target \
  ls-mxvk-image-assets ls-mxvk-console-assets ls-mxvk-darkside-assets \
  ls-mxvk-circuit-stack-assets
cmake --install "$build/mxparser"
cmake -S "$project_root/compiler/MXVM/examples/mxvk/mutatris" -B "$build/mutatris-assets" \
  "${common[@]}" -DMXVK_SOURCE_DIR="$siblings/MXVK"
cmake --build "$build/mutatris-assets" --parallel "$jobs"
cmake -S "$project_root/compiler/MXVM/src/frontend/pas/Asteroids" \
  -B "$build/asteroids-assets" "${common[@]}" -DMXVK_SOURCE_DIR="$siblings/MXVK"
cmake --build "$build/asteroids-assets" --parallel "$jobs"
cmake -S "$project_root/compiler/MXVM" -B "$build/mxvm" -G Ninja \
  -DWITH_LSC=ON -DCMAKE_PREFIX_PATH="$sdk" \
  -DCMAKE_BUILD_TYPE="${CMAKE_BUILD_TYPE:-Release}" \
  -DCMAKE_INSTALL_PREFIX="$install_prefix" -DCMAKE_INSTALL_LIBDIR=lib \
  -DCMAKE_EXE_LINKER_FLAGS=-Wl,-headerpad_max_install_names \
  -DCMAKE_SHARED_LINKER_FLAGS=-Wl,-headerpad_max_install_names -DWITH_SDL=ON \
  "${ffi[@]}" \
  -DWITH_MXVK=ON -DWITH_MUTATRIS=ON -DWITH_ASTEROIDS="$asteroids_bytecode" \
  -DMXVM_MUTATRIS_ASSET_DIR="$build/mutatris-assets" \
  -DMXVM_ASTEROIDS_ASSET_DIR="$build/asteroids-assets"
cmake --build "$build/mxvm" --parallel "$jobs"
cmake --install "$build/mxvm" --prefix "$build/mxvm-install"
# Build Mutatris with this checkout's tools and generated assets.  Looking
# them up on PATH can select an older installed compiler during a fresh build.
cmake -S "$project_root/system" -B "$build/masterx" "${common[@]}" \
  -DCMAKE_INSTALL_PREFIX="$install_prefix" \
  -DMASTERX_USE_SDL2=OFF -DMASTERX_LSC=ON -DWITH_MXCMD=ON \
  -DMASTERX_NATIVE_GAMES="$native_games" \
  -DMASTERX_ASTEROIDS_ASSET_DIR="$build/asteroids-assets" \
  -DMASTERX_MXPARSER_ROOT="$sdk" \
  -DMASTERX_LSC_EXECUTABLE="$sdk/bin/ls-c" \
  -DMASTERX_LSC_EXAMPLES_DIR="$siblings/MXParser/examples" \
  -DMASTERX_MXX_EXECUTABLE="$build/mxvm-install/bin/mxx" \
  -DMASTERX_MXVMC_EXECUTABLE="$build/mxvm-install/bin/mxvmc" \
  -DMASTERX_LSC2MXVM_EXECUTABLE="$build/mxvm-install/bin/lsc2mxvm" \
  -DMASTERX_BUILD_POOL=ON -DMASTERX_POOL_DEMO_DIR="$siblings/MXVK/examples/pool_demo" \
  -DMASTERX_BUILD_MUTATRIS3D=ON \
  -DMASTERX_SUPERMASTERKONG_SOURCE_DIR="$project_root/compiler/MXVM/src/frontend/pas/SuperMasterKong" \
  -DMASTERX_MUTATRIS_RESOURCE_DIR="$build/mutatris-assets" \
  -DMASTERX_MUTATRIS_BYTECODE=
cmake --build "$build/masterx" --parallel "$jobs"
python3 "$root/bundle-macos.py" "$project_root" "$siblings" "$build" "$sdk"
if "$install_masterx"; then
  cmake --install "$build/masterx"
  cmake --install "$build/mxvm"
fi
echo "Created $build/MasterX.app" 
