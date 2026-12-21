#!/usr/bin/env python3
"""WiModem-compatible Hayes modem emulator for Lynx64 testing.

Creates a PTY (or uses an existing serial device), speaks the small Hayes
AT subset used by Lynx64, and bridges data mode to a real TCP connection.
For example, to test a 9600-baud C64 build under VICE:

    python3 tools/wimodem_emulator.py --baud 9600 --link /tmp/wimodem-pty
    python3 -m http.server 8080 --bind 127.0.0.1

    x64sc -default -autostartprgmode 1 -autostart build/lynx64-auto.prg \
        +sound -sounddev dummy \
        -userportdevice 2 -rsuserdev 0 -rsuserup9600 -rsuserbaud 9600 \
        -rsdev1 "$(cat /tmp/wimodem-pty)" -rsdev1baud 9600

The C64 must select the same baud rate (4800 is the compiled default;
9600 is selectable) and VICE's -rsuserbaud/-rsdev1baud must match it as well.
"""

import argparse
import os
import pty
import selectors
import signal
import socket
import sys
import termios
import time
import tty


class WiModemEmulator:
    def __init__(self, args):
        self.args = args
        self.baud = args.baud
        self.echo = not args.no_echo
        self.mode = "cmd"
        self.command = bytearray()
        self.serial_tx = bytearray()
        self.net_tx = bytearray()
        self.sock = None
        self.pending_plus = 0
        self.plus_time = 0.0
        self.escape_deadline = 0.0
        self.last_data_time = 0.0
        self.running = True
        self.selector = selectors.DefaultSelector()
        self.log_file = open(args.log, "a", buffering=1) if args.log else None
        self.master = None
        self.slave = None
        self.link_path = None
        self._open_serial()
        self._register_serial()

    def log(self, message):
        if self.log_file is not None:
            now = time.strftime("%H:%M:%S")
            self.log_file.write("%s %s\n" % (now, message))

    def _open_serial(self):
        if self.args.device:
            self.serial_fd = os.open(self.args.device,
                                     os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
            if os.isatty(self.serial_fd):
                tty.setraw(self.serial_fd)
            self.slave_path = self.args.device
        else:
            self.master, self.slave = pty.openpty()
            tty.setraw(self.master)
            tty.setraw(self.slave)
            os.set_blocking(self.master, False)
            self.serial_fd = self.master
            self.slave_path = os.ttyname(self.slave)

        if self.args.link:
            tmp = self.args.link + ".tmp"
            with open(tmp, "w") as f:
                f.write(self.slave_path + "\n")
            os.replace(tmp, self.args.link)
            self.link_path = self.args.link

        print(self.slave_path, flush=True)
        self.log("serial %s baud %d echo %s" %
                 (self.slave_path, self.baud, "on" if self.echo else "off"))

    def _register_serial(self):
        events = selectors.EVENT_READ
        if self.serial_tx:
            events |= selectors.EVENT_WRITE
        if self.serial_fd in [k.fd for k in self.selector.get_map().values()]:
            self.selector.modify(self.serial_fd, events, "serial")
        else:
            self.selector.register(self.serial_fd, events, "serial")

    def _update_serial_events(self):
        try:
            key = self.selector.get_key(self.serial_fd)
        except KeyError:
            return
        events = selectors.EVENT_READ
        if self.serial_tx:
            events |= selectors.EVENT_WRITE
        if key.events != events:
            self.selector.modify(self.serial_fd, events, "serial")

    def _register_net(self):
        if self.sock is None:
            return
        events = 0
        if self.mode == "data" and len(self.serial_tx) < self.args.buffer:
            events |= selectors.EVENT_READ
        if self.net_tx:
            events |= selectors.EVENT_WRITE
        try:
            key = self.selector.get_key(self.sock)
            if key.events != events:
                self.selector.modify(self.sock, events, "net")
        except KeyError:
            self.selector.register(self.sock, events, "net")

    def _update_net_events(self):
        self._register_net()

    def _close_sock(self):
        if self.sock is None:
            return
        try:
            self.selector.unregister(self.sock)
        except (KeyError, ValueError):
            pass
        try:
            self.sock.close()
        except OSError:
            pass
        self.sock = None
        self.net_tx.clear()

    def send_serial(self, data):
        self.serial_tx.extend(data)
        self._update_serial_events()
        self._update_net_events()

    def send_net(self, data):
        if not data:
            return
        self.net_tx.extend(data)
        self._update_net_events()

    def reply(self, line):
        self.send_serial(("\r\n" + line + "\r\n").encode("ascii"))

    def reply_ok(self):
        self.reply("OK")

    def command_echo(self, data):
        if not self.echo:
            return
        for b in data:
            if b == 13:
                self.send_serial(b"\r\n")
            elif b >= 32 or b == 9:
                self.send_serial(bytes((b,)))

    def _dial(self, target):
        target = target.strip()
        if not target:
            self.reply("NO CARRIER")
            return

        port = self.args.default_port
        host = target
        if target.startswith("["):
            end = target.find("]")
            if end > 0:
                host = target[1:end]
                rest = target[end + 1:]
                if rest.startswith(":") and rest[1:].isdigit():
                    port = int(rest[1:])
        elif ":" in target:
            maybe_host, maybe_port = target.rsplit(":", 1)
            if maybe_port.isdigit():
                host, port = maybe_host, int(maybe_port)

        self._close_sock()
        self.net_tx.clear()
        self.log("DIAL %s:%d" % (host, port))
        try:
            sock = socket.create_connection((host, port),
                                            timeout=self.args.connect_timeout)
        except (OSError, ValueError) as exc:
            self.log("DIAL FAILED %s:%d: %s" % (host, port, exc))
            self.reply("NO CARRIER")
            return

        sock.setblocking(False)
        try:
            sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        except OSError:
            pass
        self.sock = sock
        self.mode = "data"
        self.pending_plus = 0
        self.escape_deadline = 0.0
        self.last_data_time = time.monotonic()
        self._register_net()
        self.log("CONNECT %d %s:%d" % (self.baud, host, port))
        self.reply("CONNECT %d" % self.baud)

    def _remote_closed(self):
        self._close_sock()
        self.mode = "cmd"
        self.pending_plus = 0
        self.escape_deadline = 0.0
        self.command.clear()
        self.log("NO CARRIER")
        self.reply("NO CARRIER")

    def _handle_command_line(self, raw):
        try:
            line = raw.decode("ascii", "ignore").strip()
        except Exception:
            return
        if not line:
            return
        up = line.upper()
        self.log("AT %r" % line)

        if up == "ATE0":
            self.echo = False
            self.reply_ok()
            return
        if up == "ATE1":
            self.echo = True
            self.reply_ok()
            return
        if up in ("ATZ", "AT&F", "AT&F0"):
            self.echo = True
            self._close_sock()
            self.mode = "cmd"
            self.reply_ok()
            return
        if up == "AT" or up.startswith("ATS") or up.startswith("AT+") or \
                up.startswith("ATV") or up.startswith("ATX") or \
                up.startswith("ATQ") or up.startswith("ATL") or \
                up.startswith("ATM") or up.startswith("ATC") or \
                up.startswith("AT&"):
            self.reply_ok()
            return
        if up.startswith("ATI"):
            self.reply("WiModem %d emulator (Lynx64)" % self.baud)
            self.reply_ok()
            return
        if up in ("ATH", "ATH0", "ATH1"):
            self._close_sock()
            self.mode = "cmd"
            self.reply_ok()
            return
        if up == "ATO":
            if self.sock is not None:
                self.mode = "data"
                self.pending_plus = 0
                self.last_data_time = time.monotonic()
                self._register_net()
                self.reply("CONNECT %d" % self.baud)
            else:
                self.reply("NO CARRIER")
            return
        if up.startswith("ATD"):
            rest = line[3:]
            if rest[:1].upper() in ("T", "P", "W"):
                rest = rest[1:]
            if rest.startswith(" "):
                rest = rest[1:]
            self._dial(rest)
            return
        if up.startswith("AT"):
            # Accept other harmless settings commands used by terminals.
            self.reply_ok()
            return
        self.reply("ERROR")

    def _command_byte(self, b):
        self.command_echo(bytes((b,)))
        if b in (13, 10):
            line = bytes(self.command)
            self.command.clear()
            if line:
                self._handle_command_line(line)
        else:
            if len(self.command) < 128:
                self.command.append(b)
            else:
                self.command.clear()

    def _data_byte(self, b, now):
        if b == ord("+"):
            if self.pending_plus == 0:
                if now - self.last_data_time >= 1.0:
                    self.pending_plus = 1
                    self.plus_time = now
                    return
                self.send_net(b"+")
                self.last_data_time = now
                return
            if now - self.plus_time > 1.0:
                self.send_net(b"+" * self.pending_plus)
                self.pending_plus = 0
                if now - self.last_data_time >= 1.0:
                    self.pending_plus = 1
                    self.plus_time = now
                    return
            self.pending_plus += 1
            self.plus_time = now
            if self.pending_plus == 3:
                self.escape_deadline = now + 1.0
            elif self.pending_plus > 3:
                self.send_net(b"+" * self.pending_plus)
                self.pending_plus = 0
            return

        if self.pending_plus:
            self.send_net(b"+" * self.pending_plus)
            self.pending_plus = 0
        self.send_net(bytes((b,)))
        self.last_data_time = now

    def _serial_read(self):
        try:
            data = os.read(self.serial_fd, 4096)
        except BlockingIOError:
            return
        except OSError:
            self.running = False
            return
        if not data:
            return
        now = time.monotonic()
        if self.mode == "cmd":
            for b in data:
                self._command_byte(b)
        else:
            for b in data:
                self._data_byte(b, now)

    def _serial_write(self):
        if not self.serial_tx:
            return
        try:
            n = os.write(self.serial_fd, self.serial_tx[:4096])
        except BlockingIOError:
            return
        except OSError:
            self.running = False
            return
        del self.serial_tx[:n]

    def _net_read(self):
        if self.sock is None or self.mode != "data":
            return
        try:
            data = self.sock.recv(4096)
        except BlockingIOError:
            return
        except OSError:
            data = b""
        if not data:
            self._remote_closed()
            return
        self.send_serial(data)

    def _net_write(self):
        if self.sock is None or not self.net_tx:
            return
        try:
            n = self.sock.send(self.net_tx[:4096])
        except BlockingIOError:
            return
        except OSError:
            self._remote_closed()
            return
        if n == 0:
            self._remote_closed()
            return
        del self.net_tx[:n]

    def _timers(self):
        if self.mode != "data" or self.pending_plus == 0:
            return
        now = time.monotonic()
        if self.pending_plus == 3:
            if now >= self.escape_deadline:
                self.pending_plus = 0
                self.escape_deadline = 0.0
                self.mode = "cmd"
                self.command.clear()
                self._update_net_events()
                self.log("ESCAPE")
                self.reply_ok()
        elif now - self.plus_time > 1.0:
            self.send_net(b"+" * self.pending_plus)
            self.pending_plus = 0

    def run(self):
        while self.running:
            self._update_serial_events()
            self._update_net_events()
            timeout = 0.05
            if self.mode == "data" and self.pending_plus:
                deadline = (self.escape_deadline if self.pending_plus == 3
                            else self.plus_time + 1.0)
                timeout = max(0.0, min(timeout, deadline - time.monotonic()))
            try:
                events = self.selector.select(timeout)
            except (OSError, ValueError):
                continue
            for key, mask in events:
                if key.data == "serial":
                    if mask & selectors.EVENT_READ:
                        self._serial_read()
                    if mask & selectors.EVENT_WRITE:
                        self._serial_write()
                elif key.data == "net":
                    if mask & selectors.EVENT_READ:
                        self._net_read()
                    if mask & selectors.EVENT_WRITE:
                        self._net_write()
            self._timers()

    def close(self):
        self.running = False
        self._close_sock()
        try:
            self.selector.close()
        except Exception:
            pass
        for fd in (self.master, self.slave):
            if fd is not None:
                try:
                    os.close(fd)
                except OSError:
                    pass
        if self.link_path:
            try:
                os.unlink(self.link_path)
            except OSError:
                pass
        if self.log_file is not None:
            self.log("stopped")
            self.log_file.close()


def parse_args(argv):
    p = argparse.ArgumentParser(description=__doc__,
                                formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--baud", type=int, default=4800,
                   help="baud rate reported on CONNECT (default: 4800)")
    p.add_argument("--device", help="use this serial device instead of a new PTY")
    p.add_argument("--link", help="write the PTY/serial path to this file")
    p.add_argument("--log", help="append modem event log to this file")
    p.add_argument("--default-port", type=int, default=23,
                   help="TCP port when ATDT omits :port (default: 23)")
    p.add_argument("--connect-timeout", type=float, default=10.0,
                   help="TCP connect timeout in seconds (default: 10)")
    p.add_argument("--buffer", type=int, default=2048,
                   help="pause reading TCP when serial TX queue reaches this")
    p.add_argument("--no-echo", action="store_true",
                   help="start with command echo disabled")
    return p.parse_args(argv)


def main(argv=None):
    args = parse_args(sys.argv[1:] if argv is None else argv)
    emu = WiModemEmulator(args)

    def stop(_signum, _frame):
        emu.running = False

    signal.signal(signal.SIGTERM, stop)
    signal.signal(signal.SIGINT, stop)
    try:
        emu.run()
    finally:
        emu.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
