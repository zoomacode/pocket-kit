"""Send photos to Pocket Kit or copy voice memos from it over USB."""
import argparse
from datetime import datetime
import hashlib
import os
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory
import zlib

from feed import device


FORMATS = {
    ".jpg": "jpeg", ".jpeg": "jpeg", ".png": "png", ".heic": "heic", ".heif": "heic",
    ".webp": "webp", ".tif": "tiff", ".tiff": "tiff", ".gif": "gif", ".bmp": "bmp",
    ".avif": "avif",
}
PHOTO_LIMIT = 96 * 1024
CHUNK = 1024


def send(dev, data):
    if dev.write(data) != len(data):
        raise OSError("Incomplete USB write. Check the cable.")


def read_some(read, size):
    # feed.device uses a 0.5 second read timeout. Allow for flash writes.
    for _ in range(10):
        data = read(size)
        if data:
            return data
    raise TimeoutError("Incomplete USB response. Check the cable and firmware.")


def reply(dev):
    line = b""
    while len(line) < 128:
        line += read_some(dev.readline, 128 - len(line))
        if line.endswith(b"\n"):
            line = line[:-1].removesuffix(b"\r")
            if line in (b"PHOTO/1 BUSY", b"MEMOS/1 BUSY"):
                raise ValueError("The Core2 is busy. Stop recording or playback first.")
            if line == b"PHOTO/1 FULL":
                raise ValueError("Photo storage is full.")
            if line in (b"PHOTO/1 ERROR", b"MEMOS/1 ERROR"):
                raise ValueError("The Core2 reported a media transfer error.")
            return line
    raise ValueError("Oversized USB response.")


JPEG = ["-strip", "-depth", "8", "-interlace", "none", "-quality", "88", "jpeg:-"]
FOCUS = Path(__file__).resolve().parents[1] / "build/photo-focus"


def render(path, options):
    # Restrict decoding to the selected format and its first frame. Passing the
    # file via stdin keeps user filenames out of ImageMagick's input syntax.
    source = FORMATS[path.suffix.lower()] + ":-[0]"
    command = ["magick", source, "-auto-orient", "-colorspace", "sRGB",
               "-background", "black", "-alpha", "remove", "-alpha", "off",
               *options]
    with os.fdopen(os.open(path, os.O_RDONLY | os.O_NOFOLLOW), "rb") as image:
        try:
            return subprocess.run(command, stdin=image, stdout=subprocess.PIPE,
                                  stderr=subprocess.DEVNULL, check=True, timeout=60).stdout
        except FileNotFoundError:
            raise ValueError("Install ImageMagick with brew install imagemagick.") from None
        except (subprocess.CalledProcessError, subprocess.TimeoutExpired):
            raise ValueError("ImageMagick could not convert this photo.") from None


def fitted_photo(path):
    # Match the exact first-generation JPEG, including its black borders.
    data = render(path, ["-print", "%w %h\n", "-resize", "320x240", "-gravity", "center",
                         "-extent", "320x240", *JPEG])
    dimensions, _, jpeg = data.partition(b"\n")
    if not jpeg.startswith(b"\xff\xd8") or not jpeg.endswith(b"\xff\xd9"):
        raise ValueError("ImageMagick returned an invalid JPEG.")
    width, height = map(int, dimensions.split())
    return jpeg, height > width


def convert_photo(path):
    return fitted_photo(path)[0]


def best_axis(length, size, faces, weights, vertical):
    """Find an offset that keeps faces intact and salient detail clear of the edges."""
    prefix = [0.0]
    for weight in weights:
        prefix.append(prefix[-1] + weight)

    def mass(start, end):
        if not prefix[-1]:
            return 0
        lo = round(start * len(weights) / length)
        hi = round(end * len(weights) / length)
        return (prefix[hi] - prefix[lo]) / prefix[-1]

    def score(start):
        end = start + size
        # Prefer the center in the absence of evidence for a different crop.
        value = -0.15 * abs((start + end) / 2 - length / 2) / length
        value += mass(start, end) + 0.4 * mass(start + size*.1, end - size*.1)
        for origin, span, importance in faces:
            last = origin + span
            captured = max(0, min(last, end) - max(origin, start)) / span
            whole = start <= origin and last <= end
            headroom = span * (0.32 if vertical else 0.18)
            padded = start <= origin - headroom and last + 0.18*span <= end
            center = (origin + last) / 2
            offset = abs((center - start) / size - (0.4 if vertical else 0.5))
            value += importance * (10*captured + 4*whole + 2*padded - 1.5*offset)
        return value

    start = max(range(length - size + 1), key=score)
    return start, score(start)


