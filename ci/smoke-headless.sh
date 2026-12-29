#!/usr/bin/env bash
set -euo pipefail

# Run inside dbus-run-session. The compositor signals readiness on fd 3.
tmp="$(mktemp -d)"
pid=""
cleanup() {
  if [[ -n "$pid" ]] && kill -0 "$pid" 2>/dev/null; then
    kill -KILL "$pid" 2>/dev/null || true
    wait "$pid" 2>/dev/null || true
  fi
  cat "$tmp/compositor.log" 2>/dev/null || true
  rm -rf "$tmp"
}
trap cleanup EXIT
mkdir -m 700 "$tmp/runtime" "$tmp/home"
export XDG_RUNTIME_DIR="$tmp/runtime" HOME="$tmp/home"
export XDG_CONFIG_HOME="$tmp/home/config" XDG_CACHE_HOME="$tmp/home/cache"
export LIBGL_ALWAYS_SOFTWARE=1

exec 3>"$tmp/ready"
cutefish-compositor --no-drm --headless-outputs 1 --no-xwayland --ready-fd 3 \
  >"$tmp/compositor.log" 2>&1 &
pid=$!
exec 3>&-

for ((i=0; i<300; i++)); do
  [[ -s "$tmp/ready" ]] && break
  if ! kill -0 "$pid" 2>/dev/null; then
    wait "$pid" || true
    pid=""
    echo "Compositor exited before readiness" >&2
    exit 1
  fi
  sleep 0.1
done
if [[ "$(cat "$tmp/ready")" != R ]]; then
  echo "Compositor did not signal readiness within 30 seconds" >&2
  exit 1
fi
kill -TERM "$pid"
for ((i=0; i<100; i++)); do
  kill -0 "$pid" 2>/dev/null || break
  sleep 0.1
done
if kill -0 "$pid" 2>/dev/null; then
  echo "Compositor did not exit within 10 seconds of SIGTERM" >&2
  exit 1
fi
wait "$pid"
pid=""
echo "Compositor signaled readiness and exited cleanly."
