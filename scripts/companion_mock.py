#!/usr/bin/env python3
"""Serves companion/index.html with a fake API, to work on the companion page without the board.

    python scripts/companion_mock.py [--port 8080] [--update-error CODE] [--rolled-back VERSION] [--clock-unset]

Open http://localhost:8080/ (add ?lang=es for a pad in Spanish). The answers follow
knowledge/architecture/companion.md; what the page sends is printed here. A firmware upload is checked like the
board checks its first bytes and written nowhere; --update-error makes it fail with that answer, and --rolled-back
shows a version that did not start. The pad's clock follows this computer's until the page sets it; --clock-unset
starts it unset, as a board without a backup cell after a power cut.
"""
import argparse
import datetime
import http.server
import json
import pathlib
import random
import re
import struct
import time
import urllib.parse

ROOT = pathlib.Path(__file__).resolve().parent.parent
PAGE = ROOT / "companion" / "index.html"
STARTED = time.time()

SETTINGS = """# Lifepad settings
version=1
language=en
seat1.color=red
seat2.color=blue
seat3.color=green
seat4.color=violet
seat1.name=1
seat2.name=2
seat3.name=3
seat4.name=
layout.two=facing
layout.multi=facing
crown=name
rule.poison=off
rule.commander-damage=on
rule.damage-lowers-life=on
rule.turn-counter=on
rule.monarch=on
rule.turn-timer=on
rule.commander-tax=on
hold-step=5
brightness=70
sleep-minutes=15
dim-when-idle=on
stay-awake-in-game=off
match-play=off
sound=alerts
battery=off
name1=ANA
name2=LUIS
name3=MARTA
name4=PABLO
name5=
name6=
name7=
name8=
# end
"""

RECORDS = {
    "games": 23, "kinds": {"commander": 17, "standard": 3, "match": 3}, "first_won": 8, "game_ms": 20 * 2_460_000,
    "longest_game_ms": 4_380_000, "last": {"time": 1764460800, "kind": "commander", "winner": "MARTA"},
    "names": [
        {"name": "ANA", "played": {"commander": 16, "standard": 2, "match": 2}, "won": {"commander": 6, "standard": 1, "match": 1},
         "out": {"life": 6, "poison": 1, "commander": 3, "conceded": 1, "lost": 0},
         "beaten_by": [{"name": "MARTA", "games": 4}, {"name": "LUIS", "games": 3}], "streak": 2,
         "turn_ms": 9_120_000, "turns": 140, "longest_game_ms": 4_380_000},
        {"name": "LUIS", "played": {"commander": 16, "standard": 1, "match": 3}, "won": {"commander": 4, "standard": 0, "match": 2},
         "out": {"life": 9, "poison": 0, "commander": 2, "conceded": 2, "lost": 0},
         "beaten_by": [{"name": "ANA", "games": 5}], "streak": -1,
         "turn_ms": 7_480_000, "turns": 131, "longest_game_ms": 3_900_000},
        {"name": "MARTA", "played": {"commander": 15, "standard": 0, "match": 1}, "won": {"commander": 6, "standard": 0, "match": 0},
         "out": {"life": 5, "poison": 2, "commander": 1, "conceded": 0, "lost": 1},
         "beaten_by": [{"name": "PABLO", "games": 2}], "streak": 1,
         "turn_ms": 10_300_000, "turns": 118, "longest_game_ms": 4_100_000},
        {"name": "PABLO", "played": {"commander": 10, "standard": 0, "match": 0}, "won": {"commander": 3, "standard": 0, "match": 0},
         "out": {"life": 4, "poison": 0, "commander": 2, "conceded": 1, "lost": 0},
         "beaten_by": [{"name": "ANA", "games": 3}], "streak": 0,
         "turn_ms": 5_200_000, "turns": 77, "longest_game_ms": 3_300_000},
    ],
}