def portrait_window(height, observations):
    """Choose a 4:3 crop on the oriented 640-pixel-wide source."""
    faces, rows, columns = [], [], []
    for line in observations.splitlines():
        fields = line.split()
        if fields[:1] == ["face"]:
            x, y, w, h = map(float, fields[1:])
            if w > 0 and h > 0:
                faces.append((x*640, y*height, w*640, h*height))
        elif fields[:1] == ["rows"]:
            rows = list(map(float, fields[1:]))
        elif fields[:1] == ["columns"]:
            columns = list(map(float, fields[1:]))
    if not faces and not (sum(rows) and sum(columns)):
        return 0, (height-480)//2, 640, 480

    xs = [(x, w, 0.5+w/640) for x, _, w, _ in faces]
    ys = [(y, h, 0.5+w/640) for _, y, w, h in faces]
    best = None
    # All windows have at least one source pixel per display pixel. A modest
    # zoom bonus helps small subjects, but never outweighs clipping a face.
    for width in (640, 576, 512, 448, 400, 352, 320):
        h = width*3//4
        x, sx = best_axis(640, width, xs, columns, False)
        y, sy = best_axis(height, h, ys, rows, True)
        if faces:
            bonus = -2.8 * abs(max(box[3] for box in faces) / h - 0.38)
        else:
            bonus = 0.32 * (1 - width / 640)
        score = sx + sy + bonus
        if best is None or score > best[0]:
            best = score, (x, y, width, h)
    return best[1]


def portrait_fill(path):
    # Resize from the original, never from the small letterboxed JPEG.
    data = render(path, ["-resize", "640x", "+repage", "-strip", "-depth", "8", "png:-"])
    if not data.startswith(b"\x89PNG\r\n\x1a\n") or int.from_bytes(data[16:20], "big") != 640:
        raise ValueError("Invalid portrait preview.")
    height = int.from_bytes(data[20:24], "big")
    if height < 640:
        raise ValueError("The photo changed during upload.")
    try:
        result = subprocess.run([str(FOCUS)], input=data, stdout=subprocess.PIPE,
                                stderr=subprocess.DEVNULL, check=True, timeout=20).stdout.decode("ascii")
    except (OSError, subprocess.SubprocessError):
        result = ""
    if "ready" not in result:
        print("Local subject detection unavailable. Using center crop.", flush=True)
    x, y, width, h = portrait_window(height, result)
    try:
        return subprocess.run(["magick", "png:-", "-crop", f"{width}x{h}+{x}+{y}",
                               "+repage", "-resize", "320x240", *JPEG],
                              input=data, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                              check=True, timeout=30).stdout
    except subprocess.SubprocessError:
        raise ValueError("Could not crop this portrait.") from None


def photo_inventory(dev):
    send(dev, b"PHOTOS?\n")
    try:
        first = reply(dev)
    except TimeoutError:
        raise ValueError("No photo list received. Update the Pocket Kit firmware before uploading.") from None
    begin = re.fullmatch(rb"PHOTOS/1 BEGIN (\d+)", first)
    if not begin or int(begin[1]) > 1024:
        raise ValueError("Invalid photo list from the Core2.")
    count = int(begin[1])
    inventory = {}
    seen_ids = set()
    for _ in range(count):
        row = re.fullmatch(rb"P ([1-9]\d{0,6}) ([0-9a-f]{64}) ([01])", reply(dev))
        if not row or int(row[1]) in seen_ids:
            raise ValueError("Invalid photo entry. Nothing uploaded.")
        seen_ids.add(int(row[1]))
        inventory[row[2].decode("ascii")] = (int(row[1]), row[3] == b"1")
    if reply(dev) != f"PHOTOS/1 END {count}".encode("ascii"):
        raise ValueError("Incomplete photo list. Nothing uploaded.")
    return inventory


