#!/usr/bin/env python3
"""Run commands on the calculator's USB console and print the replies.

    scripts/console.py info bq             # each command, then its reply
    scripts/console.py @120:"keys watch"   # @SECONDS: waits longer, printing as it comes
    scripts/console.py -p /dev/cu.usbmodem1101 info

The port defaults to the only /dev/cu.usbmodem* there is. Standard library
only (no pyserial): opening a CDC port gets no data until DTR is set, which
termios alone can't do, so it is set by ioctl. Exits 2 if the board leaves
USB (2nd then ON turns it off), keeping what it printed. Only one program
can read the port at a time: a second one gets part of each reply. Commands:
docs/TECHNICAL.md, "Console".
"""
import fcntl
import glob
import os
import select
import struct
import sys
import termios
import time

TIOCMBIS = 0x8004746C  # macOS: set modem lines
TIOCM_DTR = 0x002
REPLY_S = 1.5  # what a plain command gets to answer


def open_port(path):
    fd = os.open(path, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    a = termios.tcgetattr(fd)
    a[0] = a[1] = a[3] = 0  # raw: no input, output or line processing
    a[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
    a[4] = a[5] = termios.B115200  # ignored on USB
    termios.tcsetattr(fd, termios.TCSANOW, a)
    fcntl.ioctl(fd, TIOCMBIS, struct.pack("I", TIOCM_DTR))
    return fd


def relay(fd, seconds):
    """Print what arrives for this long. False if the port went away."""
    end = time.time() + seconds
    while time.time() < end:
        if not select.select([fd], [], [], 0.1)[0]:
            continue
        try:
            data = os.read(fd, 4096)
        except BlockingIOError:
            continue
        except OSError as e:
            print(f"\n[port lost: {e}]", flush=True)
            return False
        print(data.decode(errors="replace"), end="", flush=True)
    return True


def read_until(fd, end, seconds):
    """What arrives up to and including end, or None if it doesn't in time."""
    got, stop = "", time.time() + seconds
    while time.time() < stop:
        if select.select([fd], [], [], 0.1)[0]:
            try:
                got += os.read(fd, 4096).decode(errors="replace")
            except BlockingIOError:
                continue
            except OSError:
                return None
            if got.endswith(end):
                return got
    return None


def find_port():
    """The only /dev/cu.usbmodem* there is, or exit."""
    ports = glob.glob("/dev/cu.usbmodem*")
    if len(ports) != 1:
        sys.exit(f"found {len(ports)} /dev/cu.usbmodem* ports: give one with -p "
                 "(none: is the board on, and did macOS ask to allow it?)")
    return ports[0]


def main(argv):
    port = None
    if argv[:1] == ["-p"]:
        port, argv = argv[1], argv[2:]
    if not argv:
        sys.exit(__doc__)
    if port is None:
        port = find_port()

    fd = open_port(port)
    if not relay(fd, 1.0):  # the banner
        sys.exit(2)
    for arg in argv:
        seconds, cmd = REPLY_S, arg
        if arg.startswith("@") and ":" in arg:
            seconds, cmd = float(arg[1:arg.index(":")]), arg[arg.index(":") + 1:]
        os.write(fd, (cmd + "\r").encode())
        if not relay(fd, seconds):
            sys.exit(2)
        if cmd == "keys watch":  # any input stops it; left on, it eats the next command
            os.write(fd, b"\r")
            relay(fd, 0.3)
    print()


if __name__ == "__main__":
    main(sys.argv[1:])
