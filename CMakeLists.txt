cmake_minimum_required(VERSION 3.18)
project(blueos LANGUAGES C ASM)

set(CHIP      0 CACHE STRING "0: detect, 1: SC6531E, 2: SC6531, 3: SC6530")
set(TWO_STAGE 0 CACHE STRING "0: single stage, 1: two change")
set(LIBC_SDIO 0 CACHE STRING "0: USB mode, 3: SD card mode")
set(LTO       0 CACHE STRING "1: enable -flto, 0: disable -flto")
set(QEMU      0 CACHE STRING "1: build for qemu, 0: build for real hardware")

set(THIRD_PARTY  "${CMAKE_CURRENT_SOURCE_DIR}/third_party/")
set(FPDOOM_DIR    "${THIRD_PARTY}/fpdoom/")
set(SYSDIR        "${THIRD_PARTY}/fpdoom/fpdoom/")
set(PACK_RELOC_SRC "${FPDOOM_DIR}/pack_reloc/pack_reloc.c")
set(PACK_RELOC_BIN "${CMAKE_CURRENT_BINARY_DIR}/pack_reloc")

if(NOT HOST_CC)
    set(HOST_CC "cc")
endif()

# 1. Host uzerinde pack_reloc derle (pack_reloc/Makefile esdegeri)
add_custom_command(
    OUTPUT "${PACK_RELOC_BIN}"
    COMMAND "${HOST_CC}" -s -O2 -Wall -Wextra -std=c99 -pedantic -Wno-unused
            "${PACK_RELOC_SRC}" -o "${PACK_RELOC_BIN}"
    DEPENDS "${PACK_RELOC_SRC}"
    COMMENT "Derleniyor (HOST): pack_reloc"
)
add_custom_target(pack_reloc_host DEPENDS "${PACK_RELOC_BIN}")

# 2. Sistem kaynak dosyalari (blueos: SYS_EXTRA = sdio microfat sfc)
set(SYS_SRCS usbio common libc syscomm syscode sdio microfat sfc)

# Kaynak dosya yol cozumleyici (.c veya .s)
function(resolve_sys_srcs out_var)
    set(_res "")
    foreach(_name ${ARGN})
        set(_found "")
        if(T117 EQUAL 1)
            foreach(_ext c s)
                if(EXISTS "${SYSDIR_T117}/${_name}.${_ext}")
                    set(_found "${SYSDIR_T117}/${_name}.${_ext}")
                    break()
                endif()
            endforeach()
        endif()
        if(_found STREQUAL "")
            foreach(_ext c s)
                if(EXISTS "${SYSDIR}/${_name}.${_ext}")
                    set(_found "${SYSDIR}/${_name}.${_ext}")
                    break()
                endif()
            endforeach()
        endif()
        if(_found STREQUAL "")
            message(FATAL_ERROR "Sistem kaynak dosyasi bulunamadi: ${_name}")
        endif()
        list(APPEND _res "${_found}")
    endforeach()
    set(${out_var} "${_res}" PARENT_SCOPE)
endfunction()

# 3. Hedef mimari, linker script ve bayraklar
set(LDSCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/sc6531e_fdl.ld")
set(ARCH_CFLAGS -march=armv5te -mthumb)
set(ARCH_LFLAGS "")
if(CHIP EQUAL 2 OR QEMU EQUAL 1)
    list(APPEND ARCH_LFLAGS -Wl,--defsym,IMAGE_START=0x34000000)
else()
    list(APPEND ARCH_LFLAGS -Wl,--defsym,IMAGE_START=0x14000000)
endif()
if(NOT CHIP EQUAL 0)
    list(APPEND ARCH_CFLAGS -DCHIP=${CHIP})
endif()

set(OPT_FLAG -Oz)

set(COMMON_CFLAGS
    ${OPT_FLAG}
    -Wall -Wextra -funsigned-char
    -fno-PIE -ffreestanding -fno-strict-aliasing
    -fomit-frame-pointer
    -ffunction-sections -fdata-sections
    -fno-unwind-tables -fno-asynchronous-unwind-tables
    -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0
    -isystem "${SYSDIR}/include"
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
    "${SYSDIR}"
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
# 5. blueos.elf hedefi (TWO_STAGE=0)
resolve_sys_srcs(RESOLVED_SYS_SRCS start entry ${SYS_SRCS})

add_executable(blueos.elf
    "${CMAKE_CURRENT_SOURCE_DIR}/main.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/jerry_port.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/setjmp.S"
    "${CMAKE_CURRENT_SOURCE_DIR}/js_repl.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/js_runner.c"
    ${RESOLVED_SYS_SRCS}
)
set_target_properties(blueos.elf PROPERTIES SUFFIX "")

target_compile_options(blueos.elf PRIVATE
    $<$<COMPILE_LANGUAGE:C>:${COMMON_CFLAGS} -std=c99 -pedantic>
    $<$<COMPILE_LANGUAGE:ASM>:${ARCH_CFLAGS}>
)

target_include_directories(blueos.elf PRIVATE "${SYSDIR}")
target_compile_definitions(blueos.elf PRIVATE EMBEDDED=2)
target_link_options(blueos.elf PRIVATE ${COMMON_LFLAGS})

target_link_libraries(blueos.elf PRIVATE
    freertos_kernel
    freertos_config
    gcc
    jerry-core
)

# CMake / Makefile'da doğru multilib (ARMv5 + Thumb-interwork) libgcc'yi otomatik bulur:
execute_process(
    COMMAND ${CMAKE_C_COMPILER} -mcpu=arm926ej-s -mthumb -mthumb-interwork -print-libgcc-file-name
    OUTPUT_VARIABLE LIBGCC_PATH
    OUTPUT_STRIP_TRAILING_WHITESPACE
)
target_link_libraries(blueos.elf PRIVATE jerry-core ${LIBGCC_PATH})

# 6. blueos.bin uretimi (objcopy -j .text + pack_reloc)
set(BLUEOS_REL  "${CMAKE_CURRENT_BINARY_DIR}/blueos.rel")
set(BLUEOS_TEXT "${CMAKE_CURRENT_BINARY_DIR}/blueos.text.bin")
set(BLUEOS_BIN  "${CMAKE_CURRENT_BINARY_DIR}/blueos.bin")

add_custom_command(
    OUTPUT "${BLUEOS_REL}"
    COMMAND "${PACK_RELOC_BIN}" "$<TARGET_FILE:blueos.elf>" "${BLUEOS_REL}"
    DEPENDS blueos.elf pack_reloc_host
    COMMENT "Relocation paketleniyor: blueos.rel"
)

add_custom_command(
    OUTPUT "${BLUEOS_BIN}"
    COMMAND "${FPDOOM_OBJCOPY}" -O binary -j .text "$<TARGET_FILE:blueos.elf>" "${BLUEOS_TEXT}"
    COMMAND "${CMAKE_COMMAND}" -E cat "${BLUEOS_TEXT}" "${BLUEOS_REL}" > "${BLUEOS_BIN}"
    DEPENDS blueos.elf "${BLUEOS_REL}"
    COMMENT "Uretiliyor: blueos.bin"
)

add_custom_target(blueos_bin ALL DEPENDS "${BLUEOS_BIN}")
