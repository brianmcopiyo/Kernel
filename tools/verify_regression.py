#!/usr/bin/env python3
import os
import socket
import struct
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
WORK = Path("/tmp/kernel-verify")
SERIAL = WORK / "serial.log"
MONITOR = WORK / "qemu.monitor"
MONITOR_PORT = 45555
DISK = WORK / "disk.img"
ISO = ROOT / "build" / "kernel.iso"
KERNEL = ROOT / "build" / "kernel.elf"
PLACED = ROOT / "build" / "iso_root" / "boot" / "kernel.elf"

SPECIAL = {
    " ": "spc",
    ".": "dot",
    "/": "slash",
    "-": "minus",
    ";": "semicolon",
    "=": "equal",
    "&": "shift-7",
    "$": "shift-4",
    "_": "shift-minus",
    ">": "shift-dot",
    "|": "shift-backslash",
    "*": "shift-8",
    "?": "shift-slash",
    '"': "shift-apostrophe",
    "'": "apostrophe",
    "\\": "backslash",
    ":": "shift-semicolon",
    ",": "comma",
}


class Failure(Exception):
    pass


def key_name(ch):
    if ch in SPECIAL:
        return SPECIAL[ch]
    if "A" <= ch <= "Z":
        return "shift-" + ch.lower()
    if ch.isalnum():
        return ch
    raise Failure("unsupported key " + repr(ch))


def read_serial():
    if not SERIAL.exists():
        return ""
    return SERIAL.read_text(encoding="latin1", errors="replace")


def wait_for(text, timeout=20.0):
    deadline = time.time() + timeout
    while time.time() < deadline:
        if text in read_serial():
            return
        time.sleep(0.1)
    raise Failure("timed out waiting for " + text)


def wait_idle(minimum=0.4, idle=0.5, timeout=12.0):
    time.sleep(minimum)
    deadline = time.time() + timeout
    last = read_serial()
    stable = time.time()
    while time.time() < deadline:
        time.sleep(0.15)
        now = read_serial()
        if now != last:
            last = now
            stable = time.time()
        elif time.time() - stable >= idle:
            return
    return


def monitor_connect():
    deadline = time.time() + 10.0
    use_unix = hasattr(socket, "AF_UNIX")
    while time.time() < deadline:
        if use_unix:
            if MONITOR.exists():
                sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
                try:
                    sock.connect(str(MONITOR))
                    sock.settimeout(2.0)
                    try:
                        sock.recv(4096)
                    except socket.timeout:
                        pass
                    return sock
                except OSError:
                    sock.close()
        else:
            sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            try:
                sock.connect(("127.0.0.1", MONITOR_PORT))
                sock.settimeout(2.0)
                try:
                    sock.recv(4096)
                except socket.timeout:
                    pass
                return sock
            except OSError:
                sock.close()
        time.sleep(0.1)
    raise Failure("QEMU monitor did not start")


def monitor_cmd(sock, command):
    sock.sendall((command + "\n").encode("ascii"))
    time.sleep(0.02)
    try:
        sock.recv(4096)
    except socket.timeout:
        pass


def type_line(sock, line):
    for ch in line:
        monitor_cmd(sock, "sendkey " + key_name(ch))
        time.sleep(0.03)
    monitor_cmd(sock, "sendkey ret")


def run_command(sock, line, pause=0.6, wait_text=None):
    before = len(read_serial())
    type_line(sock, line)
    if wait_text is not None:
        deadline = time.time() + 20.0
        while time.time() < deadline:
            out = read_serial()[before:]
            if wait_text in out:
                wait_idle(minimum=0.25, idle=0.4, timeout=6.0)
                return read_serial()[before:]
            time.sleep(0.1)
        wait_idle(minimum=pause, idle=0.55, timeout=8.0)
        return read_serial()[before:]
    wait_idle(minimum=pause, idle=0.55, timeout=14.0)
    return read_serial()[before:]


def expect_contains(output, needle, label):
    if needle not in output:
        raise Failure(label + " missing " + needle + "\n" + output[-800:])


def make_disk():
    data = bytearray(2 * 1024 * 1024)
    struct.pack_into("<IIII", data, 512, 0x52465331, 1, 0, 0)
    DISK.write_bytes(data)


