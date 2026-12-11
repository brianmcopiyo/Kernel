import socket
import subprocess
import time
from pathlib import Path

exe = r"C:\Users\HP\AppData\Local\Temp\kernel-toolchain\qemu-official\qemu-system-x86_64.exe"
serial = Path(r"C:\tmp\kernel-verify\serial.log")
if serial.exists():
    serial.unlink()
args = [
    exe, "-M", "q35", "-smp", "4",
    "-cdrom", r"C:/Users/HP/Documents/GitHub/Kernel/build/kernel.iso",
    "-drive", r"file=C:/tmp/kernel-verify/disk.img,if=none,id=hd0,format=raw",
    "-device", "ide-hd,drive=hd0",
    "-device", "virtio-gpu-pci",
    "-netdev", "user,id=net0",
    "-device", "e1000,netdev=net0",
    "-serial", "file:C:/tmp/kernel-verify/serial.log",
    "-monitor", "tcp:127.0.0.1:45555,server,nowait",
    "-display", "none",
    "-no-reboot",
    "-boot", "d",
]
proc = subprocess.Popen(args, cwd=r"C:\Users\HP\AppData\Local\Temp\kernel-toolchain\qemu-official", stdout=subprocess.PIPE, stderr=subprocess.PIPE)
deadline = time.time() + 20
while time.time() < deadline:
    if serial.exists() and "PIT and interrupts enabled." in serial.read_text(errors="replace"):
        break
    time.sleep(0.2)
time.sleep(1.0)
sock = socket.create_connection(("127.0.0.1", 45555), timeout=5)
sock.settimeout(1.0)
try:
    greeting = sock.recv(4096)
except socket.timeout:
    greeting = b""
print("greeting", greeting[:200])

def cmd(line):
    sock.sendall((line + "\n").encode())
    time.sleep(0.05)
    try:
        return sock.recv(4096)
    except socket.timeout:
        return b""

print("info", cmd("info status"))
for ch in "cpu info":
    name = "spc" if ch == " " else ch
    print("key", name, cmd("sendkey " + name))
print("ret", cmd("sendkey ret"))
time.sleep(2.0)
print("--- serial ---")
print(serial.read_text(errors="replace")[-1500:])
cmd("quit")
try:
    proc.wait(timeout=5)
except subprocess.TimeoutExpired:
    proc.kill()
