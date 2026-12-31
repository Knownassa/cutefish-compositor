# Install Cutefish

This installer supports x86_64 Fedora and Arch Linux from a full Git checkout.
On Arch, update the system first with `sudo pacman -Syu`.

```bash
bash install.sh
```

Run as your regular user. The installer asks before installing build
dependencies and uses sudo when needed. It builds from the current checkout,
installs the packages and adds **Cutefish** to the Wayland session menu.
It does not change the display manager or default session. Log out and select
Cutefish at the login screen.

For CI, `bash install.sh --yes --output-dir /path/to/packages` also copies
the built packages to the specified directory. This opts into installing
build dependencies without a prompt.

## Build space

The build defaults to `/var/tmp`. Set `TMPDIR` to use another writable,
disk-backed directory. RAM-backed tmpfs and ramfs are rejected. The installer
requires 4 GiB free in the build filesystem and at least 2 GiB free on the
filesystems containing `/usr` and `/var/cache` for dependencies. These are
preflight safeguards, not guaranteed upper bounds. The Fedora 45 CI run for
commit a24e2e3 measured a 410 MiB work-directory peak and a 1.31 GiB
filesystem free-space decrease. The 4 GiB threshold provides headroom for
larger dependency caches and build variations. Package caches and existing
system packages can change the space required.

To record the sampled high-water mark, run

```bash
bash install.sh --measure-space
# Or select a disk-backed location
TMPDIR=/path/to/disk/builds bash install.sh --measure-space
```

The final `SPACE_REPORT` line reports the peak work-directory size and the
change in free space on its filesystem. Sampling occurs every 15 seconds.
Filesystem changes can include other processes, and separate filesystems are
not included in that delta. The Fedora installer uses two build jobs by default,
disables LTO and omits debug symbols for local packages. Set
`CMAKE_BUILD_PARALLEL_LEVEL` to adjust CMake parallelism.

## Uninstall

Fedora

```bash
sudo dnf remove cutefish-desktop cutefish-compositor cutefish-framework-clients cutefish-toolkit cutefish-icons
```

Arch

```bash
sudo pacman -R cutefish-desktop
```

Review the package manager's transaction before confirming. Build dependencies
and shared system services remain installed unless you remove them separately.

## Portals

The Cutefish session configures the GTK XDG portal backend for file dialogs.
Screen sharing through the XDG ScreenCast portal is unsupported. The compositor
has image-capture protocols, but this checkout does not supply a compatible
ScreenCast portal backend. Installing PipeWire alone does not provide one.
Portal behavior requires a graphical session test.
