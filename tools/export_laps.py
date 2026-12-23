"""Export the Core2 Activity log over USB to a new local CSV file."""
import argparse
from datetime import datetime
import os
from pathlib import Path
import re
from tempfile import NamedTemporaryFile

from feed import device


HEADER = b"session,lap,started_local,ended_local,duration_ms,total_ms,trigger,orientation_deg\n"
STAMP = re.compile(rb"\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}\.\d{3}")


def valid_time(value):
    if not value:
        return True  # RTC unset.
    if not STAMP.fullmatch(value):
        return False
    try:
        datetime.fromisoformat(value.decode("ascii"))
    except ValueError:
        return False
    return True


def valid_row(row):
    fields = row.split(b",")
    if len(fields) != 8:
        return False
    session, lap, start, end, duration, total, trigger, degrees = fields
    return (session.isdigit() and int(session) > 0 and lap.isdigit() and int(lap) > 0
            and valid_time(start) and valid_time(end) and duration.isdigit() and total.isdigit()
            and trigger in (b"turn", b"button", b"stop", b"knock")
            and degrees in (b"0", b"90", b"180", b"270"))


def reply(dev):
    # A serial timeout can split one line. Never accept a partial final frame.
    line = b""
    for _ in range(8):
        line += dev.readline(256 - len(line))
        if line.endswith(b"\n"):
            line = line[:-1].removesuffix(b"\r")
            if line == b"LAPS/1 BUSY":
                raise ValueError("Stop Activity before exporting laps.")
            if line == b"LAPS/1 ERROR":
                raise ValueError("The Core2 could not read the lap log.")
            return line
        if len(line) >= 256:
            raise ValueError("Oversized lap log response.")
    raise TimeoutError("Incomplete lap log response. Check the USB connection and firmware.")


def receive(dev, stream):
    dev.write(b"LAPS?\n")
    if reply(dev) != b"LAPS/1 BEGIN":
        raise ValueError("Expected a Pocket Kit lap log.")
    stream.write(HEADER)
    count = 0
    while True:
        line = reply(dev)
        if line.startswith(b"LAPS/1 END "):
            if line != f"LAPS/1 END {count}".encode("ascii"):
                raise ValueError("Lap count mismatch. Retry the export.")
            return count
        if not line.startswith(b"L|") or not valid_row(line[2:]):
            raise ValueError("Invalid lap record. Retry the export.")
        stream.write(line[2:] + b"\n")
        count += 1


def export_laps(port="auto", output=None):
    path = Path(output) if output is not None else (
        Path("build/laps") / datetime.now().strftime("laps-%Y%m%d-%H%M%S-%f.csv"))
    path.parent.mkdir(parents=True, exist_ok=True, mode=0o700)
    if os.path.lexists(path):
        raise FileExistsError(path)
    # The private temporary file lives beside its destination. A hard link
    # publishes it atomically and fails if another export won the same name.
    with NamedTemporaryFile(dir=path.parent, prefix=".laps-", suffix=".partial") as tmp:
        with device(port) as dev:
            count = receive(dev, tmp)
        tmp.flush()
        os.fsync(tmp.fileno())
        os.link(tmp.name, path)
    return path, count


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", default="auto", help="USB serial port (default auto-detect)")
    parser.add_argument("--output", type=Path, help="new CSV path (default build/laps/laps-TIMESTAMP.csv)")
    args = parser.parse_args(argv)
    try:
        path, count = export_laps(args.port, args.output)
    except FileExistsError:
        parser.exit(1, "Destination already exists. Choose another file with --output.\n")
    except (OSError, ValueError) as exc:
        parser.exit(1, f"Lap export stopped. {exc}\n")
    print(f"Saved {count} lap records to {path}")


if __name__ == "__main__":
    main()
