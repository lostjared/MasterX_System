file(MAKE_DIRECTORY "${WORK_DIR}")
if(WIN32)
    set(ENV{PATH} "${RUNTIME_DIR};$ENV{PATH}")
endif()

function(run_checked)
    execute_process(COMMAND ${ARGV} WORKING_DIRECTORY "${WORK_DIR}"
        RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE errors
        OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(NOT status STREQUAL "0")
        message(FATAL_ERROR "${ARGV} failed (${status})\n${output}${errors}")
    endif()
    set(actual "${output}" PARENT_SCOPE)
endfunction()

function(check_program name expected)
    run_checked("${LSC}" "${name}.c")
    run_checked("${MXVMC}" "${name}.mxvm")
    if(NOT actual STREQUAL expected)
        message(FATAL_ERROR "Unexpected output for ${name}.mxvm: ${actual}")
    endif()
    run_checked("${MXVMC}" "${name}.mxvm" --action translate --target bytecode -o "${name}.mx")
    run_checked("${MXVMC}" --run "${name}.mx")
    if(NOT actual STREQUAL expected)
        message(FATAL_ERROR "Unexpected bytecode output for ${name}: ${actual}")
    endif()
    foreach(target IN ITEMS generic windows linux macos macos-arm)
        run_checked("${MXVMC}" "${name}.mxvm" --action translate --target "${target}" -o "${name}.${target}")
    endforeach()
endfunction()

configure_file("${EXAMPLE}" "${WORK_DIR}/example.c" COPYONLY)
check_program(example "total=26, average=13.0")

file(WRITE "${WORK_DIR}/scope.c" [=[
int hits;
int bump(void) { return ++hits; }
int add(int a, int b) { return a + b; }

int main(void) {
    char text[] = "a\x62" "c";
    int n = 0;
    int *p = &n;
    { int n = 10; *p = n; }
    if ((0 && bump()) || (1 || bump()))
        n += add(bump(), add(2, 3));
    do {
        switch (n--) {
        case 16: continue;
        case 15: hits += 2;
        default: ++hits; break;
        }
    } while (n >= 15);
    unsigned char byte = 255;
    ++byte;
    int written = lsprintf("%s %d %d %d %lu %%\n", text, hits, n, byte, sizeof text);
    lsprintf("%d\n", written);
    return 0;
}
]=])
check_program(scope "abc 4 14 0 4 %\n15")

function(reject source)
    file(WRITE "${WORK_DIR}/bad.c" "${source}")
    file(WRITE "${WORK_DIR}/keep.mxvm" "previous")
    execute_process(COMMAND "${LSC}" bad.c -o keep.mxvm WORKING_DIRECTORY "${WORK_DIR}"
        RESULT_VARIABLE status ERROR_VARIABLE errors)
    file(READ "${WORK_DIR}/keep.mxvm" previous)
    if(status STREQUAL "0" OR NOT errors MATCHES "line [12]" OR NOT previous STREQUAL "previous")
        message(FATAL_ERROR "Expected a diagnostic and preserved output for ${source}\n${errors}")
    endif()
endfunction()

reject("int main(void) { return 1;")
reject("int main(void) { return undeclared; }")
reject("int main(void) { lsprintf(\"%n\", 0); return 0; }")
reject("int imported(int x); int main(void) { return imported(1); }")
reject("int main(void) { int a[1048577]; return 0; }")

file(WRITE "${WORK_DIR}/bounds.c"
    "int main(void) { int a[2] = {1,2}; int next = 7; return a[2]; }")
run_checked("${LSC}" bounds.c -o bounds.mxvm)
execute_process(COMMAND "${MXVMC}" bounds.mxvm WORKING_DIRECTORY "${WORK_DIR}"
    RESULT_VARIABLE status OUTPUT_VARIABLE output)
if(NOT status STREQUAL "1" OR NOT output MATCHES "array index out of bounds")
    message(FATAL_ERROR "Expected an array bounds error, got ${status}: ${output}")
endif()
