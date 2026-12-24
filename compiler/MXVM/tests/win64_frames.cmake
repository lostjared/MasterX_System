file(MAKE_DIRECTORY "${WORK_DIR}")
function(run)
    execute_process(COMMAND ${ARGV} WORKING_DIRECTORY "${WORK_DIR}"
        RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error)
    if(NOT status STREQUAL "0")
        message(FATAL_ERROR "${ARGV} failed (${status})\n${output}${error}")
    endif()
    set(actual "${output}" PARENT_SCOPE)
endfunction()

run("${MXVMC}" -a translate -t windows -o frames.s "${FIXTURE}")
get_filename_component(fixture_dir "${FIXTURE}" DIRECTORY)
run("${CC}" frames.s WinPeer.s "${fixture_dir}/win64_mxvk_stub.c" -o frames.exe)
run("${WORK_DIR}/frames.exe")
if(NOT actual STREQUAL "1 120 1 120 2.50 ok\n")
    message(FATAL_ERROR "Unexpected Win64 frame test output '${actual}'")
endif()
file(READ "${WORK_DIR}/frames.s" assembly)
if(assembly MATCHES "WinFrames_unused_scalar:|\\.extern WinPeer_WinPeer\\." OR
   NOT assembly MATCHES "call mxvk_key_down\n[ \t]*movq 32\\(%rsp\\), %rsp\n[ \t]*testl %eax, %eax" OR
   NOT assembly MATCHES "call mxvk_key_down\n[ \t]*movslq %eax, %rax" OR
   NOT assembly MATCHES "call WinPeer_get_value\n[ \t]*addq WinPeer_rax" OR
   NOT assembly MATCHES "call WinPeer_consume_rax\n[ \t]*movq %rax, WinFrames_rax" OR
   NOT assembly MATCHES "andb %dl, %al")
    message(FATAL_ERROR "Missing Win64 input, return-slot or symbol cleanup")
endif()
if(assembly MATCHES "call llabs|WinFrames_preserved\\(%rip\\)|WinFrames_(line_format|newline):|\\.either_true:")
    message(FATAL_ERROR "Found a redundant Win64 call, spill, format string or boolean branch")
endif()
if(NOT assembly MATCHES "idivq %rcx\n[ \t]*movq %rax, [^\n]+\n[ \t]*movq %rdx," OR
   NOT assembly MATCHES "call exit\n[ \t]*\\.seh_endproc|call exit\n\\.failure:")
    message(FATAL_ERROR "Missing direct remainder store or exit cleanup")
endif()
