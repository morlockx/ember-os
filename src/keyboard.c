/* PS/2 keyboard on IRQ 1: turns set 1 scancodes into CP437 characters. */
#include <stdint.h>
#include "cpu.h"
#include "io.h"
#include "keyboard.h"
#include "lib.h"

#define KEYS 0x58

struct layout {
    const char *name;
    uint8_t normal[KEYS], shift[KEYS], altgr[KEYS];
};

/* Keys that are the same in every supported layout. */
#define COMMON(q,w,e,r,t,y,u,i,o,p,a,s,d,f,g,h,j,k,l,z,x,c,v,b,n,m)          \
    [0x0E] = '\b', [0x0F] = ' ', [0x1C] = '\n', [0x39] = ' ',                 \
    [0x10] = q, w, e, r, t, y, u, i, o, p,                                    \
    [0x1E] = a, s, d, f, g, h, j, k, l,                                       \
    [0x2C] = z, x, c, v, b, n, m,                                             \
    [0x37] = '*', [0x4A] = '-', [0x4E] = '+'

#define LOWER COMMON('q','w','e','r','t','y','u','i','o','p','a','s','d','f', \
                     'g','h','j','k','l','z','x','c','v','b','n','m')
#define UPPER COMMON('Q','W','E','R','T','Y','U','I','O','P','A','S','D','F', \
                     'G','H','J','K','L','Z','X','C','V','B','N','M')

static const struct layout layouts[] = {
    {
        .name = "us",
        .normal = {
            LOWER,
            [0x02] = '1','2','3','4','5','6','7','8','9','0','-','=',
            [0x1A] = '[',']', [0x27] = ';','\'','`', [0x2B] = '\\',
            [0x33] = ',','.','/', [0x56] = '\\',
        },
        .shift = {
            UPPER,
            [0x02] = '!','@','#','$','%','^','&','*','(',')','_','+',
            [0x1A] = '{','}', [0x27] = ':','"','~', [0x2B] = '|',
            [0x33] = '<','>','?', [0x56] = '|',
        },
    },
    {
        /* Dead keys (accents) print the bare symbol. */
        .name = "es",
        .normal = {
            LOWER,
            [0x02] = '1','2','3','4','5','6','7','8','9','0','\'',0xAD,
            [0x1A] = '`','+', [0x27] = 0xA4,'\'',0xA7, [0x2B] = 0x87,
            [0x33] = ',','.','-', [0x56] = '<',
        },
        .shift = {
            UPPER,
            [0x02] = '!','"',0xFA,'$','%','&','/','(',')','=','?',0xA8,
            [0x1A] = '^','*', [0x27] = 0xA5,'"',0xA6, [0x2B] = 0x80,
            [0x33] = ';',':','_', [0x56] = '>',
        },
        .altgr = {
            [0x02] = '|','@','#','~',
            [0x1A] = '[',']', [0x28] = '{','\\', [0x2B] = '}',
        },
    },
};

static const struct layout *layout = &layouts[0];
static bool shift_l, shift_r, altgr, caps, extended;

/* Single producer (the IRQ), single consumer (the shell). */
static volatile uint16_t queue[64];
static volatile uint8_t head, tail;

static void push(uint16_t key)
{
    uint8_t next = (head + 1) % 64;
    if (next == tail)
        return;                     /* full: drop the key */
    queue[head] = key;
    head = next;
}

static void on_key(void)
{
    uint8_t sc = inb(0x60);
    if (sc == 0xE0) {               /* prefix of the extended keys */
        extended = true;
        return;
    }
    bool ext = extended;
    bool down = !(sc & 0x80);       /* the top bit marks a key release */
    extended = false;
    sc &= 0x7F;

    if (ext) {
        switch (sc) {
        case 0x38: altgr = down; break;
        case 0x48: if (down) push(KEY_UP); break;
        case 0x50: if (down) push(KEY_DOWN); break;
        case 0x1C: if (down) push('\n'); break;     /* keypad Enter */
        case 0x35: if (down) push('/'); break;      /* keypad slash */
        }
        return;
    }
    if (sc == 0x2A) { shift_l = down; return; }
    if (sc == 0x36) { shift_r = down; return; }
    if (!down)
        return;
    if (sc == 0x3A) { caps = !caps; return; }
    if (sc >= KEYS)
        return;

    bool shift = shift_l || shift_r;
    uint8_t c = layout->normal[sc];
    if (altgr && layout->altgr[sc])
        c = layout->altgr[sc];
    else if (shift != (caps && c >= 'a' && c <= 'z'))
        c = layout->shift[sc];
    if (c)
        push(c);
}

void keyboard_init(void)
{
    while (inb(0x64) & 1)           /* discard anything typed during boot */
        inb(0x60);
    irq_install(1, on_key);
}

int keyboard_getkey(void)
{
    for (;;) {
        __asm__ volatile("cli");
        if (head != tail)
            break;
        /* STI takes effect after the next instruction, so no key can slip
         * in between the check above and the HLT. */
        __asm__ volatile("sti; hlt");
    }
    uint16_t key = queue[tail];
    tail = (tail + 1) % 64;
    __asm__ volatile("sti");
    return key;
}

bool keyboard_set_layout(const char *name)
{
    for (unsigned i = 0; i < sizeof layouts / sizeof *layouts; i++)
        if (!strcmp(layouts[i].name, name)) {
            layout = &layouts[i];
            return true;
        }
    return false;
}

const char *keyboard_layout(void) { return layout->name; }
