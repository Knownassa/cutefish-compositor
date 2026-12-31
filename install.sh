#!/usr/bin/env bash
set -euo pipefail

usage() {
  echo "Usage: bash install.sh [--yes] [--measure-space] [--output-dir DIR]" >&2
  exit 2
}

yes=0
measure=0
output=""
while (($#)); do
  case "$1" in
    --yes) yes=1; shift ;;
    --measure-space) measure=1; shift ;;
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
  if (( EUID == 0 )); then "$@"; else sudo -- "$@"; fi
}

# TMPDIR takes precedence. Never silently fall back to a RAM filesystem.
base="${TMPDIR:-/var/tmp}"
[[ -d "$base" && -w "$base" ]] || { echo "Build directory is not writable: $base" >&2; exit 1; }
base="$(cd -- "$base" && pwd -P)"
fstype="$(stat -f -c %T -- "$base")"
if [[ "$fstype" == tmpfs || "$fstype" == ramfs ]]; then
  echo "Build directory $base is $fstype. Set TMPDIR to a disk-backed directory, such as /var/tmp." >&2
  exit 1
fi
available="$(df -Pk -- "$base" | awk 'NR == 2 {print $4}')"
required_kib=$((4 * 1024 * 1024))
echo "Build location: $base ($fstype); available: ${available} KiB; required: ${required_kib} KiB (4 GiB)."
if (( available < required_kib )); then
  echo "Insufficient space. Free space or set TMPDIR to a larger disk-backed directory." >&2
  exit 1
fi
for path in /usr /var/cache; do
  free="$(df -Pk -- "$path" | awk 'NR == 2 {print $4}')"
  if (( free < 2 * 1024 * 1024 )); then
    echo "At least 2 GiB free is required on the filesystem containing $path for dependencies." >&2
    exit 1
  fi
done

echo "This installs build dependencies and Cutefish packages using the system package manager."
if (( ! yes )); then
  read -r -p "Continue? [y/N] " answer
  [[ "$answer" == y || "$answer" == Y ]] || exit 1
fi
if (( EUID != 0 )); then
  command -v sudo >/dev/null || { echo "sudo is required." >&2; exit 1; }
  sudo -v
fi
work="$(mktemp -d -- "$base/cutefish-build.XXXXXXXX")"
sampler=""
sample_space() {
  local used free
  used="$(du -sk -- "$work" 2>/dev/null | awk '{print $1}')" || return 0
  free="$(df -Pk -- "$work" | awk 'NR == 2 {print $4}')" || return 0
  [[ "$used" =~ ^[0-9]+$ && "$free" =~ ^[0-9]+$ ]] || return 0
  printf '%s %s\n' "$used" "$free" >> "$work/.space-samples"
}
cleanup() {
  local status=$?
  if [[ -n "$sampler" ]]; then
    kill "$sampler" 2>/dev/null || true
    wait "$sampler" 2>/dev/null || true
    sample_space || true
    awk -v initial="$available" '
      { if ($1 > peak) peak=$1; if (!seen || $2 < min) min=$2; seen=1 }
      END { if (seen) {
        delta=initial-min; if (delta<0) delta=0;
        printf "SPACE_REPORT work_peak_kib=%.0f filesystem_delta_kib=%.0f initial_free_kib=%.0f minimum_free_kib=%.0f\n", peak, delta, initial, min
      }}' "$work/.space-samples" 2>/dev/null || true
  fi
  rm -rf -- "$work"
  return "$status"
}
trap cleanup EXIT
mkdir -p "$work/tmp"
export TMPDIR="$work/tmp"
if (( measure )); then
  sample_space
  (while :; do sleep 15; sample_space; done) &
  sampler=$!
fi
if [[ -n "$output" ]]; then
  mkdir -p "$output"
  output="$(cd "$output" && pwd)"
fi

if [[ "$ID" == fedora ]]; then
  as_root dnf install -y git rpm-build rpmdevtools dnf5-plugins curl tar gzip
  export RUNNER_TEMP="$work"
  export CUTEFISH_LOCAL_BUILD=1
  export CMAKE_BUILD_PARALLEL_LEVEL="${CMAKE_BUILD_PARALLEL_LEVEL:-2}"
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
