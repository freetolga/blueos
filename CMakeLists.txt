cmake_minimum_required(VERSION 3.18)
project(blueos LANGUAGES C ASM)

set(CHIP      0 CACHE STRING "0: detect, 1: SC6531E, 2: SC6531, 3: SC6530")
set(TWO_STAGE 0 CACHE STRING "0: single stage, 1: two change")
set(LIBC_SDIO 0 CACHE STRING "0: USB mode, 3: SD card mode")
set(LTO       0 CACHE STRING "1: enable -flto, 0: disable -flto")
set(QEMU      0 CACHE STRING "1: build for qemu, 0: build for real hardware")

set(THIRD_PARTY  "${CMAKE_CURRENT_SOURCE_DIR}/third_party/")
set(FPDOOM_DIR    "${THIRD_PARTY}/fpdoom/")

if(NOT HOST_CC)
    set(HOST_CC "cc")
endif()


# 3. Hedef mimari, linker script ve bayraklar
set(LDSCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/sc6531e_picolibc.ld")
set(ARCH_CFLAGS -march=armv5te -mthumb)
set(ARCH_LFLAGS "")
list(APPEND ARCH_LFLAGS -Wl,--defsym,IMAGE_START=0x34000000)
if(NOT CHIP EQUAL 0)
    list(APPEND ARCH_CFLAGS -DCHIP=${CHIP})
endif()


set(COMMON_CFLAGS
    -Os
    -Wall -Wextra -funsigned-char
    -fno-PIE -ffreestanding -fno-strict-aliasing
    -fomit-frame-pointer
    -ffunction-sections -fdata-sections
    -fno-unwind-tables -fno-asynchronous-unwind-tables
    -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0
    ${ARCH_CFLAGS}
)

if(NOT TWO_STAGE EQUAL -1)
    list(APPEND COMMON_CFLAGS -DTWO_STAGE=${TWO_STAGE})
endif()
if(NOT LIBC_SDIO EQUAL 0)
    list(APPEND COMMON_CFLAGS -DLIBC_SDIO=${LIBC_SDIO} -DFAT_WRITE=1)
endif()
if(NOT LTO EQUAL 0)
    list(APPEND COMMON_CFLAGS -flto)
endif()
if(NOT QEMU EQUAL 0)
    list(APPEND COMMON_CFLAGS -DQEMU_BUILD)
endif()


set(COMMON_LFLAGS
    -pie -nostartfiles -nodefaultlibs -nostdlib
    "-T${LDSCRIPT}"
    -Wl,--gc-sections
    -Wl,-z,notext
    -Wl,-z,norelro
    -Wl,-Bsymbolic
    -Wl,--build-id=none
    ${ARCH_LFLAGS}
)

# 4a. FreeRTOS-Kernel ve ozel ARMv5 portu
add_library(freertos_config INTERFACE)
target_include_directories(freertos_config SYSTEM INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
target_compile_options(freertos_config INTERFACE
    $<$<COMPILE_LANGUAGE:C>:${COMMON_CFLAGS}>
    $<$<COMPILE_LANGUAGE:ASM>:${ARCH_CFLAGS}>
)

set(FREERTOS_HEAP "4" CACHE STRING "" FORCE)
set(FREERTOS_PORT "A_CUSTOM_PORT" CACHE STRING "" FORCE)

add_library(freertos_kernel_port_headers INTERFACE)
target_include_directories(freertos_kernel_port_headers INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/port"
)

add_library(freertos_kernel_port OBJECT
    "${CMAKE_CURRENT_SOURCE_DIR}/asmcode.s"
    "${CMAKE_CURRENT_SOURCE_DIR}/port/port.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/port/portASM.S"
)

add_subdirectory("${THIRD_PARTY}/FreeRTOS-Kernel")

target_link_libraries(freertos_kernel_port PRIVATE
    freertos_kernel_port_headers
    freertos_kernel_include
    freertos_config
)



# 4b. jerryscript motoru
set(JERRY_MATH ON CACHE BOOL "" FORCE)
set(JERRY_CMDLINE OFF CACHE BOOL "" FORCE)
set(JERRY_EXT     OFF CACHE BOOL "" FORCE)
add_subdirectory("${THIRD_PARTY}/jerryscript")
target_compile_options(jerry-core PRIVATE
    $<$<COMPILE_LANGUAGE:C>:${COMMON_CFLAGS} -std=c99 -pedantic -Wno-error=unterminated-string-initialization> 
)
target_compile_options(jerry-math PRIVATE
    $<$<COMPILE_LANGUAGE:C>:${COMMON_CFLAGS} -std=c99 -pedantic>
)

# 4c. picolibc
set(__THREAD_LOCAL_STORAGE 0)
add_subdirectory("${THIRD_PARTY}/picolibc")
# 5. blueos.elf hedefi (TWO_STAGE=0)
add_executable(blueos.elf
    "${CMAKE_CURRENT_SOURCE_DIR}/main.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/plot.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/js_runner.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/usb_shell.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/usbio.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/breakout.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/asmcode.s"
    "${CMAKE_CURRENT_SOURCE_DIR}/syscode.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/syscalls.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/syscomm.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/start.s"
    "${CMAKE_CURRENT_SOURCE_DIR}/jerry_port.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/setjmp.S"
    "${CMAKE_CURRENT_SOURCE_DIR}/js_repl.c"
    "${FPDOOM_DIR}/fpdoom/sdio.c"
    "${FPDOOM_DIR}/fpdoom/microfat.c"
)

target_include_directories(blueos.elf PRIVATE
    "${FPDOOM_DIR}/fpdoom/"
)
set_target_properties(blueos.elf PROPERTIES SUFFIX "")

target_compile_options(blueos.elf PRIVATE
    $<$<COMPILE_LANGUAGE:C>:${COMMON_CFLAGS} -std=c99 -pedantic>
    $<$<COMPILE_LANGUAGE:ASM>:${ARCH_CFLAGS}>
)

target_compile_definitions(blueos.elf PRIVATE EMBEDDED=2 FAT_WRITE=1)
target_link_options(blueos.elf PRIVATE ${COMMON_LFLAGS})

target_link_libraries(blueos.elf PRIVATE
    freertos_kernel
    freertos_config
    gcc
    c
    m
    jerry-core
)

# CMake / Makefile'da doğru multilib (ARMv5 + Thumb-interwork) libgcc'yi otomatik bulur:
execute_process(
    COMMAND ${CMAKE_C_COMPILER} -mcpu=arm926ej-s -mthumb -mthumb-interwork -print-libgcc-file-name
    OUTPUT_VARIABLE LIBGCC_PATH
    OUTPUT_STRIP_TRAILING_WHITESPACE
)
target_link_libraries(blueos.elf PRIVATE jerry-core ${LIBGCC_PATH})

# 6. blueos.bin uretimi (objcopy -j .text)
set(BLUEOS_TEXT "${CMAKE_CURRENT_BINARY_DIR}/blueos.text.bin")
set(BLUEOS_BIN  "${CMAKE_CURRENT_BINARY_DIR}/blueos.bin")

add_custom_command(
    OUTPUT "${BLUEOS_BIN}"
    COMMAND "${FPDOOM_OBJCOPY}" -O binary -j .text "$<TARGET_FILE:blueos.elf>" "${BLUEOS_TEXT}"
    COMMAND "${CMAKE_COMMAND}" -E cat "${BLUEOS_TEXT}" "$<TARGET_FILE:blueos.elf>" > "${BLUEOS_BIN}"
    DEPENDS blueos.elf
    COMMENT "Uretiliyor: blueos.bin"
)

add_custom_target(blueos_bin ALL DEPENDS "${BLUEOS_BIN}")
