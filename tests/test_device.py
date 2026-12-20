import io
import os
import sys
import tempfile
import unittest
from pathlib import Path
from datetime import datetime
from unittest.mock import Mock, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import flash
import load
import wifi


class DeviceTests(unittest.TestCase):
    def test_cache_selects_only_matching_quotes(self):
        path = Mock()
        month = "Q|0|AAA|USD|1M|1738905600|15|0|15|1738905600"
        day = month.replace("1M", "1D")
        path.read_text.return_value = f"T|old\nW|forget\nH|AAA=33\n{month}\n{day}\n"
        self.assertEqual(load.charts(path, ["AAA"]), [month, day])
        with self.assertRaises(ValueError):
            load.charts(path, ["BBB"])
        path.read_text.return_value = day
        with self.assertRaises(ValueError):
            load.charts(path, ["AAA"])

    @patch("load.time.sleep")
    @patch("sys.stdout", new_callable=io.StringIO)
    def test_offline_install(self, out, sleep):
        dev = Mock()
        stamp = datetime.now().isoformat(timespec="seconds")
        report = (f"POCKET-STATUS/1 board=core2 display=320x240 time={stamp} "
                  "storage=1 settings=1 charts=2 saved=2 group=1 points=2 ").encode()
        dev.readline.side_effect = [report+b"uptime=7000", report+b"uptime=9000",
                                    *([b"boot message"]*20), b"POCKET-KIT/1",
                                    report+b"uptime=1550"]
        load.install(dev, ["AAA"], "H|AAA=123.45", ["Q|day","Q|month"])
        self.assertTrue(any(c.args[0] == b"H|AAA=123.45\n" for c in dev.write.call_args_list))
        self.assertNotIn("123.45", out.getvalue())
        self.assertIn("after restart", out.getvalue())

    def test_unknown_board_rejected_before_holdings(self):
        dev = Mock()
        dev.readline.return_value = b"POCKET-STATUS/1 board=other display=320x240"
        with self.assertRaisesRegex(ValueError, "identify"):
            load.install(dev, ["AAA"], "H|AAA=123.45", [])
        dev.write.assert_called_once_with(b"STATUS?\n")

    def test_missing_save_or_unavailable_basket(self):
        with self.assertRaisesRegex(ValueError, "saved"):
            load.check({"settings":"1", "charts":"2", "saved":"1"}, 2, 1)
        with self.assertRaisesRegex(ValueError, "missing quotes"):
            load.check({"settings":"1", "charts":"2", "saved":"2", "group":"0"}, 2, 1)

    def test_wifi_framing(self):
        self.assertEqual(wifi.encode_network("Net|A", "12345678"), b"W|4e65747c41|3132333435363738\n")
        for name, key in [("", "12345678"), ("office", "short"), ("x"*33, "12345678")]:
            with self.assertRaises(ValueError):
                wifi.encode_network(name, key)

    def test_no_upload_after_incomplete_backup(self):
        with tempfile.TemporaryDirectory() as temp:
            original = Path.cwd()
            try:
                os.chdir(temp)
                tool = Path(".platformio/packages/tool-esptoolpy/esptool.py")
                tool.parent.mkdir(parents=True)
                tool.touch()
                with patch.dict(os.environ, {"PLATFORMIO_CORE_DIR": ".platformio"}), \
                        patch("flash.subprocess.run") as call:
                    call.side_effect = lambda args, **kw: Path(args[-1]).write_bytes(b"too short")
                    with self.assertRaisesRegex(ValueError, "mismatch"):
                        flash.flash("mock-port")
                    self.assertEqual(call.call_count, 1)
                    self.assertIn("read_flash", call.call_args.args[0])
            finally:
                os.chdir(original)
