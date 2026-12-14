# Serial Sender

A small desktop app for sending programs to a Replica 1 Plus over its USB
serial port. It types the program into WozMon as hex, checks that every
byte arrived correctly, and then starts it. It works with any raw 6502
binary, including the Trail to Oregon game (`../apple1-trail/dist/trail.bin`).

## Setup

You need Python 3 with Tk, and pyserial.

```
cd serial
pip3 install -r requirements.txt
```

- **Mac:** Python from python.org already includes Tk. If you use Homebrew's
  Python, also run `brew install python-tk`.
- **Windows:** the python.org installer includes Tk.
- **Linux:** install your distribution's Tk package for Python, for example
  `sudo apt install python3-tk`.

## Using it

1. Plug in the Replica 1 Plus and close any terminal program that is using
   its serial port.
2. Start the app:
   ```
   python3 serial_sender.py
   ```
3. Pick the serial port. Click Refresh if you plugged the Replica in after
   starting the app.
   - **Mac:** `/dev/cu.usbserial-...`. Use the `cu.` port, not the `tty.`
     one, which can hang.
   - **Windows:** a `COM` port, such as `COM8`.
   - **Linux:** usually `/dev/ttyUSB0`.
4. Pick the program file (a `.bin` file, not the `.txt` hex dump).
5. Press RESET on the Replica so the WozMon `\` prompt shows.
6. Click Send.

While it runs, the Replica's screen fills with lines of hex. That is
WozMon's normal reply to each line and to the read-back check, not an error.
Sending the 13.5K game takes several minutes at 9600 baud, plus a minute or
two for the check.

## How it avoids garbled programs

WozMon can only take one character at a time, and it loses any character
that arrives while it is busy. A single lost character, often a space
between two hex bytes, shifts every byte after it. The program then still
starts but prints garbage. To prevent that, Serial Sender:

1. sends one character, then waits until the Replica echoes that same
   character back before sending the next;
2. after each line, waits until WozMon has finished printing its reply;
3. reads the whole program back from the Replica's memory with WozMon's
   `AAAA.BBBB` command and compares it with the file;
4. re-sends any lines that came out wrong, up to 3 times, and checks again.

The program is only started once every byte matches.

## Settings

| Setting | Default | What it does |
| --- | --- | --- |
| Baud rate | 9600 | The Replica 1 Plus uses 9600, 8N1, no flow control. |
| Load address | 0280 | Where the program goes in memory, in hex. |
| Bytes per line | 16 | Bytes in each WozMon line (1 to 32). |
| Line delay | 200 ms | How long the Replica must be quiet before the next line is sent. |
| Echo timeout | 1000 ms | How long to wait for each character's echo. |
| Char delay | 50 ms | Fixed delay per character, used only when "Wait for echo" is off. |
| Wait for echo | on | Off sends with fixed delays instead, as the Replica manual describes. |
| Check bytes after sending | on | Reads the program back and fixes bad lines. |
| Run when done | on | Starts the program with `0280R` after loading. |

## Troubleshooting

- **No ports listed:** check the USB cable and click Refresh. Older versions
  of macOS may need the FTDI USB-serial driver from ftdichip.com.
- **"Couldn't open" the port:** another program, such as a terminal, is using
  it. Close that program and try again.
- **The check keeps failing:** raise the line delay to 400 ms or more, or
  turn off "Wait for echo".
- **After you cancel:** press RESET on the Replica before sending again.

## Files

- `serial_sender.py` - the Serial Sender window
- `transfer.py` - the transfer itself (no window code)
- `requirements.txt` - Python packages needed (pyserial)
