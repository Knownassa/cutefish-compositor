#!/usr/bin/env bash
set -euo pipefail

usage() {
  echo "Usage: bash install.sh [--yes] [--output-dir DIR]" >&2
  exit 2
}

yes=0
output=""
while (($#)); do
  case "$1" in
    --yes) yes=1; shift ;;
    --output-dir) (($# >= 2)) || usage; output="$2"; shift 2 ;;
    *) usage ;;
  esac
done

root="$(cd "$(dirname "$0")" && pwd)"
[[ -f "$root/packaging/PKGBUILD" ]] || { echo "Run from a full checkout." >&2; exit 1; }
. /etc/os-release
case "$ID" in
  fedora|arch) ;;
  *) echo "Only Fedora and Arch are supported by this installer." >&2; exit 1 ;;
esac
if [[ "$ID" == arch && $EUID == 0 ]]; then
  echo "Run as a regular user on Arch; makepkg does not build as root." >&2
  exit 1
fi
as_root() {
  if (( EUID == 0 )); then "$@"; else sudo "$@"; fi
}
echo "This installs build dependencies and Cutefish packages using the system package manager."
if (( ! yes )); then
  read -r -p "Continue? [y/N] " answer
  [[ "$answer" == y || "$answer" == Y ]] || exit 1
fi
if (( EUID != 0 )); then
  command -v sudo >/dev/null || { echo "sudo is required." >&2; exit 1; }
  sudo -v
fi
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
if [[ -n "$output" ]]; then
  mkdir -p "$output"
  output="$(cd "$output" && pwd)"
fi

if [[ "$ID" == fedora ]]; then
  as_root dnf install -y git rpm-build rpmdevtools dnf5-plugins curl tar gzip
  export RUNNER_TEMP="$work"
  bash "$root/ci/build-rpms.sh"
  mapfile -t rpms < <(find "$work/cutefish-rpmbuild/RPMS" -name '*.rpm' ! -name '*-devel-*' | sort)
  (("${#rpms[@]}" > 0)) || { echo "No RPMs built." >&2; exit 1; }
  as_root dnf install -y "${rpms[@]}"
  if [[ -n "$output" ]]; then
    find "$work/cutefish-rpmbuild/RPMS" -name '*.rpm' -exec cp -t "$output" -- {} +
  fi
else
  # Update Arch fully before running this installer.
  as_root pacman -S --needed --noconfirm base-devel git
  mkdir "$work/arch"
  cp "$root/packaging/PKGBUILD" "$root/packaging/build-stack.sh" \
     "$root/packaging/framework-CMakeLists.txt" "$root/packaging/cutefish.desktop" "$work/arch/"
  export CUTEFISH_COMPOSITOR_SOURCE="$root"
  (
    cd "$work/arch"
    if (( yes )); then
      makepkg --syncdeps --noconfirm
    else
      makepkg --syncdeps
    fi
  )
  shopt -s nullglob
  packages=("$work/arch/"*.pkg.tar.zst)
  (("${#packages[@]}" > 0)) || { echo "No Arch packages built." >&2; exit 1; }
  if (( yes )); then
    as_root pacman -U --noconfirm "${packages[@]}"
  else
    as_root pacman -U "${packages[@]}"
  fi
  if [[ -n "$output" ]]; then cp -- "${packages[@]}" "$output/"; fi
fi
echo "Cutefish is installed. Select Cutefish from your login screen's session menu."
