#!/bin/sh
# Runs on the Mac; no board or ESP-IDF needed.
set -e
cd "$(dirname "$0")"
out=$(mktemp -d)
flags="-std=c++17 -Wall -Wextra -Werror -fsanitize=address,undefined -I../src"
c++ $flags test_layout.cpp ../src/xlinx/gallery_layout.cpp ../src/xlinx/scene_layout.cpp -o "$out/layout"
c++ $flags test_menu_flow.cpp ../src/menu_flow.cpp -o "$out/menu"
"$out/layout"
"$out/menu"
