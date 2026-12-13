# Kernel

A freestanding x86_64 kernel booted by Limine. After startup it brings up serial output and a pixel-aware desktop on the Limine framebuffer through five `libgui` parts plus a frame pacer: an independent desktop surface, taskbar, base window form, pointer, syscall event/surface bridge, and a PIT-driven budget that presents dirty spans within a bounded frame interval scaled by active windows. The idle loop pumps pointer and mouse input, marks clock and sysmon regions dirty on overlap-safe ticks that also refresh intersecting higher-z footprints with a border pad, then commits a frame when the drift-compensated period is due before `cpu_halt`. Frame flush restores cursor save-under first, paints budgeted damage with desktop behind chrome, retains unconsumed dirty rects for later frames, then redraws the pointer so save-under stays atomic around the full flush. Dirty rects deduplicate by containment so nested footprints do not force redundant full-window repaints, coalesce only when adjacent unions stay tight, and keep cursor-sized 12-by-12 marks from merging into distant dock or window spans. Drag and resize steps dirty padded old and new bounds plus overlapping neighbors, and slot changes abort stale manip state so focus and z-order churn cannot leave border seams or cursor trails. A modal drag or resize session cancels cleanly on Escape with geometry revert, on button release, or on focus loss. Closing or minimizing the focused window raises the next highest visible slot. Damage paints windows front-to-back then desktop, top bar, and dock, with dock pills filled and labeled as whole boxes so partial dirty strips cannot slice glyphs. Terminal and console grids clamp to a shared 48-by-80 cell viewport. Desktop and taskbar fills route through a span sink, and 32-bit `fb32` fills match through a `uint32_t` buffer helper without `uint64_t` pointers. Memory managers, PCI, AHCI, optional e1000, and RFS1 follow.

This document is the index. Numbered sections live under `docs/` so each file stays under 500 lines.

## Contents

1. [Overview](docs/overview.md#1-overview)
2. [Getting started](docs/overview.md#2-getting-started)
3. [Boot and runtime](docs/runtime.md#3-boot-and-runtime)
4. [Console and keyboard](docs/runtime.md#4-console-and-keyboard)
5. [Interactive shell](docs/runtime.md#5-interactive-shell)
6. [Filesystem and storage](docs/subsystems.md#6-filesystem-and-storage)
7. [Networking](docs/subsystems.md#7-networking)
8. [Application store](docs/subsystems.md#8-application-store)
9. [Command reference](docs/reference.md#9-command-reference)
10. [Example session](docs/reference.md#10-example-session)
11. [Architecture and internals](docs/reference.md#11-architecture-and-internals)
12. [Limits and constants](docs/reference.md#12-limits-and-constants)

## Docs

| File | Sections |
| --- | --- |
| [docs/overview.md](docs/overview.md) | What the kernel provides, source layout, toolchain, build targets |
| [docs/runtime.md](docs/runtime.md) | Boot, QEMU, consoles, keyboard, shell |
| [docs/subsystems.md](docs/subsystems.md) | Filesystem, networking, store, accounts |
| [docs/reference.md](docs/reference.md) | Commands, example session, internals, limits |

Typical build:

- `make clean && make`
- `make iso`
- `make run`
