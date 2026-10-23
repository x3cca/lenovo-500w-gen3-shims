# Lenovo 500w Gen 3 Linux shims

Two small DKMS modules that restore tablet mode and automatic display rotation
on the Lenovo 500w Gen 3 (machine type `82J3`) when its firmware devices are
not handled by the upstream Linux kernel.

- `lenovo_500w_tablet` reports `SW_TABLET_MODE`, allowing the desktop to
  disable the keyboard and touchpad. The `lenovo-500w-hinge` service reads both
  accelerometers and enters tablet mode at 200°, including tent and stand
  positions. It returns to laptop mode at 190° to avoid switching repeatedly
  near the threshold. The original `YMC2017` Hall switch handles fully folded mode.
- `lenovo_500w_accel` exposes the display and base LIS2DW12 accelerometers
  hidden behind the unsupported `SMOC103` ACPI device.
- The udev rule identifies the display sensor and supplies its tested mount
  matrix for correct GNOME screen rotation.

## Scope and warning

This is hardware-specific compatibility code. Both modules are restricted to
the firmware interfaces found on the Lenovo 500w Gen 3; the accelerometer shim
also checks DMI product name `82J3`. Do not install it on another model without
first verifying its ACPI paths, I2C buses, addresses, and sensor orientation.

Tested on Fedora 44 with kernels `6.19.10-300.fc44.x86_64` and
`7.1.12-200.fc44.x86_64`, GNOME/Wayland, and Secure Boot enabled.

## Install

Install the build dependencies first:

```sh
sudo dnf install dkms kernel-devel-$(uname -r) iio-sensor-proxy python3
```

Then run:

```sh
sudo ./install.sh
```

DKMS signs modules automatically when Secure Boot is enabled. On a new DKMS
setup, enroll its public key when prompted by Fedora's MOK workflow and reboot.
Never copy or publish the private key from `/var/lib/dkms`.

After reboot, verify:

```sh
dkms status
lsmod | grep -E 'lenovo_500w_(tablet|accel)'
systemctl status lenovo-500w-hinge.service
monitor-sensor
```

Open the screen past 200° and test keyboard inhibition in tent mode, then
return below 190° and verify the keyboard and touchpad work again. Also test
fully folded mode. Rotate the whole device through all four orientations
while `monitor-sensor` is running.

The helper uses the board-specific raw axes at I2C addresses `2-0019` and
`3-0018`, independently of the desktop's display rotation matrix. It requires
two consistent gravity readings, so switching takes about 1–2 seconds. Motion
or a nearly vertical hinge prevents a reliable angle measurement; the last
valid estimate expires after 15 seconds and the driver falls back to the Hall
switch. Angles within 20° of the closed/folded seam also use this fallback.
The root-only `hinge_angle` sysfs attribute accepts degrees 0–360, or `-1` to
invalidate the estimate. Reboot after upgrading to load the new kernel module.

For development, run `python3 -m unittest discover -s tests` and `make -C tablet`.

## Uninstall

```sh
sudo ./uninstall.sh
```

Reboot afterward so the original ACPI device layout is restored cleanly.

## License

GPL-2.0; see [LICENSE](LICENSE). The tablet module additionally permits later
GPL versions through its SPDX declaration.

