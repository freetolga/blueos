cmake_minimum_required(VERSION 3.18)
project(blueos LANGUAGES C ASM)

set(ARCH      "sc6530" CACHE STRING "port-specific folder")
set(LTO       0 CACHE STRING "1: enable -flto, 0: disable -flto")
set(QEMU      0 CACHE STRING "1: build for qemu, 0: build for real hardware")
set(CMAKE_BUILD_TYPE "MinSizeRel")

set(THIRD_PARTY  "${CMAKE_CURRENT_SOURCE_DIR}/third_party/")
set(FPDOOM       "${THIRD_PARTY}/fpdoom")

set(COMMON_CFLAGS "")
set(INCLUDE_DIRS  "${CMAKE_CURRENT_SOURCE_DIR}/include")

# 3. Hedef mimari, linker script ve bayraklar

include(${CMAKE_CURRENT_SOURCE_DIR}/arch/${ARCH}/${ARCH}.cmake)
list(APPEND COMMON_CFLAGS ${ARCH_CFLAGS})
list(APPEND COMMON_INCLUDE_DIRS ${ARCH_INCLUDE_DIRS})

# 4a. FreeRTOS-Kernel ve ozel ARMv5 portu
add_library(freertos_config INTERFACE)
target_include_directories(freertos_config SYSTEM INTERFACE
    ${COMMON_INCLUDE_DIRS}
)
target_compile_options(freertos_config INTERFACE
    $<$<COMPILE_LANGUAGE:C>:${COMMON_CFLAGS}>
    $<$<COMPILE_LANGUAGE:ASM>:${COMMON_CFLAGS}>
)

set(FREERTOS_HEAP "4" CACHE STRING "" FORCE)
set(FREERTOS_PORT "A_CUSTOM_PORT" CACHE STRING "" FORCE)

add_library(freertos_kernel_port_headers INTERFACE)
target_include_directories(freertos_kernel_port_headers INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/arch/${ARCH}/freertos_port"
)

add_library(freertos_kernel_port OBJECT
    ${ARCH_FREERTOS_KERNEL_PORT}
)

add_subdirectory("${THIRD_PARTY}/FreeRTOS-Kernel")

target_link_libraries(freertos_kernel_port PRIVATE
    freertos_kernel_port_headers
    freertos_kernel_include
    freertos_config
)

# 4a. microrl
add_subdirectory(${THIRD_PARTY}/microrl)


# 4b. jerryscript motoru
#set(JERRY_PROFILE "es5.1" CACHE STRING "" FORCE)
set(JERRY_MATH OFF CACHE BOOL "" FORCE)
set(JERRY_SYSTEM_ALLOCATOR ON CACHE BOOL "" FORCE)
set(JERRY_ERROR_MESSAGES OFF CACHE BOOL "" FORCE)
set(JERRY_LINE_INFO OFF CACHE BOOL "" FORCE)
set(JERRY_CMDLINE OFF CACHE BOOL "" FORCE)
set(JERRY_PORT_DEFAULT ON CACHE BOOL "" FORCE)
add_subdirectory(third_party/jerryscript)
target_compile_options(jerry-core PRIVATE -Wno-error)
target_compile_options(jerry-core PRIVATE
    $<$<COMPILE_LANGUAGE:C>:${COMMON_CFLAGS} -mfloat-abi=soft -std=c99 -pedantic -Wno-error=missing-declarations -Wno-error=unterminated-string-initialization> 
)
target_compile_options(jerry-port-default PRIVATE -Wno-error)
target_compile_options(jerry-port-default PRIVATE
    $<$<COMPILE_LANGUAGE:C>:${COMMON_CFLAGS} -mfloat-abi=soft -std=c99 -pedantic -Wno-error=missing-declarations -Wno-error=unterminated-string-initialization> 
)

# 4d. spleentt font
set(SPLEENTT_DIR "${CMAKE_SOURCE_DIR}/third_party/spleentt-5x8-font")
set(SPLEENTT_PSF "${SPLEENTT_DIR}/SpleenttMedium.psf")
set(SPLEENTT_OBJ "${CMAKE_CURRENT_BINARY_DIR}/spleentt_font.o")

add_custom_command(
    OUTPUT "${SPLEENTT_OBJ}"
    COMMAND "${CMAKE_OBJCOPY}" -I binary -O elf32-littlearm -B arm
            --rename-section .data=.rodata.font,contents,alloc,load,readonly,data
            --redefine-sym _binary_SpleenttMedium_psf_start=_font_psf_start
            --redefine-sym _binary_SpleenttMedium_psf_end=_font_psf_end
            SpleenttMedium.psf "${SPLEENTT_OBJ}"
    WORKING_DIRECTORY "${SPLEENTT_DIR}"
    DEPENDS "${SPLEENTT_PSF}"
    COMMENT "Font bolumu uretiliyor: .rodata.font"
)

add_custom_target(splentt_font_obj DEPENDS "${SPLEENTT_OBJ}")

# 5. blueos.elf hedefi (TWO_STAGE=0)
add_executable(blueos.elf
    "${CMAKE_CURRENT_SOURCE_DIR}/core/main.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/core/repl.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/core/js_runner.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/api/js_native_api.c"
    "${FPDOOM}/fpdoom/sdio.c"
    "${FPDOOM}/fpdoom/microfat.c"
    ${ARCH_SOURCES}
    ${SPLEENTT_OBJ}
)

set_target_properties(blueos.elf PROPERTIES SUFFIX "")

target_compile_options(blueos.elf PRIVATE
    $<$<COMPILE_LANGUAGE:C>:${COMMON_CFLAGS} ${ARCH_CFLAGS} -mfloat-abi=soft -std=c99 -pedantic -DSDIO_USE_DMA=0 -DSDIO_HIGHSPEED=0>
    $<$<COMPILE_LANGUAGE:ASM>:${ARCH_CFLAGS}>
    $<$<COMPILE_LANGUAGE:ASM>:-Wa,-I${CMAKE_CURRENT_SOURCE_DIR}/arch/sc6530>
)

target_compile_definitions(blueos.elf PRIVATE
    ${ARCH_COMPILE_DEFINITIONS}
)

target_include_directories(blueos.elf PRIVATE
    ${INCLUDE_DIRS}
    ${THIRD_PARTY}/microrl/src/
    ${FPDOOM}/fpdoom/
)

target_link_options(blueos.elf PRIVATE ${ARCH_LFLAGS} -Wl,--orphan-handling=warn)

target_link_libraries(blueos.elf PRIVATE
    freertos_kernel
    freertos_config
    jerry-core
    jerry-port-default
    microrl
    m
    c
    /usr/lib/gcc/arm-none-eabi/15/thumb/nofp/libgcc.a
)

# final binary
set(BLUEOS_TEXT "${CMAKE_CURRENT_BINARY_DIR}/blueos.text.bin")
set(BLUEOS_BIN  "${CMAKE_CURRENT_BINARY_DIR}/blueos.bin")
include(${CMAKE_CURRENT_SOURCE_DIR}/arch/${ARCH}/link.cmake)
