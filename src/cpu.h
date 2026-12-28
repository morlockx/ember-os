#pragma once
#include <stdint.h>

/* CPU state saved by isr.asm. The order matches the pushes, last one first. */
struct regs {
    uint32_t es, ds;
    uint32_t edi, esi, ebp, esp, ebx, edx, ecx, eax;   /* pusha */
    uint32_t vector, error;
    uint32_t eip, cs, eflags;                          /* pushed by the CPU */
};

typedef void (*irq_handler)(void);

void gdt_init(void);
void idt_init(void);
void irq_install(int irq, irq_handler handler);
