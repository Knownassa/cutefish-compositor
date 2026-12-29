#!/usr/bin/env bash
set -euo pipefail

root="${GITHUB_WORKSPACE}"
compositor="${root}/compositor/protocols"
toolkit="${root}/deps/toolkit/protocols"

# These protocols are used by both the compositor and toolkit.
shared=(
  cutefish-shell-v1.xml
  cutefish-main-menu-v1.xml
  cutefish-status-item-v1.xml
  cutefish-surface-blur-v1.xml
  cutefish-window-hints-v1.xml
  cutefish-window-placement-v1.xml
  virtual-keyboard-unstable-v1.xml
)
for name in "${shared[@]}"; do
  sha256sum "${compositor}/${name}" "${toolkit}/${name}"
  cmp "${compositor}/${name}" "${toolkit}/${name}"
done
