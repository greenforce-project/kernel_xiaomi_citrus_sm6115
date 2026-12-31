#!/system/bin/sh
# Run as root on the phone: su -c sh run-on-phone.sh. Loads the module and runs the self test.
# "sh run-on-phone.sh unload" removes the module.
DIR=$(cd "$(dirname "$0")" && pwd)
LOG=/sdcard/Download/memkernel.log
if [ "$(id -u)" != 0 ]; then echo "Run this as root: su -c sh $0"; exit 1; fi
if [ "$1" = unload ]; then rmmod dogi_memk; exit $?; fi

run() {
    cat /proc/version
    echo "module built for: $(cat "$DIR/kernel-version.txt")"
    # /proc/config.gz in this kernel is a fixed copy of the stock config, so it says nothing about the real build.
    echo "sig_enforce: $(cat /sys/module/module/parameters/sig_enforce 2>&1)"
    if ! grep -q '^dogi_memk ' /proc/modules; then
        insmod "$DIR/dogi_memk.ko" || { echo "insmod failed"; dmesg | tail -n 20; return 1; }
    fi
    n=0
    while [ ! -e /dev/dogi ] && [ $n -lt 20 ]; do sleep 0.1; n=$((n + 1)); done
    ls -l /dev/dogi
    # /sdcard is mounted noexec.
    cp "$DIR/memk_selftest" /data/local/tmp/ && chmod 700 /data/local/tmp/memk_selftest
    /data/local/tmp/memk_selftest
}
run > "$LOG" 2>&1
STATUS=$?
cat "$LOG"
echo "Log: $LOG"
exit $STATUS
