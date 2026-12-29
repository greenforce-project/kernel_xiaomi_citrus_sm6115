#ifndef MEMKERNEL_KSYMS_H
#define MEMKERNEL_KSYMS_H

/* Link-time (pre-KASLR) addresses taken from the matching kernel build's System.map.
 *
 * kallsyms_lookup_name is not exported on this kernel and KASLR is on, so the module cannot
 * look symbols up or trust static addresses directly. Instead it computes the kernel-image
 * KASLR slide at run time from an exported anchor it can take the address of (printk):
 *
 *     slide = (unsigned long)&printk - KSYM_PRINTK_LINK;
 *     sys_call_table = KSYM_SYS_CALL_TABLE_LINK + slide;
 *
 * All kernel-image symbols share one slide, so this is exact. REGENERATE these three values
 * whenever the kernel itself is rebuilt (they are specific to one vmlinux):
 *
 *     grep -wE 'printk|sys_call_table|tainted_mask' out/System.map
 *
 * Source: /root/memkernel-citrus/out/System.map, vermagic
 * 4.19.325-cip137-st21-greenforce-gf86ad59d7cae-dirty (the build flashed on the phone). */

#define KSYM_PRINTK_LINK          0xffffff80101602d8UL
#define KSYM_SYS_CALL_TABLE_LINK  0xffffff8011f67240UL
#define KSYM_TAINTED_MASK_LINK    0xffffff80126833b8UL
#define KSYM_INPUT_MUTEX_LINK     0xffffff8012482c58UL
#define KSYM_INPUT_DEV_LIST_LINK  0xffffff8012482c78UL

#endif
