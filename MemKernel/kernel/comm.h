#ifndef MEMKERNEL_COMM_H
#define MEMKERNEL_COMM_H

struct CopyMemory
{
	pid_t pid;
	uintptr_t addr;
	void *buffer;
	size_t size;
};

struct ModuleBase
{
	pid_t pid;
	char *name;
	uintptr_t base;
};

struct HideProc
{
	pid_t pid;
	int enable;
};

struct HideFile
{
	char *path;
	int enable;
};

struct GetPid
{
	char *name;
	pid_t pid;
};

struct TouchEvent
{
	int slot;
	int x;
	int y;
};

enum Operations
{
	OP_READ_MEM = 0x801,
	OP_WRITE_MEM = 0x802,
	OP_MODULE_BASE = 0x803,
	OP_HIDE_PROC = 0x804,
	OP_HIDE_FILE = 0x805,
	OP_GET_PID = 0x806,
	OP_HIDE_SELF = 0x807,
	OP_TOUCH_DOWN = 0x808,
	OP_TOUCH_MOVE = 0x809,
	OP_TOUCH_UP = 0x80A,
};

#endif