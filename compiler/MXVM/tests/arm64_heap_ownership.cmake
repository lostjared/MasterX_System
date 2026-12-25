file(MAKE_DIRECTORY "${WORK_DIR}")
execute_process(
    COMMAND "${MXVMC}" "${FIXTURE}" --action compile --target macos-arm --path "${MODULE_DIR}"
    WORKING_DIRECTORY "${WORK_DIR}"
    RESULT_VARIABLE compiled
    OUTPUT_VARIABLE output
    ERROR_VARIABLE errors
)
if(NOT compiled STREQUAL "0")
    message(FATAL_ERROR "ARM64 ownership fixture compilation failed\n${output}\n${errors}")
endif()

file(READ "${WORK_DIR}/r.s" assembly)
foreach(symbol IN ITEMS _r_s _r_p)
    if(NOT assembly MATCHES "[.]zerofill __DATA,__bss,${symbol}_heap_owned,1,0")
        message(FATAL_ERROR "ARM64 emitter omitted the one-byte ownership flag for ${symbol}")
    endif()
endforeach()
if(NOT assembly MATCHES "_r_s: [.]quad 0")
    message(FATAL_ERROR "ARM64 ownership fixture did not exercise an integer slot")
endif()
string(REGEX MATCH "[.]cleanup:\n([^\n]*\n)*\tret\n" epilogue "${assembly}")
if(NOT epilogue MATCHES "\tbl _free\n" OR
   NOT epilogue MATCHES "_r_s_heap_owned@PAGE" OR
   NOT epilogue MATCHES "_r_p_heap_owned@PAGE")
    message(FATAL_ERROR "ARM64 emitter omitted program-return cleanup")
endif()

execute_process(
    COMMAND "${WORK_DIR}/r"
    WORKING_DIRECTORY "${WORK_DIR}"
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE errors
)
if(NOT result STREQUAL "0" OR NOT output STREQUAL "literal\n2.5\nliteral\n")
    message(FATAL_ERROR "ARM64 ownership fixture failed with ${result}\n${output}\n${errors}")
endif()
