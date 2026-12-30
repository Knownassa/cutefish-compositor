#!/usr/bin/env python3
"""Run only explicitly configured Boxes domains. See README.md."""
import argparse
import json
import pathlib
import shlex
import subprocess
import time

def run(args, timeout=120, check=True):
    result = subprocess.run(args, text=True, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, timeout=timeout)
    if check and result.returncode:
        raise RuntimeError(f"{shlex.join(args)}: {result.stdout}")
    return result

def available(args):
    try:
        return run(args, timeout=15, check=False).returncode == 0
    except (OSError, subprocess.TimeoutExpired):
        return False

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
        if not (vm.get("packages") or vm.get("artifact")) or not all(vm.get(k) for k in ("snapshot", "ssh", "session_start", "session_stop")):
            raise SystemExit("Missing VM configuration")
        if vm["ssh"].startswith("-") or any(c.isspace() for c in vm["ssh"]):
            raise SystemExit("Invalid SSH destination")
    if args.dry_run:
        for vm in vms:
            print(f"{vm['distro']}: {vm['name']} snapshot={vm['snapshot']} "
                  f"packages={vm.get('packages', 'GitHub artifact')} SSH={vm['ssh']} (no VM operations)")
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
            raise SystemExit("Cannot uniquely identify Boxes session; set backend to native or flatpak")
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
        ssh = ["ssh", "-o", "BatchMode=yes", "-o", "ConnectTimeout=5", vm["ssh"]]
        def guest(command, check=True):
            return run(ssh + [command], timeout=1200, check=check)
        try:
            # Never reset an already running guest.
            state = run(virsh + ["domstate", name]).stdout.strip()
            if state != "shut off":
                raise RuntimeError("Domain must be shut off before snapshot restore: " + state)
            snapshots = run(virsh + ["snapshot-list", name, "--name"]).stdout.splitlines()
            if vm["snapshot"] not in snapshots:
                raise RuntimeError("Configured snapshot not found")
            if vm.get("artifact"):
                artifact = vm["artifact"]
                packages = folder / "artifact"
                packages.mkdir()
                run(["gh", "run", "download", str(artifact["run_id"]), "-R",
                     artifact["repo"], "-n", artifact["name"], "-D", str(packages)], timeout=1200)
            else:
                packages = pathlib.Path(vm["packages"]).resolve()
            pattern = {"fedora": "*.rpm", "arch": "*.pkg.tar.zst", "debian": "*.deb"}[vm["distro"]]
            files = sorted(packages.rglob(pattern))
            if not files or not all(p.is_file() for p in files):
                raise RuntimeError("No matching local packages in " + str(packages))
            # Mark ownership before revert, since it can start the domain before returning an error.
            started = True
            run(virsh + ["snapshot-revert", name, vm["snapshot"], "--running"], timeout=180)
            for _ in range(90):
                if available(ssh + ["true"]):
                    break
                time.sleep(2)
            else:
                raise RuntimeError("SSH did not become ready")
            remote = guest("mktemp -d /tmp/cutefish-test.XXXXXXXX").stdout.strip()
            if not remote.startswith("/tmp/cutefish-test.") or "\n" in remote:
                raise RuntimeError("Unexpected guest temporary directory")
            run(["scp", "-o", "BatchMode=yes", *map(str, files), vm["ssh"] + ":" + remote + "/"], timeout=1200)
            q = shlex.quote(remote)
            install = {"fedora": "sudo -n dnf install -y", "arch": "sudo -n pacman -U --noconfirm",
                       "debian": "sudo -n apt-get install -y"}[vm["distro"]]
            result = guest(install + " " + q + "/" + pattern, check=False)
            (folder / "install.log").write_text(result.stdout)
            if result.returncode:
                raise RuntimeError("Package installation failed; see install.log")
            result = guest(vm["session_start"], check=False)
            (folder / "session-start.log").write_text(result.stdout)
            time.sleep(8)
            for label, command in {
                "journal": "journalctl --user -b --no-pager",
                "system-journal": "sudo -n journalctl -b --no-pager _EXE=/usr/bin/cutefish-compositor",
                "session": "loginctl list-sessions --no-pager",
                "compositor": "journalctl --user -b --no-pager _COMM=cutefish-compo",
                "graphics": "command -v glxinfo >/dev/null && glxinfo -B || true",
                "packages": {"fedora": "rpm -qa", "arch": "pacman -Q", "debian": "dpkg-query -W"}[vm["distro"]],
            }.items():
                (folder / (label + ".log")).write_text(guest(command, check=False).stdout)
            journal = (folder / "journal.log").read_text() + (folder / "system-journal.log").read_text()
            (folder / "missing-icons.log").write_text("\n".join(
                line for line in journal.splitlines() if "icon" in line.lower()
                and any(w in line.lower() for w in ("missing", "not found", "failed", "unknown"))))
            shot = run(virsh + ["screenshot", name, str(folder / "screen.ppm")], check=False)
            report["screenshot"] = shot.stdout
            report["pass"] = result.returncode == 0 and guest("pgrep -x cutefish-compo >/dev/null || pgrep -f '^(/usr/bin/)?cutefish-compositor( |$)' >/dev/null", check=False).returncode == 0
            if not report["pass"]:
                report["error"] = "Compositor process not found"
        except Exception as exc:
            report["error"] = str(exc)
        finally:
            if started:
                try:
                    try:
                        guest(vm["session_stop"], check=False)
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
