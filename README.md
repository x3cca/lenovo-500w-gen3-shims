# Lenovo 500w Gen 3 Linux shims

Two small DKMS modules that restore tablet mode and automatic display rotation
on the Lenovo 500w Gen 3 (machine type `82J3`) when its firmware devices are
not handled by the upstream Linux kernel.

- `lenovo_500w_tablet` reads the `YMC2017` hinge Hall sensor and reports
  `SW_TABLET_MODE`, allowing the desktop to disable the keyboard and touchpad.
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
sudo dnf install dkms kernel-devel-$(uname -r) iio-sensor-proxy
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
monitor-sensor
```

Fold the display fully back to test keyboard inhibition. Rotate the whole
device through all four orientations while `monitor-sensor` is running.

## Uninstall

```sh
sudo ./uninstall.sh
```

Reboot afterward so the original ACPI device layout is restored cleanly.

## License

GPL-2.0; see [LICENSE](LICENSE). The tablet module additionally permits later
GPL versions through its SPDX declaration.