GAMES = ["﻿id;date;format;players;match_game;first;winner;winner_name;length;turn"]
for i, (date, fmt, n, w, name, length) in enumerate([
        ("2026-11-21 21:10", "commander", 4, 2, "MARTA", "1:02:11"), ("2026-11-21 22:30", "commander", 4, 0, "ANA", "0:48:30"),
        ("2026-11-27 20:05", "standard", 2, 1, "LUIS", "0:21:40"), ("2026-11-28 21:40", "commander", 3, 0, "ANA", "0:55:02"),
        ("2026-11-29 22:15", "commander", 4, 2, "MARTA", "1:13:00")], start=1):
    GAMES.append(f"{0x3a7c0000 + i * 7919:08x};{date};{fmt};{n};;1;{w + 1};{name};{length};9")
GAMES_CSV = "\r\n".join(GAMES) + "\r\n"

state = {"lang": "en", "settings": SETTINGS, "requests": 0, "update_error": None, "rolled_back": None,
         "clock_offset": 0.0,
         "log": [f"I ({i * 37}) lifepad: boot step {i}" for i in range(1, 40)]}
SLOT_SIZE = 4 * 1048576
# lp_update_check: the image header's magic byte and chip id (ESP32-S3), the app description's magic and project.
APP_DESC = 32
HEADER_SIZE = APP_DESC + 256


def app_version(head):
    """The version of an app image's first bytes, or None when they are not a Lifepad app for the ESP32-S3."""
    if len(head) < HEADER_SIZE or head[0] != 0xE9 or struct.unpack_from("<H", head, 12)[0] != 9:
        return None
    if struct.unpack_from("<I", head, APP_DESC)[0] != 0xABCD5432:
        return None
    cstr = lambda b: b.split(b"\0", 1)[0].decode("ascii", "replace")
    if cstr(head[APP_DESC + 48:APP_DESC + 80]) != "lifepad":
        return None
    return cstr(head[APP_DESC + 16:APP_DESC + 48])


SHOTS = 8


def shot_bmp(n):
    """A 480x480 RGB565 BMP like the board's screenshots: the pad's dark background with a band in a player color."""
    colors = [0x1A6DCC, 0xC5483A, 0x15803D, 0x7E22CE]
    band = colors[n % len(colors)]
    to565 = lambda rgb: ((rgb >> 19) & 0x1F) << 11 | ((rgb >> 10) & 0x3F) << 5 | ((rgb >> 3) & 0x1F)
    bg, fg = struct.pack("<H", to565(0x0C0D10)), struct.pack("<H", to565(band))
    rows = b"".join((fg if 160 <= y < 320 else bg) * 480 for y in range(480))
    header_size = 14 + 40 + 12
    file_header = struct.pack("<2sIHHI", b"BM", header_size + len(rows), 0, 0, header_size)
    info = struct.pack("<IiiHHIIiiII", 40, 480, -480, 1, 16, 3, len(rows), 2835, 2835, 0, 0)
    return file_header + info + struct.pack("<III", 0xF800, 0x07E0, 0x001F) + rows


def has_updates(version):
    """Whether `version` is LP_UPDATE_MIN_VERSION (0.3.0) or later, as lp_update_check reads it."""
    match = re.match(r"v?(\d+)\.(\d+)\.(\d+)", version)
    return match is not None and tuple(int(n) for n in match.groups()) >= (0, 3, 0)


