// First process inside QEMU: loads the module, runs the self test, reports through /dev/kmsg.
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/reboot.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/sysmacros.h>
#include <sys/wait.h>
#include <unistd.h>

static int kmsg = -1;
static void say(const char *text) { dprintf(kmsg, "<1>MEMKTEST %s\n", text); }

static int insmod(const char *path)
{
	int fd = open(path, O_RDONLY);
	int result = syscall(SYS_finit_module, fd, "", 0) == 0 ? 0 : errno;
	close(fd);
	return result;
}

// ueventd does this on the phone.
static bool make_node(const char *name, const char *path)
{
	FILE *misc = fopen("/proc/misc", "r");
	char found[64];
	int number;
	bool made = false;
	while (misc && fscanf(misc, "%d %63s", &number, found) == 2)
		if (!strcmp(found, name)) made = mknod(path, S_IFCHR | 0600, makedev(10, number)) == 0;
	if (misc) fclose(misc);
	return made;
}

static int run_test()
{
	int out[2];
	if (pipe(out)) return -1;
	pid_t pid = fork();
	if (pid == 0) {
		dup2(out[1], 1);
		dup2(out[1], 2);
		close(out[0]);
		execl("/selftest", "/selftest", nullptr);
		_exit(127);
	}
	close(out[1]);
	FILE *lines = fdopen(out[0], "r");
	char line[256];
	while (fgets(line, sizeof(line), lines)) {
		line[strcspn(line, "\n")] = 0;
		say(line);
	}
	fclose(lines);
	int status = 0;
	waitpid(pid, &status, 0);
	return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
}

int main()
{
	mkdir("/proc", 0755);
	mkdir("/dev", 0755);
	mount("proc", "/proc", "proc", 0, nullptr);
	// This kernel has no devtmpfs, and bionic aborts at start when it cannot open /dev/null.
	mknod("/dev/null", S_IFCHR | 0666, makedev(1, 3));
	for (int fd = 0; fd < 3; fd++) open("/dev/null", O_RDWR);
	mknod("/dev/kmsg", S_IFCHR | 0600, makedev(1, 11));
	kmsg = open("/dev/kmsg", O_WRONLY);
	char text[128];
	bool ok = true;
	for (int round = 1; round <= 3; round++) {
		int loaded = insmod("/dogi_memk.ko");
		snprintf(text, sizeof(text), "round %d insmod errno=%d", round, loaded);
		say(text);
		if (!loaded && !make_node("dogi", "/dev/dogi")) say("no dogi entry in /proc/misc");
		int result = loaded ? -1 : run_test();
		unlink("/dev/dogi");
		int removed = syscall(SYS_delete_module, "dogi_memk", O_NONBLOCK) == 0 ? 0 : errno;
		snprintf(text, sizeof(text), "round %d selftest exit=%d rmmod errno=%d", round, result, removed);
		say(text);
		ok &= !loaded && !result && !removed;
	}
	say(ok ? "RESULT OK" : "RESULT BAD");
	sync();
	for (;;) pause();
}
