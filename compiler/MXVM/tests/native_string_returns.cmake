file(MAKE_DIRECTORY "${WORK_DIR}")

function(run_checked)
    execute_process(
        COMMAND ${ARGV}
        WORKING_DIRECTORY "${WORK_DIR}"
        RESULT_VARIABLE result
        OUTPUT_VARIABLE output
        ERROR_VARIABLE errors
        TIMEOUT 30
    )
    if(NOT result STREQUAL "0")
        message(FATAL_ERROR "Command failed with ${result}\n${ARGV}\n${output}\n${errors}")
    endif()
    set(run_output "${output}" PARENT_SCOPE)
endfunction()

run_checked("${MXX}" -i "${FIXTURES}/func_string_test.pas" -o func_string_test.mxvm)
if(TARGET_BACKEND STREQUAL "generic")
    run_checked("${MXVMC}" func_string_test.mxvm --action translate --target generic --path "${MODULE_DIR}")
    set(flags -O1 -g -Wall -Wextra)
    if(SANITIZE)
        list(APPEND flags -fsanitize=address,undefined)
    endif()
    run_checked("${CC}" ${flags} -Dmain=mxv_generated_main
        -Dmalloc=mxv_test_malloc -Dcalloc=mxv_test_calloc -Dfree=mxv_test_free
        -c func_string_test.c -o generated.o)
    run_checked("${CC}" ${flags} -Dmalloc=mxv_test_malloc -c "${STRING_SOURCE}" -o string.o)
    run_checked("${CC}" ${flags} "-DMXV_EXPECTED_LIVE_AT_ALLOCATIONS=0,1,1,2,2,3,2,3,2,3,2,3"
        "${FIXTURES}/generic_heap_ownership.c" generated.o string.o -o func_string_test)
else()
    run_checked("${MXVMC}" func_string_test.mxvm --action compile --target macos-arm --path "${MODULE_DIR}")
    file(STRINGS "${WORK_DIR}/func_string_test.s" return_flag
        REGEX "[.]zerofill __DATA,__bss,_func_string_test_arg0_heap_owned,1,0")
    if(NOT return_flag)
        message(FATAL_ERROR "The ARM64 result slot is missing its one-byte ownership flag")
    endif()
endif()

run_checked("${WORK_DIR}/func_string_test")
if(NOT run_output STREQUAL "label 1\nlabel 11\nlabel 2\nlabel 12\nlabel 3\nlabel 13\nstatic label\n")
    message(FATAL_ERROR "Unexpected ${TARGET_BACKEND} string-return output\n${run_output}")
endif()
