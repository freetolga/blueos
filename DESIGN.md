# BlueOS Design Overview

## general-design
BlueOS uses a RTOS+interrupt+queue structure using FreeRTOS to schedule tasks and manage ring-buffers across tasks, each driver whether machine depedant or not is a FreeRTOS task

- This design archetype was chosen for the `v1.x` series due to a limited pool of inputs(keypad & sdcard) and a limited pool of outputs(the display) to simplify the sleep-by-default/tickless-idle event-loop

- An interrupt structure with RTOS tasks were choosen so that *keypad handling* __and__ the *REPL `stdin`* could both be interrupt driven using `wfi` or equivelent instructions to *sleep* the microprocessor when there is no event while also being able to handle common state like input buffers using `xQueueSend` and `xQueueReceive`

- Ring Buffers were choosen to eliminate large static buffers to save on RAM usage and also to to make a fully interrupt-driven keypad system

- Kernel-space apps are also FreeRTOS tasks(like `core/js_runner.c` or `core/js_repl.c`) they may not depend on any machine specific details but only the common driver-API
`js_runner.c` handles

- User-space apps are written as JerryScript-compatible .js files with select functionality written in Kernel-space C

- All JS-native-API's must be clearly defined in `api/` and must seperate between `Native` and `Simulator` targets using `#ifdef BLUEOS_SIM`


## directory-structure
- Machine dependant code lives in `arch/`
- Machine independant(mostly filesystem) drivers lives in `drivers/` but may only call common interfaces and expose common interfaces
- The entry-point and core functionality live in `core/`
- the include directory for `core/` is `include/`
- Every `port` must have its own `<portname>.cmake` file to define how the OS is linked for the target platform, a `<portname>.ld` file for the linker-script and a `init.c` file that must implement the `arch_init()` function
- `demos/` include some sample JS code that can be copied to SD-card and ran from the device TODO: make sdcard emulation work
