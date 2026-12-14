CC ?= x86_64-elf-gcc
LD ?= x86_64-elf-ld
QEMU ?= qemu-system-x86_64
XORRISO ?= xorriso
LIMINE ?= limine
LIMINE_DIR ?= /usr/local/share/limine

CFLAGS := -std=gnu11 -ffreestanding -fno-stack-protector -fno-pic -mno-red-zone -mcmodel=kernel -mgeneral-regs-only -Wall -Wextra -Werror -Wno-excessive-regsave -I.
LDFLAGS := -nostdlib -z max-page-size=0x1000 -T arch/64bit/linker.ld

WIDTH_NEUTRAL_SRCS := \
	boot/requests.c \
	drivers/serial/uart16550.c \
	drivers/gpu/framebuffer.c \
	drivers/gpu/font.c \
	drivers/console/console.c \
	drivers/console/state.c \
	drivers/console/view.c \
	drivers/console/draw.c \
	mm/runtime.c

ARCH_X86_64_SRCS := \
	arch/x86_64/gdt.c \
	arch/x86_64/tss.c \
	arch/x86_64/exception.c \
	arch/x86_64/idt.c \
	arch/x86_64/pic.c \
	arch/x86_64/pit.c

BIT64_SUBSYSTEM_SRCS := \
	block/block.c \
	block/queue.c \
	core/store.c \
	core/store/text.c \
	core/store/sig.c \
	core/store/fetch.c \
	core/store/archive.c \
	core/store/pkg.c \
	core/store/policy.c \
	core/store/launch.c \
	core/store/cmd.c \
	core/store/db.c \
	core/store/stage.c \
	core/auth.c \
	core/auth/text.c \
	core/auth/session.c \
	core/auth/access.c \
	core/auth/db.c \
	core/auth/cmd.c \
	drivers/net/e1000.c \
	net/net.c \
	net/checksum.c \
	net/arp.c \
	net/proto.c \
	net/tcp.c \
	net/http.c \
	net/diag.c \
	drivers/bus/bus.c \
	drivers/bus/rtc.c \
	drivers/input/ps2_keyboard.c \
	drivers/input/ps2_mouse.c \
	drivers/pci/pci.c \
	drivers/storage/ahci.c \
	fs/vfs.c \
	fs/path.c \
	fs/guard.c \
	fs/entry.c \
	fs/io.c \
	fs/tree.c \
	fs/compress.c \
	fs/file.c \
	fs/dir.c \
	fs/mount.c \
	mm/pmm.c \
	mm/vmm.c \
	mm/heap.c \
	core/kmain.c \
	core/shell.c \
	core/shell/emit.c \
	core/shell/str.c \
	core/shell/expand.c \
	core/shell/alias.c \
	core/shell/input.c \
	core/shell/cmd_sys.c \
	core/shell/cmd_pci.c \
	core/shell/cmd_fs_list.c \
	core/shell/cmd_env.c \
	core/shell/cmd_fs.c \
	core/shell/cmd_text.c \
	core/shell/cmd_hw.c \
	core/shell/dispatch.c \
	core/shell/dispatch_more.c \
	core/shell/pipe.c \
	core/smp.c \
	core/smp/lock.c \
	core/smp/dispatch.c \
	core/smp/queue.c \
	core/smp/bringup.c \
	core/smp/task.c \
	core/smp/cmd.c \
	core/sched/sched.c \
	core/sched/wait.c \
	core/process.c \
	core/job.c \
	core/syscall.c \
	core/dma.c \
	core/audit.c \
	core/ipc.c \
	core/syncprim.c \
	core/coreinv.c \
	core/condiag.c \
	core/textmetric.c \
	core/termout.c \
	core/klog.c \
	core/termlog.c \
	core/termsess.c \
	core/termdiag.c \
	core/termhelp.c \
	drivers/devreg.c \
	core/memory.c \
	core/memory/pool.c \
	core/memory/map.c \
	core/memory/cmd.c \
	core/gpu.c \
	core/gpu/surface.c \
	core/gpu/cmd.c \
	core/gui.c \
	core/gui/surface.c \
	core/gui/surface_draw.c \
	core/gui/event.c \
	core/gui/kernel_api.c \
	core/gui/widget.c \
	core/gui/controls.c \
	core/gui/winops.c \
	core/gui/theme.c \
	core/gui/cursor.c \
	core/gui/window.c \
	core/gui/cmd.c \
	core/gui/desktop.c \
	core/gui/paint.c \
	core/gui/paint_occ.c \
	core/gui/paint_draw.c \
	core/gui/paint_chrome.c \
	core/gui/input.c \
	core/gui/apps/terminal.c \
	core/gui/apps/sysmon.c \
	core/gui/apps/about.c \
	libgui/libgui.c \
	libgui/bridge.c \
	libgui/rect.c \
	libgui/span.c \
	libgui/fill.c \
	libgui/button.c \
	libgui/palette.c \
	libgui/desktop.c \
	libgui/taskbar.c \
	libgui/form.c \
	libgui/pointer.c \
	libgui/frame_pace.c \
	arch/64bit/boot.c \
	arch/64bit/longmode.c \
	arch/64bit/kernel64.c

