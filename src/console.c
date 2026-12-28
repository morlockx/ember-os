/* Text output: VGA text mode (80x25), mirrored to the COM1 serial port. */
#include <stdarg.h>
#include <stdbool.h>
#include "console.h"
#include "io.h"
#include "lib.h"

#define COLS 80
#define ROWS 25
#define COM1 0x3F8

/* Each cell is two bytes: the character (CP437) and its color attribute. */
static volatile uint16_t *const vga = (uint16_t *)0xB8000;
static int row, col;
static uint8_t attr = LIGHT_GREY;

static uint16_t cell(char c) { return (uint16_t)(attr << 8) | (uint8_t)c; }

static void serial_init(void)
{
    outb(COM1 + 1, 0x00);   /* no serial interrupts */
    outb(COM1 + 3, 0x80);   /* DLAB on: the next two bytes set the speed */
    outb(COM1 + 0, 0x03);   /* 38400 baud */
    outb(COM1 + 1, 0x00);
    outb(COM1 + 3, 0x03);   /* 8 bits, no parity, 1 stop bit */
    outb(COM1 + 2, 0xC7);   /* enable and clear the FIFOs */
}

static void serial_putc(char c)
{
    /* Bounded wait, so a machine without a serial port does not hang. */
    for (int i = 0; i < 10000 && !(inb(COM1 + 5) & 0x20); i++)
        ;
    outb(COM1, (uint8_t)c);
}

static void move_cursor(void)
{
    uint16_t pos = (uint16_t)(row * COLS + col);
    outb(0x3D4, 0x0F);
    outb(0x3D5, pos & 0xFF);
    outb(0x3D4, 0x0E);
    outb(0x3D5, pos >> 8);
}

static void scroll(void)
{
    for (int i = 0; i < COLS * (ROWS - 1); i++)
        vga[i] = vga[i + COLS];
    for (int i = COLS * (ROWS - 1); i < COLS * ROWS; i++)
        vga[i] = cell(' ');
    row = ROWS - 1;
}

void console_clear(void)
{
    for (int i = 0; i < COLS * ROWS; i++)
        vga[i] = cell(' ');
    row = col = 0;
    move_cursor();
}

void console_color(enum color fg, enum color bg)
{
    attr = (uint8_t)(bg << 4 | fg);
}

void console_init(void)
{
    serial_init();
    outb(0x3D4, 0x0A);      /* cursor shape: scanlines 14 to 15 */
    outb(0x3D5, 14);
    outb(0x3D4, 0x0B);
    outb(0x3D5, 15);
    console_clear();
}

void console_putc(char c)
{
    if (c == '\n')
        serial_putc('\r');
    serial_putc(c);

    switch (c) {
    case '\n':
        col = 0;
        row++;
        break;
    case '\b':
        if (col > 0) {
            col--;
        } else if (row > 0) {
            row--;
            col = COLS - 1;
        }
        vga[row * COLS + col] = cell(' ');
        break;
    default:
        vga[row * COLS + col] = cell(c);
        if (++col == COLS) {
            col = 0;
            row++;
        }
    }
    if (row == ROWS)
        scroll();
    move_cursor();
}

static void put_uint(uint32_t v, unsigned base, int width, char pad)
{
    char buf[11];
    int n = 0;
    do {
        buf[n++] = "0123456789abcdef"[v % base];
        v /= base;
    } while (v);
    for (int i = n; i < width; i++)
        console_putc(pad);
    while (n)
        console_putc(buf[--n]);
}

void kprintf(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    for (; *fmt; fmt++) {
        if (*fmt != '%') {
            console_putc(*fmt);
            continue;
        }
        fmt++;
        char pad = ' ';
        int width = 0;
        if (*fmt == '0') {
            pad = '0';
            fmt++;
        }
        while (*fmt >= '0' && *fmt <= '9')
            width = width * 10 + (*fmt++ - '0');

        switch (*fmt) {
        case 's': {
            const char *s = va_arg(ap, const char *);
            while (*s)
                console_putc(*s++);
            break;
        }
        case 'c':
            console_putc((char)va_arg(ap, int));
            break;
        case 'd': {
            int v = va_arg(ap, int);
            if (v < 0)
                console_putc('-');
            put_uint(v < 0 ? 0u - (uint32_t)v : (uint32_t)v, 10, width, pad);
            break;
        }
        case 'u':
            put_uint(va_arg(ap, uint32_t), 10, width, pad);
            break;
        case 'x':
            put_uint(va_arg(ap, uint32_t), 16, width, pad);
            break;
        case 'p':
            kprintf("0x");
            put_uint((uint32_t)va_arg(ap, void *), 16, 8, '0');
            break;
        case '%':
            console_putc('%');
            break;
        case '\0':
            va_end(ap);
            return;
        default:
            console_putc('%');
            console_putc(*fmt);
        }
    }
    va_end(ap);
}
