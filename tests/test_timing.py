from pathlib import Path
import sys
import unittest
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from timing import summarize
from latency import summarize as latency


class TimingTest(unittest.TestCase):
    def test_slow_window(self):
        samples = [(i, i*20000+(30000 if i >= 30 else 0)) for i in range(121)]
        result = summarize(samples)
        self.assertEqual(result["frames"], 121)
        self.assertEqual(result["longest_ms"], 50)
        self.assertEqual(result["p95_ms"], 20)
        self.assertEqual(result["over_25_ms"], 1)
        self.assertAlmostEqual(result["slowest_window_fps"], 60/1.23, places=3)

    def test_input_latency(self):
        stats = latency([(100, 101, 200), (200100, 350100, 350099)])
        self.assertEqual(stats["visible"]["misses"], 1)
        self.assertEqual(stats["audible"]["misses"], 0)
        self.assertEqual(stats["audible"]["max_ms"], 149.999)
        for s in [[], [(1, 0, 1)], [(3, 4, 2)], [(2, 2, 2), (2, 3, 3)]]:
            with self.assertRaises(ValueError):
                latency(s)

    def test_bad_sequences(self):
        for seq in [[(1, 0)], [(1, 2), (3, 3)], [(1, 3), (2, 3)], [(4, 1), (4, 2)]]:
            with self.assertRaises(ValueError):
                summarize(seq)


if __name__ == "__main__":
    unittest.main()
