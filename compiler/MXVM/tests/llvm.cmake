file(MAKE_DIRECTORY "${WORK_DIR}")
if(WIN32)
    set(ENV{PATH} "${RUNTIME_DIR};$ENV{PATH}")
endif()
set(fixtures "${CMAKE_CURRENT_LIST_DIR}/fixtures")
file(WRITE "${WORK_DIR}/input.txt" "abcdef\n")

function(run)
    execute_process(COMMAND ${ARGV} WORKING_DIRECTORY "${WORK_DIR}"
        INPUT_FILE "${WORK_DIR}/input.txt" RESULT_VARIABLE status
        OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 20
        OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(NOT status STREQUAL "0")
        message(FATAL_ERROR "${ARGV} failed (${status})\n${output}${errors}")
    endif()
    set(actual "${output}" PARENT_SCOPE)
endfunction()

# Emission must work on its own, including cross-object calls and storage.
set(ENV{CLANG} "${WORK_DIR}/no-such-clang")
run("${MXVMC}" "${fixtures}/generic_object.mxvm" --action translate --target llvm -o "objects test.ll")
file(READ "${WORK_DIR}/objects test.ll" ir)
foreach(pattern "define i32 @main" "call void" "GenericHelper.counter" "GenericPeer" "icmp eq i64")
    if(NOT ir MATCHES "${pattern}")
        message(FATAL_ERROR "Missing LLVM IR: ${pattern}")
    endif()
endforeach()
foreach(ext c s)
    if(EXISTS "${WORK_DIR}/GenericHelper.${ext}")
        message(FATAL_ERROR "LLVM emitted a non-LLVM intermediate")
    endif()
endforeach()

# An explicit target must take precedence even when Clang is unavailable.
set(apple_triple "arm64-apple-macosx15.4.0")
run("${MXVMC}" "${fixtures}/generic_integer_limits.mxvm" -a translate -t llvm
    --toolchain "${apple_triple}" -o explicit.ll)
file(STRINGS "${WORK_DIR}/explicit.ll" explicit_target REGEX "^target triple = ")
if(NOT explicit_target STREQUAL "target triple = \"${apple_triple}\"")
    message(FATAL_ERROR "Unexpected explicit LLVM target: ${explicit_target}")
endif()

execute_process(COMMAND "${MXVMC}" "${fixtures}/generic_integer_limits.mxvm"
    --action compile --target llvm --opt-level 7 WORKING_DIRECTORY "${WORK_DIR}"
    RESULT_VARIABLE status ERROR_VARIABLE errors)
if(status STREQUAL "0" OR NOT errors MATCHES "optimization level")
    message(FATAL_ERROR "Expected a diagnostic for invalid optimization level")
endif()

if(NOT CLANG)
    message(STATUS "Clang not found, checked LLVM emission only")
    return()
endif()
set(ENV{CLANG} "${CLANG}")
if(WIN32)
    get_filename_component(bin "${CLANG}" DIRECTORY)
    set(ENV{PATH} "${bin};$ENV{PATH}")
    run("${CLANG}" -dumpmachine)
    if(actual MATCHES "windows-msvc")
        set(abi --vc)
    endif()
endif()
file(WRITE "${WORK_DIR}/inline.mxvm" [=[
program InlineText {
    section data {
        int value = 42
    }
    section code {
        print "%s %lld\n", "value", value
        done
    }
}
]=])
run("${MXVMC}" inline.mxvm --action compile --target llvm ${abi} --opt-level 0)
if(APPLE)
    # Check both the saved compile input and separately translated IR against
    # the actual Clang driver, including its macOS deployment version.
    run("${MXVMC}" inline.mxvm --action translate --target llvm -o translated.ll)
    foreach(ir_file InlineText.ll translated.ll)
        run("${CLANG}" -Werror=override-module -c "${ir_file}" -o "${ir_file}.o")
    endforeach()
endif()
run("${WORK_DIR}/InlineText${EXE_SUFFIX}")
if(NOT actual STREQUAL "value 42")
    message(FATAL_ERROR "Unexpected literal output: ${actual}")
endif()
run("${MXVMC}" "${fixtures}/generic_object.mxvm" --action compile --target llvm ${abi})
run("${WORK_DIR}/GenericObject${EXE_SUFFIX}")
# These fixtures deliberately provide their own native functions.
foreach(name arm64_native_abi win64_frames)
    if(name STREQUAL "win64_frames")
        set(stub win64_mxvk_stub.c)
    else()
        set(stub arm64_native_abi.c)
    endif()
    run("${MXVMC}" "${fixtures}/${name}.mxvm" -a translate -t llvm ${abi} -o "${name}.ll")
    run("${CLANG}" -O2 "${name}.ll" "${fixtures}/${stub}" -o "${name}${EXE_SUFFIX}")
    run("${WORK_DIR}/${name}${EXE_SUFFIX}")
endforeach()
foreach(name generic_integer_limits generic_shared_branch register_format native_memory)
    set(exe "${WORK_DIR}/${name} test${EXE_SUFFIX}")
    run("${MXVMC}" "${fixtures}/${name}.mxvm" -a compile -t llvm ${abi} --opt-level 2 -o "${exe}")
    run("${exe}")
    if(name STREQUAL "native_memory" AND NOT actual STREQUAL "abc")
        message(FATAL_ERROR "Unexpected stack, allocation or input result: ${actual}")
    elseif(name STREQUAL "register_format" AND NOT actual MATCHES "2.5 test 3 4 5 6 7")
        message(FATAL_ERROR "Unexpected formatted output: ${actual}")
    endif()
endforeach()
