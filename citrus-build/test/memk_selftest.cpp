// Checks the driver against a forked child whose memory contents are known.
#include <signal.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include "../kernel/MemKernel/user/driver.hpp"

static int failures = 0;

static void check(bool ok, const char *what)
{
	printf("%s %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok) failures++;
}

int main()
{
	setvbuf(stdout, nullptr, _IONBF, 0); // lines must survive a crash
	constexpr size_t kPage = 4096, kSize = kPage * 4;
	int ready[2], request[2], reply[2];
	if (pipe(ready) || pipe(request) || pipe(reply)) return 2;
	// Mapped before fork so both processes use the same address but, once written, separate pages.
	auto *target = static_cast<uint8_t *>(mmap(nullptr, kSize, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0));
	if (target == MAP_FAILED) return 2;

	pid_t child = fork();
	if (child < 0) return 2;
	if (child == 0) {
		char byte = 0;
		for (size_t i = 0; i < kSize; i++) target[i] = uint8_t(i * 7 + i / kPage);
		if (::write(ready[1], &byte, 1) != 1 || ::read(request[0], &byte, 1) != 1) _exit(1);
		uint64_t seen;
		memcpy(&seen, target + kPage - 4, sizeof(seen));
		if (::write(reply[1], &seen, sizeof(seen)) != sizeof(seen)) _exit(1);
		pause();
		_exit(0);
	}
	char byte = 0;
	if (::read(ready[0], &byte, 1) != 1) return 2;

	driver->initialize(child);
	const uintptr_t address = reinterpret_cast<uintptr_t>(target);
	static uint8_t buffer[kSize];

	check(driver->read(address, buffer, kSize) == ssize_t(kSize), "read of 4 pages returns full size");
	bool same = true;
	for (size_t i = 0; i < kSize; i++) same &= buffer[i] == uint8_t(i * 7 + i / kPage);
	check(same, "content matches the child");
	check(target[1] == 0, "parent copy is separate from the child");

	const uint64_t value = 0x1122334455667788ull;
	check(driver->write<uint64_t>(address + kPage - 4, value), "write across a page boundary");
	check(driver->read<uint64_t>(address + kPage - 4) == value, "read back of the write");
	uint64_t seen = 0;
	bool answered = ::write(request[1], &byte, 1) == 1 && ::read(reply[0], &seen, sizeof(seen)) == sizeof(seen);
	check(answered && seen == value, "child itself sees the written value");

	uint64_t dummy;
	check(driver->read(0x10, &dummy, sizeof(dummy)) == -1, "unmapped address is refused");

	char path[256] = {}, line[512];
	ssize_t length = readlink("/proc/self/exe", path, sizeof(path) - 1);
	const char *name = length > 0 ? strrchr(path, '/') + 1 : "";
	uintptr_t expected = 0;
	if (FILE *maps = fopen("/proc/self/maps", "r")) {
		while (!expected && fgets(line, sizeof(line), maps))
			if (strstr(line, name)) expected = strtoull(line, nullptr, 16);
		fclose(maps);
	}
	check(expected && driver->get_module_base(name) == expected, "module base matches /proc maps");
	check(driver->get_module_base("no-such-lib.so") == 0, "missing module gives 0");
	check(open(DEVICE_NAME, O_RDWR) == -1, "second open is refused while in use");

	kill(child, SIGKILL);
	waitpid(child, nullptr, 0);
	check(driver->read(address, &dummy, sizeof(dummy)) == -1, "dead process is refused");
	printf("SELFTEST failures=%d\n", failures);
	return failures ? 1 : 0;
}
