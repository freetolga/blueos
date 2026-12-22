# BlueOS Design Overview

## general-design
BlueOS uses FreeRTOS to schedule tasks and manage ring-buffers across tasks, each driver whether machine depedant or not is a FreeRTOS task

Kernel-space apps are also FreeRTOS tasks(like `core/js_runner.c` or `core/js_repl.c`) they may not depend on any machine specific details but only the common driver-API

User-space apps are written as JerryScript-compatible .js files with select functionality written in Kernel-space C

All api's must be clearly defined in `api/` and must seperate between Native and Simulator targets using `#ifdef`


## directory-structure
- Machine dependant code lives in `arch/`
- Machine independant(mostly filesystem) drivers lives in `drivers/` but may only call common interfaces and expose common interfaces
- The entry-point and core functionality live in `core/`
- the include directory for `core/` is `include/`
- Every `port` must have its own `<portname>.cmake` file to define how the OS is linked for the target platform, a `<portname>.ld` file for the linker-script and a `init.c` file that must implement the `arch_init()` function
- `demos/` include some sample JS code that can be copied to SD-card and ran from the device TODO: make sdcard emulation work