def read_rfs1_file(name):
    data = DISK.read_bytes()
    magic, version, count, reserved = struct.unpack_from("<IIII", data, 512)
    if magic != 0x52465331:
        raise Failure("RFS1 magic missing after verification")
    entries = []
    offset = 512 + 16
    entry_size = 32 + 4 + 4 + 1 + 1 + 1 + 1
    for i in range(count):
        raw = data[offset + i * entry_size: offset + (i + 1) * entry_size]
        entry_name = raw[:32].split(b"\x00", 1)[0].decode("latin1")
        start, size = struct.unpack_from("<II", raw, 32)
        entries.append((entry_name, start, size, raw[40], raw[41], raw[42]))
    for entry_name, start, size, kind, parent, flags in entries:
        if entry_name == name and kind == 1:
            payload = data[start * 512: start * 512 + size]
            return payload
    raise Failure("RFS1 file not found: " + name)


def start_server():
    env = os.environ.copy()
    Path("/tmp/store-system-version").write_text("2\n", encoding="utf-8")
    proc = subprocess.Popen(
        [sys.executable, str(ROOT / "tools" / "app_server.py"), "--host", "0.0.0.0", "--port", "8080"],
        cwd=str(ROOT),
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
        env=env,
    )
    time.sleep(0.4)
    if proc.poll() is not None:
        raise Failure("app server failed to start on port 8080")
    return proc


def qemu_path(path):
    return str(path).replace("\\", "/")


def start_qemu():
    if MONITOR.exists():
        MONITOR.unlink()
    if SERIAL.exists():
        SERIAL.unlink()
    if hasattr(socket, "AF_UNIX"):
        monitor_arg = "unix:" + qemu_path(MONITOR) + ",server,nowait"
    else:
        monitor_arg = "tcp:127.0.0.1:" + str(MONITOR_PORT) + ",server,nowait"
    cmd = [
        "qemu-system-x86_64",
        "-M", "q35",
        "-smp", "4",
        "-cdrom", qemu_path(ISO),
        "-drive", "file=" + qemu_path(DISK) + ",if=none,id=hd0,format=raw",
        "-device", "ide-hd,drive=hd0",
        "-vga", "std",
        "-netdev", "user,id=net0",
        "-device", "e1000,netdev=net0",
        "-serial", "file:" + qemu_path(SERIAL),
        "-monitor", monitor_arg,
        "-display", "none",
        "-no-reboot",
    ]
    return subprocess.Popen(cmd, cwd=str(ROOT), stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)


def stop_proc(proc):
    if proc is None:
        return
    if proc.poll() is None:
        proc.terminate()
        try:
            proc.wait(timeout=5)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.wait(timeout=5)


