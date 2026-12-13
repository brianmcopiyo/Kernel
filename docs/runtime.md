## 3. Boot and runtime

### 3.1 Local boot

- `make run`


This starts QEMU with `-M q35`, boots the ISO, and connects COM1 to the terminal. Serial output is also mirrored on the framebuffer console. `make iso` places the newly built kernel at `boot():/boot/kernel.elf` on the Limine boot medium. A staged system update is kept on the RFS1 volume at `/store/staging/kernel.elf`, copied to `/boot/kernel.elf`, and recorded in `/store/system.next`. Those RFS1 images match the staged payload, and the staged image is placed at `boot():/boot/kernel.elf` before the next boot.

QEMU verification boots that Limine image with `-smp 4`, an AHCI `disk.img` RFS1 volume, a second display adapter, and `tools/app_server.py` on port 8080. The automated harness in `tools/verify/verify_regression.py` builds the ISO, places the kernel at `boot():/boot/kernel.elf`, starts the catalog server, and asserts SMP, memory, GPU, authentication, permission, store, application registry, RFS1, color versus plain pipe and redirect output, and staged reboot preparation. After the first session writes accounts, packages, registry records, and staged images, the harness boots the same RFS1 volume again and confirms those records, `/store/staging/kernel.elf`, `/boot/kernel.elf`, and `/store/system.next` are still present. The same run also repeats application-processor dispatch, memory allocation and release, and secondary display switching and rendering before checking checksum trailers and session privilege state. The session checks `cpu info`, `cpu list`, `cpu select <id>`, `cpu dispatch <cpu_id|auto> <cmd>`, `smp stats`, `mem info`, `mem pools`, `mem regions`, `mem alloc <pool> <bytes>`, `mem free <pool> <bytes>`, `gpu list`, `gpu info`, `gpu select <idx>`, and `gpu test <idx>`, then confirms existing authentication and store commands still run. Dispatch reports the target processor, the executed command, and completion status. Application processors run queued commands from per-processor queues, and completion, timeout, and cancellation restore queue depth, execution state, and the executing processor without leaving a later dispatch on stale state. Lock acquisition takes the processor table lock before the matching per-processor lock. Pool allocations keep aligned extents, guard tags, coalesced free ranges, and mapped frame, virtual, and DMA addresses, and they reject zero-length, out-of-range, unmatched, and guard-damaged releases. DMA extents stay below 16 MiB, normal extents stay between 16 MiB and 4 GiB, and high extents start at or above 4 GiB. Usable memory is counted in the pool that owns each address range. Allocation searches past frames that belong to a different range and releases those frames after a matching extent is found. Pool commands report allocation counts, active extents, fragments, and free bytes, and they reject zero-length requests, oversized requests, and unbalanced frees. GPU tests draw on the primary adapter and on a secondary software surface, and adapter selection refreshes console dimensions while preserving console state. Piped and redirected output is captured without ANSI escape sequences. Status and subsystem labels are amber, while IDs, names, addresses, sizes, counts, resolutions, and values are green. Staged updates keep `/store/staging/kernel.elf`, `/boot/kernel.elf`, and `/store/system.next` synchronized with `boot():/boot/kernel.elf` before the reboot notice. A later boot of the same volume reloads the persisted databases and staged images.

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
11. PIC, PIT at 100 Hz, PS/2 keyboard, PS/2 mouse, and interrupts
12. Pixel desktop on the Limine framebuffer when it is ready, then the interactive shell, including variant identity output and restore of `/aliases.cfg` when the volume is mounted

The default bootable image links the 64-bit variant. Each dedicated image links the boot module from its own width folder, so serial, console, and shell output report that variant name, label, profile, data width, word width, address width, linked width, and kernel base. Variant boot initialization records local profile state and does not change device, console, processor, memory, or display state. Shared sources compile without a variant include path, so width headers stay inside the variant folders and do not change 64-bit pointer or address handling in the portable kernel. The `arch` command prints the same identity and checks an extent length that belongs to the linked variant, and the `width` command prints the width, word, and address sizes. Identity labels are amber and identity values are green on the console. Piped and redirected identity output stays plain text without ANSI escape sequences.

