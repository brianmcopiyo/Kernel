## 1. Overview

The kernel is a small educational operating-system core. It runs as a 64-bit ELF image, uses Limine as the bootloader, and boots into a pixel-aware desktop on the Limine framebuffer when that surface is present, with the interactive shell inside a framed Terminal window. Serial COM1 still carries the same boot lines and command responses.

### 1.1 What the kernel provides

| Area | Capability |
| --- | --- |
| Boot | Limine BIOS and UEFI boot of `build/kernel.elf` |
| Consoles | UART serial output plus a pixel desktop on the Limine framebuffer, with shell text clipped to the Terminal window client |
| Input | PS/2 keyboard with Shift, arrows, Backspace, and Tab, plus PS/2 mouse pointer, window drag, and focus |
| Memory | Physical page allocator, virtual memory mapping, kernel heap, and page-backed DMA, normal, high, and device pools |
| Hardware | PCI enumeration, AHCI SATA disks, Intel e1000-family NICs |
| Processors | Multi-core bring-up, spinlock-protected dispatch queues, and load-balanced scheduling |
| Storage | 512-byte sector block devices registered as `sd*` |
| Filesystem | RFS1 volume with files, directories, copy, move, and compression |
| Shell | Commands, history, aliases, scripts, pipes, redirection, and wildcards |
| Network | Static IPv4 address, ARP, ICMP ping, UDP send, and HTTP GET |
| Store | Launchable store session, catalog listing, install, update, removal, path protection, and staged system updates |

### 1.2 Source layout

