from verify_regression import (
    Failure, KERNEL, PLACED, expect_contains, read_rfs1_file, run_command,
)


def run_reboot_session(monitor):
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



def run_reboot_disk_checks():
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
