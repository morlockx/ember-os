/* Interrupts: the IDT, the two 8259 PICs and the exception screen. */
#include "console.h"
#include "cpu.h"
#include "io.h"

#define VECTORS   48        /* 32 CPU exceptions + 16 hardware IRQs */
#define IRQ_BASE  32

#define PIC1_CMD  0x20
#define PIC1_DATA 0x21
#define PIC2_CMD  0xA0
#define PIC2_DATA 0xA1
#define PIC_EOI   0x20

struct idt_entry {
    uint16_t offset_low, selector;
    uint8_t  zero, type;
    uint16_t offset_high;
} __attribute__((packed));

extern const uint32_t isr_table[VECTORS];

static struct idt_entry idt[256];
static irq_handler handlers[16];

static const char *const exception_names[] = {
    "Divide error", "Debug", "NMI", "Breakpoint", "Overflow",
    "Bound range exceeded", "Invalid opcode", "Device not available",
    "Double fault", "Coprocessor segment overrun", "Invalid TSS",
    "Segment not present", "Stack fault", "General protection fault",
    "Page fault", "Reserved", "x87 error", "Alignment check",
    "Machine check", "SIMD error",
};

/* By default IRQ 0-7 arrive as vectors 8-15, which collide with exceptions.
 * Move them to 32-47. */
static void pic_remap(void)
{
    outb(PIC1_CMD, 0x11);  io_wait();   /* begin initialization */
    outb(PIC2_CMD, 0x11);  io_wait();
    outb(PIC1_DATA, IRQ_BASE);      io_wait();
    outb(PIC2_DATA, IRQ_BASE + 8);  io_wait();
    outb(PIC1_DATA, 0x04); io_wait();   /* the second PIC hangs off IRQ 2 */
    outb(PIC2_DATA, 0x02); io_wait();
    outb(PIC1_DATA, 0x01); io_wait();   /* 8086 mode */
    outb(PIC2_DATA, 0x01); io_wait();
    outb(PIC1_DATA, 0xFB);              /* mask everything except IRQ 2 */
    outb(PIC2_DATA, 0xFF);
}

void idt_init(void)
{
    for (int i = 0; i < VECTORS; i++) {
        idt[i].offset_low  = isr_table[i] & 0xFFFF;
        idt[i].offset_high = isr_table[i] >> 16;
        idt[i].selector    = 0x08;
        idt[i].type        = 0x8E;      /* present, ring 0, interrupt gate */
    }
    pic_remap();

    struct {
        uint16_t limit;
        uint32_t base;
    } __attribute__((packed)) ptr = { sizeof idt - 1, (uint32_t)idt };
    __asm__ volatile("lidt %0" : : "m"(ptr));
}

void irq_install(int irq, irq_handler handler)
{
    handlers[irq] = handler;
    uint16_t port = irq < 8 ? PIC1_DATA : PIC2_DATA;
    outb(port, inb(port) & (uint8_t)~(1 << (irq & 7)));
}

static void __attribute__((noreturn)) panic(const struct regs *r)
{
    const char *name = r->vector < sizeof exception_names / sizeof *exception_names
                     ? exception_names[r->vector] : "Reserved";
    uint32_t cr2;
    __asm__ volatile("mov %%cr2, %0" : "=r"(cr2));

    console_color(WHITE, RED);
    kprintf("\n*** KERNEL PANIC: %s (vector %u, error 0x%x) ***\n",
            name, r->vector, r->error);
    console_color(LIGHT_GREY, BLACK);
    /* The CPU stays in ring 0, so the old ESP is just above the frame. */
    kprintf("eax=%08x ebx=%08x ecx=%08x edx=%08x\n", r->eax, r->ebx, r->ecx, r->edx);
    kprintf("esi=%08x edi=%08x ebp=%08x esp=%08x\n", r->esi, r->edi, r->ebp,
            (uint32_t)(r + 1));
    kprintf("eip=%08x  cs=%08x efl=%08x cr2=%08x\n", r->eip, r->cs, r->eflags, cr2);
    kprintf("System halted. Reset the machine to continue.");
    for (;;)
        __asm__ volatile("cli; hlt");
}

/* Called from isr_common in isr.asm. */
void interrupt_dispatch(const struct regs *r)
{
    if (r->vector < IRQ_BASE)
        panic(r);

    uint32_t irq = r->vector - IRQ_BASE;
    if (handlers[irq])
        handlers[irq]();
    if (irq >= 8)
        outb(PIC2_CMD, PIC_EOI);
    outb(PIC1_CMD, PIC_EOI);
}
