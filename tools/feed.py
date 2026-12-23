"""Send your local clock, watchlist and Yahoo Finance charts to a Core2."""

import argparse
import json
import math
import queue
import re
import ssl
import sys
import threading
import time
from contextlib import contextmanager
from datetime import datetime
from decimal import Decimal, InvalidOperation
from http.client import HTTPException
from urllib.parse import quote
from urllib.request import Request, urlopen

import certifi
import serial
from serial.tools import list_ports

RANGES = {"1D": "range=1d&interval=5m", "1M": "range=1mo&interval=1d"}
SAMPLES = 40


def symbols_arg(value):
    symbols = [s.strip().upper() for s in value.split(",")]
    if (len(symbols) > 12 or len(set(symbols)) != len(symbols)
            or any(len(s) > 12 or not re.fullmatch(r"\^?[A-Z0-9][A-Z0-9.=-]*", s) for s in symbols)):
        raise argparse.ArgumentTypeError("Provide 1–12 distinct tickers, e.g. VOO,QQQ,DIA")
    return symbols


def auto_port():
    matches = [p.device for p in list_ports.comports()
               if not p.device.startswith("/dev/tty.")
               and (p.vid, p.pid) in {(0x10C4, 0xEA60), (0x1A86, 0x55D4)}]
    if len(matches) != 1:
        raise ValueError(f"Found {len(matches)} possible Core2 ports. Connect one or pass --port DEVICE")
    return matches[0]


def handshake(dev):
    # Boot messages can arrive in a burst. Drain them before retrying so they
    # don't consume all our attempts before the firmware has initialized.
    for attempt in range(12):
        dev.write(b"KIT?\n")
        for _ in range(48):
            reply = dev.readline()
            if reply.strip() == b"POCKET-KIT/1":
                # On reset several probes can queue before setup() completes.
                # Consume their replies before the first command, especially
                # before the uploader starts its binary transfer. Some early
                # probes may have been lost during boot, so stop on timeout.
                for _ in range(attempt):
                    extra = dev.readline()
                    if not extra:
                        break
                    if extra.strip() != b"POCKET-KIT/1":
                        raise ValueError("Unexpected USB reply during Pocket Kit startup.")
                return
            if not reply:
                break
    raise ValueError("Pocket Kit did not respond. Check the port and firmware.")


@contextmanager
def device(port):
    # A bridge may reset the board on open. Wait for the Pocket Kit firmware
    # before sending any configuration or share counts.
    with serial.Serial(baudrate=115200, timeout=0.5, write_timeout=2) as dev:
        dev.port = auto_port() if port == "auto" else port
        dev.dtr = dev.rts = False
        dev.open()
        handshake(dev)
        yield dev


@contextmanager
def output(args):
    if args.stdout or args.once:
        yield lambda line: print(line, flush=True)
    else:
        with device(args.port) as dev:
            yield lambda line: dev.write((line + "\n").encode("ascii"))


def clock_line(symbols):
    local = datetime.now()
    return f"T|{local:%H:%M:%S}|{local:%Y-%m-%d}|{len(symbols)}|{','.join(symbols)}"


def positions_line(path, symbols):
    if path is None:
        return "H|-"
    try:
        with open(path, encoding="utf-8") as source:
            positions = json.load(source, parse_float=Decimal, parse_int=Decimal)
    except (OSError, ValueError, InvalidOperation):
        raise ValueError("Cannot read local positions JSON") from None
    if not isinstance(positions, dict) or not positions.keys() <= set(symbols):
        raise ValueError("Positions must map watchlist tickers to share quantities")
    pairs = []
    for symbol in symbols:
        if symbol not in positions:
            continue
        shares = positions[symbol]
        if (not isinstance(shares, Decimal) or not shares.is_finite()
                or not 0 < shares <= 1_000_000_000 or shares.as_tuple().exponent < -12):
            raise ValueError("Expected positive quantities up to 1 billion, with up to 12 decimals")
        pairs.append(f"{symbol}={shares:f}")
    return "H|" + (",".join(pairs) or "-")


def price(value):
    value = float(value)
    if not math.isfinite(value) or not 0.000001 <= value < 1e9:
        raise ValueError("Invalid price")
    return value


def decimal(value):
    return f"{value:.6f}".rstrip("0").rstrip(".")


