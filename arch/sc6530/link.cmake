set(BLUEOS_TEXT "${CMAKE_CURRENT_BINARY_DIR}/blueos.text.bin")
set(BLUEOS_BIN  "${CMAKE_CURRENT_BINARY_DIR}/blueos.bin")

add_custom_command(
    OUTPUT "${BLUEOS_BIN}"
    COMMAND "${CMAKE_OBJCOPY}" -O binary -j .text "$<TARGET_FILE:blueos.elf>" "${BLUEOS_TEXT}"
    COMMAND "${CMAKE_COMMAND}" -E cat "${BLUEOS_TEXT}" "$<TARGET_FILE:blueos.elf>" > "${BLUEOS_BIN}"
    DEPENDS blueos.elf
    COMMENT "Uretiliyor: blueos.bin"
)

add_custom_target(blueos_bin ALL DEPENDS "${BLUEOS_BIN}")
