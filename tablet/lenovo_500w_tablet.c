// SPDX-License-Identifier: GPL-2.0-or-later
/* Lenovo 500w Gen 3 (82J3) legacy YMC2017 tablet-mode compatibility. */

#include <linux/acpi.h>
#include <linux/input.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/platform_device.h>
#include <linux/workqueue.h>

#define YMC_POLL_INTERVAL_MS 250
#define YMC_HALL_PATH "\\_SB.PC00.LPCB.H_EC.HLSS"

/* HLSS values: 0 is neither end stop, 1 is lid closed, 2 is folded back. */
#define YMC_HALL_CLOSED 1
#define YMC_HALL_FOLDED 2

struct ymc_legacy {
	struct platform_device *pdev;
	struct input_dev *input;
	struct delayed_work poll_work;
	acpi_handle hall_handle;
	u64 hall_raw;
	bool hall_valid;
	bool tablet_mode;
	struct mutex lock;
	unsigned long hinge_updated;
	bool hinge_valid;
	bool hinge_tablet;
};

static void ymc_report_state(struct platform_device *pdev,
			     struct ymc_legacy *ymc, u64 raw)
{
	bool tablet_mode;

	/* Userspace refreshes the angle from the two IIO accelerometers.
	 * Keep the Hall switch usable if the helper stops or sensors disappear.
	 */
	mutex_lock(&ymc->lock);
	if (raw == YMC_HALL_CLOSED)
		/* A closed lid is not a tablet; drop any stale angle too. */
		ymc->hinge_valid = false;
	tablet_mode = raw == YMC_HALL_FOLDED ||
		(ymc->hinge_valid &&
		 time_before(jiffies, ymc->hinge_updated + 15 * HZ) &&
		 ymc->hinge_tablet);

	if (!ymc->hall_valid || raw != ymc->hall_raw)
		dev_info(&pdev->dev, "hall sensor raw state 0x%llx\n", raw);

	ymc->hall_raw = raw;
	ymc->hall_valid = true;
	if (tablet_mode == ymc->tablet_mode)
		goto out;

	ymc->tablet_mode = tablet_mode;
	input_report_switch(ymc->input, SW_TABLET_MODE, tablet_mode);
	input_sync(ymc->input);
	dev_info(&pdev->dev, "tablet mode %s\n",
		 tablet_mode ? "on" : "off");
out:
	mutex_unlock(&ymc->lock);
}

/* Degrees from closed (0) through flat (180) to folded back (360).
 * Only root can supply angles; -1 invalidates the accelerometer estimate.
 */
static ssize_t hinge_angle_store(struct device *dev,
				struct device_attribute *attr,
				const char *buf, size_t count)
{
	struct ymc_legacy *ymc = dev_get_drvdata(dev);
	int angle, error;

	error = kstrtoint(buf, 10, &angle);
	if (error)
		return error;
	if (angle < -1 || angle > 360)
		return -EINVAL;

	mutex_lock(&ymc->lock);
	ymc->hinge_valid = angle >= 0;
	ymc->hinge_updated = jiffies;
	if (angle >= 200)
		ymc->hinge_tablet = true;
	else if (angle <= 190)
		ymc->hinge_tablet = false;
	mutex_unlock(&ymc->lock);
	mod_delayed_work(system_wq, &ymc->poll_work, 0);
	return count;
}
static DEVICE_ATTR_WO(hinge_angle);

static struct attribute *ymc_attrs[] = {
	&dev_attr_hinge_angle.attr,
	NULL,
};
ATTRIBUTE_GROUPS(ymc);

static void ymc_poll_work(struct work_struct *work)
{
	struct ymc_legacy *ymc =
		container_of(to_delayed_work(work), struct ymc_legacy, poll_work);
	struct platform_device *pdev = ymc->pdev;
	unsigned long long raw;
	acpi_status status;

	status = acpi_evaluate_integer(ymc->hall_handle, NULL, NULL, &raw);
	if (ACPI_SUCCESS(status))
		ymc_report_state(pdev, ymc, raw);

	schedule_delayed_work(&ymc->poll_work,
			      msecs_to_jiffies(YMC_POLL_INTERVAL_MS));
}

static void ymc_legacy_notify(acpi_handle handle, u32 event, void *context)
{
	struct platform_device *pdev = context;
	struct ymc_legacy *ymc = platform_get_drvdata(pdev);

	if (event != 0x90) {
		dev_dbg(&pdev->dev, "ignoring ACPI event 0x%x\n", event);
		return;
	}

	mod_delayed_work(system_wq, &ymc->poll_work, 0);
}

static int ymc_legacy_probe(struct platform_device *pdev)
{
	struct acpi_device *adev = ACPI_COMPANION(&pdev->dev);
	struct ymc_legacy *ymc;
	int error;

	if (!adev)
		return -ENODEV;

	ymc = devm_kzalloc(&pdev->dev, sizeof(*ymc), GFP_KERNEL);
	if (!ymc)
		return -ENOMEM;
	ymc->pdev = pdev;
	mutex_init(&ymc->lock);

	ymc->input = devm_input_allocate_device(&pdev->dev);
	if (!ymc->input)
		return -ENOMEM;

	ymc->input->name = "Lenovo 500w Tablet Mode Switch";
	ymc->input->phys = "YMC2017/input0";
	ymc->input->id.bustype = BUS_HOST;
	ymc->input->dev.parent = &pdev->dev;
	input_set_capability(ymc->input, EV_SW, SW_TABLET_MODE);

	platform_set_drvdata(pdev, ymc);
	INIT_DELAYED_WORK(&ymc->poll_work, ymc_poll_work);
	error = acpi_get_handle(NULL, YMC_HALL_PATH, &ymc->hall_handle);
	if (ACPI_FAILURE(error)) {
		dev_err(&pdev->dev, "cannot resolve EC hall sensor %s\n",
			YMC_HALL_PATH);
		return -ENODEV;
	}
	error = input_register_device(ymc->input);
	if (error)
		return error;

	input_report_switch(ymc->input, SW_TABLET_MODE, 0);
	input_sync(ymc->input);

	error = acpi_dev_install_notify_handler(adev, ACPI_DEVICE_NOTIFY,
						ymc_legacy_notify, pdev);
	if (error)
		return error;
	schedule_delayed_work(&ymc->poll_work, 0);

	dev_info(&pdev->dev, "legacy YMC2017 tablet switch registered (EC polling)\n");
	return 0;
}

static void ymc_legacy_remove(struct platform_device *pdev)
{
	struct ymc_legacy *ymc = platform_get_drvdata(pdev);

	cancel_delayed_work_sync(&ymc->poll_work);
	acpi_dev_remove_notify_handler(ACPI_COMPANION(&pdev->dev),
				       ACPI_DEVICE_NOTIFY, ymc_legacy_notify);
}

static const struct acpi_device_id ymc_legacy_ids[] = {
	{ "YMC2017", 0 },
	{ }
};
MODULE_DEVICE_TABLE(acpi, ymc_legacy_ids);

static struct platform_driver ymc_legacy_driver = {
	.probe = ymc_legacy_probe,
	.remove = ymc_legacy_remove,
	.driver = {
		.name = "lenovo-500w-tablet",
		.acpi_match_table = ymc_legacy_ids,
		.dev_groups = ymc_groups,
	},
};
module_platform_driver(ymc_legacy_driver);

MODULE_AUTHOR("OpenAI Codex");
MODULE_DESCRIPTION("Lenovo 500w Gen 3 legacy YMC2017 tablet-mode switch");
MODULE_LICENSE("GPL");

