#pragma once
#include <stdbool.h>

/* Values above 0xFF cannot clash with CP437 characters. */
enum { KEY_UP = 0x100, KEY_DOWN };

void        keyboard_init(void);
int         keyboard_getkey(void);              /* sleeps until a key arrives */
bool        keyboard_set_layout(const char *name);
const char *keyboard_layout(void);
