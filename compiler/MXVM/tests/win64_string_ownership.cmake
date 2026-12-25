file(MAKE_DIRECTORY "${WORK_DIR}")

function(run)
    execute_process(COMMAND ${ARGV} WORKING_DIRECTORY "${WORK_DIR}"
        RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error)
    if(NOT status STREQUAL "0")
        message(FATAL_ERROR "${ARGV} failed (${status})\n${output}${error}")
    endif()
endfunction()

run("${MXX}" -i "${FIXTURE}" -o strings.mxvm)
run("${MXVMC}" -a translate -t windows strings.mxvm)

file(READ "${WORK_DIR}/strings.mxvm" ir)
file(READ "${WORK_DIR}/Win64StringOwnership.s" assembly)
string(FIND "${ir}" "PROC_END_Process:" exit_position)
if(exit_position EQUAL -1)
    message(FATAL_ERROR "Missing Process exit")
endif()
string(SUBSTRING "${ir}" ${exit_position} -1 exit_ir)

# The literal path has no owner; heap results acquire the companion owner.
if(NOT ir MATCHES "mov Process_fragment__owned_string, 0\n[ \t]*mov Process_fragment, str_" OR
   NOT ir MATCHES "mov Process_fragment__owned_string, _tmpptr" OR
   NOT ir MATCHES "free Process_characterText__owned_string\n[ \t]*mov Process_characterText__owned_string, _tmpptr" OR
   NOT ir MATCHES "invoke mxvk_console_print, _tmpptr[0-9]+\n[ \t]*free _tmpptr[0-9]+")
    message(FATAL_ERROR "Missing Pascal string ownership instructions")
endif()
foreach(owner IN ITEMS fragment characterText command argument)
    if(NOT exit_ir MATCHES "free Process_${owner}__owned_string")
        message(FATAL_ERROR "Missing exit cleanup for ${owner}")
    endif()
endforeach()

# Verify the Win64 backend kept the null checks, free calls and zeroing.
foreach(owner IN ITEMS fragment characterText command argument)
    if(NOT assembly MATCHES "Win64StringOwnership_Process_${owner}__owned_string\\(%rip\\), %rcx\n[ \t]*test %rcx, %rcx\n[ \t]*jz 1f\n[ \t]*call free\n[ \t]*movq \\$0, Win64StringOwnership_Process_${owner}__owned_string")
        message(FATAL_ERROR "Missing guarded free for ${owner}")
    endif()
endforeach()
if(NOT assembly MATCHES "call mxvk_console_print\n[ \t]*movslq %eax, %rax\n[ \t]*movq Win64StringOwnership__tmpptr[0-9]+\\(%rip\\), %rcx\n[ \t]*test %rcx, %rcx\n[ \t]*jz 1f\n[ \t]*call free")
    message(FATAL_ERROR "Missing free after mxvk_console_print")
endif()
