#!/usr/bin/env bash
set -euo pipefail
set -x

source_dir="$(cd "$(dirname "$0")/.." && pwd)"
deps_dir="${GITHUB_WORKSPACE}/deps"
build_dir="${RUNNER_TEMP}/cutefish"
prefix=/usr/local

# Source acquisition happens before any package build.
"${deps_dir}/toolkit/scripts/fetch-skia.sh"

cmake -S "${deps_dir}/toolkit" -B "${build_dir}/toolkit" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="${prefix}" -DBUILD_TESTING=OFF
cmake --build "${build_dir}/toolkit" --parallel 2
cmake --install "${build_dir}/toolkit"
ldconfig

cmake -S "${source_dir}/ci/framework-clients" -B "${build_dir}/clients" \
    -DCUTEFISH_FRAMEWORK_SOURCE_DIR="${deps_dir}/framework" \
    -DCUTEFISH_FRAMEWORK_CLIENTS="accounts;appearance;audio;bluez;networkmanager;powerprofiles;upower" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="${prefix}" -DBUILD_TESTING=OFF
cmake --build "${build_dir}/clients" --parallel 2
cmake --install "${build_dir}/clients"
ldconfig

cmake -S "${source_dir}" -B "${build_dir}/compositor" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="${prefix}" -DBUILD_TESTING=OFF
cmake --build "${build_dir}/compositor" --parallel 2
cmake --install "${build_dir}/compositor"
ldconfig
