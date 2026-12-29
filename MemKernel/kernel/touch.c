// Kernel-side touch injection into the real touchscreen input_dev, the way Paradise does it: no uinput
// device is created, so no new entry appears in /proc/bus/input/devices or /sys/class/input. Events are
// emitted into the actual digitizer, indistinguishable from a real finger.
//
// The touchscreen is found by walking the input device list (its address comes from the KASLR slide,
// since the list symbol is not exported) under input_mutex, picking the first multitouch (type B)
// absolute device. input_event and friends are exported / inline, so emitting is straightforward.

#include "touch.h"
#include "ksyms.h"

#include <linux/kernel.h>
#include <linux/printk.h>
#include <linux/list.h>
#include <linux/mutex.h>
#include <linux/input.h>
#include <linux/input/mt.h>
#include <linux/bitops.h>

/* Resolved once from the KASLR slide. */
static struct list_head *g_input_dev_list;
static struct mutex *g_input_mutex;

/* Which slots we currently hold down, to drive BTN_TOUCH (down on first contact, up on last). */
static u32 g_active_slots;

static void resolve_symbols(void)
{
	unsigned long slide = (unsigned long)&printk - KSYM_PRINTK_LINK;

	if (!g_input_dev_list)
		g_input_dev_list = (struct list_head *)(KSYM_INPUT_DEV_LIST_LINK + slide);
	if (!g_input_mutex)
		g_input_mutex = (struct mutex *)(KSYM_INPUT_MUTEX_LINK + slide);
}

/* First registered multitouch (protocol B) touchscreen, or NULL. Caller holds input_mutex. */
static struct input_dev *find_touchscreen(void)
{
	struct input_dev *dev;

	list_for_each_entry(dev, g_input_dev_list, node) {
		if (test_bit(EV_ABS, dev->evbit) &&
		    test_bit(ABS_MT_POSITION_X, dev->absbit) &&
		    test_bit(ABS_MT_POSITION_Y, dev->absbit) &&
		    dev->mt) {
			return dev;
		}
	}
	return NULL;
}

/* Incoming x/y are normalised 0..65535 in the panel's native orientation; map them onto the panel's
 * reported absolute range. This keeps the digitizer resolution a kernel-side detail. */
static int scale_axis(struct input_dev *dev, unsigned int code, int norm)
{
	int lo = 0, hi = 65535;

	if (norm < 0)
		norm = 0;
	if (norm > 65535)
		norm = 65535;
	if (dev->absinfo) {
		lo = dev->absinfo[code].minimum;
		hi = dev->absinfo[code].maximum;
	}
	if (hi <= lo)
		return norm;
	return lo + (int)((long)(hi - lo) * norm / 65535);
}

int memk_touch(int action, int slot, int x, int y)
{
	struct input_dev *dev;
	int max_slots;

	resolve_symbols();
	if ((unsigned long)g_input_dev_list < 0xffffff0000000000UL ||
	    (unsigned long)g_input_mutex < 0xffffff0000000000UL)
		return -EINVAL;

	mutex_lock(g_input_mutex);
	dev = find_touchscreen();
	if (!dev) {
		mutex_unlock(g_input_mutex);
		return -ENODEV;
	}

	max_slots = dev->mt->num_slots;
	if (slot < 0)
		slot = 0;
	if (max_slots > 0 && slot >= max_slots)
		slot = max_slots - 1;
	if (slot > 31)
		slot = 31; /* our BTN_TOUCH bookkeeping bitmap is 32 wide */

	input_mt_slot(dev, slot);

	switch (action) {
	case MEMK_TOUCH_DOWN:
	case MEMK_TOUCH_MOVE:
		input_mt_report_slot_state(dev, MT_TOOL_FINGER, true);
		input_report_abs(dev, ABS_MT_POSITION_X, scale_axis(dev, ABS_MT_POSITION_X, x));
		input_report_abs(dev, ABS_MT_POSITION_Y, scale_axis(dev, ABS_MT_POSITION_Y, y));
		if (action == MEMK_TOUCH_DOWN) {
			if (g_active_slots == 0)
				input_report_key(dev, BTN_TOUCH, 1);
			g_active_slots |= (1u << slot);
		}
		break;
	case MEMK_TOUCH_UP:
		input_mt_report_slot_state(dev, MT_TOOL_FINGER, false);
		g_active_slots &= ~(1u << slot);
		if (g_active_slots == 0)
			input_report_key(dev, BTN_TOUCH, 0);
		break;
	default:
		mutex_unlock(g_input_mutex);
		return -EINVAL;
	}

	input_sync(dev);
	mutex_unlock(g_input_mutex);
	return 0;
}
