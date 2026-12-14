"""transfer.py - send a binary to a Replica 1 Plus through WozMon over serial.

The program is typed into WozMon as hex ("0280: D8 A2 FF ..."), then started
with "280R". The Replica 1 Plus serial port runs at 9600 baud, 8N1, with no
flow control.

WozMon can only take one character at a time; anything sent while it is busy
is lost. A single lost character (often a space) shifts every byte after it,
and the program then prints garbage. To prevent that, the transfer:

  1. sends one character, then waits until the Replica echoes that same
     character back before sending the next;
  2. after each line, waits until WozMon has finished printing its reply;
  3. reads the whole program back from the Replica's memory, compares it
     with the file, and re-sends any lines that came out wrong.

The program is only started once every byte matches.

This module has no user interface. The Serial Sender app (serial_sender.py) runs
`Transfer.run()` on a worker thread and receives updates via callbacks.
"""
import re
import time
from dataclasses import dataclass

import serial
import serial.tools.list_ports

DUMP_LINE = re.compile(r"([0-9A-F]{4}):((?: [0-9A-F]{2})+)")
VERIFY_BLOCK = 256   # bytes read back per WozMon "AAAA.BBBB" command
MAX_RETRIES = 3


class Cancelled(Exception):
    pass


class TransferError(Exception):
    pass


@dataclass
class Settings:
    port: str
    addr: int = 0x0280
    baud: int = 9600
    bytes_per_line: int = 16
    use_echo: bool = True          # False: fixed delays instead of echo waits
    echo_timeout_ms: float = 1000
    char_delay_ms: float = 50      # only used when use_echo is False
    line_delay_ms: float = 200     # silence to wait for after each line
    verify: bool = True
    run: bool = True


def list_ports():
    """[(device, description)] for every serial port on this computer."""
    return [(p.device, p.description) for p in serial.tools.list_ports.comports()]


def check_binary(path):
    """Read and sanity-check a program file. Returns its bytes."""
    if path.lower().endswith(".txt"):
        raise TransferError("That looks like the hex-dump text file. "
                            "Choose the .bin file instead.")
    try:
        with open(path, "rb") as f:
            data = f.read()
    except OSError as e:
        raise TransferError("Can't read that file: %s" % e.strerror)
    if not data:
        raise TransferError("That file is empty.")
    return data


def build_lines(data, addr, per_line):
    """WozMon store commands as (start offset, length, text)."""
    lines = []
    for i in range(0, len(data), per_line):
        chunk = data[i:i + per_line]
        text = "%04X: %s" % (addr + i, " ".join("%02X" % b for b in chunk))
        lines.append((i, len(chunk), text))
    return lines


