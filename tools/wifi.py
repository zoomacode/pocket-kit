"""Provision or forget one protected 2.4 GHz network over a local USB cable."""
import argparse
from getpass import getpass
import sys
import time

from feed import clock_line, device, positions_line, symbols_arg


def encode_network(ssid, password):
    name, key = ssid.encode(), password.encode()
    if not 1 <= len(name) <= 32 or not 8 <= len(key) <= 63 or b"\0" in name + key:
        raise ValueError("Use an SSID of 1–32 bytes and a password of 8–63 bytes.")
    return f"W|{name.hex()}|{key.hex()}\n".encode("ascii")


def provision(port, symbols, positions, forget=False):
    with device(port) as dev:
        if forget:
            line = b"W|forget\n"
        else:
            print("Settings will be stored on the Core2 and it will restart.")
            line = encode_network(input("2.4 GHz Wi-Fi name: "), getpass("Wi-Fi password: "))
        dev.reset_input_buffer()
        if not forget:
            dev.write((clock_line(symbols) + "\n" + positions + "\n").encode("ascii"))
        dev.write(line)
        deadline = time.monotonic() + 4
        while time.monotonic() < deadline:
            reply = dev.readline().strip()
            if reply == b"W OK":
                print("Settings saved. Restarting the Core2.")
                return
            if reply == b"W ERROR":
                raise ValueError("Could not save network settings.")
        raise TimeoutError("No confirmation from the device.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", default="auto")
    parser.add_argument("--symbols", type=symbols_arg, required=True)
    parser.add_argument("--positions")
    parser.add_argument("--forget", action="store_true")
    args = parser.parse_args()
    try:
        provision(args.port, args.symbols, positions_line(args.positions,args.symbols), args.forget)
    except (OSError, ValueError, EOFError) as exc:
        sys.exit(f"Setup stopped. {exc}")
