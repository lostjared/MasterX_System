file(MAKE_DIRECTORY "${WORK_DIR}")
if(WIN32)
    set(ENV{PATH} "${RUNTIME_DIR};${MODULE_DIR}/modules/gfx;$ENV{PATH}")
endif()
set(ENV{SDL_VIDEODRIVER} dummy)
set(ENV{SDL_RENDER_DRIVER} software)
set(ENV{MXVM_GFX_LIBRARY} "${GFX_RUNTIME}")

function(run_checked)
    execute_process(COMMAND ${ARGV} WORKING_DIRECTORY "${WORK_DIR}"
        RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE errors
        OUTPUT_STRIP_TRAILING_WHITESPACE TIMEOUT 15)
    if(NOT status STREQUAL "0")
        message(FATAL_ERROR "${ARGV} failed (${status})\n${output}${errors}")
    endif()
    set(actual "${output}" PARENT_SCOPE)
endfunction()

function(check_ir name)
    file(READ "${WORK_DIR}/${name}.mxvm" ir)
    if(NOT ir MATCHES "section module [^}]*gfx" OR NOT ir MATCHES "invoke gfx_open")
        message(FATAL_ERROR "Missing gfx import or call in ${name}")
    endif()
    foreach(target IN ITEMS generic windows linux macos macos-arm)
        run_checked("${MXVMC}" --path "${MODULE_DIR}" "${name}.mxvm" --action translate
            --target "${target}" -o "${name}.${target}")
    endforeach()
endfunction()

file(WRITE "${WORK_DIR}/draw.pas" [=[
program Draw;
var status: integer;
begin
    status := gfx_open('Pascal gfx', 128, 96);
    if status = 1 then
    begin
        gfx_clear();
        gfx_text(5.5, 10.0, 'Hello');
        writeln(gfx_present());
        gfx_close();
    end;
end.
]=])
run_checked("${MXX}" -i draw.pas -o draw.mxvm)
check_ir(draw)
if(GFX_RUNTIME)
    run_checked("${MXVMC}" --path "${MODULE_DIR}" draw.mxvm)
    if(NOT actual STREQUAL "1")
        message(FATAL_ERROR "Expected a successful Pascal frame, got ${actual}")
    endif()
endif()

if(LSC)
    run_checked("${LSC}" "${CMAKE_CURRENT_LIST_DIR}/../examples/gfx/demo.c" -o demo.mxvm)
    check_ir(demo)
    if(GFX_RUNTIME)
        run_checked("${MXVMC}" --path "${MODULE_DIR}" demo.mxvm -- smoke)
    endif()
    file(WRITE "${WORK_DIR}/alias.c" "using gfx; int main(void) { return gfx_running(); }")
    run_checked("${LSC}" alias.c -o -)
    if(NOT actual MATCHES "invoke gfx_running")
        message(FATAL_ERROR "Expected the gfx alias to import gfx_running")
    endif()
    file(WRITE "${WORK_DIR}/invalid.c" "using gfx; int main(void) { return gfx_line(2, 3); }")
    execute_process(COMMAND "${LSC}" invalid.c WORKING_DIRECTORY "${WORK_DIR}"
        RESULT_VARIABLE status ERROR_VARIABLE errors)
    if(status STREQUAL "0" OR NOT errors MATCHES "argument count")
        message(FATAL_ERROR "Expected invalid gfx_line arity, got ${status}: ${errors}")
    endif()
endif()

# An explicit override must never silently fall back to another installation.
set(ENV{MXVM_GFX_LIBRARY} "${WORK_DIR}/no-such-runtime")
execute_process(COMMAND "${MXVMC}" --path "${MODULE_DIR}" draw.mxvm
    WORKING_DIRECTORY "${WORK_DIR}" RESULT_VARIABLE status ERROR_VARIABLE errors)
if(NOT status STREQUAL "0" OR NOT errors MATCHES "cannot load .*no-such-runtime")
    message(FATAL_ERROR "Expected missing graphics runtime diagnostic, got ${status}: ${errors}")
endif()
