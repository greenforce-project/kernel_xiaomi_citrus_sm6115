#ifndef MEMKERNEL_TOUCH_H
#define MEMKERNEL_TOUCH_H

#include <linux/kernel.h>

/* Inject a multitouch contact straight into the real touchscreen input device, so no virtual input
 * device (uinput) is created. x/y are normalised 0..65535 in the panel's native orientation (the
 * caller maps from screen pixels); the module scales them to the panel's range. enum selects down/move/up.
 * Returns 0 on success, negative errno (e.g. -ENODEV if no touchscreen was found). */
enum memk_touch_action { MEMK_TOUCH_DOWN = 0, MEMK_TOUCH_MOVE = 1, MEMK_TOUCH_UP = 2 };

int memk_touch(int action, int slot, int x, int y);

#endif
