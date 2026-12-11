#!/usr/bin/env python3
"""Set the dino's clock to this computer's local time over USB serial.

Usage:  python3 tools/set_clock.py [PORT]
PORT defaults to the first /dev/ttyACM* (Linux) or /dev/cu.usbmodem* (macOS).
On Windows pass the COM port (e.g. COM5); this needs pyserial (pip install pyserial).
"""
import datetime
import glob
import sys
import time


def find_port():
    ports = sorted(glob.glob("/dev/ttyACM*") + glob.glob("/dev/cu.usbmodem*"))
    if not ports:
        sys.exit("No board found. Plug it in (without holding BOOT) or pass the port name.")
    return ports[0]


def main():
    port = sys.argv[1] if len(sys.argv) > 1 else find_port()
    try:
        import serial  # pyserial
    except ImportError:
        serial = None
    # send just before a full second so the clock is as close as possible
    time.sleep(1 - (time.time() % 1))
    line = datetime.datetime.now().strftime("T %Y-%m-%d %H:%M:%S\n").encode()
    if serial:
        with serial.Serial(port, 115200, timeout=2) as s:
            s.write(line)
            print(s.readline().decode(errors="replace").strip() or "sent " + line.decode().strip())
    else:
        with open(port, "wb", buffering=0) as f:
            f.write(line)
        print("sent " + line.decode().strip())


if __name__ == "__main__":
    main()
