#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
build_dir="${MASTERX_BUILD_DIR:-${root}/build/macos}"
install_prefix="${MASTERX_INSTALL_PREFIX:-${root}/build/macos-install}"

cmake -S "${root}/system" -B "${build_dir}" -G Ninja \
  -DCMAKE_BUILD_TYPE="${CMAKE_BUILD_TYPE:-Release}" \
  -DCMAKE_INSTALL_PREFIX="${install_prefix}" \
  -DMASTERX_LSC="${MASTERX_LSC:-OFF}" \
  -DMASTERX_MXPARSER_ROOT="${MASTERX_MXPARSER_ROOT:-}"
cmake --build "${build_dir}"

if [[ "${1:-}" == "--install" ]]; then
  cmake --install "${build_dir}"
  printf 'Installed MasterX to %s\n' "${install_prefix}"
fi
