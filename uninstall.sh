#!/bin/sh
set -eu

if [ "$(id -u)" -ne 0 ]; then
	echo "Run as root: sudo ./uninstall.sh" >&2
	exit 1
fi

rm -f /etc/modules-load.d/lenovo-500w-tablet.conf
rm -f /etc/modules-load.d/lenovo-500w-accel.conf
rm -f /etc/udev/rules.d/61-lenovo-500w-sensor.rules

dkms remove -m lenovo-500w-tablet -v 1.0 --all || true
dkms remove -m lenovo-500w-accel -v 1.0 --all || true
rm -rf /usr/src/lenovo-500w-tablet-1.0
rm -rf /usr/src/lenovo-500w-accel-1.0

depmod -a
udevadm control --reload-rules
echo "Removed. Reboot to restore the firmware's original device layout."

