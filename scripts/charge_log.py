#!/usr/bin/env python3
"""Measure a LiPo cell while the calculator charges it over USB.

    scripts/charge_log.py                       start a log, showing progress
    scripts/charge_log.py --cell 2500           with percent and time left
    scripts/charge_log.py --show                how the newest log is going
    scripts/charge_log.py --append FILE         carry on with a log

Run the cell down to the low-battery warning first (about 3.6 V), then plug
the board into the Mac and start this: the mAh put back are the cell's usable
capacity. It reads the charger every few seconds (the console's bq command),
adds the charge current up, and stops when the charger says it's done, about
5 to 6 hours for 2000-2500 mAh at 512 mA. Ctrl-C stops it early; nothing is
lost. --show only reads the file, so it works from a second terminal.

The Mac is kept awake while it runs (not with a laptop's lid closed), and
LEFT RIGHT is pressed every 2 minutes to keep the calculator from turning
itself off: leave it on the Home screen, where that changes nothing. Expect 10-15 %: the charger reports
current in 50 mA steps. It also stops at about 256 mA, a little short of
full. Time with no readings (USB unplugged, Mac asleep) isn't counted, and is
reported. Logs go in charge-logs/, which git ignores. Standard library only.
"""
import argparse
import csv
import glob
import os
import re
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import console  # noqa: E402  (scripts/console.py)

LOGS = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "charge-logs")
PHASES = ("not charging", "pre-charge", "charging", "done")  # REG0B CHRG_STAT
KEEP_ON_S = 120   # the calculator turns off after 5 minutes without a key...
KEEP_ON = "keys LEFT RIGHT"  # ...and 2nd or ALPHA alone doesn't count as one
GAP_S = 60        # a longer hole between readings isn't counted
SETTLE_S = 60     # this long with no current, or "done": believe it
FIELDS = ("time", "volts", "mA", "phase")


def decode(reply):
    """(volts, mA, phase) from bq's register list, or None [BQ25895 REG0B, 0E, 12]."""
    regs = {int(r, 16): int(v, 16) for r, v in re.findall(r"([0-9A-F]{2})h  ([0-9A-F]{2})\b", reply)}
    if not {0x0B, 0x0E, 0x12} <= regs.keys():
        return None
    return 2.304 + (regs[0x0E] & 0x7F) * 0.020, (regs[0x12] & 0x7F) * 50, PHASES[regs[0x0B] >> 3 & 3]


def totals(rows):
    """(mAh, seconds counted, seconds missed) over (time, volts, mA, phase) rows."""
    mah = counted = missed = 0.0
    for a, b in zip(rows, rows[1:]):
        dt = b[0] - a[0]
        if dt > GAP_S:
            missed += dt
        else:
            counted += dt
            mah += (a[2] + b[2]) / 2 * dt / 3600
    return mah, counted, missed


def hm(seconds):
    return f"{int(seconds) // 3600}:{int(seconds) % 3600 // 60:02d}"


def progress(rows, cell):
    """One line: where the charge is now."""
    mah, counted, _ = totals(rows)
    _, volts, ma, phase = rows[-1]
    line = f"{hm(counted)}  {phase}  {volts:.2f} V  {ma:4d} mA  {mah:6.0f} mAh"
    if cell:
        line += f"  {100 * mah / cell:3.0f}% of {cell}"
        if ma and mah < cell and phase == "charging":
            line += f", about {hm((cell - mah) / ma * 3600)} left"
    return line


def summary(rows, cell):
    mah, counted, missed = totals(rows)
    out = [progress(rows, cell),
           f"started {time.strftime('%b %d %H:%M', time.localtime(rows[0][0]))} at {rows[0][1]:.2f} V, "
           f"last reading {time.strftime('%b %d %H:%M:%S', time.localtime(rows[-1][0]))}"]
    if missed:
        out.append(f"{hm(missed)} without readings: if it was charging then, the real total is higher")
    if rows[0][1] > 3.8:
        out.append("the cell wasn't empty at the start: this is the charge added, not its capacity")
    if rows[-1][3] == "done":
        out.append(f"RESULT: {mah:.0f} mAh put in over {hm(counted)} (expect 10-15 % either way)")
    return "\n".join(out)


def load(path):
    with open(path, newline="") as f:
        return [(float(r["time"]), float(r["volts"]), int(r["mA"]), r["phase"])
                for r in csv.DictReader(f) if r["phase"] in PHASES]  # skips a half-written last line


