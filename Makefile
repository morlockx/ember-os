CC      := gcc
AS      := nasm
QEMU    := qemu-system-i386

CFLAGS  := -m32 -std=gnu11 -O2 -g -Wall -Wextra \
           -ffreestanding -fno-pic -fno-stack-protector \
           -fno-asynchronous-unwind-tables -mgeneral-regs-only -MMD -MP
LDFLAGS := -m32 -nostdlib -static -no-pie -Wl,--build-id=none -T linker.ld

BUILD   := build
OBJS    := $(patsubst src/%.c,$(BUILD)/%.o,$(wildcard src/*.c)) \
           $(patsubst src/%.asm,$(BUILD)/%.asm.o,$(wildcard src/*.asm))
KERNEL  := $(BUILD)/ember.elf
ISO     := $(BUILD)/ember.iso

.PHONY: all iso run debug test clean
all: $(KERNEL)
iso: $(ISO)

$(BUILD):
	mkdir -p $@

$(BUILD)/%.o: src/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.asm.o: src/%.asm | $(BUILD)
	$(AS) -f elf32 -g $< -o $@

$(KERNEL): $(OBJS) linker.ld
	$(CC) $(LDFLAGS) $(OBJS) -o $@
	grub-file --is-x86-multiboot $@

$(ISO): $(KERNEL) grub.cfg
	mkdir -p $(BUILD)/iso/boot/grub
	cp $(KERNEL) $(BUILD)/iso/boot/ember.elf
	cp grub.cfg $(BUILD)/iso/boot/grub/grub.cfg
	grub-mkrescue -d /usr/lib/grub/i386-pc -o $@ $(BUILD)/iso

run: $(ISO)
	$(QEMU) -cdrom $(ISO) -m 128M -serial stdio

# Starts paused, waiting for: gdb build/ember.elf -ex 'target remote :1234'
debug: $(ISO)
	$(QEMU) -cdrom $(ISO) -m 128M -serial stdio -s -S

test: $(ISO)
	python3 tests/smoke.py $(ISO)

clean:
	rm -rf $(BUILD)

-include $(wildcard $(BUILD)/*.d)
