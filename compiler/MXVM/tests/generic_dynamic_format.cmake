file(MAKE_DIRECTORY "${WORK_DIR}")

function(run_checked)
    execute_process(COMMAND ${ARGV} WORKING_DIRECTORY "${WORK_DIR}"
        RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE errors
        OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(NOT status STREQUAL "0")
        message(FATAL_ERROR "${ARGV} failed (${status})\n${output}${errors}")
    endif()
    set(run_output "${output}" PARENT_SCOPE)
endfunction()

run_checked("${MXX}" -i "${CMAKE_CURRENT_LIST_DIR}/fixtures/generic_dynamic_format.pas" -o generic_dynamic_format.mxvm)
run_checked("${MXVMC}" --action translate --target generic -o generic_dynamic_format.c generic_dynamic_format.mxvm)
run_checked("${CC}" -std=c11 -Werror=int-conversion generic_dynamic_format.c -lm -o generic_dynamic_format.exe)
run_checked("${WORK_DIR}/generic_dynamic_format.exe")
if(NOT run_output STREQUAL "ABC")
    message(FATAL_ERROR "Expected dynamic formatting to produce ABC, got: ${run_output}")
endif()
