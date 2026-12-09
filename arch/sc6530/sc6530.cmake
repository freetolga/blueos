set(ARCH_CFLAGS
    -march=armv5te -mthumb
    -DCHIP=3
    -Os
    -Wall -Wextra -funsigned-char
    -fno-PIE -ffreestanding -fno-strict-aliasing
    -fomit-frame-pointer
    -ffunction-sections -fdata-sections
    -fno-unwind-tables -fno-asynchronous-unwind-tables
    -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0
)

if(NOT LIBC_SDIO EQUAL 0)
    list(APPEND ARCH_CFLAGS -DLIBC_SDIO=${LIBC_SDIO} -DFAT_WRITE=1)
endif()
if(NOT QEMU EQUAL 0)
    list(APPEND COMMON_CFLAGS -DQEMU_BUILD)
endif()


set(LDSCRIPT "${CMAKE_CURRENT_LIST_DIR}/sc6530.ld")
set(ARCH_LFLAGS
    -Wl,--defsym,IMAGE_START=0x34000000
    -pie -nostartfiles -nodefaultlibs -nostdlib
    "-T${LDSCRIPT}"
    -Wl,--gc-sections
    -Wl,-z,notext
    -Wl,-z,norelro
    -Wl,-Bsymbolic
    -Wl,--build-id=none
    -I,"${CMAKE_CURRENT_LIST_DIR}/include"
)

set(ARCH_SOURCES
    ${CMAKE_CURRENT_LIST_DIR}/start.s
    ${CMAKE_CURRENT_LIST_DIR}/asmcode.s
    ${CMAKE_CURRENT_LIST_DIR}/syscalls.c
    ${CMAKE_CURRENT_LIST_DIR}/init.c
    ${CMAKE_CURRENT_LIST_DIR}/syscode.c
    ${CMAKE_CURRENT_LIST_DIR}/syscomm.c
    ${CMAKE_CURRENT_LIST_DIR}/usb_shell.c
    ${CMAKE_CURRENT_LIST_DIR}/usbio.c
    ${CMAKE_CURRENT_LIST_DIR}/lcd.s
    ${CMAKE_CURRENT_LIST_DIR}/lcd.c
    ${CMAKE_CURRENT_LIST_DIR}/keypad.c
    ${CMAKE_CURRENT_SOURCE_DIR}/drivers/sdio.c
    ${CMAKE_CURRENT_SOURCE_DIR}/drivers/microfat.c
    ${CMAKE_CURRENT_LIST_DIR}/jerry_port.c
    ${CMAKE_CURRENT_LIST_DIR}/setjmp.S
)

set(ARCH_INCLUDE_DIRS
    ${CMAKE_CURRENT_LIST_DIR}/include
    ${CMAKE_CURRENT_LIST_DIR}/freertos_kernel_port/
)

set(ARCH_FREERTOS_KERNEL_PORT
    ${CMAKE_CURRENT_LIST_DIR}/freertos_kernel_port/port.c
    ${CMAKE_CURRENT_LIST_DIR}/freertos_kernel_port/portASM.S
)

set(ARCH_COMPILE_DEFINITIONS
    EMBEDDED=2 FAT_WRITE=1
)
