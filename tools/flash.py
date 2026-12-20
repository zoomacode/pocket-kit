"""Back up a stock 16 MB Core2 and then install the built firmware."""
import argparse
import os
from datetime import datetime
from pathlib import Path
import subprocess
import sys

from feed import auto_port


def flash(port):
    tool = Path(os.environ.get("PLATFORMIO_CORE_DIR", ".platformio")) / "packages/tool-esptoolpy/esptool.py"
    if not tool.exists():
        raise ValueError("First build the firmware with make firmware")
    print(f"Backing up {port}. The next step replaces the firmware.", flush=True)
    directory = Path("backups")
    directory.mkdir(mode=0o700, exist_ok=True)
    dest = directory / datetime.now().strftime("core2-%Y%m%d-%H%M%S.bin")
    stage = dest.with_suffix(".partial")
    if dest.exists() or stage.exists():
        raise ValueError("Backup name already exists. Try again in a moment.")
    esptool = [sys.executable, str(tool), "--chip", "esp32", "--port", port, "--baud", "230400"]
    subprocess.run(esptool + ["read_flash", "0", "ALL", str(stage)], check=True)
    if stage.stat().st_size != 16 * 1024 * 1024:
        raise ValueError("Expected a 16 MB Core2. Flash size mismatch, upload canceled.")
    stage.rename(dest)
    print(f"Backup saved in {dest}", flush=True)
    subprocess.run([str(Path(sys.executable).with_name("pio")), "run", "-t", "upload",
                    "--upload-port", port], check=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", default="auto")
    args = parser.parse_args()
    os.umask(0o077)
    try:
        flash(auto_port() if args.port == "auto" else args.port)
    except (ValueError, OSError, subprocess.CalledProcessError) as e:
        sys.exit(f"Installation stopped. {e}")
