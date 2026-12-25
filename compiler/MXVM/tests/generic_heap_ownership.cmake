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

run_checked("${MXVMC}" "${FIXTURES}/arm64_heap_ownership.mxvm"
    --action translate --target generic --path "${MODULE_DIR}")
set(flags -Wall -Wextra -Werror)
if(SANITIZE)
    list(APPEND flags -fsanitize=address -g)
endif()

# Count allocations and frees even on systems without LeakSanitizer.
run_checked("${CC}" ${flags} -Dmain=mxv_generated_main -Dcalloc=mxv_test_calloc -Dfree=mxv_test_free
    -c r.c -o generated.o)
run_checked("${CC}" ${flags} -Dmalloc=mxv_test_malloc -c "${STRING_SOURCE}" -o string.o)
run_checked("${CC}" ${flags} "${FIXTURES}/generic_heap_ownership.c" generated.o string.o -o generic_heap_ownership)
run_checked("${WORK_DIR}/generic_heap_ownership")
if(NOT run_output STREQUAL "literal\n2.5\nliteral\n")
    message(FATAL_ERROR "Unexpected generic ownership fixture output\n${run_output}")
endif()

# A join and two native conversions reuse the same VM pointer temporary.
run_checked("${MXX}" -i "${FIXTURES}/generic_heap_reuse.pas" -o generic_heap_reuse.mxvm)
run_checked("${MXVMC}" generic_heap_reuse.mxvm --action translate --target generic --path "${MODULE_DIR}")
run_checked("${CC}" ${flags} -Dmain=mxv_generated_main -Dmalloc=mxv_test_malloc -Dfree=mxv_test_free
    -c r.c -o reuse.o)
run_checked("${CC}" ${flags} -DMXV_EXPECTED_LIVE_AT_LAST_ALLOCATION=0
    "${FIXTURES}/generic_heap_ownership.c" reuse.o string.o -o generic_heap_reuse)
run_checked("${WORK_DIR}/generic_heap_reuse")
if(NOT run_output STREQUAL "hello world\n2.5\n7\n")
    message(FATAL_ERROR "Unexpected generic ownership reuse output\n${run_output}")
endif()
