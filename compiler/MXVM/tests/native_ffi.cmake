file(MAKE_DIRECTORY "${WORK_DIR}")
if(WIN32)
    set(ENV{PATH} "${MODULE_DIR};${MODULE_DIR}/bin;${MODULE_DIR}/modules/std;${MODULE_DIR}/modules/sdl;${COMPILER_DIR};$ENV{PATH}")
endif()
set(ENV{SDL_VIDEODRIVER} dummy)
set(ENV{SDL_AUDIODRIVER} dummy)
if(DEFINED MXVK_STUB)
    set(ENV{MXVM_MXVK_LIBRARY} "${MXVK_STUB}")
endif()

if(DEFINED DUMPBIN)
    execute_process(COMMAND "${DUMPBIN}" /nologo /exports "${STRING_RUNTIME}"
        RESULT_VARIABLE status OUTPUT_VARIABLE exports ERROR_VARIABLE errors)
    if(NOT status STREQUAL "0" OR NOT exports MATCHES "[ \t]mxvm_string_realtostr([ \t\r\n]|$)")
        message(FATAL_ERROR "Expected legacy mxvm_string_realtostr export in ${STRING_RUNTIME}\n${errors}")
    endif()
endif()

function(run_checked)
    execute_process(COMMAND "${MXVMC}" --path "${MODULE_DIR}" ${ARGV}
        WORKING_DIRECTORY "${WORK_DIR}" RESULT_VARIABLE status
        OUTPUT_VARIABLE output ERROR_VARIABLE errors OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(NOT status STREQUAL "0")
        message(FATAL_ERROR "${ARGV} failed (${status})\n${output}${errors}")
    endif()
    set(run_output "${output}" PARENT_SCOPE)
endfunction()

run_checked("${FIXTURE}")
if(NOT run_output STREQUAL EXPECTED)
    message(FATAL_ERROR "Unexpected interpreter output: ${run_output}")
endif()
run_checked("${FIXTURE}" --action translate --target bytecode -o native.mx)
run_checked(--run "${WORK_DIR}/native.mx")
if(NOT run_output STREQUAL EXPECTED)
    message(FATAL_ERROR "Unexpected bytecode output: ${run_output}")
endif()

if(CHECK_ARITY)
    file(WRITE "${WORK_DIR}/invalid.mxvm"
        "program Invalid {\n section module { std }\n section code {\n invoke pow, 2\n done\n }\n}\n")
    execute_process(COMMAND "${MXVMC}" --path "${MODULE_DIR}" invalid.mxvm
        WORKING_DIRECTORY "${WORK_DIR}" RESULT_VARIABLE status ERROR_VARIABLE errors)
    if(status STREQUAL "0" OR NOT errors MATCHES "pow: expected 2 arguments")
        message(FATAL_ERROR "Expected an arity error, got ${status}: ${errors}")
    endif()
endif()
