execute_process(COMMAND "${CLI}" -i
    INPUT_FILE "${CMAKE_CURRENT_LIST_DIR}/sdl.mxcmd"
    WORKING_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}/../modules/sdl"
    RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 20)
if(NOT "${status}" STREQUAL "0" OR NOT out MATCHES "128 96" OR NOT out MATCHES "SDL3 ok")
    message(FATAL_ERROR "SDL3 test failed with ${status} [${out}] [${err}]")
endif()
