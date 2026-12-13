/* io_host.c - stdin/stdout version of the platform layer.
 *
 * Used for two test builds:
 *   - gcc on a modern machine (make host)
 *   - cc65 for the sim6502 simulator (make sim), which runs the real
 *     6502 code under sim65
 * When input is piped in (not a terminal), typed lines are echoed so a
 * test transcript reads like a real session. TRAIL_SEED fixes the random
 * seed for repeatable gcc runs.
 */
#include <stdio.h>
#include <stdlib.h>
#include "io.h"

#ifndef __CC65__
#include <time.h>
#include <unistd.h>
#endif

static unsigned seed = 12345u;
static unsigned char echo_input = 1;

void io_init(void)
{
#ifndef __CC65__
    const char *s = getenv("TRAIL_SEED");
    seed = s ? (unsigned)atoi(s) : (unsigned)time(0);
    echo_input = !isatty(0);
#endif
}

void io_putc(char c)
{
    if (c >= 'a' && c <= 'z') {
        c -= 32;
    }
    putchar(c);
}

void io_readline(char *buf, unsigned char max)
{
    unsigned char n = 0;
    int c;
    fflush(stdout);
    for (;;) {
        c = getchar();
        if (c == EOF) {
            putchar('\n');
            exit(0);
        }
        if (c == '\n') {
            break;
        }
        if (c >= 'a' && c <= 'z') {
            c -= 32;
        }
        if (c >= ' ' && n < max) {
            buf[n++] = (char)c;
        }
    }
    buf[n] = 0;
    if (echo_input) {
        fputs(buf, stdout);
        putchar('\n');
    }
}

unsigned io_seed(void)
{
    seed = seed * 25173u + 13849u;
    return seed;
}
