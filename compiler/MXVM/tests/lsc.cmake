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
    run_checked("${LSC}" "${name}.c" ${ARGN})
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
configure_file("${CMAKE_CURRENT_LIST_DIR}/../src/cfrontend/modules.c" "${WORK_DIR}/modules.c" COPYONLY)
check_program(modules "MXVM has 4 bytes, sqrt(81) = 9.0")

file(WRITE "${WORK_DIR}/arguments.c" [=[
using cstd;
int main(int argc, char **argv) {
    char line[5];
    if (argc < 2 || argv[argc]) return 1;
    argv[1][0] = 'H';
    int n = cstd_snprintf(line, sizeof line, "%s!", argv[1]);
    char ptr[32];
    if (cstd_snprintf(ptr, sizeof ptr, "%p", line) <= 0) return 2;
    cstd_printf("%d %s %d\n", argc, line, n);
    return 0;
}
]=])
run_checked("${LSC}" arguments.c)
run_checked("${MXVMC}" arguments.mxvm -- hello)
if(NOT actual STREQUAL "2 Hell 6")
    message(FATAL_ERROR "Unexpected argument or snprintf result: ${actual}")
endif()
run_checked("${MXVMC}" arguments.mxvm --action translate --target bytecode -o arguments.mx)
run_checked("${MXVMC}" --run arguments.mx -- hello)
if(NOT actual STREQUAL "2 Hell 6")
    message(FATAL_ERROR "Unexpected bytecode argument or snprintf result: ${actual}")
endif()

file(WRITE "${WORK_DIR}/strings.c" [=[
int main(void) {
    char *s = inttostr(12345);
    char *t = copy(s, 2, 3);
    char *r = insert(t, "ab", 2);
    lsprintf("%s %s %s %lld %lld %lld\n", s, t, r, strtoint(t), pos(t, s), strat(r, 0));
    free(s);
    free(t);
    free(r);
    return 0;
}
]=])
check_program(strings "12345 234 a234b 234 2 97" --module std --module string)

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

file(WRITE "${WORK_DIR}/shared.c" [=[
int main(void) {
    char text[] = "hello";
    unsigned long long f = fopen("sample.txt", "w+");
    if (!f) return 1;
    fputs(text, f);
    long bytes = fsize(f);
    fclose(f);
    int n = 0;
    const char *fmt = "[%*.*s %d %.2f %llu %ld %lld]%n!\n";
    int printed = lsprintf(fmt, 5, 3, text, toupper(97), sqrt(16.0), strlen(text), bytes, rand_number(1), &n);
    lsprintf("%d %d\n", n, printed);
    return 0;
}
]=])
check_program(shared "[  hel 65 4.00 5 5 0]!\n21 23" --module std --module string --module io)
file(READ "${WORK_DIR}/shared.mxvm" shared_ir)
if(NOT shared_ir MATCHES "section module [{] io, lsc, std, string [}]")
    message(FATAL_ERROR "Expected the shared mxx modules")
endif()

file(WRITE "${WORK_DIR}/advanced.c" [=[
struct Pair { int a; int b; };
struct Pair pair(int a) {
    struct Pair p = {a};
    return p;
}
int main(void) {
    unsigned long long u = 18446744073709551615ULL;
    float f = 16777216.0f;
    f += 1.0f;
    struct Pair p; p = pair(23);
    int a[3] = {7,8,9};
    int *end = a + 3;
    lsprintf("%llu %llu %.0f %d %d %ld %d\n", u / 3, u % 7, f, p.a, p.b, end - a, *(end - 1));
    return 0;
}
]=])
check_program(advanced "6148914691236517205 1 16777216 23 0 3 9")

file(WRITE "${WORK_DIR}/heap.c" [=[
int main(void) {
    if (cstd_calloc(0, 4) || cstd_calloc(1048577, 8)) return 1;
    int *p = cstd_calloc(2, sizeof(int));
    p[1] = 65;
    cstd_printf("%d %d %llu %.1f\n", p[0], p[1], cstd_strlen("abc"), cstd_sqrt(25.0));
    cstd_free(p);
    return 0;
}
]=])
check_program(heap "0 65 3 5.0" --module cstd)
file(WRITE "${WORK_DIR}/imports.ls-h" [=[
__import__ void *cstd_calloc(unsigned long n, unsigned long size);
__import__ void cstd_free(void *p);
__import__ double cstd_sqrt(double x);
__import__ unsigned long long cstd_strlen(const char *s);
__import__ int cstd_printf(const char *format, ...);
]=])
check_program(heap "0 65 3 5.0" --imports imports.ls-h)

# Conversion does not require SDL, a GPU or an installed MXVK runtime.
file(WRITE "${WORK_DIR}/graphics.c"
    "int main(void) { sdl_delay(1); return mxvk_width(); }")
run_checked("${LSC}" graphics.c --module sdl --module mxvk -o -)
if(NOT actual MATCHES "invoke delay," OR NOT actual MATCHES "invoke mxvk_width")
    message(FATAL_ERROR "Expected SDL and MXVK imports")
endif()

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
reject("int sqrt(int x); int main(void) { return sqrt(1); }")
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

function(runtime_error body diagnostic)
    file(WRITE "${WORK_DIR}/fault.c" "int main(void) { ${body} }")
    run_checked("${LSC}" fault.c --module std --module io)
    execute_process(COMMAND "${MXVMC}" fault.mxvm WORKING_DIRECTORY "${WORK_DIR}"
        RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE errors)
    if(NOT status STREQUAL "1" OR NOT errors MATCHES "${diagnostic}")
        message(FATAL_ERROR "Unexpected result for ${body} (${status})\n${output}${errors}")
    endif()
endfunction()

runtime_error("lsprintf(\"%n\", 0); return 0;" "invalid %n")
runtime_error("int x; return x;" "uninitialized")
runtime_error("int *p; { int n = 2; p = &n; } return *p;" "expired")
runtime_error("int a[2]; int *p = a; return p[2];" "bounds")
runtime_error("struct S {int x; int y;}; struct S s = {1,2}; int *p = &s.x; return p[1];" "bounds")
runtime_error("int *p = malloc(4); free(p); free(p); return 0;" "repeated free")
runtime_error("int x = 2147483647; return x + 1;" "overflow")
runtime_error("int n = 32; return 1 << n;" "shift count")
runtime_error("return fclose(1234);" "file handle")
