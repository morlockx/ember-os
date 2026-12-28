# EmberOS

A tiny 32-bit operating system written from scratch in C and x86 assembly.
No libc and no kernel framework: just a freestanding kernel that boots with
GRUB and talks directly to the hardware.

![EmberOS shell](docs/shell.png)

## What works

- Multiboot entry point, own stack and own GDT
- IDT with all 32 CPU exceptions and a panic screen with a register dump
- 8259 PIC remapping, 100 Hz timer
- VGA text console with scrolling, mirrored to the serial port
- PS/2 keyboard driver with US and Spanish layouts
- Interactive shell with history

## Build and run

On Debian, Ubuntu or Kali (x86-64):

```sh
sudo apt install build-essential gcc-multilib nasm qemu-system-x86 \
                 grub-pc-bin grub-common xorriso mtools
make run      # build the ISO and boot it in QEMU
make test     # boot it headless, type commands and check the output
make debug    # start paused, waiting for GDB on port 1234
```

`build/ember.iso` should also boot in other virtual machines, as long as they
use **BIOS** firmware. UEFI is not supported yet.

## How it boots

1. The BIOS starts GRUB, which loads the kernel at 1 MiB (`linker.ld`).
2. `src/boot.asm` sets up a stack and calls `kmain`.
3. `src/kernel.c` starts each subsystem: GDT, IDT, timer and keyboard.
4. `src/shell.c` takes over and sleeps with `hlt` until a key arrives.

When an interrupt fires, a stub in `src/isr.asm` saves the CPU state and calls
`interrupt_dispatch` in `src/idt.c`. Hardware interrupts go to their driver;
exceptions end here:

![Panic screen](docs/panic.png)

## Roadmap

- [x] Boot, console, interrupts, keyboard, shell
- [ ] Physical page allocator, paging and a kernel heap
- [ ] Multitasking with a preemptive scheduler
- [ ] Ring 3, system calls and an ELF loader
- [ ] Disk driver and a simple filesystem

## License

MIT. Created by morlock.
