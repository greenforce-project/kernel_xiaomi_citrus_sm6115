#!/bin/bash
# Builds the citrus kernel plus the MemKernel module: ./build.sh [make targets]
set -euo pipefail
ROOT=$(cd "$(dirname "$0")" && pwd)
TOOLCHAIN=${TOOLCHAIN:-/root/greenforce-clang-20261107/bin}
export PATH=$TOOLCHAIN:$PATH
ARGS=(-C "$ROOT/kernel" O="$ROOT/out" ARCH=arm64 LLVM=1 LLVM_IAS=1 CC=clang LD=ld.lld AR=llvm-ar NM=llvm-nm
      OBJCOPY=llvm-objcopy OBJDUMP=llvm-objdump STRIP=llvm-strip CLANG_TRIPLE=aarch64-linux-gnu-
      CROSS_COMPILE=aarch64-linux-gnu- CROSS_COMPILE_ARM32=arm-linux-gnueabi- CROSS_COMPILE_COMPAT=arm-linux-gnueabi-)
[ -f "$ROOT/out/.config" ] || make "${ARGS[@]}" vendor/bengal-perf_defconfig
if [ $# -eq 0 ]; then
    set -- Image.gz-dtb dtbs modules
    # KernelSU includes flask.h, which only exists once SELinux has been built.
    [ -f "$ROOT/out/security/selinux/flask.h" ] || make -j"$(nproc)" "${ARGS[@]}" prepare security/selinux/
fi
make -j"$(nproc)" "${ARGS[@]}" "$@"
