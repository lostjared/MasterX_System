file(MAKE_DIRECTORY "${WORK_DIR}")
file(COPY "${FIXTURE}" DESTINATION "${WORK_DIR}")

foreach(target IN ITEMS macos-arm generic)
    execute_process(
        COMMAND "${MXVMC}" arm64_mixed_float.mxvm --action compile --target "${target}"
        WORKING_DIRECTORY "${WORK_DIR}"
        RESULT_VARIABLE compiled
        OUTPUT_VARIABLE output
        ERROR_VARIABLE errors
    )
    if(NOT compiled STREQUAL "0")
        message(FATAL_ERROR "${target} compilation failed\n${output}\n${errors}")
    endif()
    execute_process(
        COMMAND "${WORK_DIR}/MixedFloatTest"
        WORKING_DIRECTORY "${WORK_DIR}"
        RESULT_VARIABLE result
        OUTPUT_VARIABLE run_output
    )
    if(NOT result STREQUAL "0")
        message(FATAL_ERROR "${target} mixed floating-point test failed with ${result}")
    endif()
    if(NOT run_output STREQUAL "10\n")
        message(FATAL_ERROR "${target} lost the function result. Expected 10, got '${run_output}'")
    endif()
endforeach()

execute_process(
    COMMAND "${MXVMC}" arm64_mixed_float.mxvm --action interpret
    WORKING_DIRECTORY "${WORK_DIR}"
    RESULT_VARIABLE interpreted
    OUTPUT_VARIABLE interpreted_output
)
if(NOT interpreted STREQUAL "0")
    message(FATAL_ERROR "Interpreter mixed floating-point test failed with ${interpreted}")
endif()
if(NOT interpreted_output STREQUAL "10\n")
    message(FATAL_ERROR "Interpreter expected 10, got '${interpreted_output}'")
endif()