class Transfer:
    """One upload. Callbacks:
         log(text)                     a line for the activity log
         progress(stage, done, total)  stage is "Sending" or "Checking"
       Set `cancel_event` (a threading.Event) to stop early.
    """

    def __init__(self, settings, data, log, progress, cancel_event):
        if not 1 <= settings.bytes_per_line <= 32:
            raise TransferError("Bytes per line must be 1 to 32 "
                                "(WozMon's line limit is 127 characters).")
        if settings.addr + len(data) > 0x8000:
            raise TransferError("The program doesn't fit below $8000 at that load address.")
        self.s = settings
        self.data = data
        self.log = log
        self.progress = progress
        self.cancel = cancel_event
        self.port = None
        self.missed = 0

    # --- low level -----------------------------------------------------

    def _check_cancel(self):
        if self.cancel.is_set():
            raise Cancelled()

    def drain(self, quiet):
        """Read until nothing arrives for `quiet` seconds. Returns the text."""
        got = bytearray()
        last = time.time()
        while time.time() - last < quiet:
            self._check_cancel()
            b = self.port.read(self.port.in_waiting or 1)
            if b:
                got += b
                last = time.time()
        # The Apple-1 sets bit 7 on every character; strip it.
        return bytes(c & 0x7F for c in got).decode("ascii", "replace")

    def wait_echo(self, ch):
        """Wait until `ch` comes back. Other characters are skipped."""
        want = ord(ch)
        deadline = time.time() + self.s.echo_timeout_ms / 1000.0
        while time.time() < deadline:
            b = self.port.read(1)
            if b and (b[0] & 0x7F) == want:
                return True
        self.missed += 1
        return False

    def send_line(self, line, quiet=None):
        """Type one line plus RETURN. Returns what WozMon printed afterwards."""
        self._check_cancel()
        for ch in line + "\r":
            self.port.write(ch.encode("ascii"))
            if self.s.use_echo:
                self.wait_echo(ch)
            else:
                time.sleep(self.s.char_delay_ms / 1000.0)
        q = self.s.line_delay_ms / 1000.0 if quiet is None else quiet
        return self.drain(q)

    def read_memory(self, start, end):
        """Use WozMon's "AAAA.BBBB" command to read memory. Returns {addr: byte}."""
        text = self.send_line("%04X.%04X" % (start, end),
                              quiet=max(0.5, self.s.line_delay_ms / 1000.0))
        mem = {}
        for m in DUMP_LINE.finditer(text):
            a = int(m.group(1), 16)
            for i, h in enumerate(m.group(2).split()):
                mem[a + i] = int(h, 16)
        return mem

    # --- stages --------------------------------------------------------

    def send_lines(self, lines):
        for n, (_, _, text) in enumerate(lines, 1):
            self.send_line(text)
            self.progress("Sending", n, len(lines))

    def verify(self):
        """Read the program back. Returns the set of offsets that don't match."""
        bad = set()
        blocks = range(0, len(self.data), VERIFY_BLOCK)
        for n, off in enumerate(blocks, 1):
            end = min(off + VERIFY_BLOCK, len(self.data))
            want = range(self.s.addr + off, self.s.addr + end)
            # If the read command itself lost a character, the reply is
            # incomplete; ask again rather than blaming the stored bytes.
            for _ in range(3):
                mem = self.read_memory(want[0], want[-1])
                if all(a in mem for a in want):
                    break
            for i in range(off, end):
                if mem.get(self.s.addr + i) != self.data[i]:
                    bad.add(i)
            self.progress("Checking", n, len(blocks))
        return bad

    def run(self):
        s, data = self.s, self.data
        lines = build_lines(data, s.addr, s.bytes_per_line)
        self.log("Sending %d bytes to $%04X-$%04X as %d lines on %s at %d baud."
                 % (len(data), s.addr, s.addr + len(data) - 1, len(lines), s.port, s.baud))
        try:
            self.port = serial.Serial(s.port, s.baud, bytesize=8, parity="N", stopbits=1,
                                      timeout=0.05, xonxoff=False, rtscts=False)
        except serial.SerialException as e:
            raise TransferError("Couldn't open %s: %s" % (s.port, e))
        try:
            time.sleep(0.5)
            self.port.reset_input_buffer()
            self.send_line("")  # a blank line puts WozMon on a fresh prompt

            self.send_lines(lines)
            if self.missed and s.use_echo:
                self.log("Note: %d characters were not echoed back in time." % self.missed)

            if s.verify:
                for attempt in range(MAX_RETRIES + 1):
                    self.log("Reading the program back to check it...")
                    bad = self.verify()
                    if not bad:
                        self.log("All %d bytes match the file." % len(data))
                        break
                    if attempt == MAX_RETRIES:
                        raise TransferError(
                            "%d bytes are still wrong after %d retries, so the program "
                            "was not started. Try a longer line delay, or turn off "
                            "\"Wait for echo\"." % (len(bad), MAX_RETRIES))
                    redo = [l for l in lines
                            if any(o in bad for o in range(l[0], l[0] + l[1]))]
                    self.log("%d bytes came out wrong. Re-sending %d lines."
                             % (len(bad), len(redo)))
                    self.send_lines(redo)

            if s.run:
                try:
                    self.send_line("%XR" % s.addr, quiet=0.1)
                except serial.SerialException:
                    pass  # the program is already running; a hiccup now doesn't matter
                self.log("Started. The program is running on the Replica 1.")
            else:
                self.log("Loaded. Type %XR at the WozMon prompt to start." % s.addr)
        except serial.SerialException as e:
            raise TransferError("Serial error: %s" % e)
        finally:
            self.port.close()
