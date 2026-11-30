#!/usr/bin/env python3
"""Takes a screenshot of the board over the USB cable and saves it as a PNG.

    python scripts/board_shot.py COM3 shot.png

The board must run firmware with the USB link (knowledge/architecture/firmware.md, USB screenshots) and nothing
else may hold the port (close idf.py monitor). The board is not reset: DTR and RTS stay low. Needs pyserial, which
ESP-IDF's Python has.
"""
import argparse
import struct
import sys
import time
import zlib

import serial

COMMAND = b"lifepad shot\n"
TIMEOUT_S = 10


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


def read_exact(port, size, deadline):
    data = bytearray()
    while len(data) < size and time.time() < deadline:
        data += port.read(size - len(data))
    return bytes(data)


def to_png(width, height, rgb565):
    """A PNG (8-bit RGB) from little-endian RGB565 pixels, top-down."""
    rows = bytearray()
    for y in range(height):
        rows.append(0)  # no filter
        row = rgb565[y * width * 2:(y + 1) * width * 2]
        for (p,) in struct.iter_unpack("<H", row):
            rows += bytes((((p >> 11) & 0x1F) * 255 // 31, ((p >> 5) & 0x3F) * 255 // 63, (p & 0x1F) * 255 // 31))

    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))

    header = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(bytes(rows), 9)) + chunk(b"IEND", b"")


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("port", help="the board's COM port, such as COM3 or /dev/ttyACM0")
    parser.add_argument("out", help="the PNG to write")
    args = parser.parse_args()

    port = serial.Serial()
    port.port, port.baudrate, port.timeout = args.port, 115200, 0.2
    port.dtr = False
    port.rts = False
    port.open()
    port.reset_input_buffer()
    port.write(COMMAND)
    deadline = time.time() + TIMEOUT_S
    while True:
        line = read_line(port, deadline)
        if line is None:
            sys.exit("No answer from the board: is the firmware recent and the port free?")
        if line.startswith(b"LPSHOT "):
            break
    fields = line.split()
    if len(fields) != 5 or fields[3] != b"RGB565":
        sys.exit(f"The board answered {line.decode(errors='replace')}")
    width, height, size = int(fields[1]), int(fields[2]), int(fields[4])
    pixels = read_exact(port, size, deadline)
    if len(pixels) != size:
        sys.exit(f"Only {len(pixels)} of {size} bytes arrived")
    end = read_line(port, deadline)
    if end == b"":
        end = read_line(port, deadline)
    if end is None or not end.startswith(b"LPSHOT END "):
        sys.exit("The answer did not end as expected")
    if int(end.split()[2], 16) != zlib.crc32(pixels):
        sys.exit("The pixels arrived damaged (CRC mismatch); try again")
    port.close()
    with open(args.out, "wb") as f:
        f.write(to_png(width, height, pixels))
    print(f"{args.out}: {width}x{height}")


if __name__ == "__main__":
    main()
