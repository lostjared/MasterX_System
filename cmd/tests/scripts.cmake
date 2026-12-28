set(root "${CMAKE_CURRENT_LIST_DIR}/..")
file(GLOB_RECURSE scripts "${root}/scripts/*.mxcmd" "${root}/modules/sdl/*.mxcmd"
     "${root}/../system/assets/scripts/*.mxcmd" "${root}/build_release.mxcmd")
foreach(script IN LISTS scripts)
    execute_process(COMMAND "${CLI}" --check "${script}"
        RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 10)
    if(NOT "${status}" STREQUAL "0")
        message(FATAL_ERROR "Syntax check failed for ${script} [${out}] [${err}]")
    endif()
endforeach()

set(work "${CMAKE_CURRENT_BINARY_DIR}/script-test")
file(MAKE_DIRECTORY "${work}/sub")
file(WRITE "${work}/sub/args.mxcmd" [=[
echo "$0 $# $1 $2"
echo hello > ./sample.txt
cd ..
cd -
cat ./sample.txt
]=])
execute_process(COMMAND "${CLI}" sub/args.mxcmd "two words" --flag
    WORKING_DIRECTORY "${work}" RESULT_VARIABLE status
    OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 10)
if(NOT "${status}" STREQUAL "0" OR NOT out MATCHES "sub/args.mxcmd 2 two words --flag\nhello\n")
    message(FATAL_ERROR "Argument or working directory error [${out}] [${err}]")
endif()
