#!/bin/sh
set -eu
tmp=$(mktemp -d)
trap 'rm -r "$tmp"' EXIT
export HOME="$tmp" XDG_DATA_HOME="$tmp/data" XDG_STATE_HOME="$tmp/state"
bin=build/kongx
reject() { if "$@" >/dev/null 2>&1; then echo "Unexpected success: $*"; exit 1; fi; }
reject "$bin" --check
reject "$bin" --setup
reject "$bin" --launch
reject "$bin" --invalid
src="$HOME/Applications/Photoshop2020/wineprefix"
exe='drive_c/Program Files/Adobe/Adobe Photoshop 2020/Photoshop.exe'
mkdir -p "$src/$(dirname "$exe")"
touch "$src/$exe" "$src/system.reg" "$src/userdef.reg"
printf '%s\n' '[Software\\Wine\\Fonts\\Replacements]' '"Segoe UI"="Tahoma"' > "$src/user.reg"
"$bin" --setup
"$bin" --check | grep 'fallback: yes'
clone="$XDG_DATA_HOME/kongx/photoshop-2020"
cmp "$src/user.reg" "$clone/user.reg"
echo test > "$clone/user.reg"
"$bin" --setup
grep -q test "$clone/user.reg"
grep -q Tahoma "$src/user.reg"
reject "$bin" --launch "$tmp/missing image.jpg"
mv "$clone/$exe" "$clone/missing"
reject "$bin" --check
reject "$bin" --setup
mv "$clone/missing" "$clone/$exe"
mv "$XDG_DATA_HOME/kongx" "$XDG_DATA_HOME/winforge"
"$bin" --check
"$bin" --setup
test ! -e "$XDG_DATA_HOME/kongx"
echo 'Profile smoke tests passed'
