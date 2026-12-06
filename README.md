# blue-os

idk another os for b310e that im making with my own learning

**NOTE**: this project is based on fpdoom[https://github.com/ilyakurdyukov/fpdoom]


## how to build

```
sudo apt install gcc-arm-none-eabi g++-arm-none-eabi
```

LIBC_SDIO=0 -> usb booting, libc-server console and file access
LIBC_SDIO=3 -> installation to sd card, sd card file access

```
cmake -B build_sc6530 -S . -DSYSROOT=/usr/arm-none-eabi/  -DTOOLCHAIN=/usr/bin/arm-none-eabi  -DCMAKE_TOOLCHAIN_FILE=./fpdoom-modern.cmake -DLIBC_SDIO=3
```
