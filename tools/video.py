"""Prepare an unprotected movie or a folder of clips for the Core2."""
import argparse
from contextlib import ExitStack
import hashlib
import json
from pathlib import Path
import re
import shutil
import struct
import subprocess
import tempfile
import unicodedata
import zlib

from feed import device
from media import send, reply

# PKV1: header, concatenated JPEGs, optional signed mono PCM, then the
# offsets of all frames and the end of the JPEG region. All integers LE.
HEADER = struct.Struct("<4sII48s64s4x")
FPS = 10
PCM_PER_FRAME = 3200
LIMIT = 200000
EXTENSIONS = {".mp4", ".mov", ".m4v", ".avi", ".mkv", ".webm", ".mpg", ".mpeg", ".mts", ".m2ts"}


def label(name, length):
    text = unicodedata.normalize("NFKD", name).encode("ascii", "ignore")
    return b" ".join(text.split())[:length-1] or b"Untitled"


def probe(path):
    result = subprocess.run(["ffprobe", "-v", "error", "-show_entries",
                             "stream=codec_type,codec_name,codec_tag_string:stream_disposition=attached_pic",
                             "-of", "json", str(path.resolve())], stdout=subprocess.PIPE,
                            stderr=subprocess.DEVNULL, check=True)
    streams = json.loads(result.stdout)["streams"]
    if any(s.get("codec_tag_string") in ("drmi", "drms", "encv", "enca") for s in streams):
        raise ValueError("This movie is protected. Choose an unprotected local movie or clip.")
    if not any(s["codec_type"] == "video" and s.get("codec_name") and
               not s.get("disposition", {}).get("attached_pic") for s in streams):
        raise ValueError("No decodable video track found.")
    return any(s["codec_type"] == "audio" for s in streams)


def frames(stream):
    pending = bytearray()
    while chunk := stream.read(65536):
        pending.extend(chunk)
        while (end := pending.find(b"\xff\xd9")) >= 0:
            if pending[:2] != b"\xff\xd8" or end + 2 > 65536:
                raise ValueError("Unexpected video frame.")
            yield pending[:end+2]
            del pending[:end+2]
        if len(pending) > 65536:
            raise ValueError("Video frame too large.")
    if pending:
        raise ValueError("Incomplete video frame.")


def convert(path, folder, target):
    audio = probe(path)
    pcm = target.with_suffix(".pcm")
    filters = ("fps=10,scale=320:240:force_original_aspect_ratio=decrease:"
               "force_divisible_by=2:reset_sar=1,pad=320:240:(ow-iw)/2:(oh-ih)/2,setsar=1")
    args = ["ffmpeg", "-nostdin", "-loglevel", "error", "-xerror", "-i", str(path.resolve()),
            "-map", "0:V:0", "-an", "-vf", filters, "-c:v", "mjpeg", "-pix_fmt", "yuvj420p",
            "-q:v", "5", "-threads:v", "1", "-f", "mjpeg", "pipe:1"]
    if audio:
        args += ["-map", "0:a:0", "-vn", "-ac", "1", "-ar", "16000", "-af",
                 "aresample=async=1:first_pts=0", "-f", "s16le", str(pcm)]
    offsets = []
    with target.open("xb") as out:
        out.write(bytes(HEADER.size))
        with subprocess.Popen(args, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL) as proc:
            try:
                for jpeg in frames(proc.stdout):
                    if len(offsets) >= LIMIT or out.tell()+len(jpeg)+(len(offsets)+2)*(3200*audio+4) >= 2**31:
                        raise ValueError("Movie is too long. Split it into shorter files.")
                    offsets.append(out.tell())
                    out.write(jpeg)
            finally:
                if proc.poll() is None and not proc.stdout.closed:
                    proc.stdout.close()
            if proc.wait() or not offsets:
                raise ValueError("FFmpeg couldn't convert this video. Check that it plays locally without protection.")
        count = len(offsets)
        offsets.append(out.tell())
        if audio:
            with pcm.open("r+b") as sound:
                sound.truncate(count*PCM_PER_FRAME)
                shutil.copyfileobj(sound, out)
        out.write(struct.pack(f"<{len(offsets)}I", *offsets))
        out.seek(0)
        out.write(HEADER.pack(b"PKV1", count, int(audio), label(folder, 48) if folder else b"",
                              label(path.stem, 64)))
    return count


