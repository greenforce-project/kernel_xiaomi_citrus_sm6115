// Client for the MemKernel module (dogi_memk.ko, /dev/dogi). Header only, C++17, 64-bit, needs root.
//
//   #include "memkernel_driver.hpp"
//
//   memkernel::Driver driver;
//   if (!driver.open()) { /* errno: ENOENT module not loaded, EBUSY used by another process, EACCES no root */ }
//   driver.attach(memkernel::findProcess("com.example.game"));
//   uintptr_t base = driver.moduleBase("libil2cpp.so");
//   int health = 0;
//   if (driver.read(base + offset, health)) { /* health is valid */ }
//
// Only one process can have the device open at a time: keep one Driver for the whole tool.
// Its threads may share it for read and write; attach and close must not run at the same time as those.
// Load the module after every reboot: insmod /sdcard/Download/memk/dogi_memk.ko
#pragma once

#include <cctype>
#include <cerrno>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <type_traits>

#include <dirent.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <unistd.h>

namespace memkernel {

static_assert(sizeof(void *) == 8, "the module has no 32-bit interface: build the tool for arm64");

constexpr const char *kDevicePath = "/dev/dogi";

// Process id by exact command line name (the package name for apps), or -1.
inline pid_t findProcess(const char *name)
{
	DIR *proc = opendir("/proc");
	if (!proc) return -1;
	pid_t found = -1;
	while (dirent *entry = readdir(proc)) {
		if (!isdigit(static_cast<unsigned char>(entry->d_name[0]))) continue;
		const std::string path = std::string("/proc/") + entry->d_name + "/cmdline";
		FILE *file = fopen(path.c_str(), "re");
		if (!file) continue;
		char commandLine[256] = {};
		fread(commandLine, 1, sizeof(commandLine) - 1, file);
		fclose(file);
		if (strcmp(commandLine, name) == 0) {
			found = static_cast<pid_t>(atoi(entry->d_name));
			break;
		}
	}
	closedir(proc);
	return found;
}

class Driver {
public:
	Driver() = default;
	~Driver() { close(); }
	Driver(const Driver &) = delete;
	Driver &operator=(const Driver &) = delete;

	bool open(const char *path = kDevicePath)
	{
		close();
		// Close on exec: a child that kept the descriptor would keep the device busy.
		fd_ = ::open(path, O_RDWR | O_CLOEXEC);
		return fd_ >= 0;
	}

	void close()
	{
		if (fd_ >= 0) ::close(fd_);
		fd_ = -1;
		pid_ = -1;
	}

	bool isOpen() const { return fd_ >= 0; }
	pid_t pid() const { return pid_; }

	// Call again after the game restarts. The tool's own process is refused: the module holds the target's
	// memory lock while it copies into the tool, which could deadlock when both are the same process.
	bool attach(pid_t pid)
	{
		pid_ = pid > 0 && pid != getpid() ? pid : -1;
		return pid_ > 0;
	}

	// True only when every byte was copied. A failed read may leave the buffer partly filled.
	bool read(uintptr_t address, void *buffer, size_t size) const
	{
		return transfer(kReadMemory, address, buffer, size);
	}

	bool write(uintptr_t address, const void *buffer, size_t size) const
	{
		return transfer(kWriteMemory, address, const_cast<void *>(buffer), size);
	}

	// value is left unchanged when the read fails.
	template <typename T>
	bool read(uintptr_t address, T &value) const
	{
		static_assert(std::is_trivially_copyable<T>::value, "only plain data can be read");
		alignas(T) unsigned char bytes[sizeof(T)];
		if (!read(address, bytes, sizeof(T))) return false;
		memcpy(&value, bytes, sizeof(T));
		return true;
	}

	template <typename T>
	bool write(uintptr_t address, const T &value) const
	{
		static_assert(std::is_trivially_copyable<T>::value, "only plain data can be written");
		return write(address, &value, sizeof(T));
	}

	// Start of the first mapping whose file name matches, or 0. A library loaded straight from inside an APK is
	// mapped under the APK's name, so it is not found here.
	uintptr_t moduleBase(const char *name) const
	{
		if (fd_ < 0 || pid_ <= 0 || !name) return 0;
		// The module always copies 255 bytes of the name, so it needs a full-size buffer.
		char nameBuffer[256] = {};
		if (strlen(name) >= sizeof(nameBuffer) - 1) return 0;
		strcpy(nameBuffer, name);
		ModuleBase request{pid_, nameBuffer, 0};
		return ioctl(fd_, kModuleBase, &request) == 0 ? request.base : 0;
	}

private:
	// Layout and numbers from MemKernel/kernel/comm.h.
	struct CopyMemory {
		pid_t pid;
		uintptr_t address;
		void *buffer;
		size_t size;
	};
	struct ModuleBase {
		pid_t pid;
		char *name;
		uintptr_t base;
	};
	static constexpr int kReadMemory = 0x801;
	static constexpr int kWriteMemory = 0x802;
	static constexpr int kModuleBase = 0x803;

	bool transfer(int operation, uintptr_t address, void *buffer, size_t size) const
	{
		if (fd_ < 0 || pid_ <= 0 || !address || !buffer || !size || size > INT_MAX) return false;
		CopyMemory request{pid_, address, buffer, size};
		return ioctl(fd_, operation, &request) == static_cast<int>(size);
	}

	int fd_ = -1;
	pid_t pid_ = -1;
};

} // namespace memkernel
