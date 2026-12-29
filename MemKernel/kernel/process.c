#include "process.h"
#include <linux/sched.h>
#include <linux/module.h>
#include <linux/fs.h>
#include <linux/mm.h>
#include <linux/slab.h>
#include <linux/err.h>
#include <linux/limits.h>
#include <linux/string.h>
#include <linux/version.h>

#if LINUX_VERSION_CODE >= KERNEL_VERSION(4, 11, 0)
#include <linux/sched/mm.h>
#include <linux/sched/task.h>
#endif

/* Some 4.19 vendor kernels backport mmap_lock, so the version number alone does not tell. */
#if (LINUX_VERSION_CODE >= KERNEL_VERSION(5, 8, 0)) || __has_include(<linux/mmap_lock.h>)
#include <linux/mmap_lock.h>
#define MM_READ_LOCK(mm) mmap_read_lock(mm);
#define MM_READ_UNLOCK(mm) mmap_read_unlock(mm);
#else
#include <linux/rwsem.h>
#define MM_READ_LOCK(mm) down_read(&(mm)->mmap_sem);
#define MM_READ_UNLOCK(mm) up_read(&(mm)->mmap_sem);
#endif


uintptr_t get_module_base(pid_t pid, char *name)
{
	struct pid *pid_struct;
	struct task_struct *task;
	struct mm_struct *mm;
	struct vm_area_struct *vma;
#if (LINUX_VERSION_CODE >= KERNEL_VERSION(6, 1, 0))
	struct vma_iterator vmi;
#endif
	uintptr_t module_base = 0;
	char *buf;
	char *path_nm;

	pid_struct = find_get_pid(pid);
	if (!pid_struct) {
		return 0;
	}
	task = get_pid_task(pid_struct, PIDTYPE_PID);
	put_pid(pid_struct);
	if (!task) {
		return 0;
	}
	mm = get_task_mm(task);
	put_task_struct(task);
	if (!mm) {
		return 0;
	}

	/* PATH_MAX, not a 256-byte stack buffer: libGame.so is often mapped straight from the APK,
	 * whose /data/app path is long. Allocated before the mmap lock (GFP_KERNEL may sleep). */
	buf = kmalloc(PATH_MAX, GFP_KERNEL);
	if (!buf) {
		mmput(mm);
		return 0;
	}

	MM_READ_LOCK(mm);

#if (LINUX_VERSION_CODE >= KERNEL_VERSION(6, 1, 0))
	vma_iter_init(&vmi, mm, 0);
	for_each_vma(vmi, vma)
#else
	for (vma = mm->mmap; vma; vma = vma->vm_next)
#endif
	{
		if (vma->vm_file) {
			path_nm = file_path(vma->vm_file, buf, PATH_MAX - 1);
			/* file_path returns an ERR_PTR when the path does not fit; never deref that. */
			if (IS_ERR_OR_NULL(path_nm)) {
				continue;
			}
			if (!strcmp(kbasename(path_nm), name)) {
				module_base = vma->vm_start;
				break;
			}
		}
	}

	MM_READ_UNLOCK(mm);
	kfree(buf);
	mmput(mm);
	return module_base;
}
