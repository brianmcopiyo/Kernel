# Kernel

A freestanding x86_64 kernel booted by Limine. After startup it brings up serial output and a pixel-aware desktop on the Limine framebuffer through five `libgui` parts plus a frame pacer: an independent desktop surface, taskbar, base window form, pointer, syscall event/surface bridge, and a PIT-driven budget that presents dirty spans within a bounded frame interval scaled by active windows. Damage presentation restores the pointer save-under first, paints dirty rects front-to-back by window z-order so the active surface fills first and lower windows, the top bar, dock, and desktop only redraw where higher-z windows do not cover, can defer remaining dirty rects to the next frame when the budget is spent, then re-captures and redraws the 8-by-8 pointer. Window forms share one hit-test geometry, and 32-bit `fb32` keeps matching chrome and cursor restore on its own path. Memory managers, PCI, AHCI, optional e1000, and RFS1 follow.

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
