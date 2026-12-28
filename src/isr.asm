; One small stub per interrupt vector. Each one makes the stack look the same
; (error code + vector number) and then jumps to the common path.

extern interrupt_dispatch

%macro STUB 1
isr%1:
  ; Only these exceptions push an error code. The rest get a dummy one.
  %if !(%1 == 8 || (%1 >= 10 && %1 <= 14) || %1 == 17 || %1 == 21 || %1 == 29 || %1 == 30)
    push dword 0
  %endif
    push dword %1
    jmp isr_common
%endmacro

section .text
%assign i 0
%rep 48
    STUB i
%assign i i+1
%endrep

isr_common:
    pusha
    push ds
    push es
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    cld
    mov ebx, esp                 ; EBX survives the C call
    and esp, -16
    sub esp, 12
    push ebx                     ; struct regs *
    call interrupt_dispatch
    mov esp, ebx
    pop es
    pop ds
    popa
    add esp, 8                   ; drop vector and error code
    iret

section .rodata
global isr_table
isr_table:
%assign i 0
%rep 48
    dd isr%+i
%assign i i+1
%endrep

section .note.GNU-stack noalloc noexec nowrite progbits
