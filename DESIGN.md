# BlueOS Design Overview

## definition-mission-statement

BlueOS is a scientific programmable graphing calculator OS for the SM-B310E feature-phone, it aims to repurpose the hardware to replace the conventionally bulky exam calculators and distracting smartphone apps while being easy to spot and collect during exams to minimize ethical and environmental concerns

## goals-and-releases
- The `1.x` release-series are and will-be based on FreeRTOS+JerryScript
- For `2.x` different architecture & platform ideas such-as `STM32F411CEU6` or `uCLinux` will be discussed and finalized

## branching-approach
- Always keep master clean
- Draft your features in mergable `feature/*` branches and use PRs to track progress
- Merge 1 feature into master at a time and resolve all conflicts and stability-test before branching to a new minor version
- Major versions indicate significant breaking changes and/or rewrites
- Minor versions indicate a strong backward compatibility while adding new features
- Revisions only fix bugs in said Minor version
- Make a new Minor release after the planned features are implemented

## documentation-structure
For any specific implementation details refer to the accompanying documentation
```
docs/
├── KEYPAD.md             
├── DISPLAY.md            
├── JS_RUNTIME.md         
└── PORTING.md            
```


## general-design
BlueOS uses a RTOS+interrupt+queue structure using FreeRTOS to schedule tasks and manage ring-buffers across tasks, each driver whether machine depedant or not is a FreeRTOS task

- This design archetype was chosen for the `v1.x` series due to a limited pool of inputs(keypad & sdcard) and a limited pool of outputs(the display) to simplify the sleep-by-default/tickless-idle event-loop

- An interrupt structure with RTOS tasks were choosen so that *keypad handling* __and__ the *REPL `stdin`* could both be interrupt driven using `wfi` or equivelent instructions to *sleep* the microprocessor when there is no event while also being able to handle common state like input buffers using `xQueueSend` and `xQueueReceive`

- Ring Buffers were choosen to eliminate large static buffers to save on RAM usage and also to to make a fully interrupt-driven keypad system

- Kernel-space apps are also FreeRTOS tasks (like `core/js_runner.c` and `core/js_repl.c`); they may not depend on any machine-specific details and may only use the common driver API:
  - `core/js_runner.c` registers the native api functions in `api/js_native_api.c`, loading/executing `.js` scripts from the filesystem, and managing script execution lifecycle from sd-card by capturing and relasing key mutexes like `keypad_mutex` or `lcd_mutex` to direct all input and output to the script due to the possibility of interractive scripts(like a simple game).
  - `core/js_repl.c` handles the interactive REPL loop, reading `stdin` using `microrl` lines from the input queue, evaluating expressions via JerryScript, and forwarding output to the output(stdout) ring buffer called `output_write_box` in code.

## Data Flow (Keypad & REPL)
```text
[Keypad IRQ / ISR]
        │  xQueueSendFromISR()
        ▼
[vTaskKeypad (FreeRTOS Queue)]
        ▼
[third_party/microrl/src/microrl.c (custom fork with CMakeFile and config.h)]
        │
        ▼  microrl stdin(passed as pointer from input_write_box[])
        │
        ▼ xQueueReceive() (blocks task, allows wfi / tickless-idle)
[core/js_repl.c]
        │
        ▼ The REPL's stdin() gets unblocked, finishes and the REPL line gets fed into the interpreter for evaluation
        │
        ▼ xQueueSend() the output gets sent to the display driver
[Display Driver Task]
        │
        ▼ xQueueReceive()  receives the bytes from output_write_box[] after the ring buffer pointer moves, if the pointer did-not move the task is slept
        │
        ▼ lcd_*() lcd driver handles the framebuffer console and a standard T9 input algorithim that was clean-room reverse engineered through visual observation and anecdotal experience(no code/debugger/emulator was used) (full details in docs/KEYPAD.md)
[LCD (output)]
        │
        ▼ user sees the output of the program/keypad preview/game
```

- User-space apps are written as JerryScript-compatible .js files with select functionality written in Kernel-space C

- All JS-native-API's must be clearly defined in `api/` and must seperate between `Native` and `Simulator` targets using `#ifdef BLUEOS_SIM`


## directory-structure
````
blueos/
|-- api/              # Native JS API definitions (#ifdef BLUEOS_SIM separation)
|-- apps/             # User-space apps and sample JS code
|-- arch/             # Machine-dependent code and platform ports
|-- cmake/            # CMake toolchain and port build scripts
|-- core/             # Entry point and core kernel-space tasks (js_runner.c, js_repl.c, etc.)
|-- docs/             # Subsystem documentation (KEYPAD.md, DISPLAY.md, JS_RUNTIME.md, PORTING.md)
|-- include/          # Header files for core/
|-- sim/              # Host simulator target
|-- third_party/      # External dependencies (fpdoom, microrl, FreeRTOS, JerryScript, etc.)
|-- CMakeLists.txt    # Top-level CMake build configuration
|-- DESIGN.md         # High-level architecture and design overview
|-- README.md         # Build, flash, and run instructions
`-- qemu.sh           # Helper script to launch the patched QEMU build
````
- Machine dependant code lives in `arch/`
- Machine independant(mostly filesystem) drivers lives in `drivers/` but may only call common interfaces and expose common interfaces
- The entry-point and core functionality live in `core/`
- the include directory for `core/` is `include/`
- Every `port` must have its own `<portname>.cmake` file to define how the OS is linked for the target platform, a `<portname>.ld` file for the linker-script and a `init.c` file that must implement the `arch_init()` function
- `demos/` include some sample JS code that can be copied to SD-card and ran from the device TODO: make sdcard emulation work
