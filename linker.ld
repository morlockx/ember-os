ENTRY(_start)

SECTIONS
{
    /* The kernel is loaded at 1 MiB, above the BIOS and VGA areas. */
    . = 1M;
    kernel_start = .;

    /* The multiboot header must be in the first 8 KiB of the file. */
    .text   : ALIGN(4K) { KEEP(*(.multiboot)) *(.text .text.*) }
    .rodata : ALIGN(4K) { *(.rodata .rodata.*) }
    .data   : ALIGN(4K) { *(.data .data.*) }
    .bss    : ALIGN(4K) { *(COMMON) *(.bss .bss.*) }

    kernel_end = .;

    /DISCARD/ : { *(.note*) *(.comment) *(.eh_frame*) }
}
