# Citrus kernel with KernelSU-Next and MemKernel

Greenforce `qti-perf` (f86ad59d7cae, 4.19.325) for Xiaomi citrus (M2010J19CG), plus:

- KernelSU-Next legacy as a submodule, pinned to 465490a2 (kernel version 33314, UAPI 5), manual hooks.
  It pairs with the official KernelSU-Next 3.4.2 app. The app and the kernel need the same UAPI number.
  UAPI 6 is dda7eabf, UAPI 7 is aff55cb1.
- MemKernel 5568918 in `MemKernel/`, set up with `setup.sh M dogi` (module `dogi_memk.ko`, device `/dev/dogi`),
  changed to use mmap_lock, which this 4.19 kernel backports.
- `vendor/bengal-perf_defconfig`: module signing off, forced load and unload on.

`/proc/config.gz` always shows a copy of `lime-stock_defconfig`, not the real config.

## Use the driver in another tool

Copy `MemKernel/user/memkernel_driver.hpp` into the tool; its first lines show how to use it. It is a single
C++17 header for 64-bit root tools. The original `driver.hpp` stays for the example in `main.cpp`.

## Build

    mkdir work && cd work
    git clone -b citrus-ksunext-memkernel <this repository> kernel
    git -C kernel submodule update --init      # full history: the KernelSU version number is a commit count
    cp -r kernel/citrus-build/. .
    ./build.sh

Needs clang/LLVM (built with Greenforce clang 24; path in `TOOLCHAIN`), binutils for aarch64-linux-gnu and
arm-linux-gnueabi, bc, bison, flex, make, python3.

`package.sh` makes the AnyKernel3 zip and the module zip. It expects AnyKernel3 in `/root/AnyKernel3` and NDK 28.2 in
`/root/android-sdk`. Before it and `test/qemu.sh`, compile the tests with the NDK (`N` = its `bin` folder):

    mkdir -p out-user
    $N/aarch64-linux-android29-clang++ -O2 -static-libstdc++ test/memk_selftest.cpp -o out-user/memk_selftest
    $N/aarch64-linux-android29-clang++ -O2 -static test/memk_selftest.cpp -o out-user/memk_selftest_static
    $N/aarch64-linux-android29-clang++ -O2 -static test/init.cpp -o out-user/init

The kernel release string contains the commit hash, so the module only loads on the kernel from the same build.
