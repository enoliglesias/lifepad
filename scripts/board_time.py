#!/usr/bin/env python3
"""Sets the board's clock to this computer's local time over the USB cable.

    python scripts/board_time.py COM3

The board must run firmware with the USB link (knowledge/architecture/firmware.md, USB link) and nothing else may
hold the port (close idf.py monitor). The board is not reset: DTR and RTS stay low. Needs pyserial, which ESP-IDF's
Python has.
"""
import argparse
import datetime
import sys
import time

import serial

TIMEOUT_S = 5


def read_line(port, deadline):
    """The next line from the board (log lines included), without its line end; None after the deadline."""
    line = bytearray()
    while time.time() < deadline:
        c = port.read(1)
        if not c:
            continue
        if c == b"\n":
            return bytes(line).rstrip(b"\r")
        line += c
    return None


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("port", help="the board's COM port, such as COM3 or /dev/ttyACM0")
    args = parser.parse_args()

    port = serial.Serial()
    port.port, port.baudrate, port.timeout = args.port, 115200, 0.2
    port.dtr = False
    port.rts = False
    port.open()
    port.reset_input_buffer()
    now = datetime.datetime.now().strftime("%Y-%m-%d %H:%M:%S")
    port.write(f"lifepad time {now}\n".encode("ascii"))
    deadline = time.time() + TIMEOUT_S
    while True:
        line = read_line(port, deadline)
        if line is None:
            sys.exit("No answer from the board: is the firmware recent and the port free?")
        if line.startswith(b"LPTIME "):
            break
    port.close()
    if line != b"LPTIME OK":
        sys.exit(f"The board answered {line.decode(errors='replace')}")
    print(f"Clock set to {now}")


if __name__ == "__main__":
    main()
