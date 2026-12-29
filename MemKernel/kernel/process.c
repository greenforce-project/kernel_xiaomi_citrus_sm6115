#include "process.h"
#include <linux/sched.h>
#include <linux/sched/signal.h>
#include <linux/module.h>
#include <linux/fs.h>
#include <linux/mm.h>
#include <linux/slab.h>
#include <linux/err.h>
#include <linux/limits.h>
#include <linux/string.h>
#include <linux/version.h>
#include <linux/uaccess.h>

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

/* Read a task's full argv[0] (its /proc/<pid>/cmdline, up to the first NUL). For an Android app this
 * is the package name, which is longer than task->comm's 15-char limit, so comm alone is not enough. */
static int read_task_name(struct task_struct *task, char *out, int outlen)
{
	struct mm_struct *mm;
	unsigned long start, end, len;
	int got;

	mm = get_task_mm(task); /* NULL for kernel threads */
	if (!mm)
		return 0;
	spin_lock(&mm->arg_lock);
	start = mm->arg_start;
	end = mm->arg_end;
	spin_unlock(&mm->arg_lock);
	if (!start || end <= start) {
		mmput(mm);
		return 0;
	}
	len = end - start;
	if (len > (unsigned long)(outlen - 1))
		len = outlen - 1;
	got = access_process_vm(task, start, out, len, 0); /* 0 = read */
	mmput(mm);
	if (got <= 0)
		return 0;
	out[got] = '\0';
	return got;
}

/* Pid of the process whose argv[0] equals name, or 0. Done in-kernel so the tool need not scan /proc
 * from user space (which both leaves a trace and would now skip any pid it has hidden). */
pid_t get_process_pid(const char *name)
{
	struct task_struct *task;
	struct task_struct *hits[16];
	int n = 0, i;
	pid_t result = 0;
	size_t want = strlen(name);
	size_t prefix = want < (TASK_COMM_LEN - 1) ? want : (TASK_COMM_LEN - 1);
	char *buf;

	if (!name[0])
		return 0;

	/* Pass 1 under rcu: collect candidates by comm prefix (no sleeping, no user-memory reads). */
	rcu_read_lock();
	for_each_process(task) {
		if (strncmp(task->comm, name, prefix) != 0)
			continue;
		get_task_struct(task);
		hits[n++] = task;
		if (n == ARRAY_SIZE(hits))
			break;
	}
	rcu_read_unlock();

	/* Pass 2 outside the lock: confirm the full argv[0], which may need to fault in user pages. */
	buf = kmalloc(256, GFP_KERNEL);
	for (i = 0; i < n; i++) {
		if (result == 0) {
			/* Exact comm match covers names that fit in comm (<=15 chars). For a longer name
			 * (an Android package), comm is truncated, so fall back to the full argv[0]. */
			if (strcmp(hits[i]->comm, name) == 0) {
				result = hits[i]->pid;
			} else if (buf) {
				int got = read_task_name(hits[i], buf, 256);
				if (got > 0 && strcmp(buf, name) == 0)
					result = hits[i]->pid;
			}
		}
		put_task_struct(hits[i]);
	}
	kfree(buf);
	return result;
}
