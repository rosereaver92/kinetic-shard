"""Algorithm unit tests only. These arithmetic fixtures are never performance measurements."""
import unittest

from optical import measure


def wave(ms: int, n: int, skip: int = -1):
    for i in range(n):
        for t in range(0, 310000, 100):
            yield t + i * 310000, float(2000 <= t < 9000), float(0 <= t - 2000 - ms * 1000 < 60000 and i != skip)


class OpticalTests(unittest.TestCase):
    def test_limit(self):
        for ms in (27, 28, 29):
            report = measure(wave(ms, 100), 0.5, 0.5)
            self.assertEqual(report["p99_ms"], ms)
            self.assertEqual(report["observed_under_28_ms"], ms < 28)

    def test_short(self):
        self.assertFalse(measure(wave(20, 99), 0.5, 0.5)["observed_under_28_ms"])

    def test_lost(self):
        r = measure(wave(20, 101, skip=9), 0.5, 0.5)
        self.assertEqual(r["unanswered"], 1)
        self.assertFalse(r["observed_under_28_ms"])

    def test_bad_clock(self):
        with self.assertRaises(ValueError):
            measure([(0, 0, 0), (150, 1, 0), (200, 1, 1)], 0.5, 0.5)


if __name__ == "__main__":
    unittest.main()
