#!/usr/bin/env python3
import os
import shutil
import socket
import struct
import subprocess
import sys
import time
from pathlib import Path
from verify_capability_forbidden import (
    FORBIDDEN_8BIT, FORBIDDEN_16BIT, FORBIDDEN_32BIT,
)
from verify_capability_required import (
    FORBIDDEN_64BIT, REQUIRED_64BIT,
)
from verify_capability_required_narrow import (
    REQUIRED_8BIT, REQUIRED_16BIT, REQUIRED_32BIT,
)
from verify_capability_checks import (
    CHECKS_8BIT, CHECKS_16BIT, CHECKS_32BIT,
)
from verify_capability_checks64 import CHECKS_64BIT

ROOT = Path(__file__).resolve().parent.parent.parent
WORK = ROOT / "build" / "capability_smoke"
SERIAL_PORTS = {
    "8bit": 45556,
    "16bit": 45557,
    "32bit": 45558,
    "64bit": 45559,
    "default": 45560,
}
LIMINE_DIR = Path(os.environ.get(
    "LIMINE_DIR",
    "/usr/local/share/limine",
))


class Failure(Exception):
    pass


def qemu_path(path):
    return str(path).replace("\\", "/")


def which(name):
    found = shutil.which(name)
    if not found:
        raise Failure("missing tool " + name)
    return found


def elf_symbol_names(path):
    data = path.read_bytes()
    if data[:4] != b"\x7fELF":
        raise Failure(str(path) + " is not ELF")
    if data[4] != 2:
        raise Failure(str(path) + " is not ELF64")
    e_shoff = struct.unpack_from("<Q", data, 40)[0]
    e_shentsize = struct.unpack_from("<H", data, 58)[0]
    e_shnum = struct.unpack_from("<H", data, 60)[0]
    e_shstrndx = struct.unpack_from("<H", data, 62)[0]
    shstr = e_shoff + e_shstrndx * e_shentsize
    shstr_off = struct.unpack_from("<Q", data, shstr + 24)[0]
    shstr_size = struct.unpack_from("<Q", data, shstr + 32)[0]
    shstrtab = data[shstr_off:shstr_off + shstr_size]
    symtab_off = None
    symtab_size = None
    strtab_off = None
    strtab_size = None
    for i in range(e_shnum):
        sh = e_shoff + i * e_shentsize
        name_off = struct.unpack_from("<I", data, sh)[0]
        sh_type = struct.unpack_from("<I", data, sh + 4)[0]
        name = shstrtab[name_off:].split(b"\x00", 1)[0].decode("ascii", errors="replace")
        offset = struct.unpack_from("<Q", data, sh + 24)[0]
        size = struct.unpack_from("<Q", data, sh + 32)[0]
        if name == ".symtab" and sh_type == 2:
            symtab_off = offset
            symtab_size = size
        if name == ".strtab" and sh_type == 3:
            strtab_off = offset
            strtab_size = size
    if symtab_off is None or strtab_off is None:
        raise Failure(str(path) + " missing symbol table")
    strtab = data[strtab_off:strtab_off + strtab_size]
    names = set()
    entry = 24
    for off in range(0, symtab_size, entry):
        st_name = struct.unpack_from("<I", data, symtab_off + off)[0]
        if st_name == 0:
            continue
        name = strtab[st_name:].split(b"\x00", 1)[0].decode("ascii", errors="replace")
        if name:
            names.add(name)
    return names


def check_symbols(label, path, required, forbidden):
    names = elf_symbol_names(path)
    missing = [n for n in required if n not in names]
    leaked = [n for n in forbidden if n in names]
    if missing:
        raise Failure(label + " missing symbols: " + ", ".join(missing))
    if leaked:
        raise Failure(label + " leaked symbols: " + ", ".join(leaked))
    print(label + ": symbols ok (" + str(len(required)) + " required, " +
          str(len(forbidden)) + " forbidden)")


def rel_from_root(path):
    return qemu_path(path.resolve().relative_to(ROOT.resolve()))


