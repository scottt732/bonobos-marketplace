#!/bin/sh
# Copies the app Arxenal from the repository of BonobOS, where it is written and tested. It is never edited here. Only what is committed
# there is taken. Take it from the release that store.json names: the app says which kit it shows, and that is the one of the SDK.
#   take_gallery.sh <the repository of BonobOS> [commit or tag]
set -e
bonobos=${1:?"Where is the repository of BonobOS? take_gallery.sh <path> [commit or tag]"}
commit=$(git -C "$bonobos" rev-parse --verify "${2:-HEAD}^{commit}")
cd "$(dirname "$0")/apps/arxenal-gallery"
new=$(mktemp -d)
trap 'rm -rf "$new"' EXIT
git -C "$bonobos" archive --output "$new/app.tar" "$commit" apps/arxenal-gallery
tar -xf "$new/app.tar" -C "$new"
from=$new/apps/arxenal-gallery
[ -f "$from/src/app.cpp" ] || { echo "There is no app in $commit" >&2; exit 1; }
rm -rf src
mv "$from/src" src
mv "$from/icon.png" icon.png
# The version and the description are this marketplace's own
api=$(sed -n 's/.*"api": *\([0-9]*\).*/\1/p' "$from/app.json")
sed "s/\"api\": *[0-9]*/\"api\": $api/" app.json > "$new/app.json"
cat "$new/app.json" > app.json
echo "Copied from apps/arxenal-gallery of BonobOS at $commit by take_gallery.sh. Do not edit here." > src/VERSION
echo "apps/arxenal-gallery is the one at $commit"
