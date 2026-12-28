; Entry point. GRUB leaves us in 32-bit protected mode with paging off,
; the multiboot magic in EAX and a pointer to the boot info in EBX.

MB_MAGIC    equ 0x1BADB002
MB_FLAGS    equ 0x3              ; page-align modules, provide memory info

section .multiboot
align 4
    dd MB_MAGIC
    dd MB_FLAGS
    dd -(MB_MAGIC + MB_FLAGS)    ; the three fields must add up to zero

section .bss
align 16
stack_bottom:
    resb 16384
stack_top:

section .text
global _start
extern kmain
_start:
    cli
    cld
    mov esp, stack_top
    xor ebp, ebp
    sub esp, 8                   ; keep the stack 16-byte aligned at the call
    push ebx
    push eax
    call kmain
.hang:
    cli
    hlt
    jmp .hang

; void gdt_flush(const void *gdt_ptr)
global gdt_flush
gdt_flush:
    mov eax, [esp + 4]
    lgdt [eax]
    mov ax, 0x10                 ; kernel data selector
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    jmp 0x08:.reload_cs          ; a far jump is the way to reload CS
.reload_cs:
    ret

section .note.GNU-stack noalloc noexec nowrite progbits
