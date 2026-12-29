import math
import unittest

import placement

QUARTER = math.pi / 2
INF = math.inf


class rotations(unittest.TestCase):
    def assert_near(self, one, other):
        for have, want in zip(one, other):
            self.assertAlmostEqual(have, want, delta=1e-15)

    # A roll takes y to z, a pitch z to x and a yaw x to y; the roll comes first and the yaw last.
    def test_angles_turn_about_fixed_axes_in_the_order_roll_pitch_yaw(self):
        self.assert_near(placement.turned(placement.from_angles(QUARTER, 0, 0), (0, 1, 0)), (0, 0, 1))
        self.assert_near(placement.turned(placement.from_angles(0, QUARTER, 0), (0, 0, 1)), (1, 0, 0))
        self.assert_near(placement.turned(placement.from_angles(0, 0, QUARTER), (1, 0, 0)), (0, 1, 0))
        self.assert_near(placement.turned(placement.from_angles(QUARTER, QUARTER, QUARTER), (0, 1, 0)), (0, 1, 0))

    def test_a_quaternion_has_its_real_part_first_and_any_length(self):
        for length in (1.0, 0.5, 1e-3, 700.0):
            turn = placement.from_quaternion(length, 0, 0, length)
            self.assert_near(placement.turned(turn, (1, 0, 0)), (0, 1, 0))

    def test_the_angle_is_found_near_nothing_and_near_half_a_turn(self):
        for angle in (0.0, 1e-12, 1e-9, 1e-6, 0.5, QUARTER, 3.0, math.pi - 1e-9, math.pi):
            for start in (placement.UNTURNED, placement.from_angles(0.3, -1.1, 2.0)):
                turn = placement.product(start, placement.from_angles(angle, 0, 0))
                self.assertAlmostEqual(placement.angle_between(start, turn), angle, delta=1e-14)


class places(unittest.TestCase):
    # At 1 0 0 and turned by a quarter to the left, 2 0 0 further ahead lies at 1 2 0.
    def test_a_place_is_composed_from_the_outside_in(self):
        outer = (placement.from_angles(0, 0, QUARTER), (1.0, 0.0, 0.0))
        turn, shift = placement.composed(outer, (placement.UNTURNED, (2.0, 0.0, 0.0)))
        self.assertAlmostEqual(math.dist(shift, (1, 2, 0)), 0, delta=1e-15)
        self.assertAlmostEqual(placement.angle_between(turn, outer[0]), 0, delta=1e-15)

    def test_the_inverse_leads_back(self):
        place = (placement.from_angles(0.4, 1.2, -2.0), (3.0, -4.0, 5.0))
        for turn, shift in (placement.composed(place, placement.inverse(place)),
                            placement.composed(placement.inverse(place), place)):
            self.assertAlmostEqual(math.hypot(*shift), 0, delta=1e-14)
            self.assertAlmostEqual(placement.angle_between(turn, placement.UNTURNED), 0, delta=1e-14)


class gaps(unittest.TestCase):
    def agree(self, ours, theirs):
        return placement.gap(ours, theirs) is None

    def test_a_number_agrees_within_the_tolerance_of_its_size(self):
        self.assertTrue(self.agree(0.5, 0.5 + 0.9e-9))
        self.assertFalse(self.agree(0.5, 0.5 + 1.1e-9))
        self.assertTrue(self.agree(1e6, 1e6 + 0.9e-3))
        self.assertFalse(self.agree(1e6, 1e6 + 1.1e-3))

    def test_a_position_agrees_within_the_tolerance_of_its_length(self):
        self.assertTrue(self.agree((3e5, 4e5, 0.0), (3e5, 4e5, 4.9e-4)))
        self.assertFalse(self.agree((3e5, 4e5, 0.0), (3e5, 4e5, 5.1e-4)))
        self.assertFalse(self.agree((0.0, 0.0, 0.0), (0.0, 0.0, 1.1e-9)))

    def test_infinities_agree_with_their_like_alone(self):
        self.assertTrue(self.agree(INF, INF))
        self.assertTrue(self.agree(-INF, -INF))
        for ours, theirs in ((INF, -INF), (INF, 1e308), (1e308, INF), (math.nan, 1.0), (1.0, math.nan), (math.nan, math.nan)):
            with self.subTest(ours=ours, theirs=theirs):
                self.assertFalse(self.agree(ours, theirs))
        self.assertFalse(self.agree((math.nan, 0.0, 0.0), (0.0, 0.0, 0.0)))

    # At a pitch of a quarter turn only roll - yaw counts.
    def test_two_triples_for_one_rotation_agree(self):
        self.assertTrue(self.agree(placement.from_angles(0.7, QUARTER, 0.2), placement.from_angles(0.5, QUARTER, 0)))
        self.assertTrue(self.agree(placement.from_angles(math.pi, 0, 0), placement.from_angles(-math.pi, 0, 0)))
        self.assertFalse(self.agree(placement.from_angles(0.7, QUARTER, 0.2), placement.from_angles(0.7, QUARTER, 0)))

    def test_a_rotation_agrees_within_an_angle(self):
        start = placement.from_angles(0.3, 0.2, 0.1)
        for angle, whether in ((0.9e-9, True), (1.1e-9, False), (math.pi, False)):
            turn = placement.product(start, placement.from_angles(0, angle, 0))
            self.assertEqual(self.agree(turn, start), whether)

    def test_texts_agree_when_equal_and_choices_when_they_share_one(self):
        self.assertTrue(self.agree("base", "base"))
        self.assertFalse(self.agree("base", "Base"))
        self.assertTrue(self.agree(frozenset(["no"]), frozenset(["yes", "no"])))
        self.assertFalse(self.agree(frozenset(["no"]), frozenset(["yes"])))
        self.assertFalse(self.agree("1.0", 1.0))


if __name__ == "__main__":
    unittest.main()
