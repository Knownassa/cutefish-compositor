# Boxes VM tests

Run on your Linux host as the user who runs GNOME Boxes. Use dedicated test
VMs. Restoring a snapshot discards all changes since it was made. Only names in
your configuration are operated on. The runner refuses already-running VMs and
never force-powers off a guest.

## One-time setup

1. Create Fedora, Arch and Debian VMs in Boxes. Install and enable an SSH
   server in each if using SSH. Set up host SSH keys and verify each host key
   manually. Use a reachable address or SSH host alias.
2. Boxes often uses user-mode networking, which does not normally expose the
   guest SSH port to the host. The runner detects user/passt interfaces in
   libvirt XML and prefers the QEMU guest agent when configured. It also falls
   back to the agent if SSH fails. This requires a trusted guest with a working
   virtio agent channel. It does not change network or VM definitions.
3. For agent transport, install qemu-guest-agent in the guest using its package
   manager (dnf, pacman or apt), then run
   sudo systemctl start qemu-guest-agent. Enable it if the distribution
   provides an installable unit. The VM needs a virtio channel named
   org.qemu.guest_agent.0. With the VM shut down, inspect its XML using the
   appropriate virsh command below. If absent, back up the XML and use virsh
   edit on that named VM to add this channel inside devices.

   ~~~xml
   <channel type='unix'>
     <target type='virtio' name='org.qemu.guest_agent.0'/>
   </channel>
   ~~~

   Native Boxes uses virsh -c qemu:///session. For Flatpak Boxes use
   flatpak run --command=virsh org.gnome.Boxes -c qemu:///session.
   After boot, check the named VM with the matching command, for example

   ~~~bash
   virsh -c qemu:///session qemu-agent-command 'Cutefish Fedora' '{"execute":"guest-ping"}'
   flatpak run --command=virsh org.gnome.Boxes -c qemu:///session qemu-agent-command 'Cutefish Fedora' '{"execute":"guest-ping"}'
   ~~~

   Only one command applies to your installation. Use the same backend as Boxes.
   If Flatpak lacks virsh or agent access, use the native Boxes installation
   or SSH with a reachable host alias. The agent permits root commands and
   file writes in the guest. Use it only with trusted disposable VMs.
4. Install a working Cutefish login session and configure a guest user service
   that starts it on an active local seat. Set session_start and session_stop
   to the corresponding commands. Verify them manually. A user service alone
   does not acquire a graphical seat. For agent transport set agent_user to
   the non-root account with that seat and a running systemd user manager.
   For SSH configure narrowly scoped passwordless sudo for package installation
   and the system journal. SSH must also have access to the user's session bus.
5. Shut down each VM and create a clean snapshot named clean in Boxes. Verify
   that restoration works. Leave the VMs shut down before testing.
6. Install host Python 3, libvirt virsh and optionally OpenSSH and GitHub CLI.
   Flatpak Boxes is invoked with its own virsh and session. Native and Flatpak
   sessions may differ. Choose backend explicitly if detection is ambiguous.

## Run

~~~bash
cp tools/vm-test/config.example.json vm-test.local.json
# Edit names, snapshots, package paths, users and session commands first.
python3 tools/vm-test/run.py --config vm-test.local.json --dry-run
python3 tools/vm-test/run.py --config vm-test.local.json
~~~

Set transport to auto, ssh or agent. For SSH set ssh to user@host and remove
agent_user if no agent is installed. For agent set agent_user and omit ssh.
Auto detects user-mode networking and prefers the agent for it when available.
Use absolute package directories with all packages for the guest architecture.
Alternatively replace packages with an artifact object

~~~json
{"artifact":{"repo":"Knownassa/cutefish-compositor","run_id":"RUN_ID","name":"ARTIFACT_NAME"}}
~~~

Authenticate gh for private artifacts. Dry run performs no VM operations.
Results contain install and session logs, package lists, journal excerpts,
missing icon warnings, a screenshot and a JSON report. Screenshots can be blank
with 3D acceleration. A passing process check does not establish visual
correctness. Review logs and screenshots manually. Logs may contain private data.

VMs cannot validate NVIDIA hardware, real multi-monitor behavior or suspend.
If shutdown times out, inspect the named VM in Boxes. Flatpak may deny access
to the output directory or screenshots. Choose a host-accessible output path.
Do not run the runner as root.
