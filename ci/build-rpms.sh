#!/usr/bin/env bash
set -euo pipefail
set -x

source_dir="$(cd "$(dirname "$0")/.." && pwd)"
top="${RUNNER_TEMP}/cutefish-rpmbuild"
mkdir -p "${top}"/{BUILD,BUILDROOT,RPMS,SOURCES,SPECS,SRPMS}
cp "${source_dir}/packaging/cutefish.desktop" "${top}/SOURCES/"
cp "${source_dir}/ci/framework-clients/CMakeLists.txt" "${top}/SOURCES/framework-clients-CMakeLists.txt"

# Stage all remote sources before starting any RPM build.
as_root() {
  if (( EUID == 0 )); then "$@"; else sudo -- "$@"; fi
}

# Include the checked-out tracked files, including edits to tracked files.
(
  cd "$source_dir"
  git -c safe.directory="$source_dir" ls-files --cached -z |
    tar --null -T - --transform='flags=r;s,^,cutefish-compositor-checkout/,' \
      -czf "${top}/SOURCES/cutefish-compositor-checkout.tar.gz"
)

for package in cutefish-icons cutefish-toolkit cutefish-framework-clients cutefish-compositor; do
  cp "${source_dir}/packaging/${package}.spec" "${top}/SPECS/"
  if [[ "$package" != cutefish-compositor ]]; then
    spectool -g -C "${top}/SOURCES" "${top}/SPECS/${package}.spec"
  fi
done

for package in cutefish-icons cutefish-toolkit cutefish-framework-clients cutefish-compositor; do
  spec="${top}/SPECS/${package}.spec"
  as_root dnf builddep -y "${spec}"
  rpm_args=(--define "_topdir ${top}" --define 'debug_package %{nil}')
  if [[ "${CUTEFISH_LOCAL_BUILD:-0}" == 1 ]]; then
    # Keep distro hardening flags, while avoiding debug symbols and LTO.
    rpm_args+=(--define '_lto_cflags %{nil}'
      --define 'cutefish_local_flags -DCMAKE_C_FLAGS_RELEASE="-O2 -DNDEBUG -g0 -fno-lto" -DCMAKE_CXX_FLAGS_RELEASE="-O2 -DNDEBUG -g0 -fno-lto" -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=OFF'
      --define '_smp_mflags -j2')
  fi
  if [[ -n "${TMPDIR:-}" ]]; then rpm_args+=(--define "_tmppath ${TMPDIR}"); fi
  rpmbuild -bb "${rpm_args[@]}" "${spec}"
  if [[ "${package}" != cutefish-compositor ]]; then
    as_root dnf install -y "${top}"/RPMS/*/*.rpm
  fi
done

find "${top}/RPMS" -name '*.rpm' -print
