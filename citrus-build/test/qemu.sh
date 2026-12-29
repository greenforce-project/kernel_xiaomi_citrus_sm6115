#!/bin/bash
# Boots the built Image in QEMU with the module and self test. The kernel has no console QEMU can show,
# so the log is searched for in a dump of guest memory.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
WORK=$(mktemp -d "${TMPDIR:-/var/tmp}/memk-qemu.XXXXXX")
QEMU_PID=
trap '[ -z "$QEMU_PID" ] || kill "$QEMU_PID" 2>/dev/null || true; rm -rf "$WORK"' EXIT
mkdir "$WORK/root"
cp "$ROOT/out-user/init" "$WORK/root/init"
cp "$ROOT/out-user/memk_selftest_static" "$WORK/root/selftest"
cp "$ROOT/phone/dogi_memk.ko" "$WORK/root/"
(cd "$WORK/root" && find . | cpio -o -H newc --quiet | gzip) > "$WORK/initrd.gz"
qemu-system-aarch64 -M virt,gic-version=3,virtualization=on -cpu cortex-a53 -smp 2 -m 1024 -display none -serial none -nic none \
    -kernel "$ROOT/out/arch/arm64/boot/Image" -initrd "$WORK/initrd.gz" -qmp "unix:$WORK/qmp,server,nowait" \
    -append "initcall_blacklist=bootinfo_init,huaqin_pcba_early_init printk.devkmsg=on loglevel=8 print-fatal-signals=1" &
QEMU_PID=$!
for _ in $(seq 1 5); do
    sleep 10
    python3 -I - "$WORK/qmp" "$WORK/ram.bin" <<'P'
import json, socket, sys
s = socket.socket(socket.AF_UNIX); s.settimeout(30); s.connect(sys.argv[1]); f = s.makefile('rw')
f.readline()
def call(name, **args):
    f.write(json.dumps({"execute": name, "arguments": args}) + "\n"); f.flush()
    while True:
        r = json.loads(f.readline())
        if "return" in r or "error" in r: return r
call("qmp_capabilities")
r = call("pmemsave", val=0x40000000, size=1024 << 20, filename=sys.argv[2])
if "error" in r: sys.exit(str(r))
P
    strings -n 8 "$WORK/ram.bin" > "$WORK/ram.txt"
    if grep -qE 'MEMKTEST RESULT (OK|BAD)|Kernel panic - not syncing: ' "$WORK/ram.txt"; then break; fi
done
# Log records sit back to back in memory, so neither end of a line can be anchored.
grep -oE '(MEMKTEST |Linux version 4|KernelSU: (welcome|LSM hooks init)|Kernel panic - not syncing: |Internal error: |Unable to handle |kernel BUG at |unhandled (signal|exception)|Bad mode|pc : |lr : |Call trace|dogi_memk).*' "$WORK/ram.txt" \
    | grep -v '%' | awk '!seen[$0]++' | tee "$ROOT/test/qemu-result.txt"
[ -z "${KEEP_RAM_TEXT:-}" ] || cp "$WORK/ram.txt" "$KEEP_RAM_TEXT"
grep -q 'MEMKTEST RESULT OK' "$WORK/ram.txt"
