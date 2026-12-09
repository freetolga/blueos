cmake_minimum_required(VERSION 3.20)
project(blueos_sim C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# --- SDL3 (third_party/SDL icinden statik) ---
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON  CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)

add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../third_party/SDL"
                 "${CMAKE_CURRENT_BINARY_DIR}/SDL"
                 EXCLUDE_FROM_ALL)

# --- JerryScript (third_party/jerryscript icinden) ---
set(JERRY_CMDLINE OFF CACHE BOOL "" FORCE)
set(JERRY_PORT_DEFAULT ON CACHE BOOL "" FORCE)
set(JERRY_EXT ON CACHE BOOL "" FORCE)
set(JERRY_MATH ON CACHE BOOL "" FORCE)
set(ENABLE_LTO OFF CACHE BOOL "" FORCE)
set(ENABLE_STRIP OFF CACHE BOOL "" FORCE)

add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../third_party/jerryscript"
                 "${CMAKE_CURRENT_BINARY_DIR}/jerryscript"
                 EXCLUDE_FROM_ALL)

target_compile_options(jerry-core PRIVATE
    $<$<COMPILE_LANGUAGE:C>:${COMMON_CFLAGS} -std=c99 -pedantic -Wno-error=unterminated-string-initialization> 
)
target_compile_options(jerry-math PRIVATE
    $<$<COMPILE_LANGUAGE:C>:${COMMON_CFLAGS} -std=c99 -pedantic>
)

# --- Simulator Executable ---
add_executable(blueos_sim
    sim_sdl3.c
    "${CMAKE_CURRENT_SOURCE_DIR}/../api/js_native_api.c"
)

target_compile_definitions(blueos_sim PRIVATE BLUEOS_SIM=1)

target_include_directories(blueos_sim PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../include/"
)

target_link_libraries(blueos_sim PRIVATE
    SDL3::SDL3-static
    jerry-core
    jerry-port
    jerry-math
)

if(MSVC)
    target_compile_options(blueos_sim PRIVATE /W3 /utf-8)
    # Tek .exe'nin vcredist istememesi icin istersen ac:
    # set_property(TARGET blueos_sim PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
else()
    target_compile_options(blueos_sim PRIVATE -Wall -Wextra)
    if(UNIX AND NOT APPLE)
        target_link_libraries(blueos_sim PRIVATE m)
    endif()
endif()
