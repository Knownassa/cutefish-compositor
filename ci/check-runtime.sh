#!/usr/bin/env bash
set -euo pipefail
test -s /usr/share/icons/Cutefish/index.theme
test -s /usr/share/icons/hicolor/index.theme
test -d /usr/share/mime
test -s /usr/share/icons/Cutefish/index.theme
command -v fc-match >/dev/null
fc-match sans >/dev/null
find -L /usr/share/icons/Cutefish -type f \( -name '*.svg' -o -name '*.png' \) -print -quit | grep -q .
echo "Cutefish icon theme and system icon and MIME resources present"
