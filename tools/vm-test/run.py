#!/usr/bin/env python3
"""Test explicitly configured, powered-off Boxes guests."""
import argparse
import json
import pathlib
import re
import shlex
import subprocess
import time
import xml.etree.ElementTree as ET

from guest_agent import Agent


def run(args, timeout=120, check=True):
    result = subprocess.run(args, text=True, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, timeout=timeout)
    if check and result.returncode:
        raise RuntimeError(f"{shlex.join(args)}: {result.stdout}")
    return result


def user_network(xml):
    root = ET.fromstring(xml)
    return any(i.get("type") == "user" or
               (i.find("backend") is not None and i.find("backend").get("type") == "passt")
               for i in root.findall("./devices/interface"))


class SSH:
    def __init__(self, destination):
        self.destination = destination
        self.args = ["ssh", "-o", "BatchMode=yes", "-o", "ConnectTimeout=5", destination]

    def run(self, command, privileged=False):
        if privileged:
            command = "sudo -n sh -c " + shlex.quote(command)
        return run(self.args + [command], timeout=1200, check=False)

    def copy(self, source, destination):
        run(["scp", "-o", "BatchMode=yes", str(source),
             self.destination + ":" + destination], timeout=1200)


def ensure_agent_channel(virsh, name, folder):
    xml = ET.fromstring(run(virsh + ["dumpxml", name, "--inactive"]).stdout)
    if any(t.get("name") == "org.qemu.guest_agent.0"
           for t in xml.findall("./devices/channel/target")):
        return
    channel = folder / "guest-agent-channel.xml"
    channel.write_text("<channel type='unix'><target type='virtio' name='org.qemu.guest_agent.0'/></channel>\n")
    run(virsh + ["attach-device", name, str(channel), "--config"])


