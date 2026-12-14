# Kernel

A freestanding x86_64 kernel booted by Limine. Phase 1 separates a foundational kernel layer from the application desktop layer on the 64-bit GUI path. The kernel owns hardware drivers, interrupts, the PIT timer, PS/2 input, memory and address spaces, scheduling, and syscall/IPC dispatch, including a bounds-checked event queue plus surface put/fill/get/damage entry points. Phase 2 extracts a shell-agnostic `libgui` toolkit: shared rectangle and clip helpers, span emission and clipped fills, generic dock buttons, palette structs, form chrome, desktop wallpaper, pointer state with injectable hooks, and drift-compensated frame pacing. Phase 3 hardens compositor damage and occlusion in `core/gui`: equal-z occluder tie-breaks, damage-clipped dock pills and title chrome, dock dirtying on focus and slot changes, intersection-scoped System Monitor ticks, deferred dirty carryover through the frame pacer, pointer overlay redraw after paced presents, modal drag/resize revert on foreign focus or Escape with immediate present, and Terminal viewport metric sync on resize and theme changes. Phase 4 isolates Terminal, System Monitor, and About as explicit application clients under `core/gui/apps`, each owning viewport metrics, clipped client paint, scoped damage reporting, and open or toggle behavior through shared viewport and damage contracts while the compositor keeps z-order, chrome hit-testing, dock layout, and present pacing. Dock item geometry stays generic in `libgui`; Terminal, System Monitor, About, and Theme labels plus window slot mapping remain in the shell layer. The application layer owns desktop rendering, dock and window chrome policy, theme selection, Terminal viewport layout, and widget behavior, talking to the kernel through those explicit surface, event, and lifecycle contracts rather than mutating the framebuffer ad hoc across subsystems. `libgui` remains a thin bridge over the kernel event and surface API while exposing reusable toolkit primitives consumed by the compositor. The kernel idle step coordinates pointer pumping, mouse and keyboard draining, scoped periodic ticks, and drift-compensated frame pacing before `cpu_halt` without folding application policy into hardware dispatch. Frame flush restores cursor save-under first, paints budgeted damage with desktop behind chrome, retains unconsumed dirty rects for later frames, then redraws the pointer so save-under stays atomic around the full flush. Dirty rects deduplicate by containment so nested footprints do not force redundant full-window repaints, coalesce only when adjacent unions stay tight, and keep cursor-sized 12-by-12 marks from merging into distant dock or window spans. Drag and resize steps dirty padded old and new bounds plus overlapping neighbors, and slot changes abort stale manip state so focus and z-order churn cannot leave border seams or cursor trails. A modal drag or resize session cancels cleanly on Escape with geometry revert, on button release, or on focus loss. Closing or minimizing the focused window raises the next highest visible slot. Damage paints windows front-to-back then desktop, top bar, and dock, with dock pills filled and labeled as whole boxes so partial dirty strips cannot slice glyphs. Terminal and console grids clamp to a shared 48-by-80 cell viewport. Desktop and taskbar fills route through a span sink, and 32-bit `fb32` fills match through a `uint32_t` buffer helper without `uint64_t` pointers. Eight-bit stays character-cell-only, sixteen-bit stays segmented-only, and the hybrid 32/64 bridge remains absent. Memory managers, PCI, AHCI, optional e1000, and RFS1 follow.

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