Area 1 keeps each width profile on its own architectural capability group and independent kernel entry. The 8-bit image links only byte, register, zero-page, bank-window, lightweight IRQ pending/mask/bank status flags, cooperative byte-indexed task slots with READY/RUNNING/BLOCKED/EXITED states, a background execution bit, round-robin slice preemption, bounded wait/signal, an 8-bit tick counter and epoch wrap, 8-bit sleep countdowns, supervisor vs restricted user-bank privilege with low-port and zero-page guards, a byte/bank scratch store with sector-id and erase status, a serial/line-frame byte buffer with uptime and command counters, a low-power/idle flag with XOR checksum audit counters, a single-byte mailbox/signal register with test-and-set lock and console echo/verbosity line state, compact core capacity/state invariant checks, and 8-bit port I/O helpers in `arch/8bit/` with shell commands `regs8`, `load8`, `add8`, `sat8`, `bank8`, `bound8`, `irq8`, `sched8`, `tick8`, `sleep8`, `bg8`, `jobs8`, `wait8`, `priv8`, `syscall8`, `blk8`, `store8`, `net8`, `io8`, `pwr8`, `audit8`, `ipc8`, `sync8`, `con8`, `core8`, `inv8`, `vid8`, `glyph8`, and `type8`, and never pulls in 16-bit IVT or segmented fault tables, 32-bit protected-mode gates, 64-bit block queues or RFS1 journal structures, PCI/ACPI power states or IPv4/TCP socket tables, 32/64-bit DMA descriptors, multi-message queues or futex wait lists, VGA/VESA/GOP framebuffers or 3D/GPU pipelines, higher-half HHDM, SMP AP dispatch, or multi-pool allocators. The 16-bit image links only segmented `segment:offset`, `cs:ip`, `ds:si`, paragraph alignment, a 256-entry real-mode IVT, CS:IP/SP and segment-limit fault status, 20-bit real-address range checks, segmented task control blocks with 16-bit tick and sleep accounting, per-thread 20-bit stack-limit checks, foreground vs background jobs, and deadlock-safe mutex-before-semaphore lock order, supervisor vs unprivileged service-vector privilege with far-call boundary checks, a segmented 512-byte CHS/LBA16 sector window, a segmented link-frame descriptor with RTC/tick elapsed counters, segmented DMA channel/transfer bounds with checksum audit, a bounded 16-bit message-slot ring with mutex/semaphore and real-mode TTY window state, segmented core address/state invariant checks, a segmented CGA/VGA text/video buffer with page/cursor/mode state, and 16-bit port I/O helpers in `arch/16bit/` with shell commands `segs16`, `step16`, `bound16`, `vec16`, `trap16`, `sched16`, `tick16`, `sleep16`, `bg16`, `jobs16`, `wait16`, `priv16`, `syscall16`, `blk16`, `sect16`, `net16`, `time16`, `dma16`, `audit16`, `ipc16`, `sync16`, `tty16`, `core16`, `inv16`, `vid16`, `mode16`, and `type16`, and never pulls in 8-bit banking or IRQ flag tables, 32-bit gate descriptors, 64-bit block-device rings or full RFS1 journal state, 64-bit shared-memory regions or futexes, 64-bit linear framebuffers or GPU command rings, 64-bit packet rings, scatter-gather DMA, or PCIe/ACPI tables, long-mode IDT/IST/`#PF` pools, or SMP AP dispatch. The 32-bit image links only protected flat and 4 KiB page directory and table indexing, 8-byte interrupt/trap/task gate packing, ESP0 fault-stack tracking, 32-bit exception and page-fault diagnostics, priority/round-robin preemptive scheduling with CREATED/READY/RUNNING/SLEEPING/BLOCKED/ZOMBIE thread states, process address-space tracking, zombie reaping, background jobs, and a bounded `uint32_t` sleep/timeout queue, Ring 0/Ring 3 DPL descriptors with page `U/S` checks and `int 0x80`/sysenter-style syscall dispatch, a 32-bit block I/O request queue with named entry lookup, a NIC descriptor ring with ARP/IPv4 socket slots and PCI/timer diagnostics, a 32-bit DMA ring with watchdog/power state and policy audit buffer, a bounded 32-bit message/event ring with mutex/semaphore primitives and character/device driver slots, protected-mode core capacity/privilege invariant checks, a 32-bit linear framebuffer surface with clip/blit bounds and console/display state, and 32-bit port I/O helpers in `arch/32bit/` with shell commands `page32`, `map32`, `bound32`, `exc32`, `pf32`, `sched32`, `tick32`, `sleep32`, `bg32`, `jobs32`, `wait32`, `ring32`, `syscall32`, `blk32`, `fs32`, `net32`, `bus32`, `dma32`, `audit32`, `ipc32`, `sync32`, `drv32`, `core32`, `inv32`, `fb32`, `gpu32`, and `type32`, and never pulls in 8-bit banking, 16-bit IVT or paragraph fault tables, 64-bit IST slots, 64-bit SMP storage, network, or audit locks, `uint64_t` shared-memory or framebuffer/MMIO pointers, `uint64_t` DMA/MMIO addresses, canonical HHDM pools, or SMP AP dispatch. The canonical 64-bit image links `arch/64bit/` long-mode checks, `arch/x86_64/` machine support with Ring 3 user descriptors and TSS64 `RSP0`, `core/sched.c` preemptive SMP-aware scheduling on the PIT tick path, `core/process.c` process/app PID lifecycle with wait/reap and lock/IPC teardown, `core/job.c` background `&`/`jobs`/`fg`/`bg` control, `core/syscall.c` `IA32_STAR`/`IA32_LSTAR`/`IA32_FMASK` syscall ABI with `ring`/`usermode`/`syscall`, `block/queue.c` dirty-block flush with `blk`/`rfs`, NIC ring/socket diagnostics with `net`, PCI/ACPI/RTC diagnostics with `bus`/`time`, shell `status` expansion, DMA/power telemetry with `dma`, security/policy audit with `audit`, IPC channels with `ipc`, mutex/semaphore/event/barrier sync with `sync`, device/console registry diagnostics with `drv`, cross-subsystem core invariant health with `coreinv`/`inv`, console ergonomics and GPU/display surface diagnostics with `con` alongside existing `gpu` switching/rendering, pixel-exact glyph spacing and scanline/pitch metrics with `type`, and the full `core/kmain.c`, `core/shell.c`, `core/smp/`, `core/memory/`, and `core/gpu/` path with auth, store, RFS1, and amber and green console color against plain piped or redirected output. Narrow width images compile only width-neutral console, framebuffer, UART, and runtime modules plus their own capability sources, so each width produces a distinct symbol set and binary size. Shared compilations never pass a variant include directory, so width headers cannot shadow or leak into portable modules. `make smoke` runs `tools/verify_capability_smoke.py` across all four bit widths. It checks required and forbidden ELF symbols, boots each image under Limine in QEMU over a TCP serial console, confirms the width self-check, and exercises that width's capability commands. The 8-bit, 16-bit, and 32-bit paths stay free of 64-bit subsystems while covering wrap, saturation, alignment, extent reject bounds, and invalid argument no-ops. The `64bit` and default images exercise `arch`, `width`, and `bound64` canonical, higher-half, HHDM, DMA, page, and extent pass and reject checks, plus `exc` and `pf` exception and page-fault diagnostics with safe probe recovery, empty and unknown command handling, and they keep `arch_x86_64_simd_enable`, the 256-vector IDT, TSS IST stacks, and the SMP, memory, and GPU symbols that belong only to the long-mode path. Narrow and long-mode idle loops poll UART receive so capability commands can be driven over serial, and width-neutral `runtime_enable_fpu` keeps narrow console startup free of SIMD faults without linking `arch_x86_64_simd_enable` into those images. The default and `64bit` path continues to pass the full `python3 tools/verify_regression.py` suite.

