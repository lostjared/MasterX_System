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
    foreach(fixture register_loop register_alias register_difference register_flow register_live
                    register_format generic_integer_limits fibonacci)
        set(assembly "${fixture}-${target}.s")
        set(source "${CMAKE_CURRENT_LIST_DIR}/fixtures/${fixture}.mxvm")
        if(fixture STREQUAL "fibonacci")
            set(source "${CMAKE_CURRENT_LIST_DIR}/../mxvm_src/ideas/fibonacci.mxvm")
        elseif(fixture STREQUAL "register_format")
            # Exercise the same CRLF instruction boundaries as Windows mxx output.
            configure_file("${source}" "${WORK_DIR}/register_format.mxvm" @ONLY NEWLINE_STYLE CRLF)
            set(source "${WORK_DIR}/register_format.mxvm")
        endif()
        run("${MXVMC}" -a translate -t "${target}" -o "${assembly}" "${source}")

        if(fixture STREQUAL "register_format")
            file(READ "${WORK_DIR}/${assembly}" code)
            string(REGEX MATCHALL "(call|bl) _?snprintf" calls "${code}")
            list(LENGTH calls count)
            if(NOT count EQUAL 4)
                message(FATAL_ERROR "Expected four bounded string_print calls on ${target}")
            endif()
        elseif(fixture STREQUAL "register_difference" AND target STREQUAL "windows")
            file(READ "${WORK_DIR}/${assembly}" code)
            # The overflow case needs TEST even though SUB just set the flags.
            string(CONCAT pattern
                "movl [$](73|33), %ecx\n\tsubq %rax, %rcx\n"
                "\tmovq %rcx, RegisterDifference_remaining[(]%rip[)]\n"
                "\ttestq %rcx, %rcx\n\tjle [.][a-z]+\n\tcall putchar")
            string(REGEX MATCHALL "${pattern}" forwarded "${code}")
            list(LENGTH forwarded count)
            if(NOT count EQUAL 2)
                message(FATAL_ERROR "Expected both Win64 differences in the argument register\n${code}")
            endif()
        elseif(fixture STREQUAL "register_flow")
            file(READ "${WORK_DIR}/${assembly}" code)
            string(REGEX MATCH "[.]again:\n[^:]*[.]again" loop "${code}")
            if(NOT loop MATCHES "(call|bl) _?toupper" OR loop MATCHES "RegisterFlow_|@PAGE" OR
               code MATCHES "[$#](999|1234|987|54321|12345)|[ \t](sete|cset) ")
                message(FATAL_ERROR "Unexpected spill, initialization or Boolean on ${target}\n${code}")
            endif()
            if((target STREQUAL "windows" AND NOT loop MATCHES "%r1[01]") OR
               (target STREQUAL "linux" AND NOT loop MATCHES "%r[89]") OR
               (target STREQUAL "macos-arm" AND NOT loop MATCHES "x1[45]"))
                message(FATAL_ERROR "Short-lived values should use volatile registers on ${target}\n${loop}")
            endif()
        elseif(fixture STREQUAL "register_live")
            file(READ "${WORK_DIR}/${assembly}" code)
            string(REGEX MATCH "[.]loop:\n[^:]*[.]loop" loop "${code}")
            if(NOT loop MATCHES "(call|bl) _?RegisterLive_FUNC_step" OR loop MATCHES "RegisterLive_(calls|value)")
                message(FATAL_ERROR "Private loop state should survive the VM call on ${target}\n${loop}")
            endif()
        elseif(fixture STREQUAL "register_loop")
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
            if(fixture STREQUAL "register_format" AND NOT actual STREQUAL "2.5 test 3 4 5 6 7\ntes\ntes\n")
                message(FATAL_ERROR "Incorrect string_print output on ${target}\n${actual}")
            endif()
            if(fixture STREQUAL "fibonacci" AND NOT actual MATCHES "0 1 1 2 3 5 8 13 21 34 ")
                message(FATAL_ERROR "Incorrect Fibonacci sequence on ${target}\n${actual}")
            endif()
        endif()
    endforeach()
endforeach()