def identify(path):
    digest = hashlib.sha256()
    crc = 0
    with path.open("rb") as src:
        while block := src.read(1024*1024):
            digest.update(block)
            crc = zlib.crc32(block, crc)
    return digest.hexdigest()[:24], crc


def copy_card(path, card, key):
    if not card.is_dir():
        raise ValueError("Choose the mounted card's root directory.")
    folder = card / "PocketKit" / "Videos"
    folder.mkdir(parents=True, exist_ok=True)
    dest = folder / f"V{key}.PKV"
    if dest.exists():
        if identify(dest)[0] != key:
            raise ValueError("Conflicting file on card. No changes made.")
        return False
    if sum(1 for p in folder.iterdir() if re.fullmatch(r"V[0-9a-fA-F]{24}\.PKV", p.name)) >= 256:
        raise ValueError("Video library full. Move some .PKV files off the card first.")
    # Write only to a new temporary file. The library ignores partial files.
    with tempfile.TemporaryDirectory(dir=folder) as work:
        tmp = Path(work) / "clip.tmp"
        shutil.copyfile(path, tmp)
        if dest.exists() or identify(tmp)[0] != key:
            raise ValueError("Card copy could not be verified.")
        tmp.rename(dest)
    return True


def upload(dev, path, key, crc):
    size = path.stat().st_size
    send(dev, f"VIDEO|{size}|{crc}|{key}\n".encode())
    result = reply(dev)
    if result == b"VIDEO/1 EXISTS":
        return False
    if result == b"VIDEO/1 ERROR":
        raise ValueError("Cannot create a video. Check card space and the 256-video limit.")
    if result != b"VIDEO/1 READY":
        raise ValueError("Check the microSD card and close the video player or audio tools.")
    print(f"USB estimate {max(1, size//10000)} seconds", flush=True)
    sent = 0
    with path.open("rb") as src:
        while block := src.read(2048):
            send(dev, block)
            sent += len(block)
            expected = b"VIDEO/1 SAVED" if sent == size else b"VIDEO/1 NEXT"
            if reply(dev) != expected:
                raise ValueError("Video transfer failed. Check card space and retry.")
            if sent % (128*1024) == 0:
                print(f"USB {sent*100//size}%", flush=True)
    return True


def choose():
    script = """set choice to button returned of (display dialog "Add videos to Pocket Kit" buttons {"Cancel", "Folder", "Movie"} default button "Movie")
if choice is "Folder" then
    return POSIX path of (choose folder with prompt "Choose a folder of clips")
else
    return POSIX path of (choose file with prompt "Choose a movie")
end if"""
    try:
        picked = subprocess.check_output(["osascript", "-e", script], text=True, stderr=subprocess.PIPE)
    except subprocess.CalledProcessError as error:
        if "(-128)" in error.stderr:
            raise SystemExit("Video selection cancelled.") from None
        raise ValueError("Could not open the picker. Use make videos SRC=... instead.") from error
    return Path(picked.rstrip("\n"))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path)
    parser.add_argument("--card", type=Path)
    parser.add_argument("--port", default="auto")
    args = parser.parse_args()
    try:
        source = args.source or choose()
        folder = source.is_dir()
        files = sorted((p for p in source.iterdir() if p.is_file() and not p.is_symlink()
                        and not p.name.startswith(".") and p.suffix.lower() in EXTENSIONS),
                       key=lambda p: p.name.casefold()) if folder else [source]
        if not files:
            raise ValueError("No videos found in that folder.")
        if not shutil.which("ffmpeg") or not shutil.which("ffprobe"):
            raise ValueError("Install FFmpeg with brew install ffmpeg.")
        with ExitStack() as stack:
            dev = None
            for i, path in enumerate(files, 1):
                with tempfile.TemporaryDirectory() as temp:
                    target = Path(temp) / "movie.pkv"
                    print(f"Preparing video {i} of {len(files)}…", flush=True)
                    n = convert(path, source.name if folder else "", target)
                    key, crc = identify(target)
                    print(f"{n/FPS:.1f} s, {target.stat().st_size/1e6:.2f} MB", flush=True)
                    if args.card:
                        added = copy_card(target, args.card, key)
                    else:
                        if dev is None:
                            dev = stack.enter_context(device(args.port))
                        added = upload(dev, target, key, crc)
                    print("Saved." if added else "Already on card.", flush=True)
    except (ValueError, OSError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Video import stopped. {error}\n")


if __name__ == "__main__":
    main()
