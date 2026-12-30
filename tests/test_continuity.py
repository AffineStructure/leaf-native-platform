import io
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from continuity import COLUMNS, read_csv, summarize


class PlaybackTests(unittest.TestCase):
    def setUp(self):
        self.run_data = dict(zip(COLUMNS, (60, 60, 60, 22050, 22050, 100, 8, 0, 0, 0)))

    def test_multiple_runs(self):
        result = summarize([self.run_data, dict(self.run_data, peak=15)])
        self.assertEqual(result["runs"], 2)
        self.assertEqual(result["presented"], 120)
        self.assertEqual(result["received_pairs"], 44100)
        self.assertEqual(result["peak"], 15)

    def test_reject_bad_run(self):
        for key, value in (("drawn", 59), ("presented", 61), ("received_pairs", 0),
                           ("mixed_pairs", 22051), ("peak", 0), ("monitor_blocks", 0),
                           ("silent_blocks", 1), ("transport_errors", 1),
                           ("lost_frames", 2), ("lost_frames", -1), ("drawn", 60.0)):
            with self.subTest(key=key), self.assertRaisesRegex(ValueError, "Run 2"):
                summarize([self.run_data, dict(self.run_data, **{key: value})])

    def test_no_signal(self):
        for row in (dict(self.run_data, mixed_pairs=0, received_pairs=0),
                    dict(self.run_data, frames=0, drawn=0, presented=0)):
            with self.assertRaises(ValueError):
                summarize([row])

    def test_do_not_cancel_errors_between_runs(self):
        with self.assertRaises(ValueError):
            summarize([dict(self.run_data, received_pairs=n) for n in (22049, 22051)])

    def test_parse(self):
        header = ",".join(COLUMNS)
        values = ",".join(str(n) for n in self.run_data.values())
        text = header + "\n" + values + "\n"
        self.assertEqual(summarize(read_csv(io.StringIO(text)))["frames"], 60)
        for bad in ("", header, text.replace("peak", "frames"), text.replace("22050", "x"),
                    text.replace("peak", "other"), text.rstrip() + ",extra"):
            with self.assertRaises((KeyError, ValueError)):
                summarize(read_csv(io.StringIO(bad)))


if __name__ == "__main__":
    unittest.main()
