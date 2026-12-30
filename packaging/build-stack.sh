#!/usr/bin/env bash
set -euo pipefail
toolkit="$1"
framework="$2"
compositor="$3"
stage="$4"
build="$5"
icons="$6"
assets="$(cd "$(dirname "$0")" && pwd)"
mkdir -p "$build/framework-entry" "$stage"
cp "$assets/framework-CMakeLists.txt" "$build/framework-entry/CMakeLists.txt"
configure_build_install() {
  local source="$1" name="$2"
  shift 2
  cmake -S "$source" -B "$build/$name" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_PREFIX_PATH="$stage/usr" -DBUILD_TESTING=OFF "$@"
  cmake --build "$build/$name" --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-2}"
  DESTDIR="$stage" cmake --install "$build/$name"
}
configure_build_install "$icons" icons
configure_build_install "$toolkit" toolkit
configure_build_install "$build/framework-entry" framework -DCUTEFISH_FRAMEWORK_SOURCE_DIR="$framework" '-DCUTEFISH_FRAMEWORK_CLIENTS=accounts;appearance;audio;bluez;networkmanager;powerprofiles;upower'
configure_build_install "$compositor" compositor -DCUTEFISH_PAM_CONFIG="${PAM_CONFIG:-$compositor/data/cutefish-auth-fedora}" -DCUTEFISH_PAM_FINGERPRINT_CONFIG="${PAM_FINGERPRINT_CONFIG:-$compositor/data/cutefish-auth-fingerprint-fedora}"
install -Dm644 "$assets/cutefish.desktop" "$stage/usr/share/wayland-sessions/cutefish.desktop"
for notice in LICENSE LICENSE.chromium LICENSE.sommelier LICENSE.apsl; do
  install -Dm644 "$compositor/$notice" "$stage/usr/share/doc/cutefish-desktop/licenses/$notice"
done
install -Dm644 "$compositor/data/shell/emoji/LICENSE-UNICODE.txt" "$stage/usr/share/doc/cutefish-desktop/licenses/LICENSE-UNICODE.txt"
install -Dm644 "$icons/LICENSE" "$stage/usr/share/doc/cutefish-desktop/licenses/LICENSE.icons"
install -Dm644 "$toolkit/LICENSE" "$stage/usr/share/doc/cutefish-desktop/licenses/LICENSE.toolkit"
install -Dm644 "$toolkit/third_party/skia/LICENSE" "$stage/usr/share/doc/cutefish-desktop/licenses/LICENSE.skia"
install -Dm644 "$framework/LICENSE" "$stage/usr/share/doc/cutefish-desktop/licenses/LICENSE.framework"
