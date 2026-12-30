# BlueOS

BlueOS is a JavaScript-based programmable calculator OS. It uses the **FreeRTOS** kernel to schedule tasks and **JerryScript** to execute JS code in a dedicated task.

> **⚠️ URGENT WARNING:** Until the root cause (natural vs. BlueOS-caused) is identified and precautions are in place, **do not use BlueOS on battery power.** My battery expanded after overdischarging — you have been warned.

> **Note:** This project imports and modifies code from [fpdoom](https://github.com/ilyakurdyukov/fpdoom). Files excluded from cleanup were imported directly from `third_party/`.
>
> **TODO:** Rebase and import the [QEMU fork](https://github.com/Flee-Time/SM-B310E) under `third_party/`.

## How to Build

### 1. Prepare the Docker Environment
The BlueOS build image is based on **Debian 14 (forky)** (currently testing) to pull in `picolibc`.

* **TODO:** Upload prebuilt image to GitHub Container Registry:
  ```bash
  docker pull ghcr.io/freetolga/blueos-docker/<image-tag>
