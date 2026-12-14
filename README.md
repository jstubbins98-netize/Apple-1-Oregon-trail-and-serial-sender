# Trail to Oregon for the Apple-1, and Serial Sender

This project has two parts:

| Folder | What it is |
| --- | --- |
| [`apple1-trail/`](apple1-trail/README.md) | **Trail to Oregon**, a text-only wagon-trail survival game written in C for the Apple-1 |
| [`serial/`](serial/README.md) | **Serial Sender**, a desktop app that sends programs to a Replica 1 Plus over USB serial |

Each folder has its own README with full details.

## Trail to Oregon

A wagon-trail game for the Apple-1 with no pictures and no hunting. The trip
is about 10 in-game days and 240 miles long. You choose your
background, name your party, buy supplies, and then manage pace, rations,
rivers, forts, illness and accidents on the way west. Your land claim lapses
after 12 days.

- Needs an Apple-1, replica or emulator with at least 16K of RAM and WozMon.
- The program is about 13.5K and loads and runs at `$0280`.
- Ready-to-use files are in `apple1-trail/dist/`:
  - `trail.bin` is the raw binary.
  - `trail.woz.txt` is a WozMon hex dump you can paste into a terminal or
    emulator.

To rebuild it, you need [cc65](https://cc65.github.io/) and Node.js:

```
cd apple1-trail
make          # Apple-1 build, copied to dist/
make host     # play it on this computer: build/trail-host
```

See [`apple1-trail/README.md`](apple1-trail/README.md) for how to play,
memory requirements, and testing tools.

## Serial Sender

A small Python desktop app that types a program into WozMon over the
Replica 1 Plus USB serial port (9600 baud, 8N1). It checks every byte by
reading the program back from the Replica's memory, re-sends anything that
came out wrong, and then starts the program.

```
cd serial
pip3 install -r requirements.txt
python3 serial_sender.py
```

It needs Python 3 with Tk. On a Mac with Homebrew Python, also run
`brew install python-tk`.

See [`serial/README.md`](serial/README.md) for setup on each system,
settings, and troubleshooting.

## Putting the game on a Replica 1 Plus

1. Plug the Replica 1 Plus into your computer by USB.
2. Start Serial Sender: `cd serial && python3 serial_sender.py`.
3. Pick the serial port. On a Mac, choose the `/dev/cu.usbserial-...` port.
4. Pick `apple1-trail/dist/trail.bin` as the program file.
5. Press RESET on the Replica so the WozMon `\` prompt shows.
6. Click Send. The game starts by itself once every byte has been checked.
   Sending the full game takes several minutes.

Play on the Replica's own keyboard and screen, or open a terminal on the
same serial port at 9600 baud.

## Other folders

The `artifacts/`, `lib/` and `scripts/` folders and the pnpm files come
from the Replit workspace template. Neither the game nor Serial Sender uses
them.
