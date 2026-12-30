# Boxes VM tests

Run on the Linux host as the same user that runs GNOME Boxes. This restores the
configured clean snapshots, installs packages and shuts down the named guests.
All changes since the snapshot will be discarded. Use dedicated test VMs.

## One-time setup

1. Create Fedora, Arch and Debian VMs in Boxes. Install an SSH server in each,
   enable it, and set up SSH key access from the host. Use stable guest addresses
   or SSH host aliases. Verify host keys with `ssh` before running.
2. Install a working Cutefish login session and configure a guest user session
   service that starts it on an active local seat. Set its start and stop commands
   in the config. A plain SSH shell does not acquire a graphical seat. Verify the
   service manually first. Configure narrowly scoped passwordless sudo for the
   package install command and reading the system journal, or the run will fail.
3. Shut down each VM and create a clean snapshot named `clean` in Boxes.
   Verify the snapshot can be restored. Keep the VMs shut down before testing.
4. Install host Python 3, OpenSSH, libvirt virsh and optionally GitHub CLI.
   For Flatpak Boxes install Flatpak; the runner invokes virsh inside the Boxes
   sandbox. Native and Flatpak sessions can differ. If both match, choose the
   backend explicitly.
5. Copy `config.example.json` to a private config and replace every VM name,
   SSH destination, snapshot, package directory and session command. The example
   names are placeholders. Set `backend` to `flatpak`, `native` or `auto`.

## Run

```bash
cp tools/vm-test/config.example.json vm-test.local.json
# Edit vm-test.local.json before continuing.
python3 tools/vm-test/run.py --config vm-test.local.json --dry-run
python3 tools/vm-test/run.py --config vm-test.local.json
```

Use absolute package directories containing all required packages for that
architecture. Alternatively replace `packages` with an `artifact` object:

```json
{"artifact":{"repo":"Knownassa/cutefish-compositor","run_id":"RUN_ID","name":"ARTIFACT_NAME"}}
```

Authenticate `gh` for private artifacts. Dry run prints the plan without
contacting libvirt or SSH. The runner refuses running VMs, missing snapshots,
unknown domains and ambiguous backends. It never force-powers off a guest.
If shutdown times out, inspect the named VM in Boxes.

Results contain install and session logs, package lists, journal excerpts,
missing icon warnings, screenshot and a JSON report. Screenshots may be blank
with 3D acceleration. A successful process check does not establish visual
correctness. Review the screenshot and logs manually. Results can contain
private session information.

VMs cannot validate NVIDIA hardware, real multi-monitor behavior or suspend.
Flatpak Boxes may deny access to the output directory or screenshot support;
check the reported error and use a host-accessible directory. Do not run the
script as root.
