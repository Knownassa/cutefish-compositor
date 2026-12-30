# Boxes runtime investigation

The toolkit defaults to the Cutefish icon theme. Earlier packages installed
Adwaita but omitted the Cutefish theme. This change packages the pinned upstream
theme and adds MIME and icon fallback resources. The compositor package does
not include separately distributed applications or their services.

A VM can use Mesa software rendering when 3D acceleration is unavailable.
That can make animations slow. This is a hypothesis for the reported lag.
Check the guest compositor journal for EGL and DRM errors and inspect the
renderer in the guest. Compare the same workload with Boxes 3D acceleration
on and off. A blank screenshot with 3D enabled is possible.

On the guest, collect:

```bash
rpm -q cutefish-icons adwaita-icon-theme hicolor-icon-theme shared-mime-info
ls /usr/share/icons/Cutefish/index.theme
journalctl --user -b --no-pager
sudo journalctl -b _EXE=/usr/bin/cutefish-compositor --no-pager
lspci -k
```

On Arch or Debian use the native package query tool instead of rpm. If
available, run `glxinfo -B` in the graphical session to inspect the GL renderer.
This does not prove which renderer the compositor uses. Check compositor
logs as well. Capture the names of failing applications and missing icons.
Headless CI cannot verify visual appearance, latency, GPU drivers, login,
authentication or multi-monitor operation.

## Evidence from the Boxes log

The supplied log identifies virtio GPU and Mesa llvmpipe software rendering.
It records missed frame slots and delayed input dispatch. This supports software
rendering as a likely contributor to lag. It does not establish that the package
changes improve frame timing. The log also records a portal dependency failure,
an unavailable BlueZ service and display recovery failure after the seat was
disabled. These require separate guest service and seat investigation.

The Cutefish theme is now packaged. Missing application-specific icons can
still come from absent application packages or icon names. Check the affected
application and exact icon name in the guest. JPEG XL libraries are loaded
dynamically, so the packages also declare the runtime dependency explicitly.

The desktop package recommends the system services used by the framework
clients. Installing a service does not guarantee it is enabled or running.
Check systemctl status NetworkManager, bluetooth, upower and accounts-daemon
in the guest. Service names may differ by distribution. A portal also needs
a compatible backend, which is not supplied by this package.
