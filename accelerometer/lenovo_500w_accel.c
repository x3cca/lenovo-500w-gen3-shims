// SPDX-License-Identifier: GPL-2.0
/* Lenovo 500w Gen 3 SMOC103 dual-LIS2DW12 firmware compatibility bridge. */
#include <linux/device.h>
#include <linux/dmi.h>
#include <linux/i2c.h>
#include <linux/module.h>

static struct i2c_client *display_client;
static struct i2c_client *base_client;

static const struct dmi_system_id supported[] = {
	{
		.matches = {
			DMI_MATCH(DMI_SYS_VENDOR, "LENOVO"),
			DMI_MATCH(DMI_PRODUCT_NAME, "82J3"),
		},
	},
	{}
};
MODULE_DEVICE_TABLE(dmi, supported);

static int add_sensor(int bus, unsigned short addr, struct i2c_client **out)
{
	struct i2c_board_info info = {
		I2C_BOARD_INFO("lis2dw12", addr),
	};
	struct i2c_adapter *adapter;
	struct i2c_client *client;

	adapter = i2c_get_adapter(bus);
	if (!adapter)
		return -ENODEV;
	client = i2c_new_client_device(adapter, &info);
	i2c_put_adapter(adapter);
	if (IS_ERR(client))
		return PTR_ERR(client);
	*out = client;
	return 0;
}

static int __init lenovo_500w_accel_init(void)
{
	struct device *dev;
	int ret;

	if (!dmi_check_system(supported))
		return -ENODEV;

	/* Replace the unsupported firmware placeholder with the two LIS2DW12
	 * devices confirmed by their WHO_AM_I value (0x44).
	 */
	dev = bus_find_device_by_name(&i2c_bus_type, NULL, "i2c-SMOC103:00");
	if (!dev)
		return -ENODEV;
	i2c_unregister_device(to_i2c_client(dev));
	put_device(dev);

	ret = add_sensor(2, 0x19, &display_client);
	if (ret)
		return ret;
	ret = add_sensor(3, 0x18, &base_client);
	if (ret) {
		i2c_unregister_device(display_client);
		display_client = NULL;
		return ret;
	}

	pr_info("Lenovo 500w Gen 3 display/base LIS2DW12 sensors registered\n");
	return 0;
}

static void __exit lenovo_500w_accel_exit(void)
{
	if (base_client)
		i2c_unregister_device(base_client);
	if (display_client)
		i2c_unregister_device(display_client);
}

module_init(lenovo_500w_accel_init);
module_exit(lenovo_500w_accel_exit);

MODULE_AUTHOR("Local compatibility fix");
MODULE_DESCRIPTION("Lenovo 500w Gen 3 SMOC103 dual accelerometer bridge");
MODULE_LICENSE("GPL");

