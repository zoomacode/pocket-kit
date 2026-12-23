import io
import json
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import video


class VideoTests(unittest.TestCase):
    def test_protected_track_with_cover_art(self):
        tracks = [{"codec_type": "video", "codec_tag_string": "drmi"},
                  {"codec_type": "video", "codec_name": "mjpeg", "disposition": {"attached_pic": 1}}]
        with patch("video.subprocess.run") as probe:
            probe.return_value.stdout = json.dumps({"streams": tracks})
            with self.assertRaisesRegex(ValueError, "protected"):
                video.probe(Path("protected.m4v"))
            probe.return_value.stdout = json.dumps({"streams": tracks[1:]})
            with self.assertRaisesRegex(ValueError, "No decodable video"):
                video.probe(Path("art.m4v"))

    def test_frame_boundaries(self):
        jpeg = b"\xff\xd8" + bytes(65531) + b"\xff\xd9"
        self.assertEqual(list(video.frames(io.BytesIO(jpeg * 2))), [jpeg, jpeg])
        for broken in [jpeg[:-1], jpeg[1:], bytes(66000)]:
            with self.assertRaises(ValueError):
                list(video.frames(io.BytesIO(broken)))

    def test_usb(self):
        class Port(io.BytesIO):
            def __init__(self, replies):
                super().__init__(replies)
                self.sent = []

            def write(self, data):
                self.sent.append(data)
                return len(data)

        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "file.pkv"
            for n in (4096, 3900):
                data = bytes(n)
                path.write_bytes(data)
                key, crc = video.identify(path)
                header = f"VIDEO|{n}|{zlib.crc32(data)}|{key}\n".encode()
                dev = Port(b"VIDEO/1 READY\r\nVIDEO/1 NEXT\r\nVIDEO/1 SAVED\r\n")
                self.assertTrue(video.upload(dev, path, key, crc))
                self.assertEqual(dev.sent, [header, data[:2048], data[2048:]])
                dev = Port(b"VIDEO/1 EXISTS\n")
                self.assertFalse(video.upload(dev, path, key, crc))
                self.assertEqual(dev.sent, [header])
                with self.assertRaises(ValueError):
                    video.upload(Port(b"VIDEO/1 READY\nVIDEO/1 ERROR\n"), path, key, crc)

    @unittest.skipUnless(shutil.which("ffmpeg") and shutil.which("ffprobe"), "FFmpeg required")
    def test_silent_and_audio_encodes(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            for audio in (False, True):
                source = root / f"test{int(audio)}.mov"
                args = ["ffmpeg", "-loglevel", "error", "-f", "lavfi", "-i", "testsrc2=s=96x128:r=30"]
                if audio:
                    args += ["-f", "lavfi", "-i", "sine=frequency=523", "-c:a", "pcm_s16le"]
                subprocess.run(args + ["-t", "1", "-c:v", "mpeg4", str(source)], check=True)
                target = source.with_suffix(".pkv")
                self.assertEqual(video.convert(source, "Family", target), 10)
                data = target.read_bytes()
                magic, count, sound, folder, title = video.HEADER.unpack_from(data)
                self.assertEqual((magic, count, sound), (b"PKV1", 10, int(audio)))
                self.assertEqual(folder.rstrip(b"\0"), b"Family")
                self.assertEqual(title.rstrip(b"\0"), source.stem.encode())
                index = struct.unpack("<11I", data[-44:])
                self.assertEqual(index[0], 128)
                self.assertEqual(index[-1], len(data)-44-32000*audio)
                for start, end in zip(index, index[1:]):
                    self.assertEqual(data[start:start+2], b"\xff\xd8")
                    self.assertEqual(data[end-2:end], b"\xff\xd9")
                key, _ = video.identify(target)
                self.assertTrue(video.copy_card(target, root, key))
                self.assertFalse(video.copy_card(target, root, key))
