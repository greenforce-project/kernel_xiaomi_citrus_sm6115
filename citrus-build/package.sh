#!/bin/bash
# Collects the module and self test in phone/ and makes the AnyKernel3 zip. Run after build.sh.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")" && pwd)
export PATH=${TOOLCHAIN:-/root/greenforce-clang-20261107/bin}:$PATH
STRIP_NDK=/root/android-sdk/ndk/28.2.13676358/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip
llvm-strip --strip-debug "$ROOT/out/drivers/memkernel/dogi_memk.ko" -o "$ROOT/phone/dogi_memk.ko"
"$STRIP_NDK" "$ROOT/out-user/memk_selftest" -o "$ROOT/phone/memk_selftest"
cat "$ROOT/out/include/config/kernel.release" > "$ROOT/phone/kernel-version.txt"
WORK=$(mktemp -d); trap 'rm -rf "$WORK"' EXIT
git -C /root/AnyKernel3 archive HEAD | tar -x -C "$WORK"
rm -rf "$WORK/.github" "$WORK/README.md"
cp "$ROOT/out/arch/arm64/boot/Image.gz" "$WORK/"
cat > "$WORK/anykernel.sh" <<'A'
### AnyKernel3 Ramdisk Mod Script
## osm0sis @ xda-developers

properties() { '
kernel.string=Greenforce 4.19.325 citrus + KernelSU-Next legacy
do.devicecheck=1
do.modules=0
do.systemless=0
do.cleanup=1
do.cleanuponabort=0
device.name1=citrus
device.name2=lime
device.name3=chime
device.name4=juice
supported.versions=
supported.patchlevels=
supported.vendorpatchlevels=
'; } # end properties

BLOCK=/dev/block/bootdevice/by-name/boot;
IS_SLOT_DEVICE=0;
RAMDISK_COMPRESSION=auto;
PATCH_VBMETA_FLAG=auto;

. tools/ak3-core.sh;

# Only the kernel is replaced: the ramdisk and device tree stay as they are in the phone's boot image.
split_boot;
flash_boot;
A
rm -f "$ROOT"/citrus-greenforce-ksunext.zip "$ROOT"/memkernel-phone.zip
(cd "$WORK" && zip -qr9 "$ROOT/citrus-greenforce-ksunext.zip" . -x '*placeholder')
(cd "$ROOT/phone" && zip -q9 "$ROOT/memkernel-phone.zip" dogi_memk.ko memk_selftest run-on-phone.sh kernel-version.txt)
ls -l "$ROOT"/*.zip
