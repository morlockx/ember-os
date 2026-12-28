#pragma once
#include <stdint.h>

enum color {
    BLACK, BLUE, GREEN, CYAN, RED, MAGENTA, BROWN, LIGHT_GREY,
    DARK_GREY, LIGHT_BLUE, LIGHT_GREEN, LIGHT_CYAN, LIGHT_RED,
    LIGHT_MAGENTA, YELLOW, WHITE
};

void console_init(void);
void console_clear(void);
void console_color(enum color fg, enum color bg);
void console_putc(char c);

/* Supports %s %c %d %u %x %p %% and zero-padded widths such as %08x. */
void kprintf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