| Path | Role |
| --- | --- |
| `core/` | Canonical 64-bit entry, shell, package store, user accounts, and processor management |
| `core/smp/` | 64-bit processor spinlocks, dispatch queues, duplicate-APIC reject, stack-wrap AP bring-up, preemption accounting, and processor commands linked only into the default and `64bit` images |
| `core/memory/` | 64-bit pool definitions, higher-half direct-map extents, and memory commands linked only into the default and `64bit` images |
| `core/gpu/` | 64-bit adapter surface validation, test-pattern rendering, and display commands linked only into the default and `64bit` images |
| `core/gui/` | 64-bit kernel GUI layer: bounds-checked event queue, surface and syscall entry validation, idle-step coordination, Phase 3 hardened pixel compositor with equal-z occlusion, damage-clipped dock/chrome paint, scoped tick dirtying, deferred dirty carryover, modal focus abort, clip stack, coalesced dirty-rect queue, pointer save-under, and window/widget painting linked only into the default and `64bit` images |
| `core/gui/apps/` | Phase 4 application clients: Terminal viewport sync, clipped glyph replay, and row damage; System Monitor telemetry paint and scoped dirty regions; About content paint and toggle; shared viewport and damage contracts used by the compositor without embedding app paint in `libgui` or kernel dispatch |
| `libgui/` | Phase 2 shell-agnostic toolkit: rectangle/clip helpers, span emission, fill hooks, generic dock buttons, palette bundles, desktop wallpaper, taskbar item layout, form chrome, pointer state with hooks, frame pacing, and a thin event/surface bridge over the kernel API linked only into the default and `64bit` images |
| `core/auth/` | Width-neutral account and permission databases, checksums, and authentication commands |
| `core/store/` | Width-neutral package and application registry persistence, empty-checksum reject, and staged kernel update rollback |
| `core/shell/` | Canonical 64-bit interactive shell split by emit, parse, commands, and dispatch with line-length and cursor clamps |
| `core/kmain.c` | Canonical 64-bit Limine entry path linked only into the default and `64bit` images |
| `fs/vfs.c` and `fs/` | Width-neutral RFS1 virtual filesystem split by path, entries, file I/O, and directories |
| `drivers/gpu/framebuffer.c` | Width-neutral framebuffer driver |
| `drivers/console/console.c` | Width-neutral console driver |
| `arch/variant.h` | Shared variant identity, profile, link width, and extent interface implemented by each width folder |
| `boot/` | Limine requests and boot protocol headers |
| `arch/x86_64/` | Machine support for GDT, TSS IST stacks, 256-vector IDT, exception dispatch, PIC, PIT, and port I/O used by the canonical 64-bit path |
| `arch/8bit/` | 8-bit capability group: byte, register, zero-page, bank-window, saturating add/sub/mul helpers, bounded IRQ lines, lightweight IRQ and bank status flags, cooperative byte-counter scheduler with `sched8`/`tick8`/`sleep8`, task slot states READY/RUNNING/BLOCKED/EXITED, foreground/background bits, round-robin slice accounting, and bounded wait/signal with `bg8`/`jobs8`/`wait8`, supervisor vs user-bank privilege with `priv8`/`syscall8`, byte/bank scratch store with `blk8`/`store8`, serial/line-frame length checks and uptime counter with `net8`/`io8`, ordered power-state and bounded XOR checksum audit with `pwr8`/`audit8`, single-byte mailbox/signal and lock/console state with `ipc8`/`sync8`/`con8`, compact core capacity/state invariants with `core8`/`inv8`, glyph/attribute cell buffer and palette cursor with `vid8`/`glyph8`, byte-cell spacing/origin/stride metrics with `type8`, compact text-cell wrap/scroll, cursor-index and origin clamps, and severity-prefix terminal with `term8`, and `inb`/`outb` helpers with `kernel8.c` entry |
| `arch/16bit/` | 16-bit capability group: segmented `cs:ip`/`ds:si`, paragraph alignment, 20-bit segment-fit checks before wrap, real-mode IVT tracking, CS:IP/SP and segment-limit fault status, 20-bit range checks, segmented cooperative scheduler with `sched16`/`tick16`/`sleep16`, multi-app process slots, per-thread 20-bit stack-limit checks, foreground vs background jobs, deadlock-safe lock order, and `bg16`/`jobs16`/`wait16`, supervisor vs unprivileged service-vector privilege with `priv16`/`syscall16`, segmented 512-byte sector CHS/LBA16 window with overflow-safe conversion and `blk16`/`sect16`, slot-length link-frame and saturating RTC/tick counters with `net16`/`time16`, trap dispatch that rejects wrapping CS:IP, segmented DMA channel bounds and checksum audit with `dma16`/`audit16`, segmented message-slot ring and mutex/TTY state with `ipc16`/`sync16`/`tty16`, segmented core address/state invariants with `core16`/`inv16`, segmented CGA/VGA text window with mode rollback and 20-bit range fit with `vid16`/`mode16`, segmented glyph advance/gap/margin metrics with `type16`, segmented screen/scroll buffer with cursor and log-level formatting with `term16`, and `inw`/`outw` helpers with `kernel16.c` entry |
| `arch/32bit/` | 32-bit capability group: 4 KiB paging indexes, span/multiply overflow guards, 8-byte interrupt/trap/task gate tables, ESP0 fault-stack tracking, exception and page-fault diagnostics with span-checked `#PF` probes, protected-mode preemptive scheduler with `sched32`/`tick32`/`sleep32`, multi-process address-space tracking, thread states CREATED/READY/RUNNING/SLEEPING/BLOCKED/ZOMBIE, reap/teardown, background job control with `bg32`/`jobs32`/`wait32`, Ring 0/Ring 3 DPL and `int 0x80`/sysenter-style syscall with `ring32`/`syscall32`, 32-bit block queue and named entry table with length-checked `blk32`/`fs32`, NIC descriptor ring/socket table with frame-length guards and PCI/timer diagnostics with `net32`/`bus32`, DMA ring with address-span guards, watchdog/power and policy audit ring with `dma32`/`audit32`, message/event ring and duplicate-safe character-driver slots with `ipc32`/`sync32`/`drv32`, protected-mode core capacity/privilege invariants with `core32`/`inv32`, linear framebuffer surface blit/clip and display state with `fb32`/`gpu32`, per-pixel glyph blit and spacing/pitch metrics with `type32`, dirty-span terminal buffer with ANSI attributes and separate kernel log ring with `term32`, pixel-aligned GUI primitives clip/dirty/window frames with `gui32`/`ui32`, and `inl`/`outl` helpers with `kernel32.c` entry |
| `arch/64bit/` | 64-bit capability group: canonical, higher-half, HHDM, and DMA checks with `kernel64.c`, kernel base `0xffffffff80000000`, and Limine entry `kmain` |
| `core/sched/` | 64-bit preemptive SMP-aware scheduler with `uint64_t` tick accounting, sleep/timeout queues, per-thread stack canaries, wait/reap, and `sched`/`tasks`/`sleep` shell commands |
| `core/process.c` | 64-bit process and application records with unique PIDs, parent-child wait/reap, invalid-TID skip, and teardown of owned locks, IPC, and threads |
| `core/job.c` | 64-bit background job control with `&` launch, spawn/attach rollback, `jobs`, `fg`, and `bg` without replacing interactive shell input |
| `core/syscall.c` | 64-bit Ring 3 / TSS64 `RSP0` privilege model with aligned higher-half `RSP0`, canonical user-pointer checks, `IA32_STAR`/`IA32_LSTAR`/`IA32_FMASK` syscall MSRs, and `ring`/`usermode`/`syscall` shell commands |
| `core/dma.c` | 64-bit DMA descriptor accounting with canonical/length range checks, power/subsystem telemetry, and watchdog counters with `dma` |
| `core/audit.c` | Bounded security/policy audit ring recording privilege, syscall, fault, and config events with `audit` |
| `core/ipc.c` | 64-bit IPC channel and message-queue layer with receive buffer required with `ipc` |
| `core/syncprim.c` | 64-bit mutex, semaphore, event, and barrier primitives with `sync` |
| `core/coreinv.c` | Cross-subsystem core invariant and failure-containment checks with `coreinv` / `inv` |
| `core/condiag.c` | Console ergonomics and GPU/display surface diagnostics with `con` |
| `core/textmetric.c` | Pixel-exact glyph cell, spacing, margin, wrap, and scanline/pitch metrics with `type` |
| `core/termout.c` | Layered terminal output manager with cell-index bounds, dirty-span buffering, wrap/scroll, ANSI attributes, and scrollback with `term` |
| `core/klog.c` | Structured kernel log stream with ring-head wrap, INFO/DEBUG/WARN/ERROR levels, and RTC/PIT timestamps with `klog` |
| `drivers/devreg.c` | 64-bit character/device registry and console session diagnostics with `drv` |
| `mm/` | Physical memory, virtual memory, and heap |
| `drivers/` | Serial, framebuffer, console, keyboard, PCI, AHCI, e1000, and device registry |
| `block/` | Generic block-device registry plus 64-bit request queue, dirty-block tracking, and flush/sync diagnostics with `blk` |
| `fs/` | RFS1 virtual filesystem with sector-span guards, superblock persist rollback, deeper listing, create/write/append/read/truncate/unlink/rename, and dirty flush via `rfs` |
| `net/` | Ethernet, ARP, IPv4, ICMP, UDP, and TCP/HTTP helpers with header/length overflow guards plus NIC ring/socket diagnostics |
| `drivers/bus/` | PCI/ACPI scan summary and RTC wall-clock/uptime diagnostics for `bus` and `time` |
| `tools/` | Host-side application server; automated QEMU harness lives in `tools/verify/` |
| `Makefile` | Build, ISO, QEMU run, and clean targets |

