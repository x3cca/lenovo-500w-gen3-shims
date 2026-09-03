#!/bin/sh
set -eu

if [ "$(id -u)" -ne 0 ]; then
	echo "Run as root: sudo ./install.sh" >&2
	exit 1
fi

product=$(cat /sys/class/dmi/id/product_name)
vendor=$(cat /sys/class/dmi/id/sys_vendor)
if [ "$vendor" != "LENOVO" ] || [ "$product" != "82J3" ]; then
	echo "Unsupported system: $vendor $product (expected LENOVO 82J3)" >&2
	exit 1
fi

command -v dkms >/dev/null || {
	echo "dkms is required; install it with dnf first" >&2
	exit 1
}

install_module() {
	name=$1
	source_dir=$2
	target="/usr/src/$name-1.0"

	install -d "$target"
	install -m 0644 "$source_dir/Makefile" "$target/Makefile"
	install -m 0644 "$source_dir/dkms.conf" "$target/dkms.conf"
	install -m 0644 "$source_dir"/*.c "$target/"

	dkms status -m "$name" -v 1.0 2>/dev/null | grep -q . ||
		dkms add -m "$name" -v 1.0
	dkms install -m "$name" -v 1.0 --force
}

install_module lenovo-500w-tablet tablet
install_module lenovo-500w-accel accelerometer

install -m 0644 config/lenovo-500w-tablet.conf \
	/etc/modules-load.d/lenovo-500w-tablet.conf
install -m 0644 config/lenovo-500w-accel.conf \
	/etc/modules-load.d/lenovo-500w-accel.conf
install -m 0644 config/61-lenovo-500w-sensor.rules \
	/etc/udev/rules.d/61-lenovo-500w-sensor.rules

depmod -a
udevadm control --reload-rules
modprobe lenovo_500w_tablet
modprobe lenovo_500w_accel
udevadm trigger --subsystem-match=iio

echo "Installed. Reboot if DKMS/MOK enrollment or the sensor service requires it."

