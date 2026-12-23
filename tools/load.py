"""Check Pocket Kit, or install a local snapshot and verify it after a restart."""
import argparse
from datetime import datetime
from pathlib import Path
import sys
import time

from feed import RANGES, clock_line, device, handshake, positions_line, symbols_arg


def charts(path, symbols):
    # Never replay settings or commands from an old cache. Rebuild the
    # watchlist, clock and holdings from the current local configuration.
    quotes = {}
    for line in path.read_text(encoding="ascii").splitlines():
        fields = line.split("|")
        if fields[0] != "Q":
            continue
        if (len(fields) != 10 or len(line) >= 1450 or not line.isprintable()
                or not fields[1].isdigit() or int(fields[1]) >= len(symbols)
                or fields[2] != symbols[int(fields[1])] or fields[4] not in RANGES):
            raise ValueError("Cache and watchlist don't match. Run make cache first.")
        quotes[int(fields[1]), fields[4]] = line
    if len(quotes) != len(symbols) * len(RANGES):
        raise ValueError("Incomplete cache. Run make cache first.")
    return list(quotes.values())


def status(dev):
    dev.write(b"STATUS?\n")
    for _ in range(8):
        reply = dev.readline().strip()
        if not reply.startswith(b"POCKET-STATUS/1 "):
            continue
        fields = dict(item.split("=", 1) for item in reply.decode("ascii").split()[1:])
        if fields.get("board") != "core2" or fields.get("display") != "320x240":
            raise ValueError("The device did not identify as a 320x240 Core2.")
        print("Core2 320x240", *(f"{k}={fields.get(k, '?')}" for k in
              ("touch", "imu", "rtc", "time", "storage", "settings", "charts",
               "saved", "group", "points", "frames", "uptime", "theme", "brightness",
               "dim", "vibration", "wifi", "samples", "turns", "gesture", "events", "focus",
               "steady", "locked", "matched", "face", "idleclock", "idlephotos", "delay", "lapstore",
               "laps", "tracking", "sd", "photos", "memos", "videos", "rec", "mic", "spk")), flush=True)
        return fields
    raise ValueError("No status received. Check the firmware version and cable.")


def check(fields, count, members):
    if (fields.get("settings") != "1" or fields.get("charts") != str(count)
            or fields.get("saved") != str(count)):
        raise ValueError("The board did not confirm all settings and charts were saved.")
    if fields.get("group") != str(members):
        raise ValueError("The group chart is missing quotes or matching dates.")
    if abs((datetime.now() - datetime.fromisoformat(fields["time"])).total_seconds()) > 5:
        raise ValueError("The Core2 clock is out of sync.")


def install(dev, symbols, holdings, quotes):
    if status(dev).get("storage") != "1":
        raise ValueError("The board could not open its settings storage.")
    members = min(6, holdings.count(",") + 1) if holdings != "H|-" else 0
    for line in [clock_line(symbols), holdings, *quotes]:
        dev.write((line + "\n").encode("ascii"))
        dev.flush()
        time.sleep(0.04)
    before = status(dev)
    check(before, len(quotes), members)
    print("Restarting once to verify offline storage.", flush=True)
    dev.rts = True
    time.sleep(0.1)
    dev.rts = False
    time.sleep(1.2)
    dev.reset_input_buffer()
    handshake(dev)
    after = status(dev)
    if int(after["uptime"]) >= int(before["uptime"]):
        raise ValueError("Cannot confirm the board restarted.")
    check(after, len(quotes), members)
    print("Verified clock and offline charts after restart.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", default="auto")
    parser.add_argument("--cache", type=Path, help="install charts and restart the board")
    parser.add_argument("--symbols", type=symbols_arg)
    parser.add_argument("--positions")
    args = parser.parse_args()
    try:
        if args.cache:
            if not args.symbols:
                parser.error("--cache requires --symbols")
            quotes = charts(args.cache, args.symbols)
            holdings = positions_line(args.positions, args.symbols)
        with device(args.port) as dev:
            if args.cache:
                install(dev, args.symbols, holdings, quotes)
            else:
                status(dev)
    except (OSError, KeyError, ValueError) as exc:
        sys.exit(f"Device check stopped. {exc}")
