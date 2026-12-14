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
| `gui` | Run compositor self-checks and print dirty, frames, paints, windows, focus, clip, pitch, offset, theme, cursor, hit, and status |
| `gui desktop` | Present the pixel desktop, Terminal window, System Monitor, dock, and cursor on the Limine framebuffer |
| `gui theme dark\|light\|contrast` | Apply a desktop theme and repaint chrome |
| `gui open term\|sysmon\|about` | Raise or open a desktop window |
| `gui focus <id>` | Focus and raise a window by identifier |
| `gui demo` | Same presentation path as `gui desktop` |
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
| 8-bit display isolation | Character-cell `vid8` / `glyph8` / `type8` / `term8` / `con8` only; no pixel compositor, `libgui`, window z-order, cursor save-under, theme tokens, or multi-KB framebuffer GUI, and no 32/64-bit GUI symbols |
| 16-bit video/mode | Segmented CGA/VGA text window, page/cursor, and mode state with `vid16` / `mode16` only on `16bit` |
| 16-bit typography | Segmented glyph width/height with default `char_gap16 >= 2`, wider word advance, line leading above glyph height, left/top margins inset from the origin, and 20-bit range-safe setters with `type16` only on `16bit` |
| 16-bit terminal | Segmented text/cell buffer with pad insets, TRACE/DEBUG/INFO/WARN/ERROR filter, prefix completion, 8-slot history, and fixed-column table padding with `term16` / `hint16` / `filter16` / `hist16` / `table16` only on `16bit` |
| 16-bit display isolation | Segmented `vid16` / `mode16` / `tty16` / `type16` / `term16` with 20-bit fit checks only; no linear framebuffer compositor, `libgui`, window stacking, cursor save-under, or 32/64-bit GUI symbols |
| 32-bit framebuffer | Linear surface descriptor, clip/blit bounds, and display cursor/color with `fb32` / `gpu32` only on `32bit` |
| 32-bit typography | Per-pixel address (`y * pitch + x * bpp`), glyph bitmask blit into full character-advance/line-leading cells, default `char_gap >= 2` with wider word gap and line leading, margin insets, and wrap with `type32` only on `32bit` |
| 32-bit terminal | Dirty-span buffer with ANSI/SGR themes, TRACE/DEBUG/INFO/SUCCESS/WARN/ERROR/FATAL filter, bounded log search, and aligned table/progress helpers with `term32` / `search32` / `theme32` / `filter32` / `table32` only on `32bit` |
| 32-bit pixel GUI | Pixel desktop with top bar, framed Terminal and System Monitor panels, dock, dirty-rect clip/flush, and cursor save-under sampled from `fb32` with `gui32` / `ui32` only on `32bit` |
| 64-bit console/GPU diag | Console ergonomics plus GPU pitch/stride/surface telemetry with `con` and existing `gpu` on the canonical and default images |
| 64-bit pixel GUI | Phase 1–4 stack: kernel event/surface entry; shell-agnostic `libgui` toolkit; Phase 3 compositor hardening with equal-z occlusion, damage-clipped dock pills, deferred dirty carryover, scoped ticks, modal Escape/focus-loss revert, and Terminal viewport sync; Phase 4 application clients under `core/gui/apps` for Terminal, System Monitor, and About viewport/damage/paint contracts; shell layer keeps dock labels and window slot mapping with damage-span presentation, unified chrome hit-testing, window resize, pointer motion through the kernel event ring, and `gui` desktop/theme/open/focus commands on the canonical and default images |
| 64-bit typography | Pixel-exact glyph advance filled into full character/line cells, default `char_gap >= 2`, wider word gap, line leading above glyph height, LTRB margins/wrap, and scanline pitch accounting with `type` on the canonical and default images |
| 64-bit terminal/log | Layered terminal output, TRACE through FATAL structured logs with category search, virtual sessions/panes, and diagnostic views with `term` / `klog` / `dmesg` / `tty` / `split` / `top` / `perf` on the canonical and default images |
| 64-bit shell ergonomics | Tab completion including `mem` prefixes, `man` topics, history search, multiline continuation, aliases, syntax token colors, and `theme` / `hsearch` / `cpuinfo` / `memview` / `fsview` / `netstat` on the canonical and default images |
| PIC | Remaps and masks legacy IRQs |
| PIT | Runs at 100 Hz, supplies `ticks` and `uptime`, and advances the 64-bit scheduler tick and sleep wakeup path |
| PS/2 keyboard | IRQ-driven scancode set 1 input delivered to the shell |
| PS/2 mouse | IRQ12 packets with signed deltas, PIC slave cascade unmask, kernel event-queue posting, and `libgui` pointer clamp/save-under |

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
