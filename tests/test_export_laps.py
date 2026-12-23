from contextlib import chdir, redirect_stderr, redirect_stdout
import io
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import export_laps


BEGIN = b"LAPS/1 BEGIN\n"
ROW = b"1,1,2026-12-20T12:13:14.123,2026-12-20T12:13:15.123,1000,1000,turn,90"
HEADER = b"session,lap,started_local,ended_local,duration_ms,total_ms,trigger,orientation_deg\n"


class LapExportTests(unittest.TestCase):
    def setUp(self):
        self.enterContext(chdir(self.enterContext(tempfile.TemporaryDirectory())))
        self.device = self.enterContext(patch("export_laps.device"))
        self.dev = self.device.return_value.__enter__.return_value
        self.output = Path("laps.csv")

    def respond(self, data):
        self.dev.readline.side_effect = io.BytesIO(data).readline

    def test_default_export(self):
        rows = [ROW, b"1,2,,,2000,3000,button,180", b"1,3,,,500,3500,stop,270",
                b"2,1,,,830,830,knock,0"]
        frames = BEGIN + b"".join(b"L|" + row + b"\n" for row in rows) + b"LAPS/1 END 4\n"
        self.respond(frames.replace(b"\n", b"\r\n"))
        console = io.StringIO()
        with redirect_stdout(console), redirect_stderr(console):
            export_laps.main(["--port", "auto"])
        self.device.assert_called_once_with("auto")
        self.dev.write.assert_called_once_with(b"LAPS?\n")
        directory = Path("build/laps")
        path, = directory.iterdir()
        self.assertRegex(path.name, r"^laps-\d{8}-\d{6}-\d{6}\.csv$")
        self.assertEqual(directory.stat().st_mode & 0o077, 0)
        self.assertEqual(path.stat().st_mode & 0o077, 0)
        self.assertEqual(path.read_bytes(), HEADER + b"\n".join(rows) + b"\n")
        self.assertIn(str(path), console.getvalue())
        self.assertNotIn("2026-12-20", console.getvalue())

    def test_empty_log_and_split_frames(self):
        self.dev.readline.side_effect = [b"", b"LAPS/1 BE", b"GIN\n", b"LAPS/1 END 0", b"\n"]
        with redirect_stdout(io.StringIO()):
            export_laps.main(["--port", "mock", "--output", str(self.output)])
        self.device.assert_called_once_with("mock")
        self.assertEqual(self.output.read_bytes(), HEADER)

    def test_rejects_partial_or_invalid_streams(self):
        first = BEGIN + b"L|" + ROW + b"\n"
        for data in (b"", b"LAPS/1 BUSY\n", b"LAPS/1 ERROR\n", b"LAPS/2 BEGIN\n",
                     b"LAPS/1 END 0\n", BEGIN, BEGIN + b"L|" + ROW, first,
                     first + b"LAPS/1 END 1", first + b"LAPS/1 END 2\n",
                     first + b"LAPS/1 ERROR\n", first + BEGIN,
                     first + b"\xff\n", first + b"L|" + b"x" * 500 + b"\n"):
            with self.subTest(size=len(data)):
                self.respond(data)
                with self.assertRaises((ValueError, TimeoutError)):
                    export_laps.export_laps(output=self.output)
                self.assertFalse(list(Path.cwd().iterdir()))

    def test_rejects_bad_fields_without_printing_rows(self):
        for index, value in [(0, b"0"), (1, b"-1"), (2, b"2026-02-30T12:13:14.123"),
                             (3, b"2026-12-20T12:13:15"), (4, b"-100"), (5, b"=1+2"),
                             (6, b"unknown"), (7, b"45"), (7, b"90,extra")]:
            fields = ROW.split(b",")
            fields[index] = value
            self.respond(BEGIN + b"L|" + b",".join(fields) + b"\nLAPS/1 END 1\n")
            console = io.StringIO()
            with redirect_stdout(console), redirect_stderr(console), self.assertRaises(SystemExit) as err:
                export_laps.main(["--output", str(self.output)])
            self.assertNotEqual(err.exception.code, 0)
            self.assertNotIn("2026-12-20", console.getvalue())
            self.assertFalse(self.output.exists())

    def test_existing_destination_does_not_open_device(self):
        self.output.write_bytes(b"keep")
        with self.assertRaises(FileExistsError):
            export_laps.export_laps(output=self.output)
        self.device.assert_not_called()
        self.assertEqual(self.output.read_bytes(), b"keep")

    def test_competing_writer_wins_without_partial_file(self):
        def finish(*args):
            self.assertFalse(self.output.exists())
            self.output.write_bytes(b"another export")

        self.respond(BEGIN + b"L|" + ROW + b"\nLAPS/1 END 1\n")
        self.device.return_value.__exit__.side_effect = finish
        with self.assertRaises(FileExistsError):
            export_laps.export_laps(output=self.output)
        self.assertEqual(self.output.read_bytes(), b"another export")
        self.assertEqual(list(Path(".").iterdir()), [self.output])
