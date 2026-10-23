#!/usr/bin/python3
"""Feed the Lenovo 82J3 tablet switch using its dual LIS2DW12 sensors."""
import math
from pathlib import Path
import time

IIO = Path('/sys/bus/iio/devices')
SWITCH = Path('/sys/bus/platform/drivers/lenovo-500w-tablet')


def sensor(address):
    for path in IIO.glob('iio:device*'):
        if path.resolve().parent.name == address:
            if (path / 'name').read_text().strip() == 'lis2dw12':
                return path
    raise OSError(f'Missing accelerometer {address}')


def sample(path):
    # 1 Hz direct reads take a second per axis. Use 12 Hz for timely switching.
    frequency = path / 'sampling_frequency'
    if float(frequency.read_text()) < 12:
        frequency.write_text('12\n')
    return tuple(float((path / f'in_accel_{axis}_raw').read_text()) *
                 float((path / f'in_accel_{axis}_scale').read_text())
                 for axis in 'xyz')


def hinge_angle(first, second):
    # Verified on 82J3 at typing, flat and tent positions. The hinge axes
    # are X on 2-0019 and Y on 3-0018; project gravity perpendicular to them.
    x0, y0, z0 = first
    x1, y1, z1 = second
    for vector, projection in ((first, math.hypot(y0, z0)),
                               (second, math.hypot(x1, z1))):
        length = math.sqrt(sum(value * value for value in vector))
        # Motion and a near-vertical hinge make gravity-based angles unreliable.
        if not 7 < length < 12.5 or projection < 0.35 * length:
            return None
    angle = math.degrees(math.atan2(-y0, z0) - math.atan2(x1, z1)) % 360
    # Noise around the closed seam must not look like a fully folded hinge.
    # The Hall switch independently handles the fully folded position.
    if angle < 20 or angle > 340:
        return None
    return round(angle)


def switch_path():
    return next(SWITCH.glob('*/hinge_angle'))


def main():
    previous = None
    while True:
        try:
            target = switch_path()
            angle = hinge_angle(sample(sensor('2-0019')), sample(sensor('3-0018')))
            # Require two consistent samples before changing the switch.
            if angle is not None:
                if previous is not None and abs(angle - previous) <= 10:
                    target.write_text(f'{angle}\n')
                previous = angle
            else:
                previous = None
                # Preserve the last state briefly if the hinge is vertical;
                # the kernel expires it after 15 seconds without a good sample.
        except (OSError, ValueError, StopIteration):
            previous = None
        time.sleep(0.25)


if __name__ == '__main__':
    main()
