
# BlueOS

BlueOS is a JavaScript-based programmable calculator OS. It uses the **FreeRTOS** kernel to schedule tasks and **JerryScript** to execute JS code in a dedicated task.

> **⚠️ URGENT WARNING ⚠️:** Until the root cause (natural vs. BlueOS-caused) is identified and precautions are in place, **do not use BlueOS on battery power.** My battery expanded after overdischarging — you have been warned.

> **Note:** This project imports and modifies code from [fpdoom](https://github.com/ilyakurdyukov/fpdoom). Files excluded from cleanup were imported directly from `third_party/`.
>
> **TODO:** Rebase and import the [QEMU-fork](https://github.com/Flee-Time/SM-B310E) under `third_party/`.

## How to Build

### 1. Prepare the Docker Environment
The BlueOS build image is based on **Debian 14 (forky)** (currently testing) to pull in `picolibc`.

* **TODO:** Upload prebuilt image to GitHub Container Registry:
  ```bash
  docker pull ghcr.io/freetolga/blueos-docker/<image-tag>
  ```
* Enter the container with the repository mounted:
  ```bash
  docker run --rm -it -v "$(pwd):/work" -w /work <image-name> bash
  ```
* Install the nececarry packages using a glob:
  `apt update && apt install -y *-arm-none-eabi cmake`

### 2. Configure with CMake
```bash
cmake -S . -B build <options> -DCHIP=3 -DCMAKE_TOOLCHAIN_FILE=cmake/fpdoom-modern.cmake
```

**Available Options:**
* `-DLIBC_SDIO=<N>` — SD card-based `stdio` mode: `0` disables it, `3` enables it (independent of SoC).
* `-DLTO=1` — Enables global Link-Time Optimization. *(Note: JerryScript's own LTO flag does not work properly; use this instead.)*
* `-DCHIP=3` — *(Deprecated)* Historically selected the chip for the `fpdoom` HAL. Now SC6530-only; always pass `-DCHIP=3`.
* `-DQEMU=1` — *(Deprecated)* Skips `stdio-over-usb` in the `fpdoom` HAL to execute immediately after copying to PSRAM.

### 3. Compile
```bash
make -C build
```

This generates `build/blueos.bin`.

## Running

### On Device
Flash and run using `spreadtrum_flash`, follow the spreadtrum_flash and fpdoom documentation https://github.com/ilyakurdyukov/fpdoom/tree/main/fpdoom:
```bash
./spd_dump <arguments>
```

### In QEMU
Using the patched QEMU build *https://github.com/flee-time/SM-B310E*, adjust the paths in `qemu.sh` and run:
```bash
bash qemu.sh
```