Area 2 keeps processor dispatch on the shared SMP path, with the processor table lock acquired before a per-CPU lock, and keeps user, role, session, and path isolation across root, the standard user, added accounts, `su`, `chown`, `chmod`, application directories, and protected paths. The active user remains in place across store `exit` and `quit`. Application-processor dispatch records a generation for each queued command, drains the per-CPU queue only when that generation still owns the slot, and restores the executing processor and dispatch depth from a bounded stack after nested work finishes. Shell dispatch of `cpu dispatch` releases the shell lock before waiting on another processor, then reacquires it after completion. Kernel page-table mappings stay supervisor-only, so ring-3 access cannot reach the kernel address space. Unknown or inactive accounts are denied file access. Database paths, including `/store/registry.db`, stay closed to non-admin sessions. Store session changes record the active account and leave that account unchanged when the session starts or ends.

Area 3 keeps DMA, normal, high, and device pool allocation bound to valid frames, higher-half direct-map and DMA ranges, pool base and limit bounds, 16-byte alignment, 4096-byte page charging, guard tags, best-fit reuse, and free-range coalescing. Invalid, zero-byte, out-of-range, and guard-corrupted frees are rejected. DMA extents stay below 16 MiB, normal extents stay between 16 MiB and 4 GiB, high extents start at or above 4 GiB, and each recorded frame must remain inside the owning pool base and limit when those bounds apply. Account, permission, registry, package, staging, pending-state, and boot-image records keep FNV-1a checksum trailers, read-back verification with a retry, and atomic staged updates that restore the previous account or permission image when verification fails. `store update system` and `store apply` remain available, while `install system` and `uninstall system` stay rejected. Staging writes `/store/staging/kernel.elf`, places `/boot/kernel.elf`, and records `/store/system.next` with the staged checksum and `boot():/boot/kernel.elf`.

