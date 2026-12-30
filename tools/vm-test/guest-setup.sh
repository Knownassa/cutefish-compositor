#!/usr/bin/env bash
# Run once as root inside a disposable Boxes guest, before its clean snapshot.
set -euo pipefail
usage() {
  echo "Usage: sudo bash guest-setup.sh [--user USER]" >&2
  exit 2
}
target_user="$(printenv SUDO_USER || true)"
while (($#)); do
  case "$1" in
    --user) (($# >= 2)) || usage; target_user="$2"; shift 2 ;;
    *) usage ;;
  esac
done
[[ $EUID == 0 ]] || { echo "Run with sudo inside the VM." >&2; exit 1; }
systemd-detect-virt --vm --quiet || { echo "Refusing to configure a non-VM system." >&2; exit 1; }
[[ "$target_user" =~ ^[a-z_][a-z0-9_-]*$ ]] &&
  id "$target_user" >/dev/null 2>&1 &&
  [[ "$(id -u "$target_user")" != 0 ]] || usage

. /etc/os-release
case "$ID" in
  fedora)
    dnf install -y qemu-guest-agent openssh-server greetd greetd-selinux procps-ng
    ssh_service=sshd.service ;;
  arch)
    pacman -Syu --noconfirm --needed qemu-guest-agent openssh greetd procps-ng
    ssh_service=sshd.service ;;
  debian)
    apt-get update
    DEBIAN_FRONTEND=noninteractive apt-get install -y qemu-guest-agent openssh-server greetd procps
    ssh_service=ssh.service ;;
  *) echo "Supported guests are Fedora, Arch and Debian." >&2; exit 1 ;;
esac

install -d /usr/local/libexec /etc/greetd
if [[ -e /etc/greetd/config.toml && ! -e /etc/greetd/config.toml.before-cutefish-test ]]; then
  cp -a /etc/greetd/config.toml /etc/greetd/config.toml.before-cutefish-test
fi
cat > /usr/local/libexec/cutefish-test-session <<'EOF'
#!/usr/bin/env bash
set -eu
# Keep the local login alive while the runner installs the packages.
for ((i=0; i<1800; i++)); do
  if [[ -e /run/cutefish-test-installed && -x /usr/bin/cutefish-compositor ]]; then
    export XDG_SESSION_TYPE=wayland XDG_CURRENT_DESKTOP=Cutefish XDG_SESSION_DESKTOP=cutefish
    exec systemd-cat --identifier=cutefish-test-session /usr/bin/cutefish-compositor
  fi
  sleep 1
done
echo "Cutefish was not installed within 30 minutes" >&2
exit 1
EOF
cat > /usr/local/libexec/cutefish-test-status <<'EOF'
#!/usr/bin/env bash
set -eu
uid="$(id -u "$1")"
while read -r sid rest; do
  [[ -n "$sid" ]] || continue
  prop() { loginctl show-session "$sid" -p "$1" --value 2>/dev/null || true; }
  [[ "$(prop User)" == "$uid" && "$(prop Active)" == yes &&
     "$(prop Remote)" == no && -n "$(prop Seat)" ]] || continue
  for proc in /proc/[0-9]*; do
    [[ "$(stat -c %u "$proc" 2>/dev/null || true)" == "$uid" ]] || continue
    [[ "$(readlink "$proc/exe" 2>/dev/null || true)" == /usr/bin/cutefish-compositor ]] || continue
    tr '\0' '\n' < "$proc/environ" 2>/dev/null | grep -Fxq "XDG_SESSION_ID=$sid" || continue
    for socket in "/run/user/$uid"/wayland-*; do
      if [[ -S "$socket" ]]; then
        echo "Active local session $sid, compositor PID $(basename "$proc"), socket $socket"
        exit 0
      fi
    done
  done
done < <(loginctl list-sessions --no-legend --no-pager)
echo "No active local Cutefish compositor session with a Wayland socket"
exit 1
EOF
chmod 755 /usr/local/libexec/cutefish-test-session /usr/local/libexec/cutefish-test-status
cat > /etc/greetd/config.toml <<EOF
[terminal]
vt = 1

[default_session]
command = "/usr/bin/sleep infinity"
user = "$target_user"

[initial_session]
command = "/usr/local/libexec/cutefish-test-session"
user = "$target_user"
EOF
# Change the next boot only. Do not terminate the shell running this setup.
dm="$(systemctl show display-manager.service -p Id --value 2>/dev/null || true)"
if [[ -n "$dm" && "$dm" != greetd.service && "$dm" != display-manager.service ]]; then
  systemctl disable "$dm"
fi
systemctl enable --force greetd.service
systemctl set-default graphical.target
systemctl enable --now "$ssh_service"
# The host runner adds the virtio channel after restoring the snapshot.
systemctl enable qemu-guest-agent.service || true
echo "Setup complete for $target_user. Shut down the VM and create the clean snapshot."