def newest():
    logs = sorted(glob.glob(os.path.join(LOGS, "charge-*.csv")), key=os.path.getmtime)
    if not logs:
        sys.exit("no logs in charge-logs/ yet")
    return logs[-1]


def ask(fd, command):
    """The console's reply, or None if the board has gone."""
    try:
        os.write(fd, (command + "\r").encode())
    except OSError:
        return None
    return console.read_until(fd, "\r\n> ", 3.0)


def connect(port):
    """An open console, waiting for the board if it isn't there."""
    told = False
    while True:
        ports = [port] if port else glob.glob("/dev/cu.usbmodem*")
        if len(ports) > 1:
            sys.exit("more than one /dev/cu.usbmodem*: give the board's with -p")
        try:
            if ports:
                fd = console.open_port(ports[0])
                console.read_until(fd, "\r\n> ", 1.0)  # the banner
                if ask(fd, "") is not None:
                    return fd
                os.close(fd)
        except OSError:
            pass
        if not told:
            print("\nwaiting for the board (plug it in, press ON; is another program using its port?)", flush=True)
            told = True
        time.sleep(2)


def log(port, path, cell, every):
    rows = load(path) if os.path.exists(path) else []
    new_file = not rows
    fd, last_key, first, last_flow, done_since = connect(port), 0.0, len(rows), time.time(), None
    print(f"logging to {os.path.relpath(path)}; Ctrl-C stops", flush=True)
    with open(path, "a", newline="") as f:
        out = csv.writer(f)
        if new_file and f.tell() == 0:
            out.writerow(FIELDS)
        while True:
            now = time.time()
            reply = ask(fd, "bq")
            if reply is not None and now - last_key >= KEEP_ON_S:
                reply = reply if ask(fd, KEEP_ON) is not None else None
                last_key = now
            if reply is None:
                os.close(fd)
                fd, last_key = connect(port), 0.0
                last_flow, done_since = time.time(), None
                continue
            got = decode(reply)
            if got:
                rows.append((now, *got))
                out.writerow((f"{now:.1f}", f"{got[0]:.3f}", got[1], got[2]))
                f.flush()
                line = progress(rows, cell)
                print(f"\r{line}\033[K" if sys.stdout.isatty() else line, end="" if sys.stdout.isatty() else "\n",
                      flush=True)
                if got[1]:
                    last_flow = now
                done_since = (done_since or now) if got[2] == "done" else None
                if done_since and now - done_since >= SETTLE_S and any(r[2] for r in rows[first:]):
                    return rows
                if not any(r[2] for r in rows[first:]) and now - last_flow >= SETTLE_S:
                    sys.exit("\nno charge current for a minute: is a cell connected, and is it already full?")
            time.sleep(max(0.0, every - (time.time() - now)))


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("-p", "--port", help="the board's port (default: the only /dev/cu.usbmodem*)")
    p.add_argument("--cell", type=int, metavar="MAH", help="the cell's rated mAh, for percent and time left")
    p.add_argument("--every", type=float, default=5.0, metavar="S", help="seconds between readings (default 5)")
    g = p.add_mutually_exclusive_group()
    g.add_argument("--show", nargs="?", const="", metavar="FILE", help="how a log is going (default: the newest)")
    g.add_argument("--append", metavar="FILE", help="carry on with this log")
    a = p.parse_args()
    if not 0 < a.every <= GAP_S / 2:
        p.error(f"--every: up to {GAP_S // 2} seconds")

    path = a.show or a.append
    if path and not os.path.exists(path):
        sys.exit(f"no such log: {path}")
    if a.show is not None:
        path = path or newest()
        rows = load(path)
        print(os.path.relpath(path))
        print(summary(rows, a.cell) if rows else "no readings yet")
        return

    if not path:
        os.makedirs(LOGS, exist_ok=True)
        path = os.path.join(LOGS, time.strftime("charge-%Y%m%d-%H%M%S.csv"))
    try:  # macOS: no sleep while this runs
        subprocess.Popen(["caffeinate", "-i", "-w", str(os.getpid())])
    except FileNotFoundError:
        print("caffeinate not found: keep the computer awake yourself")
    try:
        log(a.port, path, a.cell, a.every)
    except KeyboardInterrupt:
        pass
    rows = load(path) if os.path.exists(path) else []
    print("\n" + (summary(rows, a.cell) if rows else "no readings"))


if __name__ == "__main__":
    main()
