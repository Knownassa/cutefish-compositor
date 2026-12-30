#!/usr/bin/env bash
set -euo pipefail
test -s /usr/share/icons/Cutefish/index.theme
test -s /usr/share/icons/hicolor/index.theme
test -d /usr/share/mime
test -r /usr/share/doc  # package documentation root
find -L /usr/share/icons/Cutefish -type f \( -name '*.svg' -o -name '*.png' \) -print -quit | grep -q .
echo "Cutefish icon theme and system icon and MIME resources present"
