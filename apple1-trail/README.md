# Trail to Oregon for the Apple-1

A text-only wagon-trail survival game written in C for the Apple-1. It plays
like the classic trail game, with two changes: there are no pictures and no
hunting, and the trip is about 10 in-game days long.

## How to play

1. Pick who you are: a banker ($800), a carpenter ($500) or a farmer ($300).
   Poorer players have less money but earn 2x or 3x points.
2. Name your party of five and choose a month to leave (March to July).
   March is cold, and July is hot.
3. Buy oxen, food, clothing, spare parts and medicine kits.
4. Each day, pick one action: travel, check your party, change pace,
   change rations, rest, or trade.
5. On the way you pass rivers (ford, float, ferry or wait), forts with
   higher-priced stores, and landmarks. At The Dalles you either raft the
   Columbia River or pay for the slower, safer toll road.

The route is 240 miles. At a steady pace it takes about 10 days. Your land
claim lapses after 12 days. You lose if your whole party dies or you arrive
too late.

Things that can happen along the way: illness (dysentery, cholera,
measles, typhoid, fever), injuries, oxen dying, broken wagon parts, thieves,
bad water, getting lost, hail, fire, wild berries, abandoned wagons, and
shortcuts. Pace, rations, weather and clothing all affect your party's
health.

Keys: type a number or Y/N, then press RETURN. On a real Apple-1, `_` is
the rubout (backspace) key.

## Requirements

- An Apple-1, replica or emulator with **at least 16K of RAM**. The program
  is about 13.5K and loads at `$0280`. The C stack sits at the top of a 32K
  map (`$7C00`-`$7FFF`), so 32K machines such as the Replica 1 work as is.
  For a 16K machine, change `__CSTACK_TOP__` in `apple1.cfg` to `$4000`.
- WozMon in ROM. Text goes out through ECHO (`$FFEF`) and the keyboard is
  read from the PIA at `$D010`/`$D011`.

## Loading it

- `dist/trail.woz.txt` is a WozMon hex dump. Paste or send it to the
  WozMon prompt (over serial, or with your emulator's paste feature). The
  last line, `0280R`, starts the game.
- `dist/trail.bin` is the raw binary for emulators that load binaries
  directly. Load it at `$0280` and run `280R`.

When the game ends and you choose not to play again, it returns to the
WozMon prompt.

### Sending it to a Replica 1 Plus over USB

The `serial` folder (next to this `apple1-trail` folder) has a small desktop
app, `replica1_loader.py`, that types the program into WozMon over the
Replica's USB serial port (9600 baud, 8N1) and then starts it. It needs
Python 3 with Tk and pyserial. From the `serial` folder, run
`pip install -r requirements.txt`. On a Mac with Homebrew Python, also run
`brew install python-tk`; Python from python.org already includes Tk.

1. Plug in the Replica 1 Plus and close any terminal program using its port.
2. Run `python3 replica1_loader.py` from the `serial` folder.
3. Pick the serial port (on a Mac, the `/dev/cu.usbserial-...` one) and the
   program file (`apple1-trail/dist/trail.bin`).
4. Press RESET on the Replica so the WozMon `\` prompt shows, then click Send.

The app waits for the Replica to echo each character back before sending
the next one, because WozMon loses characters that arrive while it is busy.
A single lost character shifts every byte after it, and the game then prints
garbage. After sending, it reads the program back from the Replica's memory,
re-sends any lines that came out wrong, and only starts the game once every
byte matches. While it runs, the Replica's screen fills with hex: that is
WozMon's normal reply to each line and to the read-back, not an error.

If the check keeps failing, raise the line delay (default 200 ms), or turn
off "Wait for echo" to use fixed delays (50 ms per character, as the Replica
manual recommends). Untick "Run when done" to load without starting.

## Building

Needs [cc65](https://cc65.github.io/) and Node.js (for the hex-dump tool).

```
make         # Apple-1 build: build/trail.bin + build/trail.woz.txt, copied to dist/
make host    # native build to play on a modern computer: build/trail-host
make sim     # 6502 build for the cc65 simulator: sim65 build/trail.sim
```

`tools/autoplay.py` plays games automatically with a random player and
checks that no line of text is wider than 40 columns:

```
python3 tools/autoplay.py build/trail-host
STRATEGY=travel python3 tools/autoplay.py sim65 build/trail.sim
```

## Files

- `src/trail.c` - the whole game
- `src/io.h` - the small interface the game uses for keyboard and screen
- `src/io_apple1.c`, `src/io_echo.s` - Apple-1 keyboard and screen code
- `src/io_host.c` - stdin/stdout version for testing
- `src/crt0.s`, `apple1.cfg` - Apple-1 startup code and memory map
- `tools/bin2woz.js` - converts the binary into a WozMon paste file