def status():
    up = time.time() - STARTED
    tasks = [("taskLVGL", 3180, 31), ("lp_board", 1210, 0), ("lp_storage", 2950, 0), ("lp_sdcard", 3100, 0),
             ("lp_wifi", 2400, 0), ("httpd", 3900, 2), ("wifi", 3800, 4), ("tiT", 1700, 1), ("IDLE0", 900, 58), ("IDLE1", 880, 64)]
    return {
        "firmware": {"version": "0.3.0", "built": "Nov 30 2026 12:00:00", "idf": "v5.5.6", "lvgl": "9.2.2",
                     "slot": "ota_0", "app_partition": SLOT_SIZE, "sha": "3f9a1c07e2b4d815", "pending": False,
                     "rolled_back": state["rolled_back"]},
        "chip": {"model": "ESP32-S3", "revision": "0.2", "cores": 2, "mhz": 240, "flash": 16 * 1048576,
                 "psram": 8 * 1048576, "mac": "44:bd:8d:f8:15:79", "temp_c": 41.5 + random.random()},
        "running": {"uptime_s": int(up) + 5400, "reset": "power on", "clock": pad_clock()},
        "memory": {"internal": {"free": 33_100 + random.randint(-900, 900), "min": 17_800, "largest": 16_384},
                   "psram": {"free": 4_267_408, "min": 4_250_112, "largest": 4_128_768},
                   "lvgl": {"used": 463_848, "free": 522_120, "largest": 522_120, "frag": 0}},
        "tasks": [{"name": n, "priority": 1, "stack_left": s, "cpu": c} for n, s, c in tasks],
        "display": {"fps": random.randint(0, 31), "backlight": 70, "state": "awake", "touch_points": 5},
        "storage": {"used": 312, "free": 7_752, "total": 8_064, "saves": 41, "failed": 0},
        "card": {"mounted": True, "name": "SD32G", "size": 31_914_983_424, "free": 31_902_000_000, "last_write_ok": True,
                 "files": [{"name": "GAMES.CSV", "size": len(GAMES_CSV)}, {"name": "SETTINGS.TXT", "size": 512}]},
        "battery": None,
        "wifi": {"network": "Lifepad-7F3A", "channel": 6, "phones": [{"mac": "a2:..:9c", "rssi": -48}], "requests": state["requests"]},
        "game": {"format": "commander", "players": 4, "turn": 4, "active": 0, "first": 0, "monarch": 2, "extra_turns": 0,
                 "game_ms": int(up * 1000) + 1_520_000, "ended": False, "winner": None,
                 "seats": [{"name": "ANA", "color": "red", "life": 27, "poison": 0, "tax": 2, "out": None, "commander": [0, 8, 0, 0]},
                           {"name": "LUIS", "color": "blue", "life": 40, "poison": 0, "tax": 4, "out": None, "commander": [0, 0, 0, 0]},
                           {"name": "MARTA", "color": "green", "life": 33, "poison": 0, "tax": 2, "out": None, "commander": [5, 0, 0, 0]},
                           {"name": "", "color": "violet", "life": 0, "poison": 0, "tax": 0, "out": "life", "commander": [0, 15, 0, 0]}]},
    }