def send_photo(dev, jpeg, *, fill_for=None):
    if not 0 < len(jpeg) <= PHOTO_LIMIT:
        raise ValueError("Converted photo must be at most 96 KiB.")
    payload = f"{len(jpeg)}|{zlib.crc32(jpeg)}"
    header = (f"FILL|{payload}|{fill_for[0]}|{fill_for[1]}" if fill_for else f"PHOTO|{payload}")
    send(dev, (header + "\n").encode("ascii"))
    if reply(dev) != b"PHOTO/1 READY":
        raise ValueError("Expected a photo upload confirmation.")
    for offset in range(0, len(jpeg), CHUNK):
        send(dev, jpeg[offset:offset + CHUNK])
        if offset + CHUNK < len(jpeg) and reply(dev) != b"PHOTO/1 NEXT":
            raise ValueError("Expected the next photo chunk request.")
    saved = re.fullmatch(rb"PHOTO/1 SAVED (\d+)", reply(dev))
    if not saved or (fill_for and int(saved[1]) != fill_for[0]):
        raise ValueError("The Core2 did not confirm the photo was saved.")
    return int(saved[1])


def photos(port, folder):
    images = sorted((p for p in folder.iterdir() if p.suffix.lower() in FORMATS
                     and not p.name.startswith(".") and not p.is_symlink() and p.is_file()),
                    key=lambda p: (p.name.casefold(), p.name))
    if not images:
        raise ValueError("No supported photos found directly inside the selected folder.")
    with device(port) as dev:
        existing = photo_inventory(dev)
        added = cropped = 0
        for i, path in enumerate(images, 1):
            jpeg, portrait = fitted_photo(path)
            key = hashlib.sha256(jpeg).hexdigest()
            index, has_fill = existing.get(key, (None, False))
            action = "Skipped"
            if index is None:
                index = send_photo(dev, jpeg)
                added += 1
                action = "Added"
            if portrait and not has_fill:
                send_photo(dev, portrait_fill(path), fill_for=(index, key))
                has_fill = True
                cropped += 1
                action += " + crop" if action == "Added" else " (added crop)"
            existing[key] = index, has_fill
            print(f"{i}/{len(images)}  {action}  slot {index}", flush=True)
    print(f"Added {added} photos, skipped {len(images)-added} already present, saved {cropped} portrait crops.")


def receive_wav(dev, path, size):
    if not 44 <= size <= 0xffffffff + 8:
        raise ValueError("Invalid memo length.")
    with path.open("xb+") as stream:
        os.fchmod(stream.fileno(), 0o600)
        remaining = size
        while remaining:
            block = read_some(dev.read, min(remaining, 4096))
            stream.write(block)
            remaining -= len(block)
        stream.seek(0)
        header = stream.read(12)
        if header != b"RIFF" + (size - 8).to_bytes(4, "little") + b"WAVE":
            raise ValueError("Invalid WAV header or length.")


def receive_memos(dev, directory):
    send(dev, b"MEMOS?\n")
    begin = re.fullmatch(rb"MEMOS/1 BEGIN (\d+)", reply(dev))
    if not begin:
        raise ValueError("Expected a voice memo transfer.")
    count = int(begin[1])
    for _ in range(count):
        memo = re.fullmatch(rb"MEMO (\d+) (\d+)", reply(dev))
        if not memo:
            raise ValueError("Invalid voice memo header.")
        receive_wav(dev, directory / f"memo-{int(memo[1])}.wav", int(memo[2]))
    if reply(dev) != f"MEMOS/1 END {count}".encode("ascii"):
        raise ValueError("Missing or incorrect final voice memo count.")
    return count


def memos(port):
    root = Path("build/memos")
    root.mkdir(mode=0o700, parents=True, exist_ok=True)
    target = root / datetime.now().strftime("%Y%m%d-%H%M%S-%f")
    # Publish the entire set together only after the final count is verified.
    with TemporaryDirectory(dir=root, prefix=".partial-") as staging:
        ready = Path(staging) / "recordings"
        ready.mkdir(mode=0o700)
        with device(port) as dev:
            count = receive_memos(dev, ready)
        if target.exists():
            raise FileExistsError("Memo export folder already exists.")
        ready.rename(target)
    print(f"Copied {count} voice memos to {target}.")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    upload = commands.add_parser("photos", help="send images from one folder")
    upload.add_argument("--folder", type=Path, required=True)
    download = commands.add_parser("memos", help="copy WAV recordings into build/memos")
    for command in (upload, download):
        command.add_argument("--port", default="auto", help="USB serial port (default auto-detect)")
    args = parser.parse_args(argv)
    try:
        if args.command == "photos":
            photos(args.port, args.folder)
        else:
            memos(args.port)
    except (OSError, ValueError) as exc:
        parser.exit(1, f"Media transfer stopped. {exc}\n")


if __name__ == "__main__":
    main()
