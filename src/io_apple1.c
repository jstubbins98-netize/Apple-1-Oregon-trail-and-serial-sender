/* io_apple1.c - Apple-1 keyboard and display.
 *
 * Output goes through the WozMon ECHO routine at $FFEF so it works on real
 * hardware and on emulators that trap ECHO. Input polls the keyboard PIA.
 * While waiting for a key we count loop passes; that count is how long the
 * player took to press the key and makes a good random seed.
 */
#include "io.h"

#define KBD   (*(volatile unsigned char *)0xD010)
#define KBDCR (*(volatile unsigned char *)0xD011)

void __fastcall__ echo(char c); /* io_echo.s: jmp $FFEF */

static unsigned counter;

void io_init(void)
{
}

void io_putc(char c)
{
    if (c == '\n') {
        c = '\r';
    } else if (c >= 'a' && c <= 'z') {
        c -= 32; /* the Apple-1 has no lowercase */
    }
    echo(c | 0x80);
}

static char getkey(void)
{
    while (!(KBDCR & 0x80)) {
        ++counter;
    }
    return KBD & 0x7F;
}

void io_readline(char *buf, unsigned char max)
{
    unsigned char n = 0;
    char c;
    for (;;) {
        c = getkey();
        if (c == '\r') {
            break;
        }
        /* The Apple-1 rubout key is "_" (it cannot erase the screen). */
        if (c == '_' || c == 8 || c == 127) {
            if (n) {
                --n;
                io_putc('_');
            }
            continue;
        }
        if (c >= 'a' && c <= 'z') {
            c -= 32;
        }
        if (c < ' ' || n >= max) {
            continue;
        }
        buf[n++] = c;
        io_putc(c);
    }
    buf[n] = 0;
    io_putc('\n');
}

unsigned io_seed(void)
{
    return counter;
}
