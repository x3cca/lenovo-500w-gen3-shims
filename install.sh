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
	# Rebuild when updating sources without changing the DKMS version.
	dkms build -m "$name" -v 1.0 --force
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

install -d /usr/local/libexec
install -m 0644 hinge/lenovo-500w-hinge.py /usr/local/libexec/lenovo-500w-hinge.py
install -m 0644 config/lenovo-500w-hinge.service /etc/systemd/system/lenovo-500w-hinge.service
systemctl daemon-reload
systemctl enable lenovo-500w-hinge.service

depmod -a
udevadm control --reload-rules
modprobe lenovo_500w_tablet
modprobe lenovo_500w_accel
udevadm trigger --subsystem-match=iio
systemctl restart lenovo-500w-hinge.service

echo "Installed. Reboot to load updated modules and start tent-mode detection."

