#!/usr/bin/env python3
"""serial_sender.py - Serial Sender: a small window for sending programs to a
Replica 1 Plus.

Pick the serial port and the program binary (e.g. apple1-trail/dist/trail.bin),
press RESET on the Replica so the WozMon "\\" prompt shows, then click Send.
The transfer itself lives in transfer.py.

Requires Python 3 with Tk, and pyserial:  pip install -r requirements.txt
"""
import os
import queue
import sys
import threading
import time

try:
    import tkinter as tk
    from tkinter import filedialog, messagebox, ttk
except ImportError:
    sys.exit("Tk is not available in this Python. On macOS with Homebrew, run:\n"
             "  brew install python-tk\n"
             "or install Python from python.org, which includes Tk.")
try:
    import transfer
except ImportError as e:
    if "serial" in str(e):
        sys.exit("pyserial is not installed. Run:  pip install -r requirements.txt")
    raise

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_BIN = os.path.normpath(os.path.join(HERE, "..", "apple1-trail", "dist", "trail.bin"))
BAUDS = ("1200", "2400", "4800", "9600", "19200", "38400", "57600", "115200")


class App(tk.Tk):
    def __init__(self):
        super().__init__()
        self.title("Serial Sender")
        self.minsize(560, 480)
        self.events = queue.Queue()     # worker thread -> UI
        self.cancel = threading.Event()
        self.worker = None
        self.stage_start = {}

        self.port = tk.StringVar()
        self.file = tk.StringVar(value=DEFAULT_BIN if os.path.exists(DEFAULT_BIN) else "")
        self.baud = tk.StringVar(value="9600")
        self.addr = tk.StringVar(value="0280")
        self.per_line = tk.IntVar(value=16)
        self.use_echo = tk.BooleanVar(value=True)
        self.echo_timeout = tk.IntVar(value=1000)
        self.char_delay = tk.IntVar(value=50)
        self.line_delay = tk.IntVar(value=200)
        self.verify = tk.BooleanVar(value=True)
        self.run_after = tk.BooleanVar(value=True)
        self.status = tk.StringVar(value="Ready.")

        self._build()
        self.refresh_ports()
        self.protocol("WM_DELETE_WINDOW", self.on_close)
        self.after(100, self.poll)

    # --- layout --------------------------------------------------------

    def _build(self):
        pad = dict(padx=8, pady=4)
        root = ttk.Frame(self, padding=10)
        root.pack(fill="both", expand=True)
        root.columnconfigure(1, weight=1)

        ttk.Label(root, text="Serial port").grid(row=0, column=0, sticky="w", **pad)
        self.port_box = ttk.Combobox(root, textvariable=self.port)
        self.port_box.grid(row=0, column=1, sticky="ew", **pad)
        ttk.Button(root, text="Refresh", command=self.refresh_ports).grid(row=0, column=2, **pad)
        self.port_hint = ttk.Label(root, foreground="gray")
        self.port_hint.grid(row=1, column=1, columnspan=2, sticky="w", padx=8)

        ttk.Label(root, text="Program file").grid(row=2, column=0, sticky="w", **pad)
        ttk.Entry(root, textvariable=self.file).grid(row=2, column=1, sticky="ew", **pad)
        ttk.Button(root, text="Browse...", command=self.browse).grid(row=2, column=2, **pad)

        opts = ttk.LabelFrame(root, text="Settings", padding=8)
        opts.grid(row=3, column=0, columnspan=3, sticky="ew", **pad)
        for c in (1, 3):
            opts.columnconfigure(c, weight=1)

        def field(r, c, label, widget):
            ttk.Label(opts, text=label).grid(row=r, column=c, sticky="w", padx=4, pady=2)
            widget.grid(row=r, column=c + 1, sticky="w", padx=4, pady=2)

        field(0, 0, "Baud rate", ttk.Combobox(opts, textvariable=self.baud, values=BAUDS, width=8))
        field(0, 2, "Load address ($)", ttk.Entry(opts, textvariable=self.addr, width=8))
        field(1, 0, "Bytes per line", ttk.Spinbox(opts, from_=1, to=32, textvariable=self.per_line, width=6))
        field(1, 2, "Line delay (ms)", ttk.Spinbox(opts, from_=0, to=5000, increment=50,
                                                   textvariable=self.line_delay, width=6))
        field(2, 0, "Echo timeout (ms)", ttk.Spinbox(opts, from_=50, to=10000, increment=50,
                                                     textvariable=self.echo_timeout, width=6))
        self.char_delay_box = ttk.Spinbox(opts, from_=0, to=1000, increment=10,
                                          textvariable=self.char_delay, width=6)
        field(2, 2, "Char delay (ms)", self.char_delay_box)

        checks = ttk.Frame(opts)
        checks.grid(row=3, column=0, columnspan=4, sticky="w", pady=(6, 0))
        ttk.Checkbutton(checks, text="Wait for echo", variable=self.use_echo,
                        command=self._sync_widgets).pack(side="left", padx=4)
        ttk.Checkbutton(checks, text="Check bytes after sending",
                        variable=self.verify).pack(side="left", padx=4)
        ttk.Checkbutton(checks, text="Run when done",
                        variable=self.run_after).pack(side="left", padx=4)

        ttk.Label(root, text='Press RESET on the Replica so the "\\" prompt shows, then click Send.',
                  foreground="gray").grid(row=4, column=0, columnspan=3, sticky="w", **pad)

        buttons = ttk.Frame(root)
        buttons.grid(row=5, column=0, columnspan=3, sticky="ew", **pad)
        self.send_btn = ttk.Button(buttons, text="Send", command=self.start)
        self.send_btn.pack(side="left")
        self.cancel_btn = ttk.Button(buttons, text="Cancel", command=self.stop, state="disabled")
        self.cancel_btn.pack(side="left", padx=8)

        self.bar = ttk.Progressbar(root, maximum=1000)
        self.bar.grid(row=6, column=0, columnspan=3, sticky="ew", **pad)
        ttk.Label(root, textvariable=self.status).grid(row=7, column=0, columnspan=3, sticky="w", **pad)

        logf = ttk.Frame(root)
        logf.grid(row=8, column=0, columnspan=3, sticky="nsew", **pad)
        root.rowconfigure(8, weight=1)
        self.log_box = tk.Text(logf, height=8, wrap="word", state="disabled")
        sb = ttk.Scrollbar(logf, command=self.log_box.yview)
        self.log_box.configure(yscrollcommand=sb.set)
        self.log_box.pack(side="left", fill="both", expand=True)
        sb.pack(side="right", fill="y")

        self._sync_widgets()

    def _sync_widgets(self):
        self.char_delay_box.configure(state="disabled" if self.use_echo.get() else "normal")

    # --- actions -------------------------------------------------------

    def refresh_ports(self):
        try:
            ports = transfer.list_ports()
        except Exception as e:  # list_ports can fail on odd systems
            ports = []
            self.log("Couldn't list serial ports: %s" % e)
        devices = [d for d, _ in ports]
        self.port_box["values"] = devices
        # On a Mac, prefer the cu.usbserial port; tty.* ports can hang.
        best = next((d for d in devices if "usbserial" in d and "/cu." in d), None) \
            or next((d for d in devices if "usb" in d.lower()), None)
        if self.port.get() not in devices:
            self.port.set(best or (devices[0] if devices else ""))
        self.port_hint.configure(
            text="%d port(s) found. The Replica usually shows up as usbserial." % len(devices)
            if devices else "No serial ports found. Plug in the Replica and click Refresh.")

    def browse(self):
        start = os.path.dirname(self.file.get()) or HERE
        path = filedialog.askopenfilename(
            title="Choose the program binary", initialdir=start,
            filetypes=[("Binary files", "*.bin"), ("All files", "*")])
        if path:
            self.file.set(path)

    def log(self, text):
        self.log_box.configure(state="normal")
        self.log_box.insert("end", text + "\n")
        self.log_box.see("end")
        self.log_box.configure(state="disabled")

    def _settings(self):
        port = self.port.get().strip()
        if not port:
            raise transfer.TransferError("Choose a serial port.")
        try:
            addr = int(self.addr.get().strip().lstrip("$"), 16)
        except ValueError:
            raise transfer.TransferError("The load address must be hex, like 0280.")
        try:
            return transfer.Settings(
                port=port, addr=addr, baud=int(self.baud.get()),
                bytes_per_line=int(self.per_line.get()),
                use_echo=self.use_echo.get(),
                echo_timeout_ms=float(self.echo_timeout.get()),
                char_delay_ms=float(self.char_delay.get()),
                line_delay_ms=float(self.line_delay.get()),
                verify=self.verify.get(), run=self.run_after.get())
        except (ValueError, tk.TclError):
            raise transfer.TransferError("Settings must be whole numbers.")

    def start(self):
        try:
            settings = self._settings()
            path = os.path.expanduser(self.file.get().strip().strip("'\""))
            if not path:
                raise transfer.TransferError("Choose the program file.")
            data = transfer.check_binary(path)
            job = transfer.Transfer(settings, data,
                                    log=lambda t: self.events.put(("log", t)),
                                    progress=lambda *a: self.events.put(("progress", a)),
                                    cancel_event=self.cancel)
        except transfer.TransferError as e:
            messagebox.showerror("Can't send", str(e))
            return
        self.cancel.clear()
        self.stage_start = {}
        self.bar["value"] = 0
        self._busy(True)
        self.status.set("Connecting...")
        self.worker = threading.Thread(target=self._work, args=(job,), daemon=True)
        self.worker.start()

    def _work(self, job):
        try:
            job.run()
            self.events.put(("done", None))
        except transfer.Cancelled:
            self.events.put(("cancelled", None))
        except transfer.TransferError as e:
            self.events.put(("error", str(e)))
        except Exception as e:  # show anything unexpected instead of dying silently
            self.events.put(("error", "Unexpected error: %r" % e))

    def stop(self):
        self.cancel.set()
        self.status.set("Cancelling...")
        self.cancel_btn.configure(state="disabled")

    def _busy(self, busy):
        self.send_btn.configure(state="disabled" if busy else "normal")
        self.cancel_btn.configure(state="normal" if busy else "disabled")

    def poll(self):
        """Apply updates from the worker thread (Tk isn't thread-safe)."""
        try:
            while True:
                kind, arg = self.events.get_nowait()
                if kind == "log":
                    self.log(arg)
                elif kind == "progress":
                    self._progress(*arg)
                elif kind == "done":
                    self._busy(False)
                    self.bar["value"] = 1000
                    self.status.set("Done.")
                elif kind == "cancelled":
                    self._busy(False)
                    self.status.set("Cancelled. Press RESET on the Replica before sending again.")
                    self.log("Cancelled.")
                elif kind == "error":
                    self._busy(False)
                    self.status.set("Failed.")
                    self.log(arg)
                    messagebox.showerror("Transfer failed", arg)
        except queue.Empty:
            pass
        self.after(100, self.poll)

    def _progress(self, stage, done, total):
        now = time.time()
        if done == 1 or stage not in self.stage_start:
            self.stage_start[stage] = now
        start = self.stage_start[stage]
        frac = done / total
        self.bar["value"] = frac * 1000
        left = (now - start) / frac - (now - start) if frac else 0
        self.status.set("%s: %d of %d lines (%d%%), about %d:%02d left"
                        % (stage, done, total, frac * 100, left // 60, left % 60)
                        if stage == "Sending" else
                        "%s: block %d of %d (%d%%), about %d:%02d left"
                        % (stage, done, total, frac * 100, left // 60, left % 60))

    def on_close(self):
        if self.worker and self.worker.is_alive():
            if not messagebox.askyesno("Transfer running", "A transfer is running. Stop it and quit?"):
                return
            self.cancel.set()
            self.worker.join(timeout=2)
        self.destroy()


if __name__ == "__main__":
    App().mainloop()
