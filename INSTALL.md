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