---

## 2. Getting started

This section covers the tools, compile flags, and commands needed to produce a bootable image.

### 2.1 Requirements

| Tool | Purpose |
| --- | --- |
| `x86_64-elf-gcc` and `x86_64-elf-ld` | Default cross compiler and linker for freestanding x86_64 objects |
| Host `gcc` and `ld` | Alternative toolchain when it can emit freestanding x86_64 objects |
| GNU Make | Drives the build, ISO creation, and QEMU launch |
| `xorriso` | Builds the hybrid ISO image |
| Limine | Supplies BIOS and UEFI boot files under `LIMINE_DIR` |
| `qemu-system-x86_64` | Local boot and serial console |

`LIMINE_DIR` defaults to `/usr/local/share/limine`. Override it on the Make command line when Limine lives elsewhere.

### 2.2 Compile flags

The Makefile compiles with:

- `-std=gnu11 -ffreestanding -fno-stack-protector -fno-pic -mno-red-zone`
- `-mcmodel=kernel -mgeneral-regs-only -Wall -Wextra -Werror`


Linking uses `-nostdlib -z max-page-size=0x1000`. The default image links with `arch/64bit/linker.ld`, and each width variant links with the linker script in its own folder. Every script places the image at `0xffffffff80000000` and starts at `kmain`.

### 2.3 Build targets

| Target | Result |
| --- | --- |
| `make` or `make all` | Builds the default 64-bit `build/kernel.elf` and the `8bit`, `16bit`, `32bit`, and `64bit` images under `build/` |
| `make 8bit` | Builds `build/8bit/kernel.elf` for the 8-bit width variant |
| `make 16bit` | Builds `build/16bit/kernel.elf` for the 16-bit width variant |
| `make 32bit` | Builds `build/32bit/kernel.elf` for the 32-bit width variant |
| `make 64bit` | Builds `build/64bit/kernel.elf` for the canonical 64-bit x86_64 long-mode variant |
| `make iso` | Creates `build/kernel.iso` and installs the Limine BIOS stages |
| `make smoke` | Runs capability smoke checks for the `8bit`, `16bit`, and `32bit` images |
| `make run` | Builds the ISO, starts QEMU on the q35 machine, and attaches COM1 to the terminal |
| `make clean` | Removes the `build/` directory |

Typical build:

- `make clean && make`
- `make smoke`
- `make iso`


Equivalent build with the host compiler:

- `make CC=gcc LD=ld clean all`


Useful Make variables:

| Variable | Default | Meaning |
| --- | --- | --- |
| `CC` | `x86_64-elf-gcc` | C compiler |
| `LD` | `x86_64-elf-ld` | Linker |
| `QEMU` | `qemu-system-x86_64` | Emulator used by `make run` |
| `XORRISO` | `xorriso` | ISO writer |
| `LIMINE` | `limine` | Limine installer tool |
| `LIMINE_DIR` | `/usr/local/share/limine` | Directory that holds Limine boot files |

---

