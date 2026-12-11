CC ?= x86_64-elf-gcc
LD ?= x86_64-elf-ld
QEMU ?= qemu-system-x86_64
XORRISO ?= xorriso
LIMINE ?= limine
LIMINE_DIR ?= /usr/local/share/limine

CFLAGS := -std=gnu11 -ffreestanding -fno-stack-protector -fno-pic -mno-red-zone -mcmodel=kernel -mgeneral-regs-only -Wall -Wextra -Werror
LDFLAGS := -nostdlib -z max-page-size=0x1000 -T arch/64bit/linker.ld

SHARED_SRCS := \
	arch/x86_64/gdt.c \
	arch/x86_64/idt.c \
	arch/x86_64/pic.c \
	arch/x86_64/pit.c \
	block/block.c \
	boot/requests.c \
	core/kmain.c \
	core/shell.c \
	core/store.c \
	core/store/db.c \
	core/store/stage.c \
	core/auth.c \
	core/auth/db.c \
	core/auth/cmd.c \
	core/smp.c \
	core/smp/lock.c \
	core/smp/dispatch.c \
	core/smp/cmd.c \
	core/memory.c \
	core/memory/pool.c \
	core/memory/map.c \
	core/memory/cmd.c \
	core/gpu.c \
	core/gpu/surface.c \
	core/gpu/cmd.c \
	drivers/net/e1000.c \
	net/net.c \
	drivers/serial/uart16550.c \
	drivers/gpu/framebuffer.c \
	drivers/gpu/font.c \
	drivers/console/console.c \
	drivers/input/ps2_keyboard.c \
	drivers/pci/pci.c \
	drivers/storage/ahci.c \
	fs/vfs.c \
	mm/pmm.c \
	mm/vmm.c \
	mm/heap.c

SRCS := $(SHARED_SRCS) arch/64bit/boot.c arch/64bit/longmode.c

OBJS := $(patsubst %.c,build/%.o,$(SRCS))
TARGET := build/kernel.elf
ISO := build/kernel.iso
VARIANT_8BIT_OBJS := $(patsubst %.c,build/8bit/%.o,$(SHARED_SRCS)) build/8bit/arch/8bit/boot.o build/8bit/arch/8bit/bus.o
VARIANT_16BIT_OBJS := $(patsubst %.c,build/16bit/%.o,$(SHARED_SRCS)) build/16bit/arch/16bit/boot.o build/16bit/arch/16bit/segment.o
VARIANT_32BIT_OBJS := $(patsubst %.c,build/32bit/%.o,$(SHARED_SRCS)) build/32bit/arch/32bit/boot.o build/32bit/arch/32bit/page.o
VARIANT_64BIT_OBJS := $(patsubst %.c,build/64bit/%.o,$(SHARED_SRCS)) build/64bit/arch/64bit/boot.o build/64bit/arch/64bit/longmode.o
VARIANT_32_64_OBJS := $(patsubst %.c,build/32_64/%.o,$(SHARED_SRCS)) build/32_64/arch/32_64/boot.o build/32_64/arch/32_64/bridge.o

.PHONY: all iso run clean 8bit 16bit 32bit 64bit 32_64 variants

all: $(TARGET) build/8bit/kernel.elf build/16bit/kernel.elf build/32bit/kernel.elf build/64bit/kernel.elf build/32_64/kernel.elf

variants: 8bit 16bit 32bit 64bit 32_64

8bit: build/8bit/kernel.elf

16bit: build/16bit/kernel.elf

32bit: build/32bit/kernel.elf

64bit: build/64bit/kernel.elf

32_64: build/32_64/kernel.elf

build/32_64/%.o: %.c
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -DARCH_VARIANT_32_64 -c $< -o $@

build/32_64/arch/32_64/%.o: arch/32_64/%.c arch/32_64/width.h arch/variant.h
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -DARCH_VARIANT_32_64 -Iarch/32_64 -c $< -o $@

build/32_64/kernel.elf: $(VARIANT_32_64_OBJS) arch/32_64/linker.ld arch/32_64/bridge.c
	mkdir -p $(dir $@)
	$(LD) -nostdlib -z max-page-size=0x1000 -T arch/32_64/linker.ld $(VARIANT_32_64_OBJS) -o $@

build/64bit/%.o: %.c
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -DARCH_VARIANT_64BIT -c $< -o $@

build/64bit/arch/64bit/%.o: arch/64bit/%.c arch/64bit/width.h arch/variant.h
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -DARCH_VARIANT_64BIT -Iarch/64bit -c $< -o $@

build/64bit/kernel.elf: $(VARIANT_64BIT_OBJS) arch/64bit/linker.ld arch/64bit/longmode.c
	mkdir -p $(dir $@)
	$(LD) -nostdlib -z max-page-size=0x1000 -T arch/64bit/linker.ld $(VARIANT_64BIT_OBJS) -o $@

build/32bit/%.o: %.c
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -DARCH_VARIANT_32BIT -c $< -o $@

build/32bit/arch/32bit/%.o: arch/32bit/%.c arch/32bit/width.h arch/variant.h
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -DARCH_VARIANT_32BIT -Iarch/32bit -c $< -o $@

build/32bit/kernel.elf: $(VARIANT_32BIT_OBJS) arch/32bit/linker.ld arch/32bit/page.c
	mkdir -p $(dir $@)
	$(LD) -nostdlib -z max-page-size=0x1000 -T arch/32bit/linker.ld $(VARIANT_32BIT_OBJS) -o $@

build/16bit/%.o: %.c
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -DARCH_VARIANT_16BIT -c $< -o $@

build/16bit/arch/16bit/%.o: arch/16bit/%.c arch/16bit/width.h arch/variant.h
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -DARCH_VARIANT_16BIT -Iarch/16bit -c $< -o $@

build/16bit/kernel.elf: $(VARIANT_16BIT_OBJS) arch/16bit/linker.ld arch/16bit/segment.c
	mkdir -p $(dir $@)
	$(LD) -nostdlib -z max-page-size=0x1000 -T arch/16bit/linker.ld $(VARIANT_16BIT_OBJS) -o $@

build/8bit/%.o: %.c
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -DARCH_VARIANT_8BIT -c $< -o $@

build/8bit/arch/8bit/%.o: arch/8bit/%.c arch/8bit/width.h arch/variant.h
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -DARCH_VARIANT_8BIT -Iarch/8bit -c $< -o $@

build/8bit/kernel.elf: $(VARIANT_8BIT_OBJS) arch/8bit/linker.ld arch/8bit/bus.c
	mkdir -p $(dir $@)
	$(LD) -nostdlib -z max-page-size=0x1000 -T arch/8bit/linker.ld $(VARIANT_8BIT_OBJS) -o $@

$(TARGET): $(OBJS) linker.ld arch/64bit/linker.ld arch/64bit/longmode.c
	mkdir -p $(dir $@)
	$(LD) $(LDFLAGS) $(OBJS) -o $@

build/arch/64bit/%.o: arch/64bit/%.c arch/64bit/width.h arch/variant.h
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -DARCH_VARIANT_64BIT -Iarch/64bit -c $< -o $@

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
