// MIT License
/*
 * Memory Operation driver for Linux Android
 *
 * Original author:  Jiang-Night
 * Current maintainer: Poko
 *
*/

#include <linux/module.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include "comm.h"
#include "memory.h"
#include "process.h"
#include "hide.h"
#include "backdoor.h"
#include "touch.h"

static long dispatch_ioctl(struct file *const file, unsigned int const cmd, unsigned long const arg)
{
	struct CopyMemory cm;
	struct ModuleBase mb;
	struct HideProc hp;
	struct HideFile hf;
	struct GetPid gp;
	struct TouchEvent te;
	int self_enable;
	char name[0x100] = {0};
	char path[512] = {0};

	switch (cmd)
	{
	case OP_READ_MEM:
	{
		if (copy_from_user(&cm, (void __user *)arg, sizeof(cm)) != 0) {
			return -1;
		}
		return readwrite_process_memory(cm.pid, cm.addr, cm.buffer, cm.size, false);
	}
	case OP_WRITE_MEM:
	{
		if (copy_from_user(&cm, (void __user *)arg, sizeof(cm)) != 0) {
			return -1;
		}
		return readwrite_process_memory(cm.pid, cm.addr, cm.buffer, cm.size, true);
	}
	case OP_MODULE_BASE:
	{
		if (copy_from_user(&mb, (void __user *)arg, sizeof(mb)) != 0 || copy_from_user(name, (void __user *)mb.name, sizeof(name) - 1) != 0) {
			return -1;
		}
		mb.base = get_module_base(mb.pid, name);
		if (copy_to_user((void __user *)arg, &mb, sizeof(mb)) != 0) {
			return -1;
		}
		break;
	}
	case OP_HIDE_PROC:
	{
		if (copy_from_user(&hp, (void __user *)arg, sizeof(hp)) != 0) {
			return -1;
		}
		return memk_hide_process(hp.pid, hp.enable);
	}
	case OP_HIDE_FILE:
	{
		if (copy_from_user(&hf, (void __user *)arg, sizeof(hf)) != 0 ||
		    copy_from_user(path, (void __user *)hf.path, sizeof(path) - 1) != 0) {
			return -1;
		}
		return memk_hide_file(path, hf.enable);
	}
	case OP_GET_PID:
	{
		if (copy_from_user(&gp, (void __user *)arg, sizeof(gp)) != 0 ||
		    copy_from_user(name, (void __user *)gp.name, sizeof(name) - 1) != 0) {
			return -1;
		}
		gp.pid = get_process_pid(name);
		if (copy_to_user((void __user *)arg, &gp, sizeof(gp)) != 0) {
			return -1;
		}
		break;
	}
	case OP_HIDE_SELF:
	{
		if (copy_from_user(&self_enable, (void __user *)arg, sizeof(self_enable)) != 0) {
			return -1;
		}
		return memk_hide_module(self_enable);
	}
	case OP_TOUCH_DOWN:
	case OP_TOUCH_MOVE:
	case OP_TOUCH_UP:
	{
		int action = cmd == OP_TOUCH_DOWN ? MEMK_TOUCH_DOWN
			   : cmd == OP_TOUCH_MOVE ? MEMK_TOUCH_MOVE
			   : MEMK_TOUCH_UP;
		if (copy_from_user(&te, (void __user *)arg, sizeof(te)) != 0) {
			return -1;
		}
		return memk_touch(action, te.slot, te.x, te.y);
	}
	default:
		break;
	}
	return 0;
}

/* The anon-inode fd handed out through the reboot backdoor carries these ops. No open/release
 * bookkeeping: anon_inode_getfd does not call ->open, and .owner pins the module while an fd is held. */
const struct file_operations memk_chan_fops = {
	.owner = THIS_MODULE,
	.unlocked_ioctl = dispatch_ioctl,
	.compat_ioctl = dispatch_ioctl,
};

int __init memkernel_entry(void)
{
	/* No /dev node and no printk: the only way in is the reboot(2) backdoor. */
	return memk_backdoor_install();
}

void __exit memkernel_unload(void)
{
	memk_backdoor_remove();
	memk_hide_cleanup();
}

module_init(memkernel_entry);
module_exit(memkernel_unload);

MODULE_DESCRIPTION("Linux Kernel.");
MODULE_LICENSE("GPL");
MODULE_AUTHOR("Linux");
