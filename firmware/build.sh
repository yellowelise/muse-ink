#!/usr/bin/env bash
# Run with ESP-IDF 6.0.3 activated. All generated files stay outside the source tree.
set -euo pipefail
umask 077
here=$(cd "$(dirname "$0")" && pwd)
work=${INK_BUILD:-"$HOME/.cache/muse-ink"}/v2
mkdir -p "$work"
cd "$work"
fetch() {
  if [[ ! -d $3 ]]; then
    curl -fsSL --retry 3 "https://codeload.github.com/$1/tar.gz/$2" -o "$3.tar.gz"
    tar -xzf "$3.tar.gz"
    mv "${1##*/}-$2" "$3"
  fi
}
fetch facebookincubator/muse-gadget-sdk 8e5cc117f2132e8d81041e47249c882fbface90d sdk
fetch m5stack/M5GFX 504242a08f9f0518455596316cd83e92c66aeb10 M5GFX
cd sdk/esp32
ln -sfn "$work/M5GFX" components/M5GFX
cp "$here"/{ink.cpp,ink.h,ink_commands.hpp,ink_actions.hpp,ink_ui.inc,ink_vm.hpp,ink_register.inc} main/
cp "$here/guide.md" devices/guides/muse-ink.md
cp "$here/sdkconfig.paper" devices/
cp "$here/ink.csv" .
rsvg-convert -w 480 -h 270 "$here/../public/room.svg" -o main/room.png
python3 -c 'from pathlib import Path; Path("main/room.h").write_text("static const unsigned char room[]={"+",".join(map(str,Path("main/room.png").read_bytes()))+"};")'
python3 "$here/overlay.py"
idf.py -B build-ink -DIDF_TARGET=esp32 -DSDKCONFIG="$PWD/build-ink/sdkconfig" \
  -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;devices/sdkconfig.paper" build
