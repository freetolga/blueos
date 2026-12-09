# blue-os

idk another os for b310e that im making with my own learning

**NOTE**: this project is based on modified fpdoom code
[https://github.com/ilyakurdyukov/fpdoom]


## how to build

```
sudo apt install gcc-arm-none-eabi g++-arm-none-eabi
```

### choose one of the I/O modes
LIBC_SDIO=0 -> usb booting, libc-server console and file access
LIBC_SDIO=3 -> installation to sd card, sd card file access
QEMU=1 -> build for qemu

### choose your chip
CHIP=1-3

### optional flags
LTO=1 - enables link time optimization(smaller and faster binary)


```
cmake -B build_sc6530_modern -S . -DCMAKE_TOOLCHAIN_FILE=./cmake/fpdoom-modern.cmake -DLIBC_SDIO=3 -DQEMU=1 -DCHIP=3
```
