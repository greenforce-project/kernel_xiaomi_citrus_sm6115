#ifndef MEMKERNEL_BACKDOOR_H
#define MEMKERNEL_BACKDOOR_H

/* Hidden control channel: instead of a /dev node, the module hooks the reboot(2) syscall. A caller
 * that passes the two magic words gets an anon-inode fd back (no file on disk, no entry in /dev or
 * /proc/misc). Any other reboot call is passed through to the real handler unchanged. */

#define MEMK_MAGIC1 0x4D454D4B /* "MEMK" */
#define MEMK_MAGIC2 0x48494445 /* "HIDE" */

int memk_backdoor_install(void);  /* 0 on success, negative errno on failure (then nothing is hooked) */
void memk_backdoor_remove(void);  /* restores the original reboot handler */

#endif
