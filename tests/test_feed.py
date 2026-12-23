import argparse
import io
import json
import unittest
from datetime import datetime
from types import SimpleNamespace
from unittest.mock import mock_open, patch

from tools import feed


def chart(closes, base=100, price=95):
    return {"chart": {"result": [{
        "meta": {"currency": "USD", "regularMarketTime": 1738905600,
                 "regularMarketPrice": price, "chartPreviousClose": base},
        "timestamp": [1738800000 + i * 300 for i in range(len(closes))],
        "indicators": {"quote": [{"close": closes}]}
    }]}}


class FeedTests(unittest.TestCase):
    def test_tickers(self):
        self.assertEqual(feed.symbols_arg("Aapl, ^GSPC, BTC-USD"), ["AAPL", "^GSPC", "BTC-USD"])
        for invalid in ("a,b,c,d,e,f,g,h,i,j,k,l,m", "A,a", "A,", ".", "ABC|123", "ABC/DEF", "A" * 13):
            with self.assertRaises(argparse.ArgumentTypeError):
                feed.symbols_arg(invalid)

    @patch("tools.feed.datetime")
    def test_clock_and_watchlist(self, local):
        local.now.return_value = datetime(2026, 12, 20, 4, 30, 15)
        self.assertEqual(feed.clock_line(["XAA", "DEMO", "XCC", "YY", "XDD"]),
                         "T|04:30:15|2026-12-20|5|XAA,DEMO,XCC,YY,XDD")

    def test_position_precision_and_order(self):
        data = '{"BBB": 5.3, "AAA": 123456789.123456789012, "CCC": 1e-12}'
        with patch("builtins.open", mock_open(read_data=data)):
            self.assertEqual(feed.positions_line("test.json", ["AAA", "BBB", "CCC"]),
                             "H|AAA=123456789.123456789012,BBB=5.3,CCC=0.000000000001")

    def test_invalid_positions_do_not_leak_amounts(self):
        for data in ('{"AAA": -357.8}', '{"XXX": 357.8}', '{"AAA": "357.8"}',
                     '{"AAA": 357.8', '{"AAA": 0}', '{"AAA": 1e-13}', '{"AAA": true}',
                     '{"AAA": 1000000001}', '{"AAA": null}', '{"AAA": NaN}', '[]'):
            with patch("builtins.open", mock_open(read_data=data)):
                with self.assertRaises(ValueError) as error:
                    feed.positions_line("test.json", ["AAA"])
                self.assertNotIn("357.8", str(error.exception))

    def test_positions_stay_local_and_clear_when_absent(self):
        self.assertEqual(feed.positions_line(None, ["AAA"]), "H|-")
        with patch("builtins.open", mock_open(read_data="{}")):
            self.assertEqual(feed.positions_line("test.json", ["AAA"]), "H|-")
        argv = ["feed.py", "--once", "--symbols", "AAA,BBB", "--positions", "test.json"]
        with patch("sys.argv", argv), patch("sys.stdout", new_callable=io.StringIO) as out, \
                patch("builtins.open", mock_open(read_data='{"AAA": 1.5}')), patch("tools.feed.refresh") as fetch:
            self.assertEqual(feed.main(), 0)
            self.assertEqual(fetch.call_args.args[0], ["AAA", "BBB"])
            clock, holdings = out.getvalue().splitlines()
            self.assertTrue(clock.startswith("T|"))
            self.assertEqual(holdings, "H|AAA=1.5")

    def test_quote_stamp_change_and_gaps(self):
        self.assertEqual(
            feed.chart_line(1, "XAA", "1D", chart([100, None, 97.5, 95])),
            "Q|1|XAA|USD|1D|1738905600|95|-5.00|100,97.5,95|1738800000,1738800600,1738800900")
        self.assertIn("|95|18.75|", feed.chart_line(0, "XAA", "1M", chart([95], base=80)))

    def test_downsampling_preserves_ends(self):
        line = feed.chart_line(0, "BTC-USD", "1D", chart(range(1, 289)))
        points = list(map(float, line.split("|")[8].split(",")))
        times = list(map(int, line.split("|")[9].split(",")))
        self.assertEqual((len(points), points[0], points[-1]), (40, 1, 288))
        self.assertEqual(points, sorted(points))
        self.assertEqual(times, [1738800000 + (p - 1) * 300 for p in points])
        self.assertLess(len(line.encode("ascii")), 1450)

    def test_invalid_timestamp_pairs_rejected(self):
        response = chart([1, 2])
        for invalid in ([1738800000], [1738800000, -1], [1738800000, 2**32]):
            response["chart"]["result"][0]["timestamp"] = invalid
            with self.assertRaises(ValueError):
                feed.chart_line(1, "XAA", "1D", response)

    def test_no_fabricated_data(self):
        for invalid in (chart([]), chart([None]), chart([1, float("nan")]),
                        chart([1], base=0), chart([1], price=-1), {"chart": {"result": None}}):
            with self.assertRaises(ValueError):
                feed.chart_line(2, "MSFT", "1M", invalid)

    @patch("tools.feed.sys.stderr", new_callable=io.StringIO)
    @patch("tools.feed.urlopen")
    def test_partial_failure_keeps_other_period(self, fetch, stderr):
        fetch.side_effect = [TimeoutError("timeout"), io.StringIO(json.dumps(chart([10, 95])))]
        lines = []
        self.assertFalse(feed.refresh(["^GSPC"], lines.append))
        self.assertIn("1D unavailable", stderr.getvalue())
        self.assertEqual(lines, ["Q|0|^GSPC|USD|1M|1738905600|95|-5.00|10,95|1738800000,1738800300"])
        self.assertIn("%5EGSPC", fetch.call_args.args[0].full_url)

    @patch("tools.feed.list_ports.comports")
    def test_usb_port_must_be_unambiguous(self, ports):
        def bridge(name):
            return SimpleNamespace(device=name, vid=0x10C4, pid=0xEA60)
        ports.return_value = [bridge("/dev/tty.usb01"), bridge("/dev/cu.usb01")]
        self.assertEqual(feed.auto_port(), "/dev/cu.usb01")
        ports.return_value.append(bridge("/dev/cu.usb02"))
        with self.assertRaises(ValueError):
            feed.auto_port()

    @patch("tools.feed.serial.Serial")
    def test_serial_framing(self, serial):
        args = SimpleNamespace(port="/dev/cu.usb01", stdout=False, once=False)
        dev = serial.return_value.__enter__.return_value
        dev.readline.return_value = b"POCKET-KIT/1\r\n"
        with feed.output(args) as send:
            send("T|12:34:56|2026-12-20|2|XAA,YY")
        serial.assert_called_once_with(baudrate=115200, timeout=0.5, write_timeout=2)
        dev = serial.return_value.__enter__.return_value
        self.assertEqual(dev.port, args.port)
        self.assertFalse(dev.dtr or dev.rts)
        self.assertEqual(dev.write.call_args_list[0].args, (b"KIT?\n",))
        dev.write.assert_called_with(b"T|12:34:56|2026-12-20|2|XAA,YY\n")


    @patch("tools.feed.serial.Serial")
    def test_boot_retries_do_not_leak_into_photo_upload(self, serial):
        dev = serial.return_value.__enter__.return_value
        for duplicates in (0, 1, 2):
            with self.subTest(duplicates=duplicates):
                dev.reset_mock()
                dev.readline.side_effect = [b"boot\r\n", b"", b"",
                                            *([b"POCKET-KIT/1\r\n"] * (duplicates + 1)),
                                            *([b""] if duplicates < 2 else []),
                                            b"PHOTO/1 READY\r\n"]
                with feed.device("test") as port:
                    self.assertEqual(port.write.call_count, 3)
                    port.write(b"PHOTO|4|0\n")
                    self.assertEqual(port.readline(), b"PHOTO/1 READY\r\n")

    @patch("tools.feed.serial.Serial")
    def test_wrong_device_never_receives_positions(self, serial):
        dev = serial.return_value.__enter__.return_value
        dev.readline.return_value = b""
        with self.assertRaises(ValueError):
            with feed.device("test"):
                self.fail("handshake should have failed")
        self.assertTrue(all(call.args == (b"KIT?\n",) for call in dev.write.call_args_list))


if __name__ == "__main__":
    unittest.main()
