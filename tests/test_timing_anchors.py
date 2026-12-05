import math
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'module/runtime'))
from muse_timing_anchors import anchored_schedule


def words(count):
    return [(i, i + 1, 10 * i, 10 * i + 5, 'word') for i in range(count)]


class TimingAnchors(unittest.TestCase):
    def test_long_number_does_not_discard_following_acoustic_anchor(self):
        text = words(10)
        for i in range(2, 8):
            text[i] = (i, i + 1, 20, 39, 'digit')
        base = [(float(i), w[2], w[3]) for i, w in enumerate(text)]
        schedule, used = anchored_schedule(text, base, {0: .1, 1: 1., 2: 2., 8: 12., 9: 13.}, 15.)
        self.assertEqual(used, 5)
        self.assertEqual([s[0] for s in schedule[2:8]], [2.] * 6)
        self.assertEqual(schedule[8][0], 12.)
        self.assertEqual([s[1:] for s in schedule], [w[2:4] for w in text])

    def test_collapsed_alignment_cannot_jump_all_words_to_start(self):
        text = words(100)
        base = [(i * .5, w[2], w[3]) for i, w in enumerate(text)]
        result, used = anchored_schedule(text, base, dict.fromkeys(range(100), 0.), 50.)
        self.assertEqual(used, 0)
        self.assertEqual(result, base)

    def test_unaligned_gap_is_interpolated_between_real_positions(self):
        text = words(7)
        base = [(float(i), w[2], w[3]) for i, w in enumerate(text)]
        result, _ = anchored_schedule(text, base, {0: 0., 2: 3., 5: 12., 6: 13.}, 14.)
        self.assertEqual([s[0] for s in result[2:6]], [3., 6., 9., 12.])

    def test_invalid_and_backwards_anchors_are_ignored(self):
        text = words(6)
        result, used = anchored_schedule(text, [], {0: .1, 1: 3., 2: 2., 3: math.nan, 4: 5., 5: math.inf}, 8.)
        self.assertEqual(used, 3)
        self.assertTrue(all(a[0] <= b[0] for a, b in zip(result, result[1:])))
        self.assertTrue(all(0 <= v[0] < 8 for v in result))

    def test_complete_well_spaced_alignment_is_retained(self):
        text = words(4)
        result, used = anchored_schedule(text, [], {0: .2, 1: 1., 2: 2.5, 3: 4.}, 5.)
        self.assertEqual(used, 4)
        self.assertEqual([v[0] for v in result], [.2, 1., 2.5, 4.])

    def test_empty_and_invalid_duration_are_safe(self):
        self.assertEqual(anchored_schedule([], [], {}, 10), ([], 0))
        self.assertEqual(anchored_schedule(words(2), [], {}, 0), ([], 0))


if __name__ == '__main__':
    unittest.main()
