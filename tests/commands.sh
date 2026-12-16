#!/usr/bin/env bash
set -eu
src=$(cd "$(dirname "$0")/.." && pwd)
json=${INK_BUILD:-"$HOME/.cache/muse-ink"}/v2/sdk/esp32/managed_components/espressif__cjson/cJSON
tmp=$(mktemp -d)
trap 'rm -f "$tmp/cJSON.o" "$tmp/commands"; rmdir "$tmp"' EXIT
cc -I"$json" -c "$json/cJSON.c" -o "$tmp/cJSON.o"
c++ -std=c++17 -Wall -Wextra -Werror -I"$json" -I"$src/firmware" "$src/tests/commands.cpp" "$tmp/cJSON.o" -o "$tmp/commands"
"$tmp/commands"
