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
run("${MXVMC}" -a translate -t generic Mutatris.mxvm)
run("${CC}" -std=c11 -fsyntax-only
    -Werror=int-conversion -Werror=int-to-pointer-cast -Werror=pointer-to-int-cast
    Mutatris.c)

file(READ "${WORK_DIR}/Mutatris.c" generated)
if(NOT generated MATCHES "const char \\*mxv_parts\\[\\] = \\{[^\n]*\\(const char \\*\\)\\(uintptr_t\\)mxv_Mutatris_BackgroundName" OR
   NOT generated MATCHES "const char \\*mxv_parts\\[\\] = \\{[^\n]*\\(const char \\*\\)\\(uintptr_t\\)mxv_Mutatris_LogBackground_EffectName" OR
   NOT generated MATCHES "mxv_Mutatris_FontPath = \\(int64_t\\)\\(uintptr_t\\)mxv_Mutatris_str_" OR
   NOT generated MATCHES "mxv_Mutatris_arg0 = \\(const char \\*\\)\\(uintptr_t\\)mxv_Mutatris_DrawScreen_LabelText")
    message(FATAL_ERROR "Mutatris generic C is missing pointer/integer conversion casts")
endif()