NARROW_SAFE_SRCS := $(WIDTH_NEUTRAL_SRCS)

SRCS := $(WIDTH_NEUTRAL_SRCS) $(ARCH_X86_64_SRCS) $(BIT64_SUBSYSTEM_SRCS)
OBJS := $(patsubst %.c,build/%.o,$(SRCS))
TARGET := build/kernel.elf
ISO := build/kernel.iso

ARCH_8BIT_SRCS := $(NARROW_SAFE_SRCS) arch/8bit/boot.c arch/8bit/bus.c arch/8bit/irq.c arch/8bit/sched.c arch/8bit/priv.c arch/8bit/blk.c arch/8bit/net.c arch/8bit/audit.c arch/8bit/ipc.c arch/8bit/coreinv.c arch/8bit/video.c arch/8bit/term.c arch/8bit/kernel/kernel8.c arch/8bit/kernel/cmd8_sys.c arch/8bit/kernel/cmd8_hw.c
ARCH_16BIT_SRCS := $(NARROW_SAFE_SRCS) arch/16bit/boot.c arch/16bit/segment.c arch/16bit/interrupt.c arch/16bit/sched.c arch/16bit/priv.c arch/16bit/blk.c arch/16bit/net.c arch/16bit/dma.c arch/16bit/ipc.c arch/16bit/coreinv.c arch/16bit/video.c arch/16bit/term.c arch/16bit/kernel/kernel16.c arch/16bit/kernel/cmd16_sys.c arch/16bit/kernel/cmd16_hw.c
ARCH_32BIT_SRCS := $(NARROW_SAFE_SRCS) arch/32bit/boot.c arch/32bit/page.c arch/32bit/interrupt.c arch/32bit/sched.c arch/32bit/priv.c arch/32bit/blk.c arch/32bit/net.c arch/32bit/dma.c arch/32bit/ipc.c arch/32bit/coreinv.c arch/32bit/video/video.c arch/32bit/video/type.c arch/32bit/term/term.c arch/32bit/term/termio.c arch/32bit/gui/gui.c arch/32bit/gui/clip.c arch/32bit/gui/draw.c arch/32bit/gui/window.c arch/32bit/gui/widget.c arch/32bit/kernel/kernel32.c arch/32bit/kernel/cmd32_sys.c arch/32bit/kernel/cmd32_hw.c
ARCH_64BIT_SRCS := $(WIDTH_NEUTRAL_SRCS) $(ARCH_X86_64_SRCS) $(BIT64_SUBSYSTEM_SRCS)

VARIANT_8BIT_OBJS := $(patsubst %.c,build/8bit/%.o,$(ARCH_8BIT_SRCS))
VARIANT_16BIT_OBJS := $(patsubst %.c,build/16bit/%.o,$(ARCH_16BIT_SRCS))
VARIANT_32BIT_OBJS := $(patsubst %.c,build/32bit/%.o,$(ARCH_32BIT_SRCS))
VARIANT_64BIT_OBJS := $(patsubst %.c,build/64bit/%.o,$(ARCH_64BIT_SRCS))

.PHONY: all iso run clean 8bit 16bit 32bit 64bit variants smoke

all: $(TARGET) build/8bit/kernel.elf build/16bit/kernel.elf build/32bit/kernel.elf build/64bit/kernel.elf

variants: 8bit 16bit 32bit 64bit

8bit: build/8bit/kernel.elf

16bit: build/16bit/kernel.elf

32bit: build/32bit/kernel.elf

64bit: build/64bit/kernel.elf

