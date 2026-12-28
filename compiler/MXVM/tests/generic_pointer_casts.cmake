file(MAKE_DIRECTORY "${WORK_DIR}")
file(COPY "${MUTATRIS_DIR}/MutatrisAssets.pas" "${MUTATRIS_DIR}/mutatris.pas"
    DESTINATION "${WORK_DIR}")

function(run)
    execute_process(COMMAND ${ARGV} WORKING_DIRECTORY "${WORK_DIR}"
        RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error)
    if(NOT status STREQUAL "0")
        message(FATAL_ERROR "${ARGV} failed (${status})\n${output}${error}")
    endif()
endfunction()

run("${MXX}" -c MutatrisAssets.pas mutatris.pas)
# Translation needs the module declarations even in builds without the MXVK runtime.
run("${MXVMC}" -a translate -t generic --include "${CMAKE_CURRENT_LIST_DIR}/../modules" Mutatris.mxvm)
set(warnings -Werror=int-conversion -Werror=int-to-pointer-cast -Werror=pointer-to-int-cast)
if(CC_ID STREQUAL "GNU")
    list(APPEND warnings -Werror=stringop-truncation)
endif()
run("${CC}" -std=c11 -fsyntax-only ${warnings} Mutatris.c)

file(READ "${WORK_DIR}/Mutatris.c" generated)
if(NOT generated MATCHES "const char \\*mxv_parts\\[\\] = \\{[^\n]*\\(const char \\*\\)\\(uintptr_t\\)mxv_Mutatris_BackgroundName" OR
   NOT generated MATCHES "const char \\*mxv_parts\\[\\] = \\{[^\n]*\\(const char \\*\\)\\(uintptr_t\\)mxv_Mutatris_LogBackground_EffectName" OR
   NOT generated MATCHES "mxv_Mutatris_FontPath = \\(int64_t\\)\\(uintptr_t\\)mxv_Mutatris_str_" OR
   NOT generated MATCHES "mxv_Mutatris_arg0 = \\(const char \\*\\)\\(uintptr_t\\)mxv_Mutatris_DrawScreen_LabelText")
    message(FATAL_ERROR "Mutatris generic C is missing pointer/integer conversion casts")
endif()
if(NOT generated MATCHES "static char \\*mxvm_strncpy\\(" OR
   NOT generated MATCHES "\\(void\\)mxvm_strncpy\\(" OR
   generated MATCHES "(^|[^A-Za-z0-9_])strncpy\\(")
    message(FATAL_ERROR "Mutatris generic C is missing the terminating string copy helper")
endif()
