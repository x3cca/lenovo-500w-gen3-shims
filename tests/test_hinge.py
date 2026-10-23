import importlib.util
import math
from pathlib import Path
import unittest

spec = importlib.util.spec_from_file_location(
    'hinge', Path(__file__).resolve().parents[1] / 'hinge/lenovo-500w-hinge.py')
hinge = importlib.util.module_from_spec(spec)
spec.loader.exec_module(hinge)


class HingeTests(unittest.TestCase):
    def test_measured_positions(self):
        for first, second, expected in (
            ((-23, -18, 1021), (-998, 170, -278), 107),
            ((-20, -15, 1011), (-2, 181, -1032), 181),
            ((40, -963, 415), (950, -7, -364), 316),
        ):
            with self.subTest(expected=expected):
                self.assertAlmostEqual(hinge.hinge_angle(
                    tuple(v * .009571 for v in first),
                    tuple(v * .009571 for v in second)), expected, delta=1)

    def test_angle_independent_of_whole_device_tilt(self):
        for angle in (90, 180, 190, 200, 270, 330):
            for tilt in (-80, 0, 65):
                a, b = map(math.radians, (tilt, tilt - angle))
                first = (0, -9.81 * math.sin(a), 9.81 * math.cos(a))
                second = (9.81 * math.sin(b), 0, 9.81 * math.cos(b))
                self.assertEqual(hinge.hinge_angle(first, second), angle)

    def test_rejects_motion_vertical_hinge_and_closed_seam(self):
        for first, second in (
            ((0, 0, 0), (0, 0, 9.81)),
            ((0, 0, 20), (0, 0, 9.81)),
            ((9.81, 0, 0), (0, 0, 9.81)),
            ((0, 0, 9.81), (0, 9.81, 0)),
            ((0, 0, 9.81), (0, 0, 9.81)),
        ):
            self.assertIsNone(hinge.hinge_angle(first, second))


if __name__ == '__main__':
    unittest.main()
