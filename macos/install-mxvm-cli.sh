#!/usr/bin/env bash
set -euo pipefail

app="${1:?Usage: install-mxvm-cli.sh /path/to/MasterX.app}"
vm_root="$(cd "$app/Contents/Resources/mxvm" && pwd -P)"
bin_dir="${MASTERX_CLI_BIN:-$HOME/.local/bin}"
for tool in mxvmc mxx mxvm-html; do
  [[ -x "$vm_root/bin/$tool" ]] || { echo "Missing executable: $tool" >&2; exit 1; }
  if [[ -e "$bin_dir/$tool" && ! -L "$bin_dir/$tool" ]]; then
    echo "Cannot replace existing file: $bin_dir/$tool" >&2
    exit 1
  fi
done
mkdir -p "$bin_dir"
for tool in mxvmc mxx mxvm-html; do
  ln -sfn "$vm_root/bin/$tool" "$bin_dir/$tool"
done
if [[ "$bin_dir" == "$HOME/.local/bin" ]]; then
  profile="$HOME/.zprofile"
  line='export PATH="$HOME/.local/bin:$PATH"'
  if ! grep -Fqx "$line" "$profile" 2>/dev/null; then
    printf '\n%s\n' "$line" >> "$profile"
  fi
else
  echo "Ensure $bin_dir appears before other MXVM installations in PATH."
fi
echo "Installed MXVM commands in $bin_dir"
echo "For this shell, run: export PATH=\"$bin_dir:\$PATH\""