def chart_line(index, symbol, period, response):
    if not response["chart"]["result"]:
        raise ValueError("No market data returned")
    result = response["chart"]["result"][0]
    meta = result["meta"]
    currency = meta["currency"]
    stamp = int(meta["regularMarketTime"])
    if not re.fullmatch("[A-Z]{3}", currency) or not 0 < stamp < 2**32:
        raise ValueError("Invalid currency or timestamp")
    last = price(meta["regularMarketPrice"])
    base = price(meta["chartPreviousClose"])
    closes = result["indicators"]["quote"][0]["close"]
    timestamps = result["timestamp"]
    if len(closes) != len(timestamps):
        raise ValueError("Chart prices and timestamps do not match")
    points = [(price(c), int(t)) for c, t in zip(closes, timestamps) if c is not None]
    if not points:
        raise ValueError("No chart samples")
    if any(not 0 < t < 2**32 for _, t in points):
        raise ValueError("Invalid chart timestamp")
    if len(points) > SAMPLES:
        # Match the firmware's integer rounding, always keeping both endpoints.
        steps = SAMPLES - 1
        points = [points[(i * (len(points) - 1) + steps // 2) // steps] for i in range(SAMPLES)]
    change = (last / base - 1) * 100
    samples = ",".join(decimal(c) for c, _ in points)
    times = ",".join(str(t) for _, t in points)
    return (f"Q|{index}|{symbol}|{currency}|{period}|{stamp}|{decimal(last)}|{change:.2f}"
            f"|{samples}|{times}")


def refresh(symbols, emit):
    ok = True
    context = ssl.create_default_context(cafile=certifi.where())
    for index, symbol in enumerate(symbols):
        for period, query in RANGES.items():
            url = f"https://query1.finance.yahoo.com/v8/finance/chart/{quote(symbol, safe='')}?{query}"
            request = Request(url, headers={"User-Agent": "Mozilla/5.0 Core2"})
            try:
                with urlopen(request, context=context, timeout=6) as response:
                    line = chart_line(index, symbol, period, json.load(response))
            except (OSError, HTTPException, KeyError, IndexError, ValueError, TypeError, OverflowError) as e:
                print(f"{symbol} {period} unavailable: {e}", file=sys.stderr)
                ok = False
                continue
            emit(line)
    return ok


def market_worker(symbols, inbox):
    while True:
        refresh(symbols, inbox.put)
        time.sleep(300)


def stream(send, symbols, send_state, clock_only=False):
    if clock_only:
        while True:
            time.sleep(5)
            send_state()

    inbox = queue.Queue()
    threading.Thread(target=market_worker, args=(symbols, inbox), daemon=True).start()
    # Repeat last good quotes on reconnect, preserving provider timestamps.
    # Spread up to 24 charts across ten seconds to avoid a UART burst.
    quotes = {}
    next_clock = time.monotonic() + 5
    next_replay = next_clock + 5
    slot = 0
    while True:
        now = time.monotonic()
        if now >= next_clock:
            send_state()
            next_clock = now + 5
        if now >= next_replay:
            if slot < len(quotes):
                line, fetched_at = list(quotes.values())[slot]
                if now - fetched_at < 300:
                    send(line)
            slot = (slot + 1) % 25
            next_replay = now + 0.4
        try:
            timeout = min(next_clock, next_replay) - time.monotonic()
            line = inbox.get(timeout=max(0, timeout))
        except queue.Empty:
            continue
        fields = line.split("|", 5)
        quotes[fields[1], fields[4]] = (line, time.monotonic())
        send(line)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    dest = parser.add_mutually_exclusive_group()
    dest.add_argument("--port", default="auto", help="serial device, default auto-detect")
    dest.add_argument("--stdout", action="store_true", help="stream protocol lines to stdout")
    parser.add_argument("--once", action="store_true", help="print one snapshot to stdout and exit")
    parser.add_argument("--symbols", type=symbols_arg, default="VOO,QQQ,DIA,IWM,GLD",
                        help="up to 12 comma-separated tickers (default %(default)s)")
    parser.add_argument("--positions", metavar="PATH", help="local JSON mapping tickers to share counts")
    parser.add_argument("--clock-only", action="store_true", help="skip external market data requests")
    args = parser.parse_args()
    if args.once and args.port != "auto":
        parser.error("--once prints to stdout only")
    holdings = positions_line(args.positions, args.symbols)
    with output(args) as send:
        def send_state():
            send(clock_line(args.symbols))
            send(holdings)

        send_state()
        if args.once:
            return 0 if args.clock_only or refresh(args.symbols, send) else 1
        stream(send, args.symbols, send_state, args.clock_only)


if __name__ == "__main__":
    try:
        sys.exit(main())
    except BrokenPipeError:
        sys.stdout = None
    except KeyboardInterrupt:
        pass
    except (OSError, ValueError) as exc:
        sys.exit(f"Feed stopped: {exc}")
