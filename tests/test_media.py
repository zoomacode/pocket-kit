from contextlib import chdir, redirect_stderr, redirect_stdout
import io
import hashlib
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch
import wave
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import media


def wav(samples):
    data = io.BytesIO()
    with wave.open(data, "wb") as f:
        f.setparams((1, 2, 16000, 0, "NONE", ""))
        f.writeframes(samples)
    return data.getvalue()


def memo(index, data):
    return f"MEMO {index} {len(data)}\n".encode() + data


class MediaTests(unittest.TestCase):
    def setUp(self):
        directory = self.enterContext(tempfile.TemporaryDirectory())
        self.enterContext(chdir(directory))
        self.console = self.enterContext(redirect_stdout(io.StringIO()))
        self.device = self.enterContext(patch("media.device"))
        self.dev = self.device.return_value.__enter__.return_value
        self.dev.write.side_effect = len
        self.magick = self.enterContext(patch("media.subprocess.run"))

    def respond(self, frames, chunk=4096):
        data = io.BytesIO(frames)
        self.dev.readline.side_effect = lambda n: data.readline(min(n, chunk))
        self.dev.read.side_effect = lambda n: data.read(min(n, chunk))

    def test_selected_folder_only_and_safe_conversion(self):
        folder = Path("pictures")
        folder.mkdir()
        original = folder / "-secret [0];*.JPG"
        original.write_bytes(b"first fake image")
        (folder / "z.png").write_bytes(b"second fake image")
        (folder / "other.png").symlink_to(original.resolve())
        (folder / "excluded.pdf").touch()
        (folder / ".hidden.jpg").touch()
        (folder / "nested").mkdir()
        (folder / "nested/unselected.heic").touch()
        inputs = []
        jpeg = b"\xff\xd8fake\xff\xd9"

        def convert(args, **kwargs):
            self.assertEqual(args[0], "magick")
            self.assertFalse(kwargs.get("shell"))
            self.assertNotIn("secret", " ".join(args))
            self.assertIn("-auto-orient", args)
            self.assertIn("-strip", args)
            for flag, value in [("-background", "black"), ("-gravity", "center"),
                                ("-resize", "320x240"), ("-extent", "320x240"),
                                ("-interlace", "none")]:
                self.assertEqual(args[args.index(flag) + 1], value)
            inputs.append(kwargs["stdin"].read())
            return subprocess.CompletedProcess(args, 0, stdout=b"640 480\n"+jpeg)

        self.magick.side_effect = convert
        self.respond(b"PHOTOS/1 BEGIN 0\nPHOTOS/1 END 0\nPHOTO/1 READY\r\nPHOTO/1 SAVED 1\r\n", chunk=3)
        media.main(["photos", "--folder", str(folder), "--port", "fake"])
        self.device.assert_called_once_with("fake")
        self.assertEqual(inputs, [b"first fake image", b"second fake image"])
        self.assertEqual(original.read_bytes(), inputs[0])
        self.assertNotIn("secret", self.console.getvalue())
        self.assertIn("skipped 1", self.console.getvalue())
        self.assertEqual(self.dev.write.call_count, 3)

    def test_existing_photo_adds_only_missing_crop(self):
        Path("new-name.jpg").touch()
        jpeg = b"jpeg1"
        key = hashlib.sha256(jpeg).hexdigest()
        for ready in [0, 1]:
            self.dev.write.reset_mock()
            frames = f"PHOTOS/1 BEGIN 1\nP 8 {key} {ready}\nPHOTOS/1 END 1\n".encode()
            if not ready:
                frames += b"PHOTO/1 READY\nPHOTO/1 SAVED 8\n"
            self.respond(frames)
            with patch("media.fitted_photo", return_value=(jpeg, True)), \
                 patch("media.portrait_fill", return_value=b"fill") as crop:
                media.photos("auto", Path("."))
            sent = [c.args[0] for c in self.dev.write.call_args_list]
            self.assertEqual(crop.call_count, 1-ready)
            expected = [b"PHOTOS?\n"]
            if not ready:
                expected += [f"FILL|4|{zlib.crc32(b'fill')}|8|{key}\n".encode(), b"fill"]
            self.assertEqual(sent, expected)

    def test_unknown_inventory_does_not_duplicate(self):
        Path("photo.png").touch()
        for frames in (b"", b"PHOTOS/1 BEGIN 0\nPHOTOS/1 END 1\n",
                       b"PHOTOS/1 BEGIN 1\nP 1 bad-hash 0\n"):
            self.dev.write.reset_mock()
            self.respond(frames)
            with self.assertRaises(ValueError):
                media.photos("auto", Path("."))
            self.dev.write.assert_called_once_with(b"PHOTOS?\n")

    def test_portrait_crop_keeps_groups_and_zooms_small_subjects(self):
        self.assertEqual(media.portrait_window(960, ""), (0, 240, 640, 480))
        x, y, w, h = media.portrait_window(960, "face 0.03 0.1 0.15 0.1\nface 0.82 0.1 0.15 0.1")
        self.assertEqual((x, w, h), (0, 640, 480))
        self.assertTrue(y <= 96 and y+h >= 192)
        x, y, w, h = media.portrait_window(960, "face 0.72 0.76 0.1 0.1")
        self.assertLess(w, 640)
        self.assertEqual(w*3, h*4)
        self.assertTrue(x<=460 and x+w>=525 and y<=729 and y+h>=826)
        self.assertTrue(x>=0 and y>=0 and x+w<=640 and y+h<=960)

    def test_exact_frames_crc_and_chunk_boundaries(self):
        for size in [1, 1024, 1025, 2048, 96 * 1024]:
            self.dev.write.reset_mock()
            photo = b"\x00\xff\n\r" * (size // 4) + b"z" * (size % 4)
            self.respond(b"PHOTO/1 READY\n" + b"PHOTO/1 NEXT\n" * ((size - 1) // 1024)
                         + b"PHOTO/1 SAVED 3\n")
            self.assertEqual(media.send_photo(self.dev, photo), 3)
            sent = [call.args[0] for call in self.dev.write.call_args_list]
            self.assertEqual(sent[0], f"PHOTO|{size}|{zlib.crc32(photo)}\n".encode())
            self.assertEqual(sent[1:], [photo[i:i + 1024] for i in range(0, size, 1024)])

    def test_no_upload_on_invalid_source(self):
        with self.assertRaises(ValueError):
            media.photos("auto", Path("."))
        self.device.assert_not_called()
        Path("sample.jpg").touch()
        self.respond(b"PHOTOS/1 BEGIN 0\nPHOTOS/1 END 0\n")
        self.magick.side_effect = subprocess.CalledProcessError(1, ["magick"])
        with self.assertRaises(ValueError):
            media.photos("auto", Path("."))
        with self.assertRaises(ValueError):
            media.send_photo(self.dev, b"x" * (96 * 1024 + 1))
        self.dev.write.assert_called_once_with(b"PHOTOS?\n")

    def test_photo_failures_never_resend(self):
        ready = b"PHOTO/1 READY\n"
        for frames, writes in [(b"PHOTO/1 FULL\n", 1), (b"PHOTO/1 BUSY\n", 1),
                               (b"PHOTO/1 ERROR\n", 1), (ready, 2),
                               (ready + b"PHOTO/1 SAVED 0\n", 2),
                               (ready + b"PHOTO/1 NEXT\nPHOTO/1 ERROR\n", 3),
                               (ready + b"PHOTO/1 NEXT\nPHOTO/1 SAVED 4", 3)]:
            self.dev.write.reset_mock()
            self.respond(frames)
            with self.assertRaises((ValueError, TimeoutError)):
                media.send_photo(self.dev, b"z" * 1025)
            self.assertEqual(self.dev.write.call_count, writes)

    def test_binary_memos_with_partial_reads_and_no_spacer(self):
        a, b = wav(b"\xff\x00\n\r" * 1200), wav(b"MEMOS/1 END 2\n")
        self.respond(b"MEMOS/1 BEGIN 2\r\n" + memo(7, a) + memo(23, b) + b"MEMOS/1 END 2\n", chunk=13)
        media.main(["memos", "--port", "auto"])
        self.device.assert_called_once_with("auto")
        self.dev.write.assert_called_once_with(b"MEMOS?\n")
        folder, = Path("build/memos").iterdir()
        self.assertRegex(folder.name, r"^\d{8}-\d{6}-\d{6}$")
        self.assertEqual(folder.stat().st_mode & 0o077, 0)
        for index, expected in [(7, a), (23, b)]:
            path = folder / f"memo-{index}.wav"
            self.assertEqual(path.stat().st_mode & 0o077, 0)
            self.assertEqual(path.read_bytes(), expected)

    def test_bad_memo_stream_never_publishes_a_partial_set(self):
        data = wav(b"\x00\x01" * 24)
        first = b"MEMOS/1 BEGIN 2\n" + memo(1, data)
        last = memo(2, data)
        end = b"MEMOS/1 END 2\n"
        for frames in [b"", b"MEMOS/1 BUSY\n", b"MEMOS/1 ERROR\n", b"x" * 256, first,
                       first + b"MEMO ../x 44\n", first + last[:-3], first + last + end[:-1],
                       first + memo(1, data) + end, first + last + b"MEMOS/1 END 3\n",
                       first + memo(2, b"!" * len(data)) + end, first + memo(2, data[0:-2]) + end]:
            self.respond(frames)
            with self.assertRaises((ValueError, OSError)):
                media.memos("auto")
            self.assertEqual(list(Path("build/memos").iterdir()), [])

    def test_empty_memo_log_and_missing_folder(self):
        self.respond(b"MEMOS/1 BEGIN 0\nMEMOS/1 END 0\n")
        media.main(["memos"])
        self.assertIn("0 voice memos", self.console.getvalue())
        with redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
            media.main(["photos"])
