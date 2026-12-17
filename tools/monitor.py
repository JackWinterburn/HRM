#!/usr/bin/env python3
"""Live heart rate in your terminal.

    pip install pyserial
    python tools/monitor.py /dev/cu.usbserial-XXXX     (ls /dev/cu.* to find it)
"""
import json
import sys

import serial

BARS = " ▁▂▃▄▅▆▇█"
WIDTH = 60


def main(port):
    wave, bpm, finger = [], 0.0, False
    with serial.Serial(port, 921600, timeout=1) as link:
        for line in link:
            try:
                msg = json.loads(line)
            except ValueError:
                continue  # boot chatter or a half-received line
            bpm = msg.get("bpm", bpm)
            finger = msg.get("finger", finger)
            if "ir" in msg and msg["t"] % 40 == 0:  # every 4th sample: 60 bars ≈ 2.4 s
                wave = (wave + [-msg["ir"]])[-WIDTH:]  # flip it: a heartbeat is a dip in IR
                draw(wave, bpm, finger)


def draw(wave, bpm, finger):
    lo, hi = min(wave), max(wave)
    span = (hi - lo) or 1
    trace = "".join(BARS[int((v - lo) / span * (len(BARS) - 1))] for v in wave)
    status = f"♥ {bpm:5.1f} bpm" if finger else "  place finger "
    print(f"\r{status}  {trace}", end="", flush=True)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(sys.argv[1])
