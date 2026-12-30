from pathlib import Path
import itertools
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "host"))
from input_sources import ButtonSources


class InputTest(unittest.TestCase):
    def setUp(self):
        self.edges = []
        self.events = []
        self.pad = ButtonSources(lambda *edge: self.edges.append(edge), self.events.append)

    def flush(self):
        while self.events:
            self.events.pop(0)()

    def test_every_release_order(self):
        sources = ("key_z", "key_a", ("pointer", 1))
        for order in itertools.permutations(sources):
            self.edges.clear()
            for src in sources:
                self.pad.press(src, "A")
            for src in order[:-1]:
                self.pad.release(src)
            self.assertEqual(self.edges, [("A", True)])
            self.pad.release(order[-1])
            self.assertEqual(self.edges, [("A", True), ("A", False)])

    def test_repeat(self):
        self.pad.press("key", "A", 9)
        self.pad.press("key", "A", 10)
        self.pad.release("key", 11)
        self.pad.press("key", "A", 11)
        self.flush()
        self.assertEqual(self.edges, [("A", True)])
        self.pad.release("key", 12)
        self.flush()
        self.pad.release("key", 13)
        self.assertEqual(self.edges, [("A", True), ("A", False)])

    def test_distinct_repress_before_idle(self):
        self.pad.press("left", "L", 1)
        self.pad.release("left", 2)
        self.pad.press("left", "L", 3)
        self.flush()
        self.assertEqual(self.edges, [("L", True), ("L", False), ("L", True)])

    def test_focus_loss(self):
        self.pad.press("z", "A", 9)
        self.pad.press("touch", "A")
        self.pad.press("left", "L")
        self.pad.release("z", 10)
        self.pad.release_all()
        self.pad.release_all()
        self.pad.press("z", "A", 11)
        self.flush()
        self.assertEqual(self.edges, [("A", True), ("L", True), ("A", False),
                                      ("L", False), ("A", True)])

    def test_move_between_buttons(self):
        self.pad.press("touch", "A")
        self.pad.press("touch", "B")
        self.pad.release("touch")
        self.assertEqual(self.edges, [("A", True), ("A", False),
                                      ("B", True), ("B", False)])

    def test_silent_reset_on_pause(self):
        self.pad.press("touch", "A")
        self.pad.release("touch", 23)
        self.pad.release_all(notify=False)
        self.pad.press("touch", "A")
        self.pad.release("touch", 23)
        self.events.pop(0)()
        self.assertEqual(self.edges, [("A", True), ("A", True)])
        self.flush()
        self.assertEqual(self.edges[-1], ("A", False))

    def test_immediate_without_defer(self):
        pad = ButtonSources(lambda *edge: self.edges.append(edge))
        pad.press("x", "B", 12)
        pad.release("x", 30)
        self.assertEqual(self.edges, [("B", True), ("B", False)])

    def test_invalid_button(self):
        with self.assertRaises(ValueError):
            self.pad.press("x", "")


if __name__ == "__main__":
    unittest.main()