def build_smoke_iso(kernel_elf, iso_path):
    root = WORK / ("iso_" + iso_path.stem)
    if root.exists():
        shutil.rmtree(root)
    boot = root / "boot"
    efi = root / "EFI" / "BOOT"
    boot.mkdir(parents=True)
    efi.mkdir(parents=True)
    shutil.copy2(kernel_elf, boot / "kernel.elf")
    shutil.copy2(ROOT / "limine.conf", root / "limine.conf")
    for name in ("limine-bios.sys", "limine-bios-cd.bin", "limine-uefi-cd.bin"):
        src = LIMINE_DIR / name
        if not src.exists():
            raise Failure("missing Limine file " + str(src))
        shutil.copy2(src, boot / name)
    efi_src = LIMINE_DIR / "BOOTX64.EFI"
    if not efi_src.exists():
        raise Failure("missing Limine file " + str(efi_src))
    shutil.copy2(efi_src, efi / "BOOTX64.EFI")
    if iso_path.exists():
        iso_path.unlink()
    xorriso = which("xorriso")
    limine = which("limine")
    root_arg = rel_from_root(root)
    iso_arg = rel_from_root(iso_path)
    proc = subprocess.run([
        xorriso, "-as", "mkisofs",
        "-b", "boot/limine-bios-cd.bin",
        "-no-emul-boot",
        "-boot-load-size", "4",
        "-boot-info-table",
        "--efi-boot", "boot/limine-uefi-cd.bin",
        "-efi-boot-part",
        "--efi-boot-image",
        "--protective-msdos-label",
        root_arg,
        "-o", iso_arg,
    ], cwd=str(ROOT), stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    if proc.returncode != 0:
        detail = (proc.stderr or proc.stdout or "").strip()
        raise Failure("xorriso failed for " + iso_path.name + "\n" + detail[-800:])
    subprocess.check_call([limine, "bios-install", iso_arg],
                          cwd=str(ROOT), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def serial_connect(port, timeout=12.0):
    deadline = time.time() + timeout
    last_err = None
    while time.time() < deadline:
        sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        try:
            sock.connect(("127.0.0.1", port))
            sock.settimeout(1.0)
            return sock
        except OSError as exc:
            last_err = exc
            sock.close()
            time.sleep(0.1)
    raise Failure("serial TCP connect failed on " + str(port) + ": " + str(last_err))


def serial_read_all(sock, buf):
    try:
        chunk = sock.recv(4096)
        if chunk:
            buf.append(chunk.decode("latin1", errors="replace"))
    except socket.timeout:
        pass
    except (ConnectionResetError, ConnectionAbortedError, BrokenPipeError) as exc:
        raise Failure("serial connection closed\n" + "".join(buf)[-800:]) from exc
    return "".join(buf)


def wait_serial(sock, buf, text, timeout=20.0):
    deadline = time.time() + timeout
    while time.time() < deadline:
        data = serial_read_all(sock, buf)
        if text in data:
            return data
        time.sleep(0.05)
    raise Failure("timed out waiting for " + repr(text) + "\n" + "".join(buf)[-800:])


def send_line(sock, line):
    sock.sendall((line + "\n").encode("ascii"))


def has_shell_prompt(text):
    return (
        "> " in text
        or "store> " in text
        or "# " in text
        or "$ " in text
        or "  #  " in text
        or "  $  " in text
        or "@kernel:" in text
        or "@kernel" in text
    )


def run_command(sock, buf, line, expect, pause=0.35):
    before = len("".join(buf))
    send_line(sock, line)
    deadline = time.time() + 8.0
    while time.time() < deadline:
        data = serial_read_all(sock, buf)
        out = data[before:]
        if expect in out and has_shell_prompt(out):
            time.sleep(pause)
            return serial_read_all(sock, buf)[before:]
        time.sleep(0.05)
    out = "".join(buf)[before:]
    if expect not in out:
        raise Failure("command " + repr(line) + " missing " + repr(expect) + "\n" + out[-800:])
    return out


def start_qemu(iso_path, port, smp=1, memory_mb=128):
    cmd = [
        which("qemu-system-x86_64"),
        "-M", "q35",
        "-smp", str(smp),
        "-m", str(memory_mb),
        "-cdrom", qemu_path(iso_path.resolve()),
        "-device", "virtio-gpu-pci",
        "-serial", "tcp:127.0.0.1:" + str(port) + ",server,nowait",
        "-display", "none",
        "-no-reboot",
    ]
    return subprocess.Popen(cmd, cwd=str(ROOT), stdout=subprocess.PIPE, stderr=subprocess.PIPE)


def stop_proc(proc):
    if proc is None:
        return
    if proc.poll() is None:
        proc.terminate()
        try:
            proc.wait(timeout=3)
        except subprocess.TimeoutExpired:
            proc.kill()
            try:
                proc.wait(timeout=3)
            except subprocess.TimeoutExpired:
                pass
    if os.name == "nt":
        subprocess.run(
            ["taskkill", "/F", "/IM", "qemu-system-x86_64.exe"],
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
            check=False,
        )
    time.sleep(0.3)


def smoke_variant(name, kernel, required, forbidden, boot_marker, checks,
                  self_check="self-ok", smp=1, memory_mb=128, boot_timeout=25.0):
    print("--- " + name + " ---")
    if not kernel.exists():
        raise Failure("missing " + str(kernel))
    check_symbols(name, kernel, required, forbidden)
    iso_path = WORK / (name + ".iso")
    build_smoke_iso(kernel, iso_path)
    port = SERIAL_PORTS[name]
    qemu = None
    sock = None
    try:
        qemu = start_qemu(iso_path, port, smp=smp, memory_mb=memory_mb)
        time.sleep(1.5)
        if qemu.poll() is not None:
            err = b""
            if qemu.stderr is not None:
                err = qemu.stderr.read()
            raise Failure(name + " QEMU exited early: " + err.decode("latin1", errors="replace")[-800:])
        sock = serial_connect(port, timeout=20.0)
        buf = []
        boot = wait_serial(sock, buf, boot_marker, timeout=boot_timeout)
        if self_check not in boot:
            wait_serial(sock, buf, self_check, timeout=20.0)
        prompt_deadline = time.time() + 20.0
        while time.time() < prompt_deadline:
            data = serial_read_all(sock, buf)
            if has_shell_prompt(data):
                break
            time.sleep(0.05)
        else:
            raise Failure("timed out waiting for shell prompt\n" + "".join(buf)[-800:])
        print(name + ": self-check ok")
        for line, expect in checks:
            out = run_command(sock, buf, line, expect)
            print(name + ": " + (line if line else "<empty>") + " ok")
            if expect not in out:
                raise Failure(name + " " + repr(line) + " failed")
    finally:
        if sock is not None:
            try:
                sock.close()
            except OSError:
                pass
        stop_proc(qemu)
    print(name + ": PASS")


def main():
    WORK.mkdir(parents=True, exist_ok=True)
    if not LIMINE_DIR.exists():
        raise Failure("LIMINE_DIR missing: " + str(LIMINE_DIR))
    if (ROOT / "arch" / "32_64").exists() or (ROOT / "build" / "32_64").exists():
        raise Failure("arch/32_64 or build/32_64 must stay absent")

    smoke_variant(
        "8bit",
        ROOT / "build" / "8bit" / "kernel.elf",
        REQUIRED_8BIT,
        FORBIDDEN_8BIT,
        "boot8: 8bit",
        CHECKS_8BIT,
        self_check="self-ok",
    )
    smoke_variant(
        "16bit",
        ROOT / "build" / "16bit" / "kernel.elf",
        REQUIRED_16BIT,
        FORBIDDEN_16BIT,
        "boot16: 16bit",
        CHECKS_16BIT,
        self_check="self-ok",
    )
    smoke_variant(
        "32bit",
        ROOT / "build" / "32bit" / "kernel.elf",
        REQUIRED_32BIT,
        FORBIDDEN_32BIT,
        "boot32: 32bit",
        CHECKS_32BIT,
        self_check="self-ok",
    )
    smoke_variant(
        "64bit",
        ROOT / "build" / "64bit" / "kernel.elf",
        REQUIRED_64BIT,
        FORBIDDEN_64BIT,
        "Kernel initialized.",
        CHECKS_64BIT,
        self_check="self-ok: yes",
        smp=2,
        memory_mb=512,
        boot_timeout=40.0,
    )
    smoke_variant(
        "default",
        ROOT / "build" / "kernel.elf",
        REQUIRED_64BIT,
        FORBIDDEN_64BIT,
        "Kernel initialized.",
        CHECKS_64BIT,
        self_check="self-ok: yes",
        smp=2,
        memory_mb=512,
        boot_timeout=40.0,
    )
    placed = ROOT / "build" / "iso_root" / "boot" / "kernel.elf"
    if placed.exists():
        if placed.read_bytes() != (ROOT / "build" / "kernel.elf").read_bytes():
            raise Failure("boot():/boot/kernel.elf does not match build/kernel.elf")
        print("default: boot placement matches build/kernel.elf")

    print("PASS")
    print("8bit, 16bit, 32bit, 64bit, and default capability smoke checks succeeded")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Failure as exc:
        print("FAIL: " + str(exc), file=sys.stderr)
        sys.exit(1)
    except subprocess.CalledProcessError as exc:
        print("FAIL: command failed " + str(exc), file=sys.stderr)
        sys.exit(1)
