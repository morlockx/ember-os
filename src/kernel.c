/* EmberOS - created by morlock */
#include "console.h"
#include "cpu.h"
#include "keyboard.h"
#include "shell.h"
#include "timer.h"

#define MULTIBOOT_LOADED_MAGIC 0x2BADB002
#define MULTIBOOT_HAS_MEMORY   0x1

struct multiboot_info {
    uint32_t flags;
    uint32_t mem_lower, mem_upper;  /* KiB below 1 MiB / from 1 MiB up */
};

static void ok(const char *what)
{
    kprintf("[");
    console_color(LIGHT_GREEN, BLACK);
    kprintf(" ok ");
    console_color(LIGHT_GREY, BLACK);
    kprintf("] %s\n", what);
}

void kmain(uint32_t magic, const struct multiboot_info *mb)
{
    console_init();
    console_color(LIGHT_RED, BLACK);
    kprintf("EmberOS 0.1\n\n");
    console_color(LIGHT_GREY, BLACK);

    if (magic != MULTIBOOT_LOADED_MAGIC) {
        kprintf("Not started by a multiboot loader, stopping.\n");
        return;
    }
    uint32_t memory_kib = mb->flags & MULTIBOOT_HAS_MEMORY
                        ? mb->mem_lower + mb->mem_upper : 0;

    gdt_init();
    ok("GDT");
    idt_init();
    ok("IDT and PIC");
    timer_init();
    ok("timer");
    keyboard_init();
    ok("keyboard");
    __asm__ volatile("sti");

    kprintf("\nType 'help' to see the commands.\n\n");
    shell_run(memory_kib);
}
