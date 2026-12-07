set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

# use static library for building baremetal arm
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(TOOLCHAIN   "/usr/bin/arm-none-eabi" CACHE STRING "The path until -tool like $TOOLCHAIN-gcc")
set(SYSROOT     "/usr/arm-none-eabi/" CACHE PATH "the sysroot folder(should atleast contain a $SYSROOT/usr/include")
set(HOST_CC "cc" CACHE STRING "host compiler for building pack_reloc and libc_server")

set(CMAKE_C_COMPILER   "${TOOLCHAIN}-gcc")
set(CMAKE_CXX_COMPILER "${TOOLCHAIN}-g++")
set(CMAKE_ASM_COMPILER "${TOOLCHAIN}-gcc")
set(FPDOOM_OBJCOPY     "${TOOLCHAIN}-objcopy" )
set(FPDOOM_NM          "${TOOLCHAIN}-nm" )

set(CMAKE_SYSROOT "${SYSROOT}")

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
