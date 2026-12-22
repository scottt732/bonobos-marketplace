#!/bin/sh
# Runs on a computer; no board or ESP-IDF needed. `./store test` says where the SDK is.
#   LVGL=<path to the sources of LVGL 9.5> FONT=<a .ttf> run.sh [folder]
#                also opens every page on a pretend screen, uses all of it, and draws the pages into the folder
set -e
cd "$(dirname "$0")"
sdk=${BONOBOS_SDK:?is set by ./store test}
out=$(mktemp -d)
c++ -std=c++20 -Wall -Wextra -Werror -fsanitize=address,undefined -I"$sdk" -I../src test_words.cpp ../src/words.cpp "$sdk/kit/src/semantics.cpp" -o "$out/test"
"$out/test"
rm -r "$out"
if [ -n "$LVGL" ]; then
    build=${KIT_BUILD:-${TMPDIR:-/tmp}/kit-app-test}
    cmake -S . -B "$build" -G Ninja -DLVGL="$LVGL" -DSDK="$sdk" > "$build.log" && ninja -C "$build" > "$build.log" || { grep error -A6 "$build.log"; exit 1; }
    "$build/test_gallery" "$FONT" "$1"
fi
