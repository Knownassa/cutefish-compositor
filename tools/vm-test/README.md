# Boxes VM tests

Use dedicated, disposable VMs. Restoring a snapshot discards changes made after
it. Automatic login exposes the test account to anyone with access to the VM.

## One-time setup

1. Create Fedora, Arch and Debian VMs in Boxes. Copy
   tools/vm-test/guest-setup.sh from this PR into each VM. Inside each VM run

   ~~~bash
   sudo bash guest-setup.sh --user "$(whoami)"
   sudo poweroff
   ~~~

   The script installs SSH, the QEMU guest agent and greetd, configures the
   local login and installs the session checker. It changes the VM's display
   manager for the next boot. It refuses to run outside a VM. The user must
   be an existing non-root account. Use the same account in agent_user.
2. Create a clean snapshot named clean while each VM is shut down. Keep it
   shut down before running tests.
3. On the Linux host install Python 3 and virsh. Flatpak Boxes uses its own
   libvirt session. Install Flatpak for that backend. Install gh if using
   GitHub artifacts. Copy config.example.json to vm-test.local.json and
   replace VM names, users and package paths.

~~~bash
cp tools/vm-test/config.example.json vm-test.local.json
# Edit vm-test.local.json
python3 tools/vm-test/run.py --config vm-test.local.json --dry-run
python3 tools/vm-test/run.py --config vm-test.local.json
~~~

The runner restores only configured VMs, adds a virtio QEMU agent channel
when needed, boots, installs packages and waits for an active local Cutefish
session with a Wayland socket. It collects logs, package lists, missing icon
warnings and a screenshot, then shuts down the guest. No manual XML or
service files are needed. Dry run performs no VM operations. A failed shutdown
is reported for manual attention.

Use absolute package folders containing all packages for the guest architecture.
Instead of packages, an entry may contain

~~~json
{"artifact":{"repo":"Knownassa/cutefish-compositor","run_id":"RUN_ID","name":"ARTIFACT_NAME"}}
~~~

## Download CI packages

Use the successful run ID for the corresponding workflow. Fedora packages come
from Fedora RPMs, and Arch and Debian packages come from Distribution matrix.

~~~bash
gh run download FEDORA_RUN_ID -R Knownassa/cutefish-compositor -n cutefish-fedora45-x86_64-rpms -D ./fedora-rpms
gh run download MATRIX_RUN_ID -R Knownassa/cutefish-compositor -n cutefish-arch-x86_64-packages -D ./arch-packages
gh run download MATRIX_RUN_ID -R Knownassa/cutefish-compositor -n cutefish-debian-trixie-amd64-debs -D ./debs
~~~

Point each packages field at its downloaded directory. Alternatively set the
artifact name and run_id in the config as shown above. Artifacts are uploaded
only after the corresponding build, installation and smoke checks pass.

Authenticate gh for private artifacts. Auto transport prefers the guest agent
on user-mode networking. SSH is optional. To use it, set ssh to a reachable
user@host, transport to ssh and session_user to the login account. SSH needs
key access and passwordless sudo for privileged runner commands. The agent
provides root access to the guest, so use trusted disposable VMs only.

The runner detects native and Flatpak Boxes sessions. Set backend to native
or flatpak if detection is ambiguous. Flatpak must be able to access the
output directory and run virsh. Results may contain private logs. Screenshots
can be blank with 3D acceleration. A session check does not validate visual
quality. VMs cannot verify NVIDIA hardware, real multi-monitor behavior or
suspend.
