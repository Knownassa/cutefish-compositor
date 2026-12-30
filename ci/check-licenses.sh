#!/usr/bin/env bash
set -euo pipefail

# Check the installed RPM notices after the packages are installed.
check() {
  local package="$1"
  shift
  local notice
  for notice in "$@"; do
    test -s "/usr/share/licenses/$package/$notice" || {
      echo "Missing or empty license notice: $package/$notice" >&2
      exit 1
    }
    echo "Found $package/$notice"
  done
}
check cutefish-toolkit LICENSE LICENSE.skia
check cutefish-framework-clients LICENSE
check cutefish-compositor LICENSE LICENSE.chromium LICENSE.sommelier LICENSE.apsl LICENSE-UNICODE.txt
check cutefish-icons LICENSE
