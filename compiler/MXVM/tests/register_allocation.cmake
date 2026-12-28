file(MAKE_DIRECTORY "${WORK_DIR}")
file(WRITE "${WORK_DIR}/input.txt" "10\n")

function(run)
    execute_process(COMMAND ${ARGV} WORKING_DIRECTORY "${WORK_DIR}"
        INPUT_FILE "${WORK_DIR}/input.txt" RESULT_VARIABLE status
        OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 20)
    set(actual "${output}" PARENT_SCOPE)
    if(NOT status STREQUAL "0")
        message(FATAL_ERROR "${ARGV} failed (${status})\n${output}${errors}")
    endif()
endfunction()

foreach(target linux windows macos-arm)
    foreach(fixture register_loop register_alias generic_integer_limits fibonacci)
        set(assembly "${fixture}-${target}.s")
        set(source "${CMAKE_CURRENT_LIST_DIR}/fixtures/${fixture}.mxvm")
        if(fixture STREQUAL "fibonacci")
            set(source "${CMAKE_CURRENT_LIST_DIR}/../mxvm_src/ideas/fibonacci.mxvm")
        endif()
        run("${MXVMC}" -a translate -t "${target}" -o "${assembly}" "${source}")

        if(fixture STREQUAL "register_loop")
            # Setup deliberately consumes more slots than each register pool.
            # Check only the loop header through the back edge for spills.
            file(READ "${WORK_DIR}/${assembly}" code)
            string(REGEX MATCH "[.]count_loop:\n[^:]*[.]count_loop" loop "${code}")
            if(NOT loop OR loop MATCHES "[(]|@PAGE|[ \t](ldr|str|ldp|stp) ")
                message(FATAL_ERROR "Missing or spilled ${target} loop\n${loop}")
            endif()
        elseif(fixture STREQUAL "fibonacci")
            # Top-level variables stay live across printf. Darwin still
            # passes the variadic argument on the stack.
            file(READ "${WORK_DIR}/${assembly}" code)
            string(REGEX MATCH "[.]loop:\n[^:]*[.]loop" loop "${code}")
            if(NOT loop OR loop MATCHES "Fibonacci_(a|b|temp|i)[(@]")
                message(FATAL_ERROR "Top-level loop variables spilled on ${target}\n${loop}")
            endif()
        endif()

        if(target STREQUAL HOST_TARGET)
            set(binary "${fixture}${EXE_SUFFIX}")
            run("${CC}" "${assembly}" -o "${binary}")
            run("${WORK_DIR}/${binary}")
            if(fixture STREQUAL "fibonacci" AND NOT actual MATCHES "0 1 1 2 3 5 8 13 21 34 ")
                message(FATAL_ERROR "Incorrect Fibonacci sequence on ${target}\n${actual}")
            endif()
        endif()
    endforeach()
endforeach()
