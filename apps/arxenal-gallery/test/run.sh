#!/bin/sh
# BonobOS tests the app itself, with LVGL. Here only: does it name the kit that it is built with?
set -e
cd "$(dirname "$0")"
said=$(sed -n 's/.*KIT = "\([0-9a-f]*\)".*/\1/p' ../src/app.cpp)
[ -n "$said" ] || { echo "The app doesn't say which kit it shows"; exit 1; }
grep -q " at $said" "${BONOBOS_SDK:?"Run this with ./store test"}/arxenal/VERSION" ||
    { echo "The app shows kit $said, and the SDK has another. Take the app of the same release: ./take_gallery.sh"; exit 1; }
echo "The gallery shows kit $said, as the SDK has"
