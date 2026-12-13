# Kernel

A freestanding x86_64 kernel booted by Limine. After startup it brings up serial and framebuffer consoles, memory managers, PCI devices, AHCI storage, an optional e1000 network stack, and the RFS1 filesystem, then starts an interactive shell.

This document is organized from high-level usage down to low-level internals. Numbered sections match the table of contents.

## Contents

1. [Overview](#1-overview)
2. [Getting started](#2-getting-started)
3. [Boot and runtime](#3-boot-and-runtime)
4. [Console and keyboard](#4-console-and-keyboard)
5. [Interactive shell](#5-interactive-shell)
6. [Filesystem and storage](#6-filesystem-and-storage)
7. [Networking](#7-networking)
8. [Application store](#8-application-store)
9. [Command reference](#9-command-reference)
10. [Example session](#10-example-session)
11. [Architecture and internals](#11-architecture-and-internals)
12. [Limits and constants](#12-limits-and-constants)

---

## 1. Overview

The kernel is a small educational operating-system core. It runs as a 64-bit ELF image, uses Limine as the bootloader, and exposes a Unix-like shell over the framebuffer and COM1 serial console.

### 1.1 What the kernel provides

| Area | Capability |
| --- | --- |
| Boot | Limine BIOS and UEFI boot of `build/kernel.elf` |
| Consoles | UART serial output plus a graphical framebuffer console routed across active and secondary display adapters |
| Input | PS/2 keyboard with Shift, arrows, Backspace, and Tab |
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
| `core/gui/` | 64-bit pixel compositor, clip stack, dirty-rect flush, and window/widget painting linked only into the default and `64bit` images |
| `core/auth/` | Width-neutral account and permission databases, checksums, and authentication commands |
| `core/store/` | Width-neutral package and application registry persistence, empty-checksum reject, and staged kernel update rollback |
| `core/shell.c` and `core/shell/` | Canonical 64-bit interactive shell split by emit, parse, commands, and dispatch with line-length and cursor clamps |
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
| `core/sched.c` | 64-bit preemptive SMP-aware scheduler with `uint64_t` tick accounting, sleep/timeout queues, per-thread stack canaries, wait/reap, and `sched`/`tasks`/`sleep` shell commands |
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
| `tools/` | Host-side application server and automated QEMU regression harness |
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

## 3. Boot and runtime

### 3.1 Local boot

- `make run`


This starts QEMU with `-M q35`, boots the ISO, and connects COM1 to the terminal. Serial output is also mirrored on the framebuffer console. `make iso` places the newly built kernel at `boot():/boot/kernel.elf` on the Limine boot medium. A staged system update is kept on the RFS1 volume at `/store/staging/kernel.elf`, copied to `/boot/kernel.elf`, and recorded in `/store/system.next`. Those RFS1 images match the staged payload, and the staged image is placed at `boot():/boot/kernel.elf` before the next boot.

QEMU verification boots that Limine image with `-smp 4`, an AHCI `disk.img` RFS1 volume, a second display adapter, and `tools/app_server.py` on port 8080. The automated harness in `tools/verify_regression.py` builds the ISO, places the kernel at `boot():/boot/kernel.elf`, starts the catalog server, and asserts SMP, memory, GPU, authentication, permission, store, application registry, RFS1, color versus plain pipe and redirect output, and staged reboot preparation. After the first session writes accounts, packages, registry records, and staged images, the harness boots the same RFS1 volume again and confirms those records, `/store/staging/kernel.elf`, `/boot/kernel.elf`, and `/store/system.next` are still present. The same run also repeats application-processor dispatch, memory allocation and release, and secondary display switching and rendering before checking checksum trailers and session privilege state. The session checks `cpu info`, `cpu list`, `cpu select <id>`, `cpu dispatch <cpu_id|auto> <cmd>`, `smp stats`, `mem info`, `mem pools`, `mem regions`, `mem alloc <pool> <bytes>`, `mem free <pool> <bytes>`, `gpu list`, `gpu info`, `gpu select <idx>`, and `gpu test <idx>`, then confirms existing authentication and store commands still run. Dispatch reports the target processor, the executed command, and completion status. Application processors run queued commands from per-processor queues, and completion, timeout, and cancellation restore queue depth, execution state, and the executing processor without leaving a later dispatch on stale state. Lock acquisition takes the processor table lock before the matching per-processor lock. Pool allocations keep aligned extents, guard tags, coalesced free ranges, and mapped frame, virtual, and DMA addresses, and they reject zero-length, out-of-range, unmatched, and guard-damaged releases. DMA extents stay below 16 MiB, normal extents stay between 16 MiB and 4 GiB, and high extents start at or above 4 GiB. Usable memory is counted in the pool that owns each address range. Allocation searches past frames that belong to a different range and releases those frames after a matching extent is found. Pool commands report allocation counts, active extents, fragments, and free bytes, and they reject zero-length requests, oversized requests, and unbalanced frees. GPU tests draw on the primary adapter and on a secondary software surface, and adapter selection refreshes console dimensions while preserving console state. Piped and redirected output is captured without ANSI escape sequences. Status and subsystem labels are amber, while IDs, names, addresses, sizes, counts, resolutions, and values are green. Staged updates keep `/store/staging/kernel.elf`, `/boot/kernel.elf`, and `/store/system.next` synchronized with `boot():/boot/kernel.elf` before the reboot notice. A later boot of the same volume reloads the persisted databases and staged images.

### 3.2 Disk attachment

AHCI needs a SATA disk. Attach a raw image as an IDE/SATA drive:

- `qemu-system-x86_64 -M q35 -cdrom build/kernel.iso -drive file=disk.img,if=none,id=hd0,format=raw -device ide-hd,drive=hd0 -serial stdio -no-reboot`


The kernel scans PCI, initializes the AHCI controller at class `1/6`, registers ATA disks as block devices, and mounts block device 0 when an `RFS1` superblock is present at LBA 1.

### 3.3 Network and store attachment

Networking uses an Intel e1000-family adapter. A QEMU session that also exposes a disk and a user-mode NIC looks like this:

- `qemu-system-x86_64 -M q35 -cdrom build/kernel.iso -drive file=disk.img,if=none,id=hd0,format=raw -device ide-hd,drive=hd0 -device e1000,netdev=n0 -netdev user,id=n0 -serial stdio -no-reboot`


The guest uses the static address `10.0.2.15`. QEMU user networking presents the host as `10.0.2.2`, which is the default store server address. Start the host catalog server before using store commands:

- `python3 tools/app_server.py --host 0.0.0.0 --port 8080`


### 3.4 Startup sequence

On entry, `kmain` initializes subsystems in this order:

1. COM1 serial console
2. Linked width-variant boot initialization and serial identity output
3. Limine base-revision check
4. GDT, TSS IST stacks for `#DF`/`#NM`/`#MC`, and the 256-vector IDT
5. Physical memory manager, virtual memory, and a 64-page kernel heap
6. Framebuffer and text console, followed by console identity output
7. SMP bring-up, memory pools, PCI bus scan, and GPU adapters
8. Network stack, when an e1000-family NIC is present
9. AHCI controller and SATA block devices
10. RFS1 mount of block device 0, when the superblock is present
11. PIC, PIT at 100 Hz, PS/2 keyboard, and interrupts
12. Interactive shell, including variant identity output and restore of `/aliases.cfg` when the volume is mounted

The default bootable image links the 64-bit variant. Each dedicated image links the boot module from its own width folder, so serial, console, and shell output report that variant name, label, profile, data width, word width, address width, linked width, and kernel base. Variant boot initialization records local profile state and does not change device, console, processor, memory, or display state. Shared sources compile without a variant include path, so width headers stay inside the variant folders and do not change 64-bit pointer or address handling in the portable kernel. The `arch` command prints the same identity and checks an extent length that belongs to the linked variant, and the `width` command prints the width, word, and address sizes. Identity labels are amber and identity values are green on the console. Piped and redirected identity output stays plain text without ANSI escape sequences.

Area 1 keeps each width profile on its own architectural capability group and independent kernel entry. The 8-bit image links only byte, register, zero-page, bank-window, lightweight IRQ pending/mask/bank status flags, cooperative byte-indexed task slots with READY/RUNNING/BLOCKED/EXITED states, a background execution bit, round-robin slice preemption, bounded wait/signal, an 8-bit tick counter and epoch wrap, 8-bit sleep countdowns, supervisor vs restricted user-bank privilege with low-port and zero-page guards, a byte/bank scratch store with sector-id and erase status, a serial/line-frame byte buffer with uptime and command counters, a low-power/idle flag with XOR checksum audit counters, a single-byte mailbox/signal register with test-and-set lock and console echo/verbosity line state, compact core capacity/state invariant checks, and 8-bit port I/O helpers in `arch/8bit/` with shell commands `regs8`, `load8`, `add8`, `sat8`, `bank8`, `bound8`, `irq8`, `sched8`, `tick8`, `sleep8`, `bg8`, `jobs8`, `wait8`, `priv8`, `syscall8`, `blk8`, `store8`, `net8`, `io8`, `pwr8`, `audit8`, `ipc8`, `sync8`, `con8`, `core8`, `inv8`, `vid8`, `glyph8`, and `type8`, and never pulls in 16-bit IVT or segmented fault tables, 32-bit protected-mode gates, 64-bit block queues or RFS1 journal structures, PCI/ACPI power states or IPv4/TCP socket tables, 32/64-bit DMA descriptors, multi-message queues or futex wait lists, VGA/VESA/GOP framebuffers or 3D/GPU pipelines, higher-half HHDM, SMP AP dispatch, or multi-pool allocators. The 16-bit image links only segmented `segment:offset`, `cs:ip`, `ds:si`, paragraph alignment, a 256-entry real-mode IVT, CS:IP/SP and segment-limit fault status, 20-bit real-address range checks, segmented task control blocks with 16-bit tick and sleep accounting, per-thread 20-bit stack-limit checks, foreground vs background jobs, and deadlock-safe mutex-before-semaphore lock order, supervisor vs unprivileged service-vector privilege with far-call boundary checks, a segmented 512-byte CHS/LBA16 sector window, a segmented link-frame descriptor with RTC/tick elapsed counters, segmented DMA channel/transfer bounds with checksum audit, a bounded 16-bit message-slot ring with mutex/semaphore and real-mode TTY window state, segmented core address/state invariant checks, a segmented CGA/VGA text/video buffer with page/cursor/mode state, and 16-bit port I/O helpers in `arch/16bit/` with shell commands `segs16`, `step16`, `bound16`, `vec16`, `trap16`, `sched16`, `tick16`, `sleep16`, `bg16`, `jobs16`, `wait16`, `priv16`, `syscall16`, `blk16`, `sect16`, `net16`, `time16`, `dma16`, `audit16`, `ipc16`, `sync16`, `tty16`, `core16`, `inv16`, `vid16`, `mode16`, and `type16`, and never pulls in 8-bit banking or IRQ flag tables, 32-bit gate descriptors, 64-bit block-device rings or full RFS1 journal state, 64-bit shared-memory regions or futexes, 64-bit linear framebuffers or GPU command rings, 64-bit packet rings, scatter-gather DMA, or PCIe/ACPI tables, long-mode IDT/IST/`#PF` pools, or SMP AP dispatch. The 32-bit image links only protected flat and 4 KiB page directory and table indexing, 8-byte interrupt/trap/task gate packing, ESP0 fault-stack tracking, 32-bit exception and page-fault diagnostics, priority/round-robin preemptive scheduling with CREATED/READY/RUNNING/SLEEPING/BLOCKED/ZOMBIE thread states, process address-space tracking, zombie reaping, background jobs, and a bounded `uint32_t` sleep/timeout queue, Ring 0/Ring 3 DPL descriptors with page `U/S` checks and `int 0x80`/sysenter-style syscall dispatch, a 32-bit block I/O request queue with named entry lookup, a NIC descriptor ring with ARP/IPv4 socket slots and PCI/timer diagnostics, a 32-bit DMA ring with watchdog/power state and policy audit buffer, a bounded 32-bit message/event ring with mutex/semaphore primitives and character/device driver slots, protected-mode core capacity/privilege invariant checks, a 32-bit linear framebuffer surface with clip/blit bounds and console/display state, and 32-bit port I/O helpers in `arch/32bit/` with shell commands `page32`, `map32`, `bound32`, `exc32`, `pf32`, `sched32`, `tick32`, `sleep32`, `bg32`, `jobs32`, `wait32`, `ring32`, `syscall32`, `blk32`, `fs32`, `net32`, `bus32`, `dma32`, `audit32`, `ipc32`, `sync32`, `drv32`, `core32`, `inv32`, `fb32`, `gpu32`, and `type32`, and never pulls in 8-bit banking, 16-bit IVT or paragraph fault tables, 64-bit IST slots, 64-bit SMP storage, network, or audit locks, `uint64_t` shared-memory or framebuffer/MMIO pointers, `uint64_t` DMA/MMIO addresses, canonical HHDM pools, or SMP AP dispatch. The canonical 64-bit image links `arch/64bit/` long-mode checks, `arch/x86_64/` machine support with Ring 3 user descriptors and TSS64 `RSP0`, `core/sched.c` preemptive SMP-aware scheduling on the PIT tick path, `core/process.c` process/app PID lifecycle with wait/reap and lock/IPC teardown, `core/job.c` background `&`/`jobs`/`fg`/`bg` control, `core/syscall.c` `IA32_STAR`/`IA32_LSTAR`/`IA32_FMASK` syscall ABI with `ring`/`usermode`/`syscall`, `block/queue.c` dirty-block flush with `blk`/`rfs`, NIC ring/socket diagnostics with `net`, PCI/ACPI/RTC diagnostics with `bus`/`time`, shell `status` expansion, DMA/power telemetry with `dma`, security/policy audit with `audit`, IPC channels with `ipc`, mutex/semaphore/event/barrier sync with `sync`, device/console registry diagnostics with `drv`, cross-subsystem core invariant health with `coreinv`/`inv`, console ergonomics and GPU/display surface diagnostics with `con` alongside existing `gpu` switching/rendering, pixel-exact glyph spacing and scanline/pitch metrics with `type`, and the full `core/kmain.c`, `core/shell.c`, `core/smp/`, `core/memory/`, and `core/gpu/` path with auth, store, RFS1, and amber and green console color against plain piped or redirected output. Narrow width images compile only width-neutral console, framebuffer, UART, and runtime modules plus their own capability sources, so each width produces a distinct symbol set and binary size. Shared compilations never pass a variant include directory, so width headers cannot shadow or leak into portable modules. `make smoke` runs `tools/verify_capability_smoke.py` across all four bit widths. It checks required and forbidden ELF symbols, boots each image under Limine in QEMU over a TCP serial console, confirms the width self-check, and exercises that width's capability commands. The 8-bit, 16-bit, and 32-bit paths stay free of 64-bit subsystems while covering wrap, saturation, alignment, extent reject bounds, and invalid argument no-ops. The `64bit` and default images exercise `arch`, `width`, and `bound64` canonical, higher-half, HHDM, DMA, page, and extent pass and reject checks, plus `exc` and `pf` exception and page-fault diagnostics with safe probe recovery, empty and unknown command handling, and they keep `arch_x86_64_simd_enable`, the 256-vector IDT, TSS IST stacks, and the SMP, memory, and GPU symbols that belong only to the long-mode path. Narrow and long-mode idle loops poll UART receive so capability commands can be driven over serial, and width-neutral `runtime_enable_fpu` keeps narrow console startup free of SIMD faults without linking `arch_x86_64_simd_enable` into those images. The default and `64bit` path continues to pass the full `python3 tools/verify_regression.py` suite.

Area 2 keeps processor dispatch on the shared SMP path, with the processor table lock acquired before a per-CPU lock, and keeps user, role, session, and path isolation across root, the standard user, added accounts, `su`, `chown`, `chmod`, application directories, and protected paths. The active user remains in place across store `exit` and `quit`. Application-processor dispatch records a generation for each queued command, drains the per-CPU queue only when that generation still owns the slot, and restores the executing processor and dispatch depth from a bounded stack after nested work finishes. Shell dispatch of `cpu dispatch` releases the shell lock before waiting on another processor, then reacquires it after completion. Kernel page-table mappings stay supervisor-only, so ring-3 access cannot reach the kernel address space. Unknown or inactive accounts are denied file access. Database paths, including `/store/registry.db`, stay closed to non-admin sessions. Store session changes record the active account and leave that account unchanged when the session starts or ends.

Area 3 keeps DMA, normal, high, and device pool allocation bound to valid frames, higher-half direct-map and DMA ranges, pool base and limit bounds, 16-byte alignment, 4096-byte page charging, guard tags, best-fit reuse, and free-range coalescing. Invalid, zero-byte, out-of-range, and guard-corrupted frees are rejected. DMA extents stay below 16 MiB, normal extents stay between 16 MiB and 4 GiB, high extents start at or above 4 GiB, and each recorded frame must remain inside the owning pool base and limit when those bounds apply. Account, permission, registry, package, staging, pending-state, and boot-image records keep FNV-1a checksum trailers, read-back verification with a retry, and atomic staged updates that restore the previous account or permission image when verification fails. `store update system` and `store apply` remain available, while `install system` and `uninstall system` stay rejected. Staging writes `/store/staging/kernel.elf`, places `/boot/kernel.elf`, and records `/store/system.next` with the staged checksum and `boot():/boot/kernel.elf`.

Area 4 keeps `arch/64bit/` as the canonical 64-bit variant beside `arch/x86_64/`, keeps the hybrid 32-bit and 64-bit bridge absent, places the boot image at `boot():/boot/kernel.elf`, and verifies SMP, memory, GPU cursor and surface preservation, authentication, permissions, store, registry, RFS1, amber and green console color against plain piped or redirected output, staging, stress, and post-reboot behavior. Each width stays scoped to its capability group through independent entry files `arch/8bit/kernel8.c`, `arch/16bit/kernel16.c`, `arch/32bit/kernel32.c`, and `arch/64bit/kernel64.c`, while width-neutral console, framebuffer, UART, and runtime modules remain safe to share without variant include paths. Multi-variant builds produce distinct binary sizes for the 8-bit, 16-bit, 32-bit, and canonical 64-bit images. Interrupt handlers keep caller-saved register state intact, and the PS/2 keyboard queues translated characters so the idle loop delivers them to the shell outside interrupt context. Port reads used by the keyboard and serial transmitter stay inlined so the returned byte survives register preservation, and packed framebuffer colors are written through an output word so interrupt-safe drawing keeps the computed pixel value. Startup enables floating-point and SSE state before console setup, and the kernel supplies byte-wise memory copy, fill, move, and compare helpers. The verification harness connects to the QEMU monitor through a Unix socket when that interface exists and through a local TCP monitor otherwise. The default image and the `64bit` image keep the full long-mode Limine path and pass the QEMU regression covering SMP dispatch, memory allocation and release, GPU cursor and surface preservation, authentication, permissions, store, registry, RFS1, amber and green console color against plain piped or redirected output, staging, stress, and post-reboot checks. The 8-bit, 16-bit, and 32-bit images stay much smaller than the canonical 64-bit image because they link only their own capability-group helpers plus width-neutral console support, and they omit SMP, memory-pool, GPU, and `arch/x86_64/` machine symbols from the linked image. Capability smoke confirms wrap, saturation, alignment, extent reject paths, and invalid argument handling over serial for every width, including `irq8`, `sched8`, `tick8`, `sleep8`, `bg8`, `jobs8`, `wait8`, `priv8`, `syscall8`, `blk8`, `store8`, `net8`, `io8`, `pwr8`, `audit8`, `ipc8`, `sync8`, `con8`, `core8`, `inv8`, `vid8`, `glyph8`, and `type8` on the 8-bit IRQ, cooperative scheduler, user-bank privilege, scratch-store, serial/line-frame, power/audit, mailbox/lock/console, core-invariant, glyph-cell, and typography path, `vec16`, `trap16`, `sched16`, `tick16`, `sleep16`, `bg16`, `jobs16`, `wait16`, `priv16`, `syscall16`, `blk16`, `sect16`, `net16`, `time16`, `dma16`, `audit16`, `ipc16`, `sync16`, `tty16`, `core16`, `inv16`, `vid16`, `mode16`, and `type16` on the 16-bit real-mode IVT, segmented scheduler, service-vector privilege, sector-window, link-frame/RTC, DMA/audit, message-slot/TTY, core-invariant, CGA/VGA text, and typography path, `exc32`, `pf32`, `sched32`, `tick32`, `sleep32`, `bg32`, `jobs32`, `wait32`, `ring32`, `syscall32`, `blk32`, `fs32`, `net32`, `bus32`, `dma32`, `audit32`, `ipc32`, `sync32`, `drv32`, `core32`, `inv32`, `fb32`, `gpu32`, and `type32` on the 32-bit protected-mode gate, preemptive scheduler, Ring 3 syscall, block/entry-table, NIC/PCI, DMA/audit, message-ring/driver, core-invariant, framebuffer, and typography path, and `bound64`, `exc`, `pf`, `sched`, `tasks`, `sleep`, `jobs`, `fg`, `bg`, `ring`, `usermode`, `syscall`, `blk`, `rfs`, `bus`, `time`, `status`, `dma`, `audit`, `ipc`, `sync`, `drv`, `coreinv`, `inv`, `con`, `type`, and `gpu` on the canonical and default Limine images at `0xffffffff80000000` with entry `kmain`. The 8-bit, 16-bit, and 32-bit images stay free of each other's privilege, scheduler, interrupt, storage, networking, audit, IPC/sync/driver, core-invariant, video/display, and typography models and of 64-bit IDT, TSS, exception, SMP, memory-pool, GPU, block-queue, NIC-diag, DMA/audit, IPC channel, syncprim, device-registry, `coreinv`, `condiag`, and `textmetric` symbols.

---

## 4. Console and keyboard

The framebuffer console mirrors serial output, renders ANSI RGB and 256-color sequences, and accepts PS/2 keyboard input. Default text is light gray on a dark background. Glyph cells fill the full character advance and line leading so consecutive words and lines keep clear breathing room. Character gap, wider word gap, line leading above glyph height, and left/top/right/bottom margins drive pixel placement and wrap bounds through shared font layout helpers, with scanline addressing as `y * pitch + x * bpp`. The shell prompt uses spaced `user@kernel:cwd  #  ` hierarchy coloring. The console wraps, scrolls by one line-leading row when the cursor reaches the bottom, and can be reset with `clear`.

### 4.1 Keyboard mapping

Shift produces uppercase letters and symbols. The shell depends on several of those symbols.

| Input | Character | Typical shell use |
| --- | --- | --- |
| Shift + letter | Uppercase letter | Names and text |
| Shift + `7` | `&` | Conditional command chains with `&&` |
| Shift + `\` | `\|` | Pipes |
| Shift + `8` | `*` | Wildcard matching any sequence |
| Shift + `/` | `?` | Wildcard matching one character |
| Shift + `.` | `>` | Output redirection |
| Shift + `'` | `"` | Double quotes |
| `'` | `'` | Single quotes, typed directly |
| `\` | `\` | Backslash escapes, typed directly |

### 4.2 Line editing keys

| Key | Action |
| --- | --- |
| Left / Right | Move the input cursor |
| Backspace | Delete the character before the cursor |
| Up / Down | Load previous or next history entries into the input line |
| Tab | Complete a unique command name, alias, or current-directory RFS1 entry |
| Enter | Execute the current line |

Tab also completes the command after a `|`. A unique directory completion appends `/`. Completion of a unique command or alias appends a trailing space.

### 4.3 Output colors

| Role | Color | Used for |
| --- | --- | --- |
| Command names | Blue | Command identifiers in listings such as `help` |
| Flags and metadata | Amber | Labels, usage text, and field names |
| Command data | Green | Values, file contents, and other results |

Pipes, `>`, and `>>` capture plain text without color sequences.

---

## 5. Interactive shell

The shell reads one line at a time, expands variables and wildcards, records history, then runs chained commands and pipelines.

### 5.1 Parsing order

A submitted line is processed as follows:

1. `$VAR` expansion
2. Wildcard expansion against current-directory entry names
3. History recording of the expanded line
4. Splitting on `;` and `&&`
5. Pipeline execution of up to four stages
6. Optional redirection of captured output to an RFS1 file

### 5.2 Quoting and escaping

| Syntax | Behavior |
| --- | --- |
| `"..."` | Groups text and still expands `$VAR` |
| `'...'` | Groups text and keeps `$`, `*`, and `?` literal |
| `\` | Escapes the next character outside single quotes |
| Quoted spaces | Stay inside one argument |
| Quoted `;`, `&&`, `\|`, and `>` | Treated as ordinary text |

### 5.3 Variables

`set <NAME> <VALUE>` stores or replaces an environment variable. `env` lists the stored variables. `$VAR` expands to the variable value during line and command execution. An unset variable expands to an empty string.

Variable names use letters, digits, and `_`, and they cannot start with a digit. The shell keeps up to 16 variables. Names may be up to 31 characters, and values may be up to 63 characters.

`STORE_HOST` and `STORE_PORT` override the default store server address and port when they are set.

### 5.4 Command chaining

| Operator | Behavior |
| --- | --- |
| `;` | Always runs the next command |
| `&&` | Runs the next command only when the previous command returned success |
| `repeat --count=<1..32> <command>` | Runs a command multiple times |

### 5.5 Pipes and redirection

| Syntax | Behavior |
| --- | --- |
| `<command> > <file>` | Writes command output to a file on the mounted RFS1 volume |
| `<command> >> <file>` | Appends command output to a file |
| `<command> \| <command>` | Sends captured output from the left-hand command to the right-hand command |

Redirection works for a single command, for commands inside `;` and `&&` chains, and on a pipeline stage. A pipeline may contain up to four stages.

`cat` with no filename prints the piped input. `write <filename>` and `append <filename>` with no following text write or append the piped input. Text filters such as `grep`, `sort`, `uniq`, `head`, `tail`, and `wc` also read piped input when no filename is given.

### 5.6 Wildcards

| Pattern | Meaning |
| --- | --- |
| `*` | Matches any sequence of characters in current-directory RFS1 entry names |
| `?` | Matches one character in current-directory RFS1 entry names |

A wildcard token expands to the matching entry names before the command runs. If no entry matches, the original token is kept. Quoted wildcards stay literal.

### 5.7 History

The shell keeps the latest 16 commands. `history` lists them with 1-based indexes. `history run <index>` executes a stored command. Up and Down arrows load history entries into the current input line for editing.

### 5.8 Aliases

| Form | Behavior |
| --- | --- |
| `alias <name>=<command>` | Defines an alias |
| `alias <name> <command>` | Defines an alias with a space separator |
| `alias` | Lists aliases |
| `unalias <name>` | Removes an alias |

Aliases persist in `/aliases.cfg` on the mounted RFS1 volume and are restored at shell startup. The shell keeps up to 16 aliases. Alias names may be up to 23 characters, and expansions may be up to 79 characters.

### 5.9 Scripts

`source <script>` runs a script file from the mounted volume, including script names that end in `.sh`. A command ending in `.sh` also runs as a script.

Script lines may use aliases, variables, command chaining, pipes, and wildcard expansion. Nested scripts may run up to four levels deep.

### 5.10 Listing and search flags

`ls` and `find` share a flag style.

| Flag | `ls` | `find` | Meaning |
| --- | --- | --- | --- |
| `--type=file\|dir\|all` | Yes | Yes | Limits results to files, directories, or both |
| `--sort=name\|size` | Yes | Yes | Orders matches by name or size |
| `--sort=none` | No | Yes | Leaves matches in directory order |
| `--prefix=<str>` | Yes | Yes | Keeps names that start with the given text |
| `--name=<str>` | No | Yes | Keeps entries whose names contain the given substring |

`ls` lists the current directory and marks folders with a trailing slash.

### 5.11 Text tools

| Command | Behavior |
| --- | --- |
| `grep [-i] [-n] <pattern> [filename]` | Prints lines that contain the pattern |
| `sort [-r] [filename]` | Prints lines in ASCII order; `-r` reverses that order |
| `uniq [-c] [filename]` | Collapses adjacent duplicate lines; `-c` prefixes each remaining line with its repeat count |
| `head [-n <count>] [filename]` | Prints the first lines, defaulting to 10 |
| `tail [-n <count>] [filename]` | Prints the last lines, defaulting to 10 |
| `wc [filename]` | Prints line, word, and byte counts |

`grep -i` matches without regard to letter case. `grep -n` prefixes each matching line with its 1-based line number. These commands read a file or piped input.

---

## 6. Filesystem and storage

### 6.1 Block devices

AHCI DMA reads and writes 512-byte sectors. Registered disks appear as `sd*` devices, named from the AHCI port number. Up to 16 block devices may be registered. The canonical 64-bit path also keeps a structured request queue with `uint64_t` LBA addressing, dirty-block tracking, and flush/sync counters exposed by `blk`. Narrow width images keep their own bounded scratch or sector models instead of that queue.

| Command | Behavior |
| --- | --- |
| `disks` | Lists active AHCI ports and registered block devices |
| `readtest` | Reads sector 0 of the first block device and prints its first 16 bytes in hexadecimal |
| `blk` | Submits a write through the 64-bit block queue, processes pending requests, reports depth, dirty, read/write/flush/error counters, and syncs dirty blocks |
| `rfs` | Reports RFS1 mount state, entry usage, cwd, and a dirty-block flush result on the canonical and default images |
| `pci` | Lists enumerated PCI devices |

### 6.2 RFS1 layout

The filesystem uses magic `RFS1` (`0x52465331`).

| Item | Value |
| --- | --- |
| Superblock location | LBA 1 |
| Maximum entries | 32 |
| Entry kinds | File or directory, each with a parent directory |
| Starting directory | Root |
| File data start | LBA 8 |
| Maximum name length | 31 characters |
| Path length | Up to 127 characters |
| Maximum file size | 4096 bytes |
| Path forms | Absolute or relative, including `.` and `..` |

Each directory change and metadata update persists through the superblock.

### 6.3 Directories and navigation

| Command | Behavior |
| --- | --- |
| `mkdir <path>` | Creates an empty folder under the resolved parent |
| `rmdir <path>` | Removes an empty directory that is not the current working directory |
| `rmdir -r <path>` | Deletes a directory together with its files and nested directories |
| `cd <path>` | Changes the current directory |
| `pwd` | Prints the current directory path |
| `ls` | Lists the current directory and marks folders with a trailing slash |
| `df` | Reports used entries, allocated file sectors, and stored file bytes |

### 6.4 Files

| Command | Behavior |
| --- | --- |
| `write <filename> <text>` | Creates or replaces a file, or writes piped input when no text is given |
| `append <filename> <text>` | Rebuilds a file with its previous contents plus the new bytes and reallocates sectors when needed |
| `truncate <filename> <size>` | Keeps the leading bytes of a file, or extends it with zero bytes, then rewrites the file |
| `cat <filename>` | Prints file contents, or prints piped input when no filename is given |
| `stat <filename>` | Prints name, size, starting sector, type, and compression state |
| `cp <src> <dst>` | Copies a file, duplicating stored bytes and preserving the compression flag |
| `rm <name>` | Deletes a file |
| `rm -r <name>` | Removes a directory tree |

An appended or truncated file cannot exceed 4096 bytes.

### 6.5 Rename and move

`mv <old> <new>` renames an entry or moves it into another directory.

- Rename updates an entry name.
- A move also updates the parent directory.
- If the destination path names an existing directory, the entry is placed inside that directory under its current name.
- A destination name that already exists in the target directory is rejected.
- A directory cannot be moved into itself or into one of its descendants.
- Moving a directory keeps its descendants attached and refreshes their parent links.
- These updates persist through the superblock.

### 6.6 Compression

`compress <src> <dst>` writes a compressed copy of a file. Compression stores a lossless run-length encoding and marks the destination compressed.

`decompress <src> <dst>` restores the original bytes into an uncompressed file.

---

## 7. Networking

The network stack initializes an Intel e1000 or e1000e adapter found on PCI class `2/0`. When the NIC is ready, the guest uses:

| Setting | Value |
| --- | --- |
| Address | `10.0.2.15` |
| Mask | `255.255.255.0` |
| Gateway | `10.0.2.2` |
| MAC address | Read from the NIC |

The stack supports Ethernet frames, ARP resolution with an 8-entry cache, IPv4, ICMP echo, UDP send, and a TCP client used for HTTP GET.

`net` prints the MAC address and IPv4 address, pings the gateway, and sends a UDP probe. A successful run reports `ping=ok` and `udp=sent`. If the network is unavailable, the command reports that state and returns failure.

---

## 8. Application store

The store downloads packages from an HTTP catalog server. By default it contacts `10.0.2.2` on port `8080`. `STORE_HOST` and `STORE_PORT` change that destination.

Launch the interactive store app with `store` or `app store`. The session uses the prompt `store> `. Inside that session, `list`, `check`, `install <app>`, `update [app]`, `uninstall <app>`, `apply`, `policy`, `acl`, `policy unsigned|restrict|signed on|off`, and `exec <app> <read|write|append|stat|rm> <path> [data]` run directly. `exit` or `quit` returns to the main `> ` prompt. From the main prompt, `store <subcommand>` still runs the same operations.

Store status and policy labels are amber. Package names, versions, paths, and data are green. Captured pipeline and redirection output stays free of ANSI escape sequences. Displayed pipeline results are also emitted without ANSI escape sequences.

Package registry persistence and staged kernel updates live in the modular store layout under `core/store/`, with `core/store.c` keeping the public store API. Installed packages are recorded in `/packages.db` and `/apps/registry.db`. Registry writes use one record per line, reject malformed names, versions, signature flags, and app paths on load, and verify the stored bytes after each write. A spinlock protects the package and registry tables. Each package payload is written as `/pkg.<name>`, and each installed app also lives in its own `/apps/<name>/` directory with `manifest.cfg` and `app.bin`. The catalog holds up to 8 packages, names may be up to 19 characters, and payloads may be up to 2048 bytes.

`app <name>` launches a registered app from `/apps/<name>/manifest.cfg`. If the manifest has no `exec=` command, the launch reports the app directory. Uninstalling an app removes `/apps/<name>/`, `/pkg.<name>`, and the matching registry entries.

The sample server in `tools/app_server.py` publishes:

| Package | Version | Signature |
| --- | --- | --- |
| `hello` | 1 by default, or `--hello-version` | Unsigned |
| `clock` | 1 | Signed |
| `notes` | 2 | Signed |
| `system` | 1 by default, or `/tmp/store-system-version` | Signed |
| `store` | 1 by default, or `/tmp/store-app-version` | Signed |

The running system is a built-in package named `system`. Its current version is compiled as `1`. `store list` always shows that entry as installed, with the compiled version as the local version. When the catalog offers a higher system version, the listing also shows the available version. The sample server publishes `system` as a signed 64-bit x86_64 ELF image.

The store app is also an installed package named `store`, with compiled version `1` until a higher catalog version is installed. `list` shows `store` as installed. `check` compares `system`, `store`, and other installed packages with the catalog. `update store` downloads a higher `store` version, writes the payload to `/pkg.store` and `/apps/store/app.bin`, and records the installed version in `/packages.db` and `/apps/registry.db`.

Signed packages carry an FNV-style signature over the name, version, and payload. Unsigned packages install while unsigned installs are allowed, which is the default. System updates always require a signed package and a valid signature.

| Command | Behavior |
| --- | --- |
| `store` | Starts the interactive store session with the `store> ` prompt |
| `app store` | Starts the same interactive store session |
| `store list` | Fetches `/catalog` and prints name, version, signature state, and local install state, including the built-in `system` package and the `store` package |
| `store check` | Reports whether `system` and `store` are current or a higher version is available, and lists installed packages with newer catalog versions |
| `store install <app>` | Downloads `/package/<app>` and installs it when it is not already present |
| `store update <app>` | Replaces an installed package when the catalog version is newer |
| `store update system` | Stages a higher signed system ELF for the next reboot |
| `store apply` | Places the staged system ELF at `/boot/kernel.elf` for the Limine boot path |
| `store update` | Updates every installed package and stages a higher system version when one is offered |
| `store uninstall <app>` | Deletes the package file and updates the registry |
| `store unsigned` | Reports whether unsigned packages are allowed |
| `store unsigned on` | Allows unsigned packages |
| `store unsigned off` | Blocks unsigned packages |
| `store policy` | Shows unsigned policy, signed protected-path policy, and the protected path list |
| `store acl` | Shows the same policy and protected path list as `store policy` |
| `store policy unsigned on\|off` | Allows or blocks unsigned package installs |
| `store policy restrict on\|off` | Enforces or relaxes unsigned protected-path reads |
| `store policy signed on\|off` | Permits or blocks signed packages from protected paths named in `allow=` |
| `store exec <app> <op> <path>` | Runs a file operation as an installed app under the path policy, including `read`, `write`, `append`, `stat`, and `rm` |

Package names may contain letters, digits, `_`, and `-`.

### 8.1 Protected paths

The store normalizes package and app paths before access checks. Normalization resolves `.` and `..`, collapses duplicate slashes, treats backslashes as separators, and compares names without regard to letter case. A path is protected when it matches one of these entries or lies under a protected prefix:

| Path | Scope |
| --- | --- |
| `/sys` | The directory and every path under it |
| `/boot` | The directory and every path under it |
| `/etc` | The directory and every path under it |
| `/kernel` | The directory and every path under it |
| `/aliases.cfg` | The shell alias file |
| `/packages.db` | The installed-package registry |
| `/store` | The directory and every path under it |
| `/store/registry.db` | The store registry path |
| `/apps/registry.db` | The application registry |
| `/etc/users.db` | The user account database |
| `/etc/perms.db` | The file permission database |

Unsigned packages cannot write, overwrite, rename, truncate, copy onto, or delete protected paths. Unsigned reads of protected paths are denied while the unsigned path restriction is enforced, which is the default. `store policy restrict off` allows unsigned apps to read protected paths, and protected writes remain blocked.

Signed packages can access a protected path only when `store policy signed on` is set and the package manifest lists that path, or a parent of it, in `allow=`. Signed access stays blocked by default.

Install and update inspect the manifest `path=`, `files=`, archive entries, and path tokens in the payload before writing files. A package that targets a protected path without permission is rejected with `Package targets a protected path.` and leaves the previous install state unchanged. App file operations through `store exec` run in the restricted caller context and report `Protected path rejected.` when a check fails.

`store exec` operations are `read`, `write`, `append`, `stat`, `rm`, `truncate`, `remove`, `rename`, `copy`, `mkdir`, and `rmdir`. `stat` uses the protected-path read policy, and `rm` uses the protected-path write policy.

Package uninstall applies the same normalized checks before deleting files the package owns. A protected path is removed only when the package is allowed to modify it. Unauthorized protected files stay in place, and the package record is still removed.

Shell commands typed by the console operator can still manage protected files.

### 8.2 System updates

`store check` compares the compiled system version with the catalog version. It reports `status=current` when no higher version is offered, and `status=available` when the server version is higher. Installed packages with a newer catalog version are listed the same way.

`store update system` downloads `/package/system`, verifies the signature, and accepts only a 64-bit little-endian x86_64 ELF payload. When the offered version is higher than the running version, the ELF is staged at `/store/staging/kernel.elf` on the RFS1 volume. Pending reboot state is recorded in `/store/system.next`. The live kernel image and memory stay unchanged while the update is staged.

The staged ELF is also written to `/boot/kernel.elf` on RFS1. Placement succeeds only when the staged image and the boot image have the same length and bytes, and when `/store/system.next` records `/store/staging/kernel.elf`, `/boot/kernel.elf`, and `boot():/boot/kernel.elf`. Before rebooting, place that verified file on the Limine boot medium at `boot():/boot/kernel.elf`, which is the path Limine loads. `store apply` repeats that placement from the staged ELF, verifies the copies again, and reports both the RFS1 boot path and the Limine destination.

`store update` also stages a higher system version and then updates installed packages. `store install system` is rejected because the system package is built in. `store uninstall system` is rejected so the core system cannot be uninstalled.

After staging, `store list` shows `pending=<version>` for `system`, and `store check` prints the pending version, staging path, and `/boot/kernel.elf`.

---

## 8.1 User accounts and file permissions

Account persistence, permission persistence, and authentication commands live in the modular authentication layout under `core/auth/`, with `core/auth.c` keeping the public authentication API. On startup the kernel creates built-in accounts `root` (UID `0`, admin privilege) and `user` (UID `1000`, standard privilege). Account records are stored in `/etc/users.db`, and the active session starts as `root`. User records must contain a valid name, a numeric UID, and the role `admin` or `user`. Permission records must contain an absolute path, a valid owner name, and a two-character mode of `r` or `-` followed by `w` or `-`. Invalid records are skipped on load, built-in accounts are restored, and saved databases are read back to confirm the written bytes. A failed read-back is written again before the save is treated as complete. Account, permission, package, and application registry files also store a checksum trailer, and a mismatched checksum causes the load to skip the damaged records. Staged system images are read back before `/boot/kernel.elf` and `/store/system.next` are accepted, and the pending state records a checksum of the staged image that `store update system` and `store apply` both verify. `install system` and `uninstall system` stay rejected. Standard users cannot read or write the account, permission, package, registry, staging, or boot database paths, and they cannot change modes on `/apps/` paths. The active user remains in effect after `su` inside the `store>` session and after `exit` or `quit`. A spinlock protects the user and permission tables.

| Command | Description |
| --- | --- |
| `whoami` | Print the active user name |
| `id` | Print the active UID, user name, and role |
| `user list` | List active accounts |
| `user add <name> [role]` | Add an account; `role` may be `admin` or `user`. Restricted to admin privilege |
| `user del <name>` | Remove an account. Restricted to admin privilege. `root` and the active user cannot be removed |
| `su <name>` | Switch the active user session |
| `chown <user> <path>` | Set the owner recorded in `/etc/perms.db`. Restricted to admin privilege |
| `chmod <rw\|ro\|rwx\|r-x\|none> <path>` | Set read and write bits recorded in `/etc/perms.db` |

File ownership and mode bits in `/etc/perms.db` are checked together with path normalization and the protected prefixes `/sys`, `/boot`, `/etc`, `/kernel`, `/aliases.cfg`, `/packages.db`, `/store`, `/store/registry.db`, `/apps/registry.db`, `/etc/users.db`, `/etc/perms.db`, `/boot/kernel.elf`, `/store/staging/kernel.elf`, `/store/system.next`, and `/store/staging`. Paths that contain control characters are rejected. `root` may read and write files subject to those protected-path and policy rules. Non-root users cannot modify protected files, database files, staged boot images, or unowned files that lack write permission. Standard users also cannot read account, permission, package, or application registry databases, and they cannot change modes under `/apps/`. Switching users inside the store session keeps that user active after `exit` or `quit`. Newly created files are owned by the active user. `store exec` applies the same ownership checks. A spinlock serializes shell command execution and protects RFS1 directory state during concurrent access. Status labels are amber and user names, UIDs, roles, paths, and data are green; piped and redirected output stays free of ANSI sequences. Processor, memory, and GPU status labels use the same amber role, while names, IDs, addresses, sizes, resolutions, and values use green. `su` works from `>` and from the `store>` session. Package install, update, uninstall, apply, and policy changes require admin privilege.

## 9. Command reference

Commands are grouped by purpose. The `help` command prints the full command list.

### 9.1 System

| Command | Description |
| --- | --- |
| `help` | List available commands |
| `uptime` | Print seconds since the PIT started |
| `ticks` | Print the PIT tick count |
| `meminfo` | Print total and free physical pages |
| `mem info` | Print pool count, region count, extents, fragments, and total, used, and free bytes |
| `mem pools` | List DMA, normal, high, and device pools with total, used, free, allocated bytes, allocation counts, fragments, and extents |
| `mem regions` | List classified memory-map regions with pool, kind, physical base, virtual base, size, free bytes, and fragment count |
| `mem alloc <pool> <bytes>` | Allocate page-backed bytes from the named pool and record the extent |
| `mem free <pool> <bytes>` | Release a matching outstanding allocation of that size from the named pool |
| `cpu info` | Print core count, online cores, the active CPU selection, and the least-loaded target |
| `cpu list` | List processor IDs, local APIC IDs, roles, states, and dispatch counters |
| `cpu select <id>` | Make the selected processor the active CPU for later diagnostics |
| `smp stats` | Print per-CPU state, task counters, completion counts, and the current selection |
| `cpu dispatch <cpu_id\|auto> <cmd>` | Run a command on the named processor or on the least-loaded application processor |
| `pci` | List enumerated PCI devices |
| `gpu list` | List display adapters with index, identity, framebuffer, resolution, pitch, frame count, and active state |
| `gpu info` | Print adapter count, the selected GPU, the console display route, and rendered frames |
| `gpu select <idx>` | Switch the active GPU, route console output to that adapter, refresh console dimensions, and restore that adapter cursor |
| `gpu test <idx>` | Draw a test pattern on the named display adapter and increment its frame count |
| `arch` | Print the linked variant name, label, profile, width, word size, address size, linked width, kernel base, and variant extent check |
| `width` | Print the linked variant width, word size, and address size |
| `disks` | List AHCI ports and block devices |
| `readtest` | Read sector 0 and print the first 16 bytes |
| `blk` | Report 64-bit block-queue depth, dirty count, I/O counters, and flush/sync state |
| `rfs` | Report RFS1 mount, entries, cwd, usage, and dirty-block flush status |
| `net` | Print MAC/IP, ping/UDP probe results, and NIC ring/socket/ARP diagnostics |
| `bus` | Report PCI device/bus counts, ACPI presence, and scan status |
| `time` | Report uptime, PIT ticks, frequency, and RTC wall-clock time |
| `status` | Report last command status, history depth, uptime, net readiness, and PCI count |
| `dma` | Report DMA ring depth, transfer/byte counters, power state, subsystem mask, and watchdog kicks |
| `audit` | Record and report privilege/syscall/fault/config audit ring events with stamps and ticks |
| `ipc` | Open a channel, send/receive a tagged message, and report channel and queue counters |
| `sync` | Exercise mutex, semaphore, event, and barrier primitives and report contention counters |
| `drv` | Open the console device entry and report registry count, opens, and console session echo state |
| `coreinv` | Run cross-subsystem capacity/state/privilege invariant checks and report ok/faults/mask |
| `inv` | Compact alias for the same core invariant check with ok/faults/status |
| `con` | Report console ergonomics and active GPU/display pitch, bpp, frames, ANSI/color/capture state |
| `clear` | Clear the console |

### 9.2 Files and directories

| Command | Description |
| --- | --- |
| `ls [--type=file\|dir\|all] [--sort=name\|size] [--prefix=<str>]` | List the current directory, optionally filtered and sorted |
| `find [--name=<str>] [--type=file\|dir\|all] [--sort=name\|size\|none] [--prefix=<str>]` | Find current-directory entries by name substring, type, prefix, and sort order |
| `stat <filename>` | Print name, size, starting sector, type, and compression state |
| `cat <filename>` | Print file contents, or print piped input when no filename is given |
| `write <filename> <text>` | Create or replace a file, or write piped input when no text is given |
| `append <filename> <text>` | Append text to a file, creating it if needed, or append piped input when no text is given |
| `truncate <filename> <size>` | Set a file size, keeping leading bytes or extending with zeros |
| `rm [-r] <name>` | Delete a file, or remove a directory tree with `-r` |
| `cp <src> <dst>` | Copy a file |
| `mv <old> <new>` | Rename or move a file or directory |
| `mkdir <path>` | Create a directory |
| `rmdir [-r] <path>` | Remove an empty directory, or remove a directory tree with `-r` |
| `cd <path>` | Change the current directory |
| `pwd` | Print the current directory path |
| `df` | Print entry usage, allocated sectors, and stored file bytes |
| `compress <src> <dst>` | Write a lossless compressed copy of a file |
| `decompress <src> <dst>` | Restore a compressed file into an uncompressed file |

### 9.3 Text processing

| Command | Description |
| --- | --- |
| `grep [-i] [-n] <pattern> [filename]` | Print lines containing a pattern, optionally ignoring case or showing line numbers |
| `sort [-r] [filename]` | Print lines from a file or piped input in ASCII order, or in reverse with `-r` |
| `uniq [-c] [filename]` | Collapse adjacent duplicate lines, optionally prefixing repeat counts |
| `head [-n <count>] [filename]` | Print the first lines of a file or piped input |
| `tail [-n <count>] [filename]` | Print the last lines of a file or piped input |
| `wc [filename]` | Print line, word, and byte counts for a file or piped input |

### 9.4 Shell control

| Command | Description |
| --- | --- |
| `repeat --count=<1..32> <command>` | Run a command repeatedly |
| `history` | List the latest stored commands, up to 16 entries |
| `history run <index>` | Execute history entry `index` |
| `set <NAME> <VALUE>` | Store or replace an environment variable |
| `env` | List environment variables |
| `$VAR` | Expand an environment variable during command execution |
| `alias [<name>=<command>]` | List aliases, or define an alias and persist it |
| `unalias <name>` | Remove an alias and update the persisted alias file |
| `source <script>` | Run a script from the mounted RFS1 volume |
| `<command> ; <command>` | Run commands in sequence |
| `<command> && <command>` | Run the next command only if the previous command succeeded |
| `<command> > <file>` | Write command output to a file |
| `<command> >> <file>` | Append command output to a file |
| `<command> \| <command>` | Send captured output from the left command to the right command |
| `*` and `?` | Expand wildcards against current-directory RFS1 entry names |
| `"..."`, `'...'`, and `\` | Group text, keep quoted operators literal, and escape the next character |

### 9.5 Store

| Command | Description |
| --- | --- |
| `store` | Start the interactive store session |
| `app store` | Start the interactive store session |
| `store list` | List catalog packages and local install state, including `system` and `store` |
| `store check` | Check for a higher system version, a higher store version, and newer installed package versions |
| `store install <app>` | Download and install a package |
| `store update [app]` | Update one package, including `store`, stage `system` when requested, or update installed packages and stage a higher system version when no name is given |
| `exit` / `quit` | Leave the interactive store session and return to the main prompt |
| `store apply` | Place the staged system ELF at `/boot/kernel.elf` before copying it to `boot():/boot/kernel.elf` |
| `store uninstall <app>` | Uninstall an installed package, except the built-in `system` package |
| `whoami` | Print the active user name |
| `id` | Print the active UID, user name, and role |
| `user list` | List user accounts stored in `/etc/users.db` |
| `user add <name> [role]` | Add a user account when the active user has admin privilege |
| `user del <name>` | Remove a user account except `root` and the active user |
| `su <name>` | Switch the active user session |
| `chmod <rw\|ro\|rwx\|r-x\|none> <path>` | Change read and write permission bits in `/etc/perms.db` |
| `chown <user> <path>` | Change the owner recorded in `/etc/perms.db` |
| `store unsigned [on\|off]` | Show or change whether unsigned packages may be installed |
| `store policy [unsigned\|restrict\|signed] [on\|off]` | Show or change unsigned install policy, unsigned path restriction, and signed protected-path access |
| `store acl` | Show the store path policy and protected paths |
| `store exec <app> <op> <path>` | Run a restricted app file operation, including `read`, `write`, `append`, `stat`, and `rm` |

### 9.6 Editing keys

| Input | Description |
| --- | --- |
| Up / Down | Load previous or next history entries into the input line |
| Left / Right | Move the input cursor |
| Backspace | Delete the character before the cursor |
| Tab | Complete a unique command, alias, or current-directory path |
| Command colors | Show command names in blue, flags and metadata in amber, and data in green |

---

## 10. Example session

The following session assumes a mounted RFS1 volume. Commands are grouped by the feature they exercise.

### 10.1 Files, directories, and compression

- `write hello.txt Hello`
- `append hello.txt world`
- `cat hello.txt`
- `truncate hello.txt 5`
- `stat hello.txt`
- `mkdir docs`
- `cd docs`
- `pwd`
- `write note.txt saved`
- `ls --type=file --sort=name --prefix=n`
- `find --name=note --type=file --sort=name --prefix=n`
- `cd ..`
- `cat docs/note.txt`
- `mv docs/note.txt docs/readme.txt`
- `mv docs/readme.txt docs`
- `cat docs/readme.txt`
- `cp docs/readme.txt docs/copy.txt`
- `compress docs/copy.txt docs/copy.rz`
- `decompress docs/copy.rz docs/copy.out`
- `cat docs/copy.out`
- `df`


### 10.2 Chaining, variables, history, and aliases

- `write hello.txt Hello && cat hello.txt`
- `repeat --count=2 pwd`
- `set GREETING hello`
- `set FILE hello.txt`
- `write $FILE $GREETING`
- `cat $FILE`
- `env`
- `history`
- `history run 1`
- `alias where=pwd`
- `where`
- `alias`
- `source boot.sh`
- `unalias where`


### 10.3 Redirection, pipes, wildcards, and quotes

- `pwd > cwd.txt`
- `pwd >> cwd.txt`
- `cat cwd.txt`
- `ls --sort=name > listing.txt ; cat listing.txt`
- `pwd | cat`
- `ls | cat`
- `pwd | write piped.txt`
- `cat piped.txt`
- `write alpha.txt one`
- `write alpine.txt two`
- `write beta.log three`
- `cat a*.txt`
- `cat alpine.tx?`
- `stat alpha.txt`
- `write quote.txt "hello world"`
- `cat quote.txt`
- `write quote.txt 'literal $FILE'`
- `cat quote.txt`


### 10.4 Text tools

- `write lines.txt alpha`
- `append lines.txt beta`
- `grep alpha lines.txt`
- `grep -i ALPHA lines.txt`
- `grep -n alpha lines.txt`
- `head -n 1 lines.txt`
- `tail -n 1 lines.txt`
- `wc lines.txt`
- `sort lines.txt`
- `sort -r lines.txt`
- `uniq lines.txt`
- `uniq -c lines.txt`
- `cat lines.txt | grep -i BETA`
- `cat lines.txt | sort`
- `cat lines.txt | uniq`
- `cat lines.txt | wc`


### 10.5 Cleanup

- `rm docs/readme.txt`
- `rm docs/copy.txt`
- `rm docs/copy.rz`
- `rm docs/copy.out`
- `rmdir docs`
- `mkdir tree`
- `write tree/leaf.txt data`
- `rm -r tree`
- `ls`
- `rm hello.txt`


### 10.6 Network and store

These commands need a working NIC, a mounted volume, and the host catalog server.

- `net`
- `store list`
- `store install clock`
- `store install hello`
- `store update hello`
- `store unsigned off`
- `store policy`
- `store exec clock read /pkg.clock`
- `store check`
- `store update system`
- `store apply`
- `store update store`
- `store`
- `list`
- `check`
- `policy`
- `exit`
- `app hello`
- `store uninstall hello`
- `ls apps`
- `whoami`
- `id`
- `user list`
- `user add alice`
- `su alice`
- `su root`


---

## 11. Architecture and internals

This section describes the low-level pieces that support the features above.

### 11.1 Boot protocol

Limine loads `boot():/boot/kernel.elf` as declared in `limine.conf`, with a 3-second timeout and the Limine protocol. The ISO staging step copies the default kernel to `build/iso_root/boot/kernel.elf` so the boot medium matches that path. The kernel is linked at `0xffffffff80000000` and starts at `kmain`. Width-specific traits stay in `arch/8bit/`, `arch/16bit/`, `arch/32bit/`, and `arch/64bit/`, each with its own independent kernel entry file. The canonical 64-bit variant is `arch/64bit/`, used with the `arch/x86_64/` machine support and by the default Limine image. Processor, memory, GPU, shell, and entry modules under `core/` link only into the default and `64bit` images. Width-neutral subsystems such as `core/auth/`, `core/store/`, `fs/vfs.c`, `drivers/console/console.c`, and `drivers/gpu/framebuffer.c` stay safe to share. The kernel consumes the framebuffer, memory map, and higher-half direct map requests. An unsupported Limine base revision halts the CPU. RFS1 lives on a separate AHCI block device, so a staged system ELF is written there first and then placed at `/boot/kernel.elf` for copying onto the Limine boot medium.

The ISO layout copies the kernel to `/boot/kernel.elf`, installs Limine BIOS and UEFI CD images, and writes a hybrid BIOS/UEFI image.

### 11.2 CPU and interrupts

| Component | Role |
| --- | --- |
| SMP | Starts application processors from the Limine multiprocessor request and tracks per-CPU state |
| GDT | Sets up the kernel code and data segments and loads the 64-bit TSS |
| TSS | Supplies RSP0 and IST stacks for double fault, device-not-available, and machine-check delivery on the 64-bit path |
| IDT | Installs all 256 interrupt and exception gates with IST wiring on vectors 7, 8, and 18 for the 64-bit path |
| 16-bit IVT | Tracks a 256-entry real-mode offset:segment vector table, CS:IP/SP fault status, and 20-bit range checks, and exposes `vec16` / `trap16` only on `16bit` |
| 8-bit IRQ flags | Tracks pending, mask, and bank status bits for byte-width lines, and exposes `irq8` only on `8bit` |
| 32-bit gates | Packs 8-byte interrupt, trap, and task gates with selector, offset, DPL, type, and present bits, tracks ESP0, and exposes `exc32` / `pf32` diagnostics only on `32bit` |
| Exceptions | Dispatches architectural faults, records RIP/RSP/RFLAGS and `#PF` CR2 error flags on 64-bit, records EIP/ESP/EFLAGS with the same page-fault flags on 32-bit, and records CS:IP/SP with segment-limit and 20-bit range status on 16-bit |
| 8-bit scheduler | Cooperative byte-indexed task slots with READY/RUNNING/BLOCKED/EXITED states, background bits, round-robin slices, and bounded wait/reap with `sched8` / `tick8` / `sleep8` / `bg8` / `jobs8` / `wait8` only on `8bit` |
| 16-bit scheduler | Segmented CS:IP/SS:SP process/thread blocks, 20-bit stack-limit checks, foreground vs background jobs, and deadlock-safe lock order with `sched16` / `tick16` / `sleep16` / `bg16` / `jobs16` / `wait16` only on `16bit` |
| 32-bit scheduler | Protected-mode EIP/ESP/CR3/ESP0 process isolation, CREATED/READY/RUNNING/SLEEPING/BLOCKED/ZOMBIE reaping, and background jobs with `sched32` / `tick32` / `sleep32` / `bg32` / `jobs32` / `wait32` only on `32bit` |
| 64-bit scheduler | PIT-driven preemptive SMP-aware run queues, process/app PIDs, thread TIDs and stack canaries, wait/reap, and `sched` / `tasks` / `sleep` / `jobs` / `fg` / `bg` on the canonical and default images |
| 8-bit privilege | Supervisor vs restricted user-bank mode with low-port and zero-page guards and `priv8` / `syscall8` only on `8bit` |
| 16-bit privilege | Supervisor vs unprivileged service-vector tier with far-call and 20-bit segment checks and `priv16` / `syscall16` only on `16bit` |
| 32-bit privilege | Ring 0/Ring 3 DPL descriptors, ESP0 stack switch, page `U/S` checks, and `int 0x80`/sysenter-style `ring32` / `syscall32` only on `32bit` |
| 64-bit privilege | Ring 3 user selectors, TSS64 `RSP0`, `IA32_STAR`/`IA32_LSTAR`/`IA32_FMASK` syscall MSRs, and `ring` / `usermode` / `syscall` on the canonical and default images |
| 8-bit scratch store | Byte-addressed EEPROM-style sector window with bank and privilege checks and `blk8` / `store8` only on `8bit` |
| 16-bit sector window | Segmented 512-byte CHS/LBA16 buffer with offset validation and `blk16` / `sect16` only on `16bit` |
| 32-bit block/FS table | `uint32_t` request queue, dirty-sector mask, and bounded named entry lookup with `blk32` / `fs32` only on `32bit` |
| 64-bit block queue | `uint64_t` LBA request queue, dirty-block flush/sync counters, and `blk` / `rfs` on the canonical and default images |
| 8-bit serial/line frame | Byte RX/TX frame buffer, line-status flags, and uptime/command counters with `net8` / `io8` only on `8bit` |
| 16-bit link frame/RTC | Segmented frame descriptor, 20-bit buffer checks, and RTC/tick counters with `net16` / `time16` only on `16bit` |
| 32-bit NIC/PCI model | Descriptor ring, socket slots, and PCI/timer summary with `net32` / `bus32` only on `32bit` |
| 64-bit net/bus/time | NIC ring/socket diagnostics, PCI/ACPI scan summary, RTC wall-clock/uptime, and `net` / `bus` / `time` / `status` on the canonical and default images |
| 8-bit power/audit | Active/idle/low-power flags, XOR checksum helper, and event counters with `pwr8` / `audit8` only on `8bit` |
| 16-bit DMA/audit | Segmented DMA channel bounds, checksum helper, and `dma16` / `audit16` only on `16bit` |
| 32-bit DMA/audit | DMA descriptor ring, watchdog/power state, and policy audit buffer with `dma32` / `audit32` only on `32bit` |
| 64-bit DMA/audit | DMA accounting, power/subsystem telemetry, and timestamped privilege/syscall/fault/config audit ring with `dma` / `audit` on the canonical and default images |
| 8-bit IPC/sync/console | Single-byte mailbox/signal, test-and-set lock flag, and echo/verbosity line state with `ipc8` / `sync8` / `con8` only on `8bit` |
| 16-bit IPC/sync/TTY | Bounded message-slot ring, 16-bit mutex/semaphore, and real-mode TTY window with `ipc16` / `sync16` / `tty16` only on `16bit` |
| 32-bit IPC/sync/driver | Message/event ring, mutex/semaphore waiters, and character-driver slots with `ipc32` / `sync32` / `drv32` only on `32bit` |
| 64-bit IPC/sync/driver | Channel/message queues, mutex/semaphore/event/barrier primitives, and device/console registry with `ipc` / `sync` / `drv` on the canonical and default images |
| 8-bit core invariants | Byte/bank/slot capacity and state-transition checks with `core8` / `inv8` only on `8bit` |
| 16-bit core invariants | Segmented 20-bit address and state-machine checks with `core16` / `inv16` only on `16bit` |
| 32-bit core invariants | Paging/gate/queue capacity and privilege consistency checks with `core32` / `inv32` only on `32bit` |
| 64-bit core invariants | Cross-subsystem scheduler/syscall/block/net/DMA/audit/IPC/driver health with `coreinv` / `inv` on the canonical and default images |
| 8-bit video/glyph | Glyph/attribute character cell buffer, palette index, and cursor with `vid8` / `glyph8` only on `8bit` |
| 8-bit typography | Byte glyph cell dimensions with default `char_gap8 >= 2`, wider `word_gap8`, `line_step8` above glyph height, non-zero origin margins, and cell/stride index with `type8` only on `8bit` |
| 8-bit terminal | Byte text-cell buffer with pad insets, wrap/scroll, compact INFO/WARN/ERROR tags, prefix hint lookup, level filter, and a 4-slot command history with `term8` / `hint8` / `filter8` / `hist8` only on `8bit` |
| 8-bit display isolation | Character-cell `vid8` / `glyph8` / `type8` / `term8` / `con8` only; no pixel compositor, window z-order, cursor save-under, theme tokens, or multi-KB framebuffer GUI, and no 32/64-bit GUI symbols |
| 16-bit video/mode | Segmented CGA/VGA text window, page/cursor, and mode state with `vid16` / `mode16` only on `16bit` |
| 16-bit typography | Segmented glyph width/height with default `char_gap16 >= 2`, wider word advance, line leading above glyph height, left/top margins inset from the origin, and 20-bit range-safe setters with `type16` only on `16bit` |
| 16-bit terminal | Segmented text/cell buffer with pad insets, TRACE/DEBUG/INFO/WARN/ERROR filter, prefix completion, 8-slot history, and fixed-column table padding with `term16` / `hint16` / `filter16` / `hist16` / `table16` only on `16bit` |
| 16-bit display isolation | Segmented `vid16` / `mode16` / `tty16` / `type16` / `term16` with 20-bit fit checks only; no linear framebuffer compositor, window stacking, cursor save-under, or 32/64-bit GUI symbols |
| 32-bit framebuffer | Linear surface descriptor, clip/blit bounds, and display cursor/color with `fb32` / `gpu32` only on `32bit` |
| 32-bit typography | Per-pixel address (`y * pitch + x * bpp`), glyph bitmask blit into full character-advance/line-leading cells, default `char_gap >= 2` with wider word gap and line leading, margin insets, and wrap with `type32` only on `32bit` |
| 32-bit terminal | Dirty-span buffer with ANSI/SGR themes, TRACE/DEBUG/INFO/SUCCESS/WARN/ERROR/FATAL filter, bounded log search, and aligned table/progress helpers with `term32` / `search32` / `theme32` / `filter32` / `table32` only on `32bit` |
| 32-bit pixel GUI | Pixel-aligned fill, 1px borders, window z-order/focus/hit-test, move/resize/minimize/close, theme tokens, buttons/labels/dividers/scrollbars, cursor save-under, and clipped blits on `fb32` / `type32` with `gui32` / `ui32` only on `32bit` |
| 64-bit console/GPU diag | Console ergonomics plus GPU pitch/stride/surface telemetry with `con` and existing `gpu` on the canonical and default images |
| 64-bit pixel GUI | Backbuffer composition with front-buffer present, window z-order/focus/hit-test, move/resize/minimize/maximize/close, themed buttons/labels/split panes/scroll viewports, cursor save-under, and clipped blits with `gui` on the canonical and default images |
| 64-bit typography | Pixel-exact glyph advance filled into full character/line cells, default `char_gap >= 2`, wider word gap, line leading above glyph height, LTRB margins/wrap, and scanline pitch accounting with `type` on the canonical and default images |
| 64-bit terminal/log | Layered terminal output, TRACE through FATAL structured logs with category search, virtual sessions/panes, and diagnostic views with `term` / `klog` / `dmesg` / `tty` / `split` / `top` / `perf` on the canonical and default images |
| 64-bit shell ergonomics | Tab completion including `mem` prefixes, `man` topics, history search, multiline continuation, aliases, syntax token colors, and `theme` / `hsearch` / `cpuinfo` / `memview` / `fsview` / `netstat` on the canonical and default images |
| PIC | Remaps and masks legacy IRQs |
| PIT | Runs at 100 Hz, supplies `ticks` and `uptime`, and advances the 64-bit scheduler tick and sleep wakeup path |
| PS/2 keyboard | IRQ-driven scancode set 1 input delivered to the shell |

The idle loop enables interrupts and halts until the next event.

Processor bring-up, recursive locks, dispatch queues, and processor commands live in the modular processor layout under `core/smp/`, with `core/smp.c` keeping the public processor API. Processor bring-up reads the Limine multiprocessor response, records the bootstrap processor and each application processor in an expanded core table, and starts application processors on private stacks. Recursive spinlocks protect the shared processor table, and each core has a lock plus a bounded dispatch queue. Lock acquisition takes the processor table lock before the matching per-CPU lock, and release reverses that order. Lock ownership stays tied to the running processor so nested acquisition does not change identity while a command is active. Each core tracks offline, idle, running, and halted state, tick and preemption counters, queue depth, last command, last status, and execution status. Selection and AP completion increment the preemption counter when a running core is switched back to idle. Dispatch completion, timeout, and failed start clear queue depth, executing processor, dispatch depth, and execution status so a later command does not observe stale state. `cpu select <id>` keeps the active processor selection consistent for later `cpu info`, `cpu list`, and `smp stats` output. Load balancing chooses the online core with the fewest dispatched tasks, then the shortest queue. `cpu dispatch <cpu_id|auto> <cmd>` places the command on the named core or on the least-loaded application processor, executes it on that core, and records dispatched tasks, completed tasks, ticks, preemptions, last command, and execution status. Application processors wait for mailbox work and run the dispatched command on their own stacks without racing shared processor state. Application-processor console output is captured into a per-core buffer and flushed by the bootstrap processor after join, so UART and ANSI console state stay single-writer. Each core keeps a bounded queue of pending command text, and nested dispatch runs without taking the shell lock again while a dispatched task is active. Higher-level subsystem locks are not held across the application-processor wait, and completion, timeout, and cancellation restore queue depth, executing processor, dispatch depth, and execution status.

### 11.3 Memory

| Component | Role |
| --- | --- |
| Physical memory manager | Tracks 4096-byte pages from the Limine memory map |
| Virtual memory manager | Maps physical pages through the higher-half direct map |
| Kernel heap | Starts from 64 freshly allocated pages and supports allocate, zeroed allocate, resize, and free |

AHCI and e1000 register spaces are mapped into high canonical addresses before MMIO access.

Memory pools, higher-half region mapping, and memory commands live in the modular memory layout under `core/memory/`, with `core/memory.c` keeping the public memory API. Memory pools classify Limine memory-map entries into DMA memory below 16 MiB, normal memory below 4 GiB, high memory at or above 4 GiB, and device memory for framebuffer and reserved-mapped ranges. Each pool records its lowest physical base and highest limit. Regions record usable, kernel and module, framebuffer, reclaimable, and reserved kinds, plus the higher-half virtual base of each physical range. Pool allocation aligns the request, takes page-backed extents, adds a guard page, and records the physical address, higher-half virtual address, DMA address, frame base, requested bytes, and page count. Each allocated frame is checked against the higher-half direct map before the extent is accepted. Allocated extents stay page-aligned and are rejected when the address is empty, unaligned, unmapped, or wraps past the end of memory. Freed extents stay cached for reuse and coalesce with adjacent free extents of the same pool. Release succeeds only when the named pool has an outstanding allocation of the requested size, the extent stays inside aligned page bounds, the recorded frame and DMA addresses still match the allocation, and the guard word is intact. Zero-length requests, allocations that exceed free capacity, out-of-range extents, and unmatched frees are rejected. A spinlock protects pool tables. `mem info`, `mem pools`, and `mem regions` report used, free, cached, and allocated bytes, allocation counts, active extents, cached fragments, pool bases, and free-byte telemetry.

### 11.4 PCI

PCI configuration space is accessed through ports `0xCF8` and `0xCFC`. The scan records up to 64 functions, including bus, slot, function, vendor, device, class, subclass, programming interface, header type, IRQ line, and six BARs.

AHCI is located by class `1` and subclass `6`. Ethernet adapters are located by class `2` and subclass `0`.

### 11.5 AHCI

The driver enables PCI memory space and bus mastering, maps ABAR from BAR5, turns on AHCI mode, and inspects implemented ports. A port is active when a device is present and the interface power state is active. ATA devices with signature `0x00000101` receive DMA command lists and are registered as block devices.

Transfers use READ DMA EXT (`0x25`) and WRITE DMA EXT (`0x35`) through a single command slot, with a PRDT that covers the requested byte count.

### 11.6 Block layer

The block layer stores name, sector count, sector size, read and write callbacks, and a driver context pointer. Callers address devices by registry index. Sector size defaults to 512 bytes.

### 11.7 RFS1 on disk

The packed superblock stores magic, version, entry count, and 32 directory records. Each record stores a name, start sector, size, type, parent index, and flags. The compressed flag is `0x01`.

Run-length encoding uses marker `0xE5` and runs of up to 255 bytes. Compression writes a new file rather than rewriting the source in place.

### 11.8 e1000 driver

The driver accepts Intel vendor `0x8086` Ethernet devices, maps BAR0, resets the controller, reads the MAC address, and programs legacy receive and transmit rings. e1000e device IDs also enable the receive and transmit queues before traffic starts.

### 11.9 Network protocols

Frames larger than the 1518-byte maximum are rejected by the sender. ARP requests resolve the next hop, using the gateway when the destination is off-link. ICMP echo uses identifier `0x4B52`. TCP receive buffering holds up to 8192 bytes and is used by HTTP GET for the store client.

### 11.10 Console rendering

The console uses a bitmap font on the Limine framebuffer, with default outer margins, character gap, word gap, and line leading that keep multi-line output from colliding, and glyph rasterization that fills each advance/leading cell. ANSI CSI sequences can set 256-color and truecolor foreground values. Serial output receives the same character stream.

Display adapters, surface validation, and display commands live in the modular GPU layout under `core/gpu/`, with `core/gpu.c` keeping the public GPU API. GPU discovery records each Limine framebuffer and each PCI display device of class `0x03`. Adapters keep an index, PCI bus, slot, and function or a virtual identifier, framebuffer address, width, height, pitch, bits per pixel, frame count, saved console cursor, and primary output state. A spinlock protects the adapter table. Secondary adapters without a Limine framebuffer receive a page-backed software surface so test patterns and console output can still be drawn. When discovery yields fewer than two adapters, the kernel adds a software surface so `gpu test` and `gpu select` can exercise a secondary index on single-framebuffer hosts. Surface binding rejects empty, undersized, oversized, or misaligned framebuffers, and software surfaces must match the adapter dimensions before they are bound. `gpu select <idx>` saves the current console cursor for the active adapter, validates the destination surface, changes the active adapter, routes framebuffer draws and console output to that adapter, refreshes console dimensions, and restores the saved cursor for that adapter. A first selection starts that adapter at the origin. `gpu test <idx>` draws a multi-band test pattern on the named adapter, increments its rendered frame count, then rebinds the active adapter and restores the active console cursor and dimensions afterward. Repeated selection and tests keep each adapter surface, saved cursor, and console dimensions intact.

### 11.11 Shell internals

| Mechanism | Behavior |
| --- | --- |
| Line buffer | Holds up to 127 characters |
| Capture buffer | Holds up to 4096 bytes for pipes and redirection |
| Stage buffer | Holds up to 127 characters per pipeline or chain stage |
| Alias expansion | Replaces the first token of a stage, except for `unalias` |
| Script reader | Loads a script into the 4096-byte file buffer and executes it line by line |
| Text tools | Split input into at most 64 lines of up to 159 characters |

---

## 12. Limits and constants

| Limit | Value |
| --- | --- |
| Shell line length | 127 characters |
| Shell history entries | 16 |
| Environment variables | 16 |
| Aliases | 16 |
| Pipeline stages | 4 |
| Repeat count | 1 to 32 |
| Script nesting | 4 levels |
| Capture and pipe buffers | 4096 bytes |
| PCI devices recorded | 64 |
| AHCI ports scanned | 32 |
| Block devices | 16 |
| Block sector size | 512 bytes |
| RFS1 entries | 32 |
| RFS1 name length | 31 characters |
| RFS1 path length | 127 characters |
| RFS1 file size | 4096 bytes |
| Store catalog size | 8 packages |
| System version | 1 |
| Store app version | 1 |
| App directories | `/apps/<name>/` |
| App registry | `/apps/registry.db` |
| User accounts | `/etc/users.db` |
| File permissions | `/etc/perms.db` |
| User records | 16 |
| Permission records | 64 |
| System staging payload | `/store/staging/kernel.elf` |
| System pending state | `/store/system.next` |
| System boot image | `/boot/kernel.elf` |
| Limine boot path | `boot():/boot/kernel.elf` |
| Processor records | 128 |
| Processor dispatch queue | 8 |
| Memory pools | 4 |
| Memory regions | 96 |
| Memory allocation records | 256 |
| GPU adapters | 8 |
| Store package name | 19 characters |
| Store payload | 2048 bytes |
| Kernel heap | 64 pages |
| Page size | 4096 bytes |
| PIT frequency | 100 Hz |
