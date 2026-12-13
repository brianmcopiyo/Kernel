#!/usr/bin/env python3
import os
import socket
import struct
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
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
    from verify_regression_session import run_first_disk_checks, run_first_session
    from verify_regression_reboot import run_reboot_disk_checks, run_reboot_session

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

        run_first_session(monitor)

        monitor_cmd(monitor, "quit")
        qemu.wait(timeout=8)
        qemu = None
        run_first_disk_checks()

        qemu = start_qemu()
        wait_for("Filesystem mounted.", timeout=25.0)
        wait_for("PIT and interrupts enabled.", timeout=10.0)
        wait_idle(minimum=0.8, idle=0.6, timeout=8.0)
        monitor = monitor_connect()
        run_reboot_session(monitor)

        monitor_cmd(monitor, "quit")
        qemu.wait(timeout=8)
        qemu = None
        monitor.close()
        monitor = None
        run_reboot_disk_checks()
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
