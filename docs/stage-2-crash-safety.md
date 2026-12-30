# Stage 2 crash safety design

## Process boundaries

Keep input routing, output ownership, lock state and the final security shield
inside the compositor. Move the desktop shell and lock UI into separate Wayland
client processes. The shell gets a restricted protocol connection and cannot
unlock the session. The lock process renders credentials UI and requests
authentication through a trusted broker. Never accept a client assertion of
successful authentication.

## Lock lifecycle

The compositor owns an explicit Unlocked, Locking, Locked and Unlocking state.
On a lock request, block normal input and cover every output before admitting
the lock client. Only acknowledge Locked after the shield has been presented
on every active output. New outputs start covered. Keep the shield independent
of client surfaces and retain it if the lock process disconnects, crashes or
fails to draw. Never reveal the desktop on a timeout.

A trusted authentication broker returns a single use result bound to the
current lock generation over an authenticated private channel. The compositor
validates the result and generation before uncovering. Reject stale or
replayed results. The shell cannot access this channel. On failure keep the
shield and offer a supervised lock UI restart. If recovery fails, keep the
session locked and provide a separately authenticated recovery path.

## Supervision and failure

The compositor launches or authenticates each client through a private
connection with narrowly scoped capabilities. Limit restart attempts and log
crash reasons without recording credentials. Shell failure removes shell
surfaces and restarts the shell without affecting lock state. Lock UI failure
leaves the compositor shield in place. Compositor failure must terminate the
session or return to a trusted display manager, with no unlocked session
resurrection. Suspend and resume must retain the lock and cover outputs before
waking them.

## Verification plan

Test client crashes before first frame, during authentication and during
unlock. Test replayed authentication, malformed protocol messages, output
hotplug, suspend and resume, and compositor termination. Assert no normal input
or pixels are exposed while locked. Verify with real hardware and screen
capture where available. This document describes a proposed design only.
