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

file(WRITE "${WORK_DIR}/compact.c" [=[
using cstd;
int main(void) {
    cstd_printf("Hello, World\n");
    for (int i = 0; i < 3; ++i)
        cstd_printf("Hello: %d\n", i);
    return 0;
}
]=])
check_program(compact "Hello, World\nHello: 0\nHello: 1\nHello: 2")
file(READ "${WORK_DIR}/compact.mxvm" compact)
if(NOT compact MATCHES "call FUNC_main" OR NOT compact MATCHES "function FUNC_main:"
   OR NOT compact MATCHES "cmp local_main_i, 3" OR NOT compact MATCHES "print str_"
   OR compact MATCHES "invoke lsc_|int tmp_|int lit_")
    message(FATAL_ERROR "Expected direct MXVM output for the counted loop\n${compact}")
endif()

file(WRITE "${WORK_DIR}/slots.c" [=[
int global = 7;
int change(void) { global = 9; return 1; }
int plus(int a, int b) { return a + b; }
void show(int n) { lsprintf("value=%d\n", n); }
int main(void) {
    int x = 3;
    int *p = &x;
    *p += 8;
    { int x = 15; show(x); }
    int n = 2;
    int old = n++;
    char bytes[4] = "a\0b";
    const char *s = "A\0Z";
    lsprintf("%d %d %d %d %d %d %d\n", n, old, x, plus(global, change()), global, bytes[2], s[2]);
    return 0;
}
]=])
check_program(slots "value=15\n3 2 11 8 9 98 90")
file(READ "${WORK_DIR}/slots.mxvm" slots)
string(REGEX MATCHALL "invoke lsc_ok" checks "${slots}")
list(LENGTH checks check_count)
if(NOT slots MATCHES "call PROC_show" OR NOT slots MATCHES "function PROC_show:"
   OR NOT slots MATCHES "call LSC_CHECK" OR NOT check_count EQUAL 1)
    message(FATAL_ERROR "Expected procedure calls and a shared runtime check")
endif()

file(WRITE "${WORK_DIR}/reuse.c" [=[
int main(void) {
    int n = 1;
    n += 2;
    n += 3;
    n += 4;
    lsprintf("%d\n", n);
    return 0;
}
]=])
check_program(reuse "10")
file(READ "${WORK_DIR}/reuse.mxvm" reuse)
string(REGEX MATCHALL "int tmp_main_[0-9]+" temps "${reuse}")
list(LENGTH temps temp_count)
if(temp_count GREATER 1)
    message(FATAL_ERROR "Sequential expressions should reuse one integer scratch slot")
endif()

file(WRITE "${WORK_DIR}/formats.c" [=[
int main(void) {
    unsigned int u = 4294967295U;
    long long z = -7;
    int a = 123;
    lsprintf("%u %lld %d %%\n", u, z, a);
    lsprintf("%%\n");
    return 0;
}
]=])
check_program(formats "4294967295 -7 123 %\n%")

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

# Circuit Stack uses these imports together, including several string arguments.
file(WRITE "${WORK_DIR}/layers.c" [=[
using mxvk;
int main(void) {
    int scene = mxvk_sprite_create(1, 1, "", "");
    mxvk_font_default(20);
    mxvk_sprite_load_layers(scene, "data/", "a.png\nb.png\n", "field.frag.spv");
    return mxvk_sprite_upload_hex(scene, 1, 1, "00000081");
}
]=])
run_checked("${LSC}" layers.c -o -)
foreach(symbol IN ITEMS mxvk_font_default mxvk_sprite_load_layers mxvk_sprite_upload_hex)
    if(NOT actual MATCHES "invoke ${symbol},")
        message(FATAL_ERROR "Missing MXVK import ${symbol}")
    endif()
endforeach()

configure_file("${CMAKE_CURRENT_LIST_DIR}/../src/cfrontend/scores.c" "${WORK_DIR}/scores.c" COPYONLY)
check_program(scores "Ada A-1 scored 23" --module cstd)

