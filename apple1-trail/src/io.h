/* io.h - tiny platform layer for the trail game.
 *
 * The game only needs four things from the machine: print a character,
 * read a line of text, a source of timing noise for the random number
 * generator, and a one-time init. Each platform supplies its own file:
 *
 *   io_apple1.c  real Apple-1 (keyboard PIA at $D010/$D011, WozMon ECHO)
 *   io_host.c    modern PC (gcc) and the cc65 sim6502 simulator, for testing
 */
#ifndef IO_H
#define IO_H

void io_init(void);
void io_putc(char c);                         /* '\n' starts a new line   */
void io_readline(char *buf, unsigned char max); /* upper-cased, no newline */
unsigned io_seed(void);                       /* changes between keypresses */

#endif