class Handler(http.server.BaseHTTPRequestHandler):
    def send(self, code, body=b"", ctype="text/plain; charset=utf-8"):
        if isinstance(body, str):
            body = body.encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Cache-Control", "no-store")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        state["requests"] += 1
        url = urllib.parse.urlparse(self.path)
        if url.path == "/":
            lang = urllib.parse.parse_qs(url.query).get("lang", [None])[0]
            if lang in ("en", "es"):
                state["lang"] = lang
                state["settings"] = "\n".join(f"language={lang}" if l.startswith("language=") else l
                                              for l in state["settings"].split("\n"))
            return self.send(200, PAGE.read_bytes(), "text/html; charset=utf-8")
        if url.path == "/api/info":
            return self.send(200, json.dumps({"version": "0.3.0", "lang": state["lang"], "network": "Lifepad-7F3A", "card": True,
                                              "clock": pad_clock()}), "application/json")
        if url.path == "/api/settings":
            return self.send(200, state["settings"])
        if url.path == "/api/records":
            return self.send(200, json.dumps(RECORDS), "application/json")
        if url.path == "/api/status":
            state["log"].append(f"I ({int((time.time() - STARTED) * 1000)}) lp_wifi: lowest internal RAM 17800")
            return self.send(200, json.dumps(status()), "application/json")
        if url.path == "/api/log":
            state["log"] = state["log"][-300:]
            return self.send(200, "\n".join(state["log"]) + "\n")
        if url.path == "/files/games.csv":
            return self.send(200, GAMES_CSV, "text/csv; charset=utf-8")
        if url.path == "/files/settings.txt":
            return self.send(200, state["settings"])
        if url.path == "/api/shots":
            shots = [{"name": f"SHOT{n:04d}.BMP", "size": len(shot_bmp(n))} for n in range(SHOTS, 0, -1)]
            return self.send(200, json.dumps({"shots": shots}), "application/json")
        match = re.fullmatch(r"/files/shots/SHOT(\d{4})\.BMP", url.path)
        if match and 1 <= int(match.group(1)) <= SHOTS:
            return self.send(200, shot_bmp(int(match.group(1))), "image/bmp")
        return self.send(404, "Not found")

    def do_POST(self):
        if urllib.parse.urlparse(self.path).path != "/api/update":
            return self.send(404, "Not found")
        size = int(self.headers.get("Content-Length", 0))
        if size == 0 or size > SLOT_SIZE:
            self.rfile.read(size)
            return self.send(400, "too-big")
        # Read slowly, about as fast as the board writes its flash, so the page's progress shows.
        head, left = b"", size
        while left:
            chunk = self.rfile.read(min(4096, left))
            if not chunk:
                return
            head = head if len(head) >= HEADER_SIZE else head + chunk
            left -= len(chunk)
            time.sleep(0.002)
        version = app_version(head)
        print(f"POST /api/update: {size} bytes, version {version}")
        if version is None:
            return self.send(400, "not-lifepad")
        if not has_updates(version):
            return self.send(400, "too-old")
        if state["update_error"]:
            return self.send(409 if state["update_error"] == "busy" else 500 if state["update_error"] == "flash" else 400,
                             state["update_error"])
        time.sleep(1.5)
        return self.send(200, json.dumps({"version": version}), "application/json")

    def do_PUT(self):
        path = urllib.parse.urlparse(self.path).path
        if path == "/api/time":
            return self.put_time()
        if path != "/api/settings":
            return self.send(404, "Not found")
        text = self.rfile.read(int(self.headers.get("Content-Length", 0))).decode("utf-8", "replace")
        lines = text.replace("\r\n", "\n").split("\n")
        if not lines or lines[0] != "# Lifepad settings" or "# end" not in lines or len(text) > 1024:
            print("PUT /api/settings refused")
            return self.send(400, "Bad settings")
        old = dict(l.split("=", 1) for l in state["settings"].split("\n") if "=" in l)
        new = dict(l.split("=", 1) for l in lines if "=" in l)
        for k in sorted(new):
            if old.get(k) != new[k]:
                print(f"  {k}: {old.get(k)!r} -> {new[k]!r}")
        state["settings"] = text
        if new.get("language") in ("en", "es"):
            state["lang"] = new["language"]
        return self.send(204)

    def put_time(self):
        text = self.rfile.read(min(int(self.headers.get("Content-Length", 0)), 64)).decode("ascii", "replace")
        try:
            if not re.fullmatch(r"\d{4}-\d\d-\d\d[ T]\d\d:\d\d:\d\d", text):
                raise ValueError(text)
            when = datetime.datetime.strptime(text.replace("T", " "), "%Y-%m-%d %H:%M:%S")
            if not 2000 <= when.year <= 2099:
                raise ValueError(text)
        except ValueError:
            print(f"PUT /api/time refused: {text!r}")
            return self.send(400, "Bad time")
        state["clock_offset"] = (when - datetime.datetime.now()).total_seconds()
        print(f"PUT /api/time: {text}")
        return self.send(204)

    def log_message(self, fmt, *args):
        pass


def pad_clock():
    """The pad's local time as the board sends it, or None while it is not set."""
    if state["clock_offset"] is None:
        return None
    return (datetime.datetime.now() + datetime.timedelta(seconds=state["clock_offset"])).strftime("%Y-%m-%d %H:%M:%S")


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--port", type=int, default=8080)
    parser.add_argument("--update-error", choices=["bad-image", "too-big", "busy", "flash"],
                        help="answer a good firmware upload with this error")
    parser.add_argument("--rolled-back", metavar="VERSION", help="report an update to VERSION that did not start")
    parser.add_argument("--clock-unset", action="store_true", help="start with the pad's clock not set")
    args = parser.parse_args()
    if args.clock_unset:
        state["clock_offset"] = None
    state["update_error"] = args.update_error
    state["rolled_back"] = args.rolled_back
    server = http.server.ThreadingHTTPServer(("127.0.0.1", args.port), Handler)
    print(f"Companion page with a fake pad on http://localhost:{args.port}/ (Ctrl+C to stop)")
    server.serve_forever()


if __name__ == "__main__":
    main()
