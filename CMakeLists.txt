cmake_minimum_required(VERSION 3.18)
project(fptest LANGUAGES C ASM)

set(T117      0 CACHE STRING "0: SC6531/SC6530, 1: UMS9117 (T117)")
set(CHIP      0 CACHE STRING "0: detect, 1: SC6531E, 2: SC6531, 3: SC6530")
set(TWO_STAGE 0 CACHE STRING "0: single stage, 1: two change")
set(LIBC_SDIO 0 CACHE STRING "0: USB mode, 3: SD card mode")
set(LTO       0 CACHE STRING "1: enable -flto, 0: disable -flto")

set(ROOT_DIR    "${CMAKE_CURRENT_SOURCE_DIR}/..")
set(SYSDIR      "${ROOT_DIR}/fpdoom")
set(SYSDIR_T117 "${ROOT_DIR}/ums9117")
set(PACK_RELOC_SRC "${ROOT_DIR}/pack_reloc/pack_reloc.c")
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

# 2. Sistem kaynak dosyalari (fptest: SYS_EXTRA = sdio microfat sfc)
set(SYS_SRCS usbio common libc syscomm syscode sdio microfat sfc)
if(T117 EQUAL 1)
    list(REMOVE_ITEM SYS_SRCS sfc)
endif()

# Kaynak dosya yol cozumleyici (.c veya .s, T117 oncelikli)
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
if(T117 EQUAL 1)
    set(LDSCRIPT "${SYSDIR_T117}/ums9117_fdl2.ld")
    set(ARCH_CFLAGS -DUMS9117=1 -mcpu=cortex-a7 -mthumb)
    set(ARCH_LFLAGS -mcpu=cortex-a7)
    if(FPDOOM_IS_CLANG)
        list(APPEND ARCH_CFLAGS --target=armv7a-linux-androideabi -mhwdiv=arm,thumb)
        list(APPEND ARCH_LFLAGS --target=armv7a-linux-androideabi)
    endif()
else()
    set(LDSCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/sc6531e_fdl.ld")
    set(ARCH_CFLAGS -march=armv5te -mthumb)
    set(ARCH_LFLAGS "")
    if(FPDOOM_IS_CLANG)
        list(APPEND ARCH_CFLAGS --target=arm-linux-androideabi -mcpu=+nodsp)
        list(APPEND ARCH_LFLAGS --target=arm-linux-androideabi)
    endif()
    if(CHIP EQUAL 2)
        list(APPEND ARCH_LFLAGS -Wl,--defsym,IMAGE_START=0x34000000)
    else()
        list(APPEND ARCH_LFLAGS -Wl,--defsym,IMAGE_START=0x14000000)
    endif()
    if(NOT CHIP EQUAL 0)
        list(APPEND ARCH_CFLAGS -DCHIP=${CHIP})
    endif()
endif()

if(FPDOOM_IS_CLANG)
    set(OPT_FLAG -Oz)
else()
    set(OPT_FLAG -Os)
endif()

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

# 4. FreeRTOS-Kernel ve ozel ARMv5 portu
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

add_subdirectory(FreeRTOS-Kernel)
set(JERRY_MATH ON CACHE BOOL "" FORCE)
add_subdirectory(jerryscript)

target_link_libraries(freertos_kernel_port PRIVATE
    freertos_kernel_port_headers
    freertos_kernel_include
    freertos_config
)

# 5. fptest.elf hedefi (TWO_STAGE=0)
resolve_sys_srcs(RESOLVED_SYS_SRCS start entry ${SYS_SRCS})

add_executable(fptest.elf
    "${CMAKE_CURRENT_SOURCE_DIR}/main.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/jerry_port.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/setjmp.S"
    "${CMAKE_CURRENT_SOURCE_DIR}/js_repl.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/js_runner.c"
    ${RESOLVED_SYS_SRCS}
)
set_target_properties(fptest.elf PROPERTIES SUFFIX "")

target_compile_options(fptest.elf PRIVATE
    $<$<COMPILE_LANGUAGE:C>:${COMMON_CFLAGS} -std=c99 -pedantic>
    $<$<COMPILE_LANGUAGE:ASM>:${ARCH_CFLAGS}>
)
target_compile_options(jerry-core PRIVATE
    $<$<COMPILE_LANGUAGE:C>:${COMMON_CFLAGS} -std=c99 -pedantic -Wno-error=unterminated-string-initialization> 
)
target_compile_options(jerry-math PRIVATE
    $<$<COMPILE_LANGUAGE:C>:${COMMON_CFLAGS} -std=c99 -pedantic>
)
target_include_directories(fptest.elf PRIVATE "${SYSDIR}")
target_compile_definitions(fptest.elf PRIVATE EMBEDDED=2)
target_link_options(fptest.elf PRIVATE ${COMMON_LFLAGS})

target_link_libraries(fptest.elf PRIVATE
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
target_link_libraries(fptest.elf PRIVATE jerry-core ${LIBGCC_PATH})

# 6. fptest.bin uretimi (objcopy -j .text + pack_reloc)
set(FPTEST_REL  "${CMAKE_CURRENT_BINARY_DIR}/fptest.rel")
set(FPTEST_TEXT "${CMAKE_CURRENT_BINARY_DIR}/fptest.text.bin")
set(FPTEST_BIN  "${CMAKE_CURRENT_BINARY_DIR}/fptest.bin")

add_custom_command(
    OUTPUT "${FPTEST_REL}"
    COMMAND "${PACK_RELOC_BIN}" "$<TARGET_FILE:fptest.elf>" "${FPTEST_REL}"
    DEPENDS fptest.elf pack_reloc_host
    COMMENT "Relocation paketleniyor: fptest.rel"
)

add_custom_command(
    OUTPUT "${FPTEST_BIN}"
    COMMAND "${FPDOOM_OBJCOPY}" -O binary -j .text "$<TARGET_FILE:fptest.elf>" "${FPTEST_TEXT}"
    COMMAND "${CMAKE_COMMAND}" -E cat "${FPTEST_TEXT}" "${FPTEST_REL}" > "${FPTEST_BIN}"
    DEPENDS fptest.elf "${FPTEST_REL}"
    COMMENT "Olusturuluyor: fptest.bin"
)

add_custom_target(fptest_bin ALL DEPENDS "${FPTEST_BIN}")
