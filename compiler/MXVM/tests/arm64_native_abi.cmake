file(MAKE_DIRECTORY "${WORK_DIR}")
execute_process(
    COMMAND "${MXVMC}" "${FIXTURES}/arm64_native_abi.mxvm" --action translate --target macos-arm
    WORKING_DIRECTORY "${WORK_DIR}"
    RESULT_VARIABLE translated
    OUTPUT_VARIABLE output
    ERROR_VARIABLE errors
)
if(NOT translated STREQUAL "0")
    message(FATAL_ERROR "ARM64 ABI fixture translation failed\n${output}\n${errors}")
endif()
file(STRINGS "${WORK_DIR}/Arm64Abi.s" unused_symbols
    REGEX "^[ \t]*[.]extern (_calloc|_strlen)$|_Arm64Abi_(unused_data|unused_pointer|r8|__funcret_Choice)")
if(unused_symbols)
    message(FATAL_ERROR "ARM64 emitter retained unused symbols: ${unused_symbols}")
endif()
file(STRINGS "${WORK_DIR}/Arm64Abi.s" puts_symbol REGEX "^[ \t]*[.]extern _puts$")
if(NOT puts_symbol)
    message(FATAL_ERROR "ARM64 emitter omitted the puts declaration")
endif()
file(STRINGS "${WORK_DIR}/Arm64Abi.s" exported_symbol REGEX "^[ \t]*[.]globl _Arm64Abi_exported_only$")
if(NOT exported_symbol)
    message(FATAL_ERROR "ARM64 emitter dropped an exported procedure")
endif()
execute_process(
    COMMAND clang -std=c11 -arch arm64 Arm64Abi.s "${FIXTURES}/arm64_native_abi.c" -o Arm64Abi
    WORKING_DIRECTORY "${WORK_DIR}"
    RESULT_VARIABLE compiled
    ERROR_VARIABLE errors
)
if(NOT compiled STREQUAL "0")
    message(FATAL_ERROR "ARM64 ABI fixture build failed\n${errors}")
endif()
execute_process(
    COMMAND "${WORK_DIR}/Arm64Abi"
    WORKING_DIRECTORY "${WORK_DIR}"
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE errors
)
if(NOT result STREQUAL "0" OR NOT output STREQUAL "-42 23 45\n987\n-42\n")
    message(FATAL_ERROR "ARM64 ABI fixture failed with ${result}\n${output}\n${errors}")
endif()