smoke: build/8bit/kernel.elf build/16bit/kernel.elf build/32bit/kernel.elf build/64bit/kernel.elf $(TARGET)
	python3 tools/verify/verify_capability_smoke.py

build/64bit/%.o: %.c
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -DARCH_VARIANT_64BIT -c $< -o $@

build/64bit/arch/64bit/%.o: arch/64bit/%.c arch/64bit/width.h arch/variant.h
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -DARCH_VARIANT_64BIT -c $< -o $@

build/64bit/kernel.elf: $(VARIANT_64BIT_OBJS) arch/64bit/linker.ld arch/64bit/longmode.c arch/64bit/kernel64.c
	mkdir -p $(dir $@)
	$(LD) -nostdlib -z max-page-size=0x1000 -T arch/64bit/linker.ld $(VARIANT_64BIT_OBJS) -o $@

build/32bit/%.o: %.c
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -DARCH_VARIANT_32BIT -c $< -o $@

build/32bit/arch/32bit/%.o: arch/32bit/%.c arch/32bit/width.h arch/variant.h
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -DARCH_VARIANT_32BIT -c $< -o $@

build/32bit/kernel.elf: $(VARIANT_32BIT_OBJS) arch/32bit/linker.ld arch/32bit/page.c arch/32bit/kernel/kernel32.c
	mkdir -p $(dir $@)
	$(LD) -nostdlib -z max-page-size=0x1000 -T arch/32bit/linker.ld $(VARIANT_32BIT_OBJS) -o $@

build/16bit/%.o: %.c
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -DARCH_VARIANT_16BIT -c $< -o $@

build/16bit/arch/16bit/%.o: arch/16bit/%.c arch/16bit/width.h arch/variant.h
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -DARCH_VARIANT_16BIT -c $< -o $@

build/16bit/kernel.elf: $(VARIANT_16BIT_OBJS) arch/16bit/linker.ld arch/16bit/segment.c arch/16bit/kernel/kernel16.c
	mkdir -p $(dir $@)
	$(LD) -nostdlib -z max-page-size=0x1000 -T arch/16bit/linker.ld $(VARIANT_16BIT_OBJS) -o $@

build/8bit/%.o: %.c
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -DARCH_VARIANT_8BIT -c $< -o $@

build/8bit/arch/8bit/%.o: arch/8bit/%.c arch/8bit/width.h arch/variant.h
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -DARCH_VARIANT_8BIT -c $< -o $@

build/8bit/kernel.elf: $(VARIANT_8BIT_OBJS) arch/8bit/linker.ld arch/8bit/bus.c arch/8bit/kernel/kernel8.c
	mkdir -p $(dir $@)
	$(LD) -nostdlib -z max-page-size=0x1000 -T arch/8bit/linker.ld $(VARIANT_8BIT_OBJS) -o $@

$(TARGET): $(OBJS) linker.ld arch/64bit/linker.ld arch/64bit/longmode.c arch/64bit/kernel64.c
	mkdir -p $(dir $@)
	$(LD) $(LDFLAGS) $(OBJS) -o $@

build/arch/64bit/%.o: arch/64bit/%.c arch/64bit/width.h arch/variant.h
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -DARCH_VARIANT_64BIT -c $< -o $@

build/%.o: %.c
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

iso: $(TARGET) limine.conf
	mkdir -p build/iso_root/boot build/iso_root/EFI/BOOT
	cp $(TARGET) build/iso_root/boot/kernel.elf
	cp limine.conf build/iso_root/limine.conf
	cp $(LIMINE_DIR)/limine-bios.sys $(LIMINE_DIR)/limine-bios-cd.bin $(LIMINE_DIR)/limine-uefi-cd.bin build/iso_root/boot/
	cp $(LIMINE_DIR)/BOOTX64.EFI build/iso_root/EFI/BOOT/BOOTX64.EFI
	$(XORRISO) -as mkisofs -b boot/limine-bios-cd.bin -no-emul-boot -boot-load-size 4 -boot-info-table --efi-boot boot/limine-uefi-cd.bin -efi-boot-part --efi-boot-image --protective-msdos-label build/iso_root -o $(ISO)
	$(LIMINE) bios-install $(ISO)

run: iso
	$(QEMU) -M q35 -cdrom $(ISO) -serial stdio -no-reboot

clean:
	rm -rf build