file(WRITE "${WORK_DIR}/streams.c" [=[
using cstd;
int main(void) {
    if (cstd_writefile("input.txt", "w", "12x34!") != 0) return 1;
    char *saved = cstd_readfile("input.txt");
    if (!saved || cstd_strcmp(saved, "12x34!")) return 2;
    cstd_free(saved);
    uint64_t f = cstd_fopen("input.txt", "rb");
    if (cstd_fclose(stdout) != -1 || cstd_fopen("input.txt", "bogus") != 0) return 8;
    int a, b, used;
    if (cstd_fscanf(f, "%dx%d%n", &a, &b, &used) != 2 || used != 5) return 3;
    if (cstd_fgetc(f) != '!' || cstd_ftell(f) != 6 || cstd_fclose(f)) return 4;
    if (cstd_fclose(f) != -1 || cstd_fgetc(f) != -1) return 9;
    f = cstd_fopen("bytes.bin", "wb");
    char bytes[4] = {'A', 0, 'B', 'C'};
    if (cstd_fwrite(bytes, 2, 2, f) != 2 || cstd_fputc('D', f) != 'D' || cstd_fclose(f)) return 5;
    f = cstd_fopen("bytes.bin", "rb");
    char buf[6];
    if (cstd_fread(buf, 2, 3, f) != 2 || buf[1] != 0 || buf[4] != 'D' || cstd_fclose(f)) return 6;
    if (cstd_snprintf(0, 0, "%d", 123) != 3) return 10;
    double value;
    unsigned int hex;
    char letter;
    if (cstd_sscanf("0x2a, 1.25e1 X", "%x%*1[,] %lf %c", &hex, &value, &letter) != 3) return 7;
    char msg[64];
    cstd_sprintf(msg, "%d %d %u %.1f %c", a, b, hex, value, letter);
    cstd_fprintf(stdout, "%s\n", msg);
    return 0;
}
]=])
check_program(streams "12 34 42 12.5 X")

if(CSTD_RUNTIME)
    set(ENV{MXVM_CSTD_LIBRARY} "${CSTD_RUNTIME}")
    file(WRITE "${WORK_DIR}/sdk.c" [=[
using cstd;
int main(void) {
    if (cstd_time() <= 0 || cstd_clock_seconds() < 0.0 || !cstd_isxdigit('e')) return 1;
    long long re = cstd_regex_capture("a123", "([0-9]+)", 0);
    if (re <= 0 || cstd_regex_group_start(re, 1) != 1 || cstd_regex_close(re)) return 2;
    long long dir = cstd_dir_open(".", "");
    char path[1024];
    int length = cstd_dir_path(dir, 0, path, sizeof path);
    if (length <= 0 || length != cstd_strlen(path) || cstd_dir_path(dir, 0, 0, 0) != length) return 3;
    if (cstd_dir_close(dir) || cstd_dir_path(dir, 0, path, sizeof path) != -1) return 4;
    cstd_printf("%lld %llu %.1f %lld\n", cstd_strtoll("ff", 16), cstd_strspn("abc1", "abc"),
                cstd_fmin(2.0, 3.0), cstd_strchr_index("xy", 'z'));
    return 0;
}
]=])
    check_program(sdk "255 3 2.0 -1")
    set(ENV{MXVM_CSTD_LIBRARY} "${WORK_DIR}/missing-cstd-library")
    execute_process(COMMAND "${MXVMC}" sdk.mxvm WORKING_DIRECTORY "${WORK_DIR}"
        RESULT_VARIABLE status ERROR_VARIABLE errors)
    if(NOT status STREQUAL "1" OR NOT errors MATCHES "cannot load .*missing-cstd-library")
        message(FATAL_ERROR "Expected missing cstd runtime diagnostic, got ${status}: ${errors}")
    endif()
    set(ENV{MXVM_CSTD_LIBRARY} "${CSTD_RUNTIME}")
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

reject("using cstd; int main(void) { return cstd_sscanf(\"5\", \"%d\", 3); }")
reject("using cstd; int main(void) { return cstd_fprintf(\"invalid\", \"%d\", 3); }")
reject("using cstd; int main(void) { cstd_eval(\"1\"); return 0; }")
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
    run_checked("${LSC}" fault.c --module std --module io --module cstd)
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
runtime_error("return fopen(\"bad\", \"invalid\") != 0;" "invalid file mode")
runtime_error("char buf[2]; return cstd_sscanf(\"abc\", \"%s\", buf);" "bounds")
runtime_error("int x; return cstd_sscanf(\"1\", \"%lf\", &x);" "incompatible scanf")
runtime_error("char buf[4]; return cstd_sscanf(\"abc\", \"%[abc\", buf);" "unterminated scanf")
runtime_error("char buf[2]; return cstd_sprintf(buf, \"abc\");" "bounds")
runtime_error("char buf[2]; return cstd_fread(buf, 1048576, 2, stdin);" "transfer size")
runtime_error("char buf[1]; return cstd_fgets(buf, 3, stdin) != 0;" "bounds")
runtime_error("int n = n; return n;" "uninitialized")
runtime_error("for (int i = 0; i < 2; ++i) i = 2147483647; return 0;" "overflow")
