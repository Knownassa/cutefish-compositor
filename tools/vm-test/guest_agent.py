"""QEMU guest agent transport for trusted test guests."""
import base64
import json
import re
import shlex
import subprocess
import time


class Agent:
    def __init__(self, virsh, domain, user):
        if not re.fullmatch(r"[a-z_][a-z0-9_-]*", user or ""):
            raise ValueError("Set agent_user to a valid guest username")
        self.virsh, self.domain, self.user = virsh, domain, user
        self.uid = None

    def call(self, execute, **arguments):
        request = {"execute": execute}
        if arguments:
            request["arguments"] = arguments
        result = subprocess.run(self.virsh + ["qemu-agent-command", self.domain,
                                json.dumps(request)], text=True, capture_output=True, timeout=35)
        if result.returncode:
            raise RuntimeError(result.stderr or result.stdout)
        response = json.loads(result.stdout)
        if "error" in response:
            raise RuntimeError(str(response["error"]))
        return response["return"]

    def execute(self, command, timeout=1200):
        pid = self.call("guest-exec", path="/bin/sh", arg=["-c", command],
                        **{"capture-output": True})["pid"]
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            status = self.call("guest-exec-status", pid=pid)
            if status.get("exited"):
                if status.get("out-truncated") or status.get("err-truncated"):
                    raise RuntimeError("Guest agent truncated command output")
                output = b"".join(base64.b64decode(status.get(k, "")) for k in
                                  ("out-data", "err-data")).decode(errors="replace")
                return subprocess.CompletedProcess(command, status.get("exitcode", 1), output)
            time.sleep(0.5)
        raise RuntimeError("Guest command timed out; guest will be shut down")

    def run(self, command, privileged=False):
        if privileged:
            return self.execute(command)
        if self.uid is None:
            result = self.execute("id -u " + shlex.quote(self.user), timeout=30)
            if result.returncode or not result.stdout.strip().isdigit():
                raise RuntimeError("Cannot resolve agent_user UID")
            self.uid = result.stdout.strip()
            if self.uid == "0":
                raise RuntimeError("agent_user must be a non-root user")
        env = ["XDG_RUNTIME_DIR=/run/user/" + self.uid,
               "DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/" + self.uid + "/bus"]
        return self.execute(shlex.join(["runuser", "-u", self.user, "--", "env",
                                        *env, "/bin/sh", "-c", command]))

    def copy(self, source, destination):
        handle = self.call("guest-file-open", path=destination, mode="wb")
        try:
            with source.open("rb") as stream:
                while chunk := stream.read(48 * 1024):
                    count = self.call("guest-file-write", handle=handle,
                                      **{"buf-b64": base64.b64encode(chunk).decode()})["count"]
                    if count != len(chunk):
                        raise RuntimeError("Short guest file write")
        finally:
            self.call("guest-file-close", handle=handle)