def connect(vm, virsh, name, user_mode):
    mode = vm.get("transport", "auto")
    # Prefer the agent for user-mode networking when explicitly provisioned.
    order = (["agent", "ssh"] if user_mode else ["ssh", "agent"]) if mode == "auto" else [mode]
    deadline = time.monotonic() + 180
    errors = {}
    while time.monotonic() < deadline:
        for kind in order:
            try:
                if kind == "agent" and vm.get("agent_user"):
                    transport = Agent(virsh, name, vm["agent_user"])
                    transport.call("guest-ping")
                    result = transport.run("true")
                elif kind == "ssh" and vm.get("ssh"):
                    transport = SSH(vm["ssh"])
                    result = run(transport.args + ["true"], timeout=12, check=False)
                else:
                    continue
                if result.returncode == 0:
                    return kind, transport
                errors[kind] = result.stdout
            except (OSError, RuntimeError, ValueError, subprocess.TimeoutExpired) as exc:
                errors[kind] = str(exc)
        time.sleep(2)
    raise RuntimeError("No guest transport became ready: " + repr(errors))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--config", required=True, type=pathlib.Path)
    parser.add_argument("--dry-run", action="store_true")
    args = parser.parse_args()
    config = json.loads(args.config.read_text())
    vms = config["vms"]
    names = [vm["name"] for vm in vms]
    if not names or len(names) != len(set(names)) or any(not n or n.startswith("-") for n in names):
        raise SystemExit("VM names must be nonempty, unique and not options")
    for vm in vms:
        if vm["distro"] not in ("fedora", "arch", "debian"):
            raise SystemExit("Unsupported distro")
        if not (vm.get("packages") or vm.get("artifact")) or not all(
                vm.get(k) for k in ("snapshot",)):
            raise SystemExit("Missing VM configuration")
        mode = vm.get("transport", "auto")
        if mode not in ("auto", "ssh", "agent"):
            raise SystemExit("Invalid transport")
        if mode in ("auto", "ssh") and not vm.get("ssh") and not vm.get("agent_user"):
            raise SystemExit("Set ssh or agent_user")
        if mode == "ssh" and not vm.get("ssh") or mode == "agent" and not vm.get("agent_user"):
            raise SystemExit("Missing selected transport configuration")
        if vm.get("ssh") and (vm["ssh"].startswith("-") or any(c.isspace() for c in vm["ssh"])):
            raise SystemExit("Invalid SSH destination")
        session_user = vm.get("session_user") or vm.get("agent_user")
        if not re.fullmatch(r"[a-z_][a-z0-9_-]*", session_user or ""):
            raise SystemExit("Set session_user or agent_user to the guest login account")
        if vm.get("agent_user") and not re.fullmatch(r"[a-z_][a-z0-9_-]*", vm["agent_user"]):
            raise SystemExit("Invalid agent_user")
    if args.dry_run:
        for vm in vms:
            print(vm["distro"], vm["name"], "snapshot=" + vm["snapshot"],
                  "transport=" + vm.get("transport", "auto"), "(no VM operations)")
        return
    output = pathlib.Path(config.get("output", "vm-test-results")).resolve()
    output.mkdir(parents=True, exist_ok=True)
    candidates = {"native": ["virsh", "-c", "qemu:///session"],
                  "flatpak": ["flatpak", "run", "--filesystem=" + str(output),
                              "--command=virsh", "org.gnome.Boxes", "-c", "qemu:///session"]}
    backend = config.get("backend", "auto")
    if backend == "auto":
        matches = []
        for key, cmd in candidates.items():
            try:
                result = run(cmd + ["list", "--all", "--name"], timeout=30, check=False)
                if result.returncode == 0 and set(names).issubset(set(result.stdout.splitlines())):
                    matches.append(key)
            except (OSError, subprocess.TimeoutExpired):
                pass
        if len(matches) != 1:
            raise SystemExit("Cannot uniquely identify Boxes session; set backend explicitly")
        backend = matches[0]
    if backend not in candidates:
        raise SystemExit("Invalid backend")
    virsh = candidates[backend]
    domains = set(run(virsh + ["list", "--all", "--name"]).stdout.splitlines())
    if not set(names).issubset(domains):
        raise SystemExit("Configured domain missing from selected session")
    failed = False
    for vm in vms:
        name = vm["name"]
        folder = output / (vm["distro"] + "-" + str(time.time_ns()))
        folder.mkdir()
        report = {"name": name, "distro": vm["distro"], "backend": backend, "pass": False}
        started = False
        guest = None
        try:
            state = run(virsh + ["domstate", name]).stdout.strip()
            if state != "shut off":
                raise RuntimeError("Domain must be shut off before snapshot restore: " + state)
            snapshots = run(virsh + ["snapshot-list", name, "--name"]).stdout.splitlines()
            if vm["snapshot"] not in snapshots:
                raise RuntimeError("Configured snapshot not found")
            report["user_mode_network"] = user_network(run(virsh + ["dumpxml", name]).stdout)
            pattern = {"fedora": "*.rpm", "arch": "*.pkg.tar.zst", "debian": "*.deb"}[vm["distro"]]
            if vm.get("artifact"):
                artifact = vm["artifact"]
                packages = folder / "artifact"
                packages.mkdir()
                run(["gh", "run", "download", str(artifact["run_id"]), "-R",
                     artifact["repo"], "-n", artifact["name"], "-D", str(packages)], timeout=1200)
            else:
                packages = pathlib.Path(vm["packages"]).resolve()
            files = sorted(p for p in packages.rglob(pattern) if p.is_file())
            if not files or any(not re.fullmatch(r"[A-Za-z0-9_.+~:-]+", p.name) for p in files):
                raise RuntimeError("No packages or unsafe package filenames")
            if len({p.name for p in files}) != len(files):
                raise RuntimeError("Duplicate package filenames")
            snapshot_xml = ET.fromstring(run(virsh + ["snapshot-dumpxml", name, vm["snapshot"]]).stdout)
            if snapshot_xml.findtext("state") != "shutoff":
                raise RuntimeError("Clean snapshot must be taken with the VM shut down")
            started = True
            run(virsh + ["snapshot-revert", name, vm["snapshot"]], timeout=180)
            if run(virsh + ["domstate", name]).stdout.strip() != "shut off":
                raise RuntimeError("Snapshot did not restore a powered-off VM")
            if vm.get("transport", "auto") != "ssh" and vm.get("agent_user"):
                ensure_agent_channel(virsh, name, folder)
            run(virsh + ["start", name], timeout=180)
            kind, guest = connect(vm, virsh, name, report["user_mode_network"])
            report["transport"] = kind
            remote = guest.run("mktemp -d /tmp/cutefish-test.XXXXXXXX").stdout.strip()
            if not re.fullmatch(r"/tmp/cutefish-test\.[A-Za-z0-9]+", remote):
                raise RuntimeError("Unexpected guest temporary directory")
            destinations = []
            for file in files:
                dest = remote + "/" + file.name
                guest.copy(file, dest)
                destinations.append(dest)
            install = {"fedora": "dnf install -y", "arch": "pacman -U --noconfirm",
                       "debian": "apt-get install -y"}[vm["distro"]]
            result = guest.run(install + " " + shlex.join(destinations), privileged=True)
            (folder / "install.log").write_text(result.stdout)
            if result.returncode:
                raise RuntimeError("Package installation failed; see install.log")
            marker = guest.run("touch /run/cutefish-test-installed", privileged=True)
            if marker.returncode:
                raise RuntimeError("Could not signal package installation: " + marker.stdout)
            session_user = vm.get("session_user") or vm["agent_user"]
            deadline = time.monotonic() + 180
            while True:
                status = guest.run("/usr/local/libexec/cutefish-test-status " + shlex.quote(session_user),
                                   privileged=True)
                if status.returncode == 0 or time.monotonic() >= deadline:
                    break
                time.sleep(3)
            (folder / "session-status.log").write_text(status.stdout)
            report["session_active"] = status.returncode == 0
            for label, command in {
                "journal": "journalctl --user -b --no-pager",
                "compositor": "journalctl --user -b --no-pager -t cutefish-test-session",
                "session": "loginctl list-sessions --no-pager",
                "graphics": "command -v glxinfo >/dev/null && glxinfo -B || true",
                "packages": {"fedora": "rpm -qa", "arch": "pacman -Q",
                             "debian": "dpkg-query -W"}[vm["distro"]],
            }.items():
                (folder / (label + ".log")).write_text(guest.run(command).stdout)
            system = guest.run("journalctl -b --no-pager -u greetd.service; journalctl -b --no-pager _EXE=/usr/bin/cutefish-compositor; journalctl -b --no-pager -t cutefish-test-session",
                               privileged=True)
            (folder / "system-journal.log").write_text(system.stdout)
            journal = (folder / "journal.log").read_text() + system.stdout
            (folder / "missing-icons.log").write_text("\n".join(
                line for line in journal.splitlines() if "icon" in line.lower()
                and any(w in line.lower() for w in ("missing", "not found", "failed", "unknown"))))
            shot = run(virsh + ["screenshot", name, str(folder / "screen.ppm")], check=False)
            report["screenshot"] = {"exit": shot.returncode, "message": shot.stdout}
            report["pass"] = report["session_active"]
            if not report["pass"]:
                report["error"] = "Active local Cutefish session and Wayland socket not found"

        except Exception as exc:
            report["error"] = str(exc)
        finally:
            if started:
                try:
                    if guest:
                        try:
                            guest.run("systemctl stop greetd.service", privileged=True)
                        except (OSError, subprocess.TimeoutExpired, RuntimeError):
                            pass
                    run(virsh + ["shutdown", name], timeout=60, check=False)
                    for _ in range(60):
                        if run(virsh + ["domstate", name]).stdout.strip() == "shut off":
                            break
                        time.sleep(2)
                    else:
                        report["pass"] = False
                        report["shutdown"] = "Timed out; VM left running for manual shutdown"
                except Exception as exc:
                    report["pass"] = False
                    report["shutdown"] = str(exc)
            (folder / "report.json").write_text(json.dumps(report, indent=2) + "\n")
        print(name, "PASS" if report["pass"] else "FAIL", folder)
        failed |= not report["pass"]
    raise SystemExit(1 if failed else 0)


if __name__ == "__main__":
    main()
