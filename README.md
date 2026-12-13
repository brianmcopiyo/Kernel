# Kernel

A freestanding x86_64 kernel booted by Limine. After startup it brings up serial output and a pixel-aware desktop on the Limine framebuffer through five `libgui` parts plus a frame pacer: an independent desktop surface, taskbar, base window form, pointer, syscall event/surface bridge, and a PIT-driven budget that presents dirty spans within a bounded frame interval scaled by active windows. The idle loop pumps pointer and mouse input, marks periodic sysmon damage, then commits a frame only when the drift-compensated period is due, using an accumulator so fractional PIT ticks do not stack skew before `cpu_halt`. Frame flush restores cursor save-under first, paints what fits the budget, retains unconsumed dirty rects for later frames, then redraws the pointer. A single pointer owner syncs mouse and event state, dirties old and new pointer footprints, and releases drag or resize on button-up or Escape. Dirty rects coalesce only when the union area stays within a quarter of the sum plus a small slack so oversized bounding boxes are rejected, window z-order renormalizes before overflow with screen-clamped restore geometry and zeroed slot cleanup, Terminal and console grids clamp to a shared 48-by-80 cell viewport with aligned cell writes under pointer save-under, and event or surface syscalls reject out-of-bounds payloads and oversized motion deltas before touching the framebuffer. Theme changes atomically refresh desktop, taskbar, chrome, console, and cursor accents. Damage presentation paints with fast higher-z span occlusion and front-to-back z-order, keeps dock pills clamped inside the bar with centered labels synced to focused windows, restores minimized windows through focus cycling, and redraws the 8-by-8 pointer after each frame. Window chrome hit-tests drive minimize, maximize, close, and resize with uncover dirty bounds and a centered About toggle, while Terminal glyphs, scroll copies, replay, and the text cursor stay clipped inside the client viewport. Desktop and taskbar fills route through a span sink primitive, and 32-bit `fb32` fills match through a `uint32_t` buffer helper without `uint64_t` pointers. Memory managers, PCI, AHCI, optional e1000, and RFS1 follow.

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