Area 4 keeps `arch/64bit/` as the canonical 64-bit variant beside `arch/x86_64/`, keeps the hybrid 32-bit and 64-bit bridge absent, places the boot image at `boot():/boot/kernel.elf`, and verifies SMP, memory, GPU cursor and surface preservation, authentication, permissions, store, registry, RFS1, amber and green console color against plain piped or redirected output, staging, stress, and post-reboot behavior. Each width stays scoped to its capability group through independent entry files `arch/8bit/kernel/kernel8.c`, `arch/16bit/kernel/kernel16.c`, `arch/32bit/kernel/kernel32.c`, and `arch/64bit/kernel64.c`, while width-neutral console, framebuffer, UART, and runtime modules remain safe to share without variant include paths. Multi-variant builds produce distinct binary sizes for the 8-bit, 16-bit, 32-bit, and canonical 64-bit images. Interrupt handlers keep caller-saved register state intact, and the PS/2 keyboard queues translated characters so the idle loop delivers them to the shell outside interrupt context. Port reads used by the keyboard and serial transmitter stay inlined so the returned byte survives register preservation, and packed framebuffer colors are written through an output word so interrupt-safe drawing keeps the computed pixel value. Startup enables floating-point and SSE state before console setup, and the kernel supplies byte-wise memory copy, fill, move, and compare helpers. The verification harness connects to the QEMU monitor through a Unix socket when that interface exists and through a local TCP monitor otherwise. The default image and the `64bit` image keep the full long-mode Limine path and pass the QEMU regression covering SMP dispatch, memory allocation and release, GPU cursor and surface preservation, authentication, permissions, store, registry, RFS1, amber and green console color against plain piped or redirected output, staging, stress, and post-reboot checks. The 8-bit, 16-bit, and 32-bit images stay much smaller than the canonical 64-bit image because they link only their own capability-group helpers plus width-neutral console support, and they omit SMP, memory-pool, GPU, and `arch/x86_64/` machine symbols from the linked image. Capability smoke confirms wrap, saturation, alignment, extent reject paths, and invalid argument handling over serial for every width, including `irq8`, `sched8`, `tick8`, `sleep8`, `bg8`, `jobs8`, `wait8`, `priv8`, `syscall8`, `blk8`, `store8`, `net8`, `io8`, `pwr8`, `audit8`, `ipc8`, `sync8`, `con8`, `core8`, `inv8`, `vid8`, `glyph8`, and `type8` on the 8-bit IRQ, cooperative scheduler, user-bank privilege, scratch-store, serial/line-frame, power/audit, mailbox/lock/console, core-invariant, glyph-cell, and typography path, `vec16`, `trap16`, `sched16`, `tick16`, `sleep16`, `bg16`, `jobs16`, `wait16`, `priv16`, `syscall16`, `blk16`, `sect16`, `net16`, `time16`, `dma16`, `audit16`, `ipc16`, `sync16`, `tty16`, `core16`, `inv16`, `vid16`, `mode16`, and `type16` on the 16-bit real-mode IVT, segmented scheduler, service-vector privilege, sector-window, link-frame/RTC, DMA/audit, message-slot/TTY, core-invariant, CGA/VGA text, and typography path, `exc32`, `pf32`, `sched32`, `tick32`, `sleep32`, `bg32`, `jobs32`, `wait32`, `ring32`, `syscall32`, `blk32`, `fs32`, `net32`, `bus32`, `dma32`, `audit32`, `ipc32`, `sync32`, `drv32`, `core32`, `inv32`, `fb32`, `gpu32`, and `type32` on the 32-bit protected-mode gate, preemptive scheduler, Ring 3 syscall, block/entry-table, NIC/PCI, DMA/audit, message-ring/driver, core-invariant, framebuffer, and typography path, and `bound64`, `exc`, `pf`, `sched`, `tasks`, `sleep`, `jobs`, `fg`, `bg`, `ring`, `usermode`, `syscall`, `blk`, `rfs`, `bus`, `time`, `status`, `dma`, `audit`, `ipc`, `sync`, `drv`, `coreinv`, `inv`, `con`, `type`, and `gpu` on the canonical and default Limine images at `0xffffffff80000000` with entry `kmain`. The 8-bit, 16-bit, and 32-bit images stay free of each other's privilege, scheduler, interrupt, storage, networking, audit, IPC/sync/driver, core-invariant, video/display, and typography models and of 64-bit IDT, TSS, exception, SMP, memory-pool, GPU, block-queue, NIC-diag, DMA/audit, IPC channel, syncprim, device-registry, `coreinv`, `condiag`, and `textmetric` symbols.

