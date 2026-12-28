/* Interactive shell. To add a command, write a function and list it below. */
#include "console.h"
#include "io.h"
#include "keyboard.h"
#include "lib.h"
#include "shell.h"
#include "timer.h"

#define LINE_MAX 128
#define HISTORY  8

extern char kernel_start[], kernel_end[];   /* from linker.ld */

static uint32_t memory_kib;
static char history[HISTORY][LINE_MAX];
static unsigned history_count;

struct command {
    const char *name, *help;
    void (*run)(char *args);
};
static const struct command commands[];

static void cmd_help(char *args)
{
    (void)args;
    for (const struct command *c = commands; c->name; c++) {
        kprintf("  %s", c->name);
        for (size_t i = strlen(c->name); i < 10; i++)
            console_putc(' ');
        kprintf("%s\n", c->help);
    }
}

static void cmd_clear(char *args) { (void)args; console_clear(); }
static void cmd_echo(char *args)  { kprintf("%s\n", args); }

static void cmd_mem(char *args)
{
    (void)args;
    kprintf("usable RAM  %u MiB (%u KiB)\n", memory_kib / 1024, memory_kib);
    kprintf("kernel      %p - %p (%u KiB)\n", (void *)kernel_start,
            (void *)kernel_end, (uint32_t)(kernel_end - kernel_start) / 1024);
}

static void cmd_uptime(char *args)
{
    (void)args;
    uint32_t s = timer_ticks() / TIMER_HZ;
    kprintf("up %02u:%02u:%02u\n", s / 3600, s / 60 % 60, s % 60);
}

static void cmd_cpu(char *args)
{
    (void)args;
    uint32_t a, b, c, d;
    char vendor[13] = { 0 };
    __asm__ volatile("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(0));
    memcpy(vendor, &b, 4);
    memcpy(vendor + 4, &d, 4);
    memcpy(vendor + 8, &c, 4);
    kprintf("vendor      %s\n", vendor);

    __asm__ volatile("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d)
                     : "a"(0x80000000));
    if (a < 0x80000004)
        return;
    char brand[49] = { 0 };
    for (uint32_t i = 0; i < 3; i++) {
        uint32_t r[4];
        __asm__ volatile("cpuid" : "=a"(r[0]), "=b"(r[1]), "=c"(r[2]), "=d"(r[3])
                         : "a"(0x80000002 + i));
        memcpy(brand + i * 16, r, 16);
    }
    kprintf("model       %s\n", brand);
}

static void cmd_peek(char *args)
{
    uint32_t addr = 0;
    int digits = 0;
    if (args[0] == '0' && args[1] == 'x')
        args += 2;
    for (; *args; args++, digits++) {
        char c = *args;
        int v = c >= '0' && c <= '9' ? c - '0'
              : c >= 'a' && c <= 'f' ? c - 'a' + 10
              : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (v < 0 || digits == 8) {
            digits = 0;
            break;
        }
        addr = addr << 4 | (uint32_t)v;
    }
    if (!digits) {
        kprintf("usage: peek <hex address>, for example: peek 100000\n");
        return;
    }
    for (int line = 0; line < 8; line++, addr += 16) {
        const volatile uint8_t *p = (const volatile uint8_t *)addr;
        uint8_t bytes[16];
        kprintf("%08x  ", addr);
        for (int i = 0; i < 16; i++) {
            bytes[i] = p[i];
            kprintf("%02x ", bytes[i]);
        }
        console_putc(' ');
        for (int i = 0; i < 16; i++)
            console_putc(bytes[i] >= 32 && bytes[i] < 127 ? (char)bytes[i] : '.');
        console_putc('\n');
    }
}

static void cmd_layout(char *args)
{
    if (*args && !keyboard_set_layout(args))
        kprintf("unknown layout, use: us, es\n");
    else
        kprintf("keyboard layout: %s\n", keyboard_layout());
}

static void cmd_crash(char *args)
{
    (void)args;
    __asm__ volatile("ud2");
}

static void cmd_reboot(char *args)
{
    (void)args;
    while (inb(0x64) & 2)
        ;
    outb(0x64, 0xFE);               /* the keyboard controller resets the CPU */
}

static void cmd_poweroff(char *args)
{
    (void)args;
    outw(0x604, 0x2000);            /* QEMU only; real hardware needs ACPI */
    kprintf("It is now safe to turn off the machine.\n");
    for (;;)
        __asm__ volatile("cli; hlt");
}

static const struct command commands[] = {
    { "help",     "list the commands",                    cmd_help },
    { "clear",    "clear the screen",                     cmd_clear },
    { "echo",     "print some text",                      cmd_echo },
    { "mem",      "show memory information",              cmd_mem },
    { "cpu",      "identify the processor",               cmd_cpu },
    { "uptime",   "time since boot",                      cmd_uptime },
    { "peek",     "hex dump of 128 bytes of memory",      cmd_peek },
    { "layout",   "show or set the keyboard (us, es)",    cmd_layout },
    { "crash",    "trigger a CPU exception on purpose",   cmd_crash },
    { "reboot",   "restart the machine",                  cmd_reboot },
    { "poweroff", "stop the machine",                     cmd_poweroff },
    { 0, 0, 0 },
};

static void replace_line(char *buf, size_t *len, const char *text)
{
    while (*len) {
        console_putc('\b');
        (*len)--;
    }
    *len = strlen(text);
    memcpy(buf, text, *len);
    kprintf("%s", text);
}

static void read_line(char *buf)
{
    size_t len = 0;
    unsigned back = 0;              /* how many entries back in the history */
    unsigned stored = history_count < HISTORY ? history_count : HISTORY;

    for (;;) {
        int key = keyboard_getkey();
        if (key == '\n') {
            buf[len] = '\0';
            console_putc('\n');
            return;
        } else if (key == '\b') {
            if (len) {
                len--;
                console_putc('\b');
            }
        } else if (key == KEY_UP) {
            if (back < stored) {
                back++;
                replace_line(buf, &len, history[(history_count - back) % HISTORY]);
            }
        } else if (key == KEY_DOWN) {
            if (back) {
                back--;
                replace_line(buf, &len, back
                    ? history[(history_count - back) % HISTORY] : "");
            }
        } else if (len < LINE_MAX - 1) {
            buf[len++] = (char)key;
            console_putc((char)key);
        }
    }
}

static void execute(char *line)
{
    while (*line == ' ')
        line++;
    if (!*line)
        return;
    memcpy(history[history_count++ % HISTORY], line, strlen(line) + 1);

    char *args = line;
    while (*args && *args != ' ')
        args++;
    if (*args)
        *args++ = '\0';
    while (*args == ' ')
        args++;

    for (const struct command *c = commands; c->name; c++)
        if (!strcmp(c->name, line)) {
            c->run(args);
            return;
        }
    kprintf("%s: command not found (try 'help')\n", line);
}

void shell_run(uint32_t kib)
{
    char line[LINE_MAX];
    memory_kib = kib;
    for (;;) {
        console_color(LIGHT_RED, BLACK);
        kprintf("ember");
        console_color(LIGHT_GREY, BLACK);
        kprintf("> ");
        read_line(line);
        execute(line);
    }
}
