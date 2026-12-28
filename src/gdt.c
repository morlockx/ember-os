/* Global Descriptor Table: flat 4 GiB code and data segments for ring 0. */
#include "cpu.h"

struct gdt_entry {
    uint16_t limit_low, base_low;
    uint8_t  base_mid, access, limit_high_flags, base_high;
} __attribute__((packed));

struct gdt_ptr {
    uint16_t limit;
    uint32_t base;
} __attribute__((packed));

extern void gdt_flush(const struct gdt_ptr *ptr);

/* 0xCF: 4 KiB granularity, 32-bit segment, top limit bits all set. */
static const struct gdt_entry gdt[] = {
    { 0, 0, 0, 0, 0, 0 },                    /* 0x00: mandatory null entry */
    { 0xFFFF, 0, 0, 0x9B, 0xCF, 0 },         /* 0x08: code, execute + read */
    { 0xFFFF, 0, 0, 0x93, 0xCF, 0 },         /* 0x10: data, read + write */
};

void gdt_init(void)
{
    const struct gdt_ptr ptr = { sizeof gdt - 1, (uint32_t)gdt };
    gdt_flush(&ptr);
}