---

## 4. Console and keyboard

When the Limine framebuffer is ready, boot paints a dark slate desktop with a 28-pixel top status bar, a framed Terminal window, a System Monitor side panel, a 36-pixel dock, and a visible arrow cursor. Damage presentation restores cursor save-under, paints intersecting dirty spans with higher-z span occlusion, tight coalescing, and front-to-back z-order within the frame budget, keeps unfinished dirty rects queued when the budget ends, keeps dock pills spaced with centered labels aligned to focus, clips Terminal glyphs, scroll copies, replay, and the text cursor to the client viewport under pointer save-under, and redraws the pointer from 8-by-8 save-under. A single pointer owner syncs motion and buttons and releases drag or resize on left button-up or Escape. Dirty rects merge only when the union stays tight, z-order renormalizes before overflow with clamped restore on maximize toggle, and Terminal scroll copies stay inside the padded client viewport while the pointer save-under is restored around glyph and scroll writes. Theme and palette changes propagate together across desktop, dock, window chrome, console, and cursor, dock pills stay clamped inside the bar, and Alt+Tab restores minimized windows while cycling focus. Wallpaper fills only uncovered dirty rectangles. The taskbar owns its pill geometry and hit regions so dock clicks do not fall through to windows. Title-bar close, minimize, maximize, and corner resize share one form hit-test path with uncover dirty bounds, and About opens as a centered toggle. Interactive console text, including the `root@kernel` prompt, is bound to the Terminal client rectangle with 12-pixel padding; a bounded line buffer is replayed when that window moves or resizes. Serial output is unchanged. Glyph cells fill the full character advance and line leading so consecutive words and lines keep clear breathing room. Character gap, wider word gap, line leading above glyph height, and left/top/right/bottom margins drive pixel placement and wrap bounds through shared font layout helpers, with scanline addressing as `y * pitch + x * bpp`. The shell prompt uses spaced `user@kernel:cwd  #  ` hierarchy coloring. The console wraps and scrolls inside the Terminal viewport, and can be reset with `clear`. Alt+Tab cycles window focus, F1 through F3 switch Dark, Light, and Contrast themes, and the mouse can click, drag title bars, and operate close, minimize, maximize, and resize chrome.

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
| Alt+Tab | Cycle desktop window focus when the pixel desktop is active |
| F1 / F2 / F3 | Apply Dark, Light, or Contrast desktop themes |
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

