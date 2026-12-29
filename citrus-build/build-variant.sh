#!/bin/bash
# ./build-variant.sh <KernelSU-Next legacy commit> <UAPI number>: builds, tests in QEMU, puts the zips in uapi<N>/
set -euo pipefail
cd "$(dirname "$0")"
git -C kernel/KernelSU-Next checkout -q "$1"
grep -qE "UAPI_VERSION( =)? $2;?$" kernel/KernelSU-Next/uapi/supercall.h || { echo "commit $1 is not UAPI $2"; exit 1; }
./build.sh > "build-uapi$2.log" 2>&1 || { grep -nE 'error:|Error [0-9]|undefined' "build-uapi$2.log" | head -20; exit 1; }
./package.sh
test/qemu.sh > "test/qemu-uapi$2.log" 2>&1 || { echo "QEMU failed"; cat "test/qemu-uapi$2.log"; exit 1; }
mkdir -p "uapi$2"
mv citrus-greenforce-ksunext.zip memkernel-phone.zip "uapi$2/"
cp phone/dogi_memk.ko "uapi$2/"
echo "UAPI $2 OK"; grep -E 'welcome|RESULT|failures' "test/qemu-uapi$2.log"