def main():
    WORK.mkdir(parents=True, exist_ok=True)
    subprocess.check_call(["make", "iso"], cwd=str(ROOT))
    if not PLACED.exists() or PLACED.read_bytes() != KERNEL.read_bytes():
        raise Failure("boot medium placement boot():/boot/kernel.elf does not match the built kernel")
    conf = (ROOT / "limine.conf").read_text(encoding="utf-8")
    if "boot():/boot/kernel.elf" not in conf:
        raise Failure("limine.conf does not load boot():/boot/kernel.elf")

    make_disk()
    server = None
    qemu = None
    monitor = None
    failures = []
    try:
        server = start_server()
        qemu = start_qemu()
        wait_for("Filesystem mounted.", timeout=25.0)
        wait_for("PIT and interrupts enabled.", timeout=10.0)
        wait_idle(minimum=0.8, idle=0.6, timeout=8.0)
        monitor = monitor_connect()

        boot = read_serial()
        for marker in (
            "Kernel initialized.",
            "SMP initialized.",
            "Memory pools initialized.",
            "GPU adapters initialized.",
            "Network initialized.",
            "AHCI initialized.",
            "Filesystem mounted.",
        ):
            expect_contains(boot, marker, "boot")

        out = run_command(monitor, "cpu info")
        expect_contains(out, "cores", "cpu info")
        expect_contains(out, "4", "cpu info")

        out = run_command(monitor, "cpu list")
        expect_contains(out, "cpu", "cpu list")
        expect_contains(out, "queue", "cpu list")
        expect_contains(out, "role", "cpu list")
        expect_contains(out, "preempt", "cpu list")
        expect_contains(out, "ticks", "cpu list")

        out = run_command(monitor, "cpu select 1")
        expect_contains(out, "cpu", "cpu select")

        out = run_command(monitor, "cpu dispatch 1 whoami", pause=2.0, wait_text="completed cpu")
        expect_contains(out, "dispatch cpu", "cpu dispatch")
        expect_contains(out, "whoami", "cpu dispatch")
        expect_contains(out, "user", "cpu dispatch")

        out = run_command(monitor, "cpu dispatch auto id", pause=2.0, wait_text="completed cpu")
        expect_contains(out, "dispatch cpu", "cpu dispatch auto")
        expect_contains(out, "uid", "cpu dispatch auto")

        for step in range(8):
            target = "1" if step % 2 == 0 else "auto"
            out = run_command(monitor, "cpu dispatch " + target + " whoami", pause=1.6, wait_text="completed cpu")
            expect_contains(out, "dispatch cpu", "cpu dispatch stress")
            expect_contains(out, "completed cpu", "cpu dispatch stress")
            expect_contains(out, "root", "cpu dispatch stress")
        out = run_command(monitor, "smp stats")
        expect_contains(out, "done", "smp stats after stress")
        expect_contains(out, "queue", "smp stats after stress")

        out = run_command(monitor, "smp stats")
        expect_contains(out, "cpu", "smp stats")
        expect_contains(out, "done", "smp stats")

        out = run_command(monitor, "mem info")
        expect_contains(out, "pools", "mem info")
        expect_contains(out, "extents", "mem info")
        expect_contains(out, "fragments", "mem info")
        expect_contains(out, "free", "mem info")
        expect_contains(out, "cached", "mem info")

        out = run_command(monitor, "mem pools")
        expect_contains(out, "pool", "mem pools")
        expect_contains(out, "fragments", "mem pools")
        expect_contains(out, "dma", "mem pools")
        expect_contains(out, "normal", "mem pools")

        out = run_command(monitor, "mem regions")
        expect_contains(out, "region", "mem regions")
        expect_contains(out, "free", "mem regions")
        expect_contains(out, "fragments", "mem regions")

        out = run_command(monitor, "mem alloc normal 16")
        expect_contains(out, "allocated", "mem alloc")
        out = run_command(monitor, "mem alloc dma 32")
        expect_contains(out, "allocated", "mem alloc dma")
        out = run_command(monitor, "mem free normal 16")
        expect_contains(out, "freed", "mem free")
        out = run_command(monitor, "mem free dma 32")
        expect_contains(out, "freed", "mem free dma")
        for step in range(6):
            size = str(16 + step * 8)
            out = run_command(monitor, "mem alloc normal " + size)
            expect_contains(out, "allocated", "mem alloc churn")
            expect_contains(out, "addr", "mem alloc churn")
        out = run_command(monitor, "mem info")
        expect_contains(out, "extents", "mem info after churn")
        for step in range(6):
            size = str(16 + step * 8)
            out = run_command(monitor, "mem free normal " + size)
            expect_contains(out, "freed", "mem free churn")
        out = run_command(monitor, "mem alloc normal 16")
        expect_contains(out, "allocated", "mem alloc after coalesce")
        out = run_command(monitor, "mem free normal 16")
        expect_contains(out, "freed", "mem free after coalesce")
        out = run_command(monitor, "mem pools")
        expect_contains(out, "cached", "mem pools after coalesce")
        expect_contains(out, "fragments", "mem pools after coalesce")
        out = run_command(monitor, "mem free high 16")
        expect_contains(out, "error", "mem free unmatched")
        out = run_command(monitor, "mem alloc high 16")
        if "allocated" not in out and "error" not in out:
            raise Failure("mem alloc high produced no status\n" + out[-400:])

        out = run_command(monitor, "gpu list")
        expect_contains(out, "gpu", "gpu list")
        expect_contains(out, "res", "gpu list")

        out = run_command(monitor, "gpu info")
        expect_contains(out, "gpus", "gpu info")

        out = run_command(monitor, "gpu test 0")
        expect_contains(out, "rendered gpu", "gpu test 0")
        out = run_command(monitor, "gpu test 1")
        expect_contains(out, "rendered gpu", "gpu test 1")

        out = run_command(monitor, "gpu select 1")
        expect_contains(out, "gpu", "gpu select 1")
        expect_contains(out, "cols", "gpu select 1")
        out = run_command(monitor, "gpu info")
        expect_contains(out, "active", "gpu info after select")
        out = run_command(monitor, "gpu select 0")
        expect_contains(out, "gpu", "gpu select 0")
        expect_contains(out, "rows", "gpu select 0")
        for step in range(4):
            out = run_command(monitor, "gpu test 1")
            expect_contains(out, "rendered gpu", "gpu test stress")
            out = run_command(monitor, "gpu select 1")
            expect_contains(out, "cols", "gpu select stress")
            out = run_command(monitor, "gpu select 0")
            expect_contains(out, "rows", "gpu select restore")
            out = run_command(monitor, "gpu info")
            expect_contains(out, "active", "gpu info stress")

        out = run_command(monitor, "whoami")
        expect_contains(out, "root", "whoami")
        out = run_command(monitor, "id")
        expect_contains(out, "uid", "id")
        out = run_command(monitor, "user list")
        expect_contains(out, "root", "user list")
        expect_contains(out, "user", "user list")
        out = run_command(monitor, "user add alice")
        expect_contains(out, "added", "user add")
        out = run_command(monitor, "su alice")
        expect_contains(out, "alice", "su alice")
        out = run_command(monitor, "whoami")
        expect_contains(out, "alice", "whoami alice")
        out = run_command(monitor, "user add bob")
        expect_contains(out, "denied", "user add privilege")
        out = run_command(monitor, "su root")
        expect_contains(out, "root", "su root")
        out = run_command(monitor, "store")
        out = run_command(monitor, "su alice")
        expect_contains(out, "alice", "store session su")
        out = run_command(monitor, "whoami")
        expect_contains(out, "alice", "store session whoami")
        out = run_command(monitor, "exit")
        out = run_command(monitor, "whoami")
        expect_contains(out, "alice", "user preserved after store exit")
        out = run_command(monitor, "id")
        expect_contains(out, "alice", "id after store exit")
        out = run_command(monitor, "user add bob")
        expect_contains(out, "denied", "user add after store exit")
        out = run_command(monitor, "su root")
        expect_contains(out, "root", "su root after session")
        out = run_command(monitor, "store install system", pause=1.2)
        if "Installed" in out and "system" in out and "built in" not in out and "error" not in out.lower() and "reject" not in out.lower():
            raise Failure("install system was not rejected\n" + out[-400:])
        out = run_command(monitor, "store uninstall system")
        if "uninstalled" in out.lower() and "cannot" not in out.lower():
            raise Failure("uninstall system was not rejected\n" + out[-400:])
        out = run_command(monitor, "exit")
        out = run_command(monitor, "whoami")
        expect_contains(out, "root", "user preserved after install checks")
        out = run_command(monitor, "store")
        out = run_command(monitor, "su alice")
        expect_contains(out, "alice", "store session su before quit")
        out = run_command(monitor, "quit")
        out = run_command(monitor, "whoami")
        expect_contains(out, "alice", "user preserved after store quit")
        out = run_command(monitor, "cat /etc/users.db")
        if "root:0:admin" in out and "denied" not in out.lower() and "Permission" not in out and "rejected" not in out.lower() and "error" not in out.lower():
            raise Failure("standard user read of users.db was not denied\n" + out[-400:])
        out = run_command(monitor, "chmod rw /apps/clock")
        expect_contains(out, "denied", "standard user apps mode change")
        out = run_command(monitor, "chown alice /apps/clock")
        expect_contains(out, "denied", "standard user chown")
        out = run_command(monitor, "su user")
        expect_contains(out, "user", "su user")
        out = run_command(monitor, "id")
        expect_contains(out, "1000", "standard user id")
        out = run_command(monitor, "su root")
        expect_contains(out, "root", "su root after privilege checks")

        out = run_command(monitor, "cat /etc/users.db")
        expect_contains(out, "root:0:admin", "users.db")
        expect_contains(out, "alice", "users.db")
        out = run_command(monitor, "cat /etc/perms.db")
        if "Store error" in out:
            raise Failure("perms.db read failed\n" + out[-400:])

        out = run_command(monitor, "store list", pause=1.4)
        expect_contains(out, "system", "store list")
        expect_contains(out, "store", "store list")
        out = run_command(monitor, "store install clock", pause=1.4)
        expect_contains(out, "Installed", "store install clock")
        out = run_command(monitor, "store install hello", pause=1.4)
        expect_contains(out, "Installed", "store install hello")
        out = run_command(monitor, "cd apps")
        out = run_command(monitor, "ls")
        expect_contains(out, "clock", "app directories")
        expect_contains(out, "registry.db", "app registry listing")
        out = run_command(monitor, "cd /")
        out = run_command(monitor, "cat /apps/registry.db")
        expect_contains(out, "clock|", "apps registry")
        expect_contains(out, "/apps/clock", "apps registry path")
        out = run_command(monitor, "cat /packages.db")
        expect_contains(out, "clock", "packages.db")
        out = run_command(monitor, "store policy")
        expect_contains(out, "/apps/registry.db", "protected registry")
        expect_contains(out, "/etc/users.db", "protected users")
        expect_contains(out, "/boot/kernel.elf", "protected boot image")
        expect_contains(out, "/store/staging/kernel.elf", "protected staging image")
        expect_contains(out, "/store/system.next", "protected pending state")
        out = run_command(monitor, "store exec clock write /apps/registry.db bad")
        expect_contains(out, "Protected path rejected.", "registry write protection")
        out = run_command(monitor, "store exec hello write /etc/users.db bad")
        expect_contains(out, "Protected path rejected.", "users write protection")

        out = run_command(monitor, "store check", pause=1.4)
        expect_contains(out, "system", "store check")
        out = run_command(monitor, "store update system", pause=1.6)
        expect_contains(out, "Staged", "store update system")
        expect_contains(out, "/store/staging/kernel.elf", "staging path")
        expect_contains(out, "/boot/kernel.elf", "boot path")
        expect_contains(out, "reboot", "reboot notice")
        expect_contains(out, "boot():/boot/kernel.elf", "limine path")
        out = run_command(monitor, "store apply")
        expect_contains(out, "Prepared", "store apply")
        expect_contains(out, "boot():/boot/kernel.elf", "apply limine path")
        out = run_command(monitor, "cat /store/system.next")
        expect_contains(out, "/store/staging/kernel.elf", "pending staging")
        expect_contains(out, "/boot/kernel.elf", "pending boot")
        expect_contains(out, "boot():/boot/kernel.elf", "pending limine")
        out = run_command(monitor, "stat /store/staging/kernel.elf")
        expect_contains(out, "kernel.elf", "staged image")
        out = run_command(monitor, "stat /boot/kernel.elf")
        expect_contains(out, "kernel.elf", "boot image")

        out = run_command(monitor, "cpu info > cpuinfo.txt")
        out = run_command(monitor, "pwd | cat > pipeout.txt")
        out = run_command(monitor, "cat cpuinfo.txt")
        expect_contains(out, "cores", "redirected cpu info")
        out = run_command(monitor, "cat pipeout.txt")
        expect_contains(out, "/", "piped redirect")

        serial = read_serial()
        if "\x1b[38;2;210;153;34m" not in serial:
            raise Failure("amber console color was not emitted")
        if "\x1b[38;2;126;231;135m" not in serial:
            raise Failure("green console color was not emitted")

        monitor_cmd(monitor, "quit")
        qemu.wait(timeout=8)
        qemu = None

        redirected = read_rfs1_file("cpuinfo.txt")
        piped = read_rfs1_file("pipeout.txt")
        if b"\x1b" in redirected or b"\x1b" in piped:
            raise Failure("redirected or piped output contains ANSI sequences")
        if b"cores" not in redirected:
            raise Failure("redirected cpu info file is incomplete")

        users = read_rfs1_file("users.db")
        if b"root:0:admin" not in users or b"alice:" not in users:
            raise Failure("users.db persistence is incomplete")
        if b"#checksum " not in users:
            raise Failure("users.db checksum trailer is missing")
        perms = read_rfs1_file("perms.db")
        if b"#checksum " not in perms:
            raise Failure("perms.db checksum trailer is missing")
        registry = read_rfs1_file("registry.db")
        if b"clock|" not in registry:
            raise Failure("apps registry persistence is incomplete")
        if b"#checksum " not in registry:
            raise Failure("apps registry checksum trailer is missing")
        packages = read_rfs1_file("packages.db")
        if b"clock" not in packages:
            raise Failure("packages.db persistence is incomplete")
        if b"#checksum " not in packages:
            raise Failure("packages.db checksum trailer is missing")
        pending = read_rfs1_file("system.next")
        staged = read_rfs1_file("kernel.elf")
        if b"checksum " not in pending:
            raise Failure("pending update does not record a staged checksum")
        if b"/store/staging/kernel.elf" not in pending:
            raise Failure("pending update does not record the staging path")
        if b"/boot/kernel.elf" not in pending or b"boot():/boot/kernel.elf" not in pending:
            raise Failure("pending update does not record boot placement paths")
        if not staged.startswith(b"\x7fELF"):
            raise Failure("staged system image is not an ELF payload")
        if PLACED.read_bytes() != KERNEL.read_bytes():
            raise Failure("boot medium kernel changed during verification")

        qemu = start_qemu()
        wait_for("Filesystem mounted.", timeout=25.0)
        wait_for("PIT and interrupts enabled.", timeout=10.0)
        wait_idle(minimum=0.8, idle=0.6, timeout=8.0)
        monitor = monitor_connect()

        reboot = read_serial()
        expect_contains(reboot, "Filesystem mounted.", "reboot mount")
        expect_contains(reboot, "SMP initialized.", "reboot smp")

        out = run_command(monitor, "whoami")
        expect_contains(out, "root", "reboot whoami")
        out = run_command(monitor, "user list")
        expect_contains(out, "root", "reboot user list")
        expect_contains(out, "alice", "reboot user list")
        out = run_command(monitor, "cat /etc/users.db")
        expect_contains(out, "root:0:admin", "reboot users.db")
        expect_contains(out, "alice", "reboot users.db")
        out = run_command(monitor, "cat /etc/perms.db")
        if "Store error" in out:
            raise Failure("perms.db did not persist across reboot\n" + out[-400:])
        out = run_command(monitor, "cat /packages.db")
        expect_contains(out, "clock", "reboot packages.db")
        expect_contains(out, "hello", "reboot packages.db")
        out = run_command(monitor, "cat /apps/registry.db")
        expect_contains(out, "clock|", "reboot apps registry")
        expect_contains(out, "/apps/clock", "reboot apps registry path")
        out = run_command(monitor, "cat /store/system.next")
        expect_contains(out, "/store/staging/kernel.elf", "reboot pending staging")
        expect_contains(out, "/boot/kernel.elf", "reboot pending boot")
        expect_contains(out, "boot():/boot/kernel.elf", "reboot pending limine")
        out = run_command(monitor, "stat /store/staging/kernel.elf")
        expect_contains(out, "kernel.elf", "reboot staged image")
        out = run_command(monitor, "stat /boot/kernel.elf")
        expect_contains(out, "kernel.elf", "reboot boot image")
        out = run_command(monitor, "cat cpuinfo.txt")
        expect_contains(out, "cores", "reboot redirected file")
        out = run_command(monitor, "cpu info")
        expect_contains(out, "cores", "reboot cpu info")
        expect_contains(out, "4", "reboot cpu info")
        out = run_command(monitor, "store policy")
        expect_contains(out, "/etc/users.db", "reboot protected users")
        expect_contains(out, "/boot/kernel.elf", "reboot protected boot image")
        out = run_command(monitor, "store apply")
        expect_contains(out, "Prepared", "reboot store apply")
        expect_contains(out, "boot():/boot/kernel.elf", "reboot apply limine path")

        monitor_cmd(monitor, "quit")
        qemu.wait(timeout=8)
        qemu = None
        monitor.close()
        monitor = None

        if read_rfs1_file("users.db").find(b"alice:") < 0:
            raise Failure("users.db lost alice after reboot")
        if b"clock" not in read_rfs1_file("packages.db"):
            raise Failure("packages.db lost clock after reboot")
        if b"/store/staging/kernel.elf" not in read_rfs1_file("system.next"):
            raise Failure("system.next lost staging path after reboot")
        if b"#checksum " not in read_rfs1_file("users.db"):
            raise Failure("users.db lost checksum after reboot")
        if b"#checksum " not in read_rfs1_file("perms.db"):
            raise Failure("perms.db lost checksum after reboot")
        if b"#checksum " not in read_rfs1_file("packages.db"):
            raise Failure("packages.db lost checksum after reboot")
        if b"#checksum " not in read_rfs1_file("registry.db"):
            raise Failure("apps registry lost checksum after reboot")
        if b"checksum " not in read_rfs1_file("system.next"):
            raise Failure("system.next lost checksum after reboot")
        if not read_rfs1_file("kernel.elf").startswith(b"\x7fELF"):
            raise Failure("staged kernel.elf lost ELF header after reboot")
        if PLACED.read_bytes() != KERNEL.read_bytes():
            raise Failure("boot medium placement changed after reboot")
    except Failure as exc:
        failures.append(str(exc))
    finally:
        if monitor is not None:
            try:
                monitor.close()
            except OSError:
                pass
        stop_proc(qemu)
        stop_proc(server)

    if failures:
        print("FAIL")
        for item in failures:
            print(item)
        if SERIAL.exists():
            print("--- serial tail ---")
            print(read_serial()[-2000:])
        return 1
    print("PASS")
    print("SMP, memory, GPU, auth, permission, store, registry, RFS1, color, redirect, staging, stress, and reboot checks succeeded")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Failure as exc:
        print("FAIL")
        print(str(exc))
        sys.exit(1)
