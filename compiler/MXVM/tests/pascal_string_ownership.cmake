file(MAKE_DIRECTORY "${WORK_DIR}")
file(WRITE "${WORK_DIR}/StringOwner.pas" [=[
program StringOwner;

procedure Check;
var ShaderPath: string;
    Value: integer;
begin
  ShaderPath := 'shaders/' + inttostr(42) + '.spv';
  Value := length(inttostr(1280));
  if Value <> 4 then halt(1);
  if length(ShaderPath) <> 14 then halt(2);
end;

begin
  Check;
  Check;
end.
]=])

function(run_check step)
    execute_process(COMMAND ${ARGN}
        WORKING_DIRECTORY "${WORK_DIR}" RESULT_VARIABLE result)
    if(NOT result STREQUAL "0")
        message(FATAL_ERROR "Pascal string ownership regression failed while ${step}: ${result}")
    endif()
endfunction()

run_check("compiling Pascal" "${MXX}" -c StringOwner.pas)
run_check("translating bytecode" "${MXVMC}" StringOwner.mxvm --action translate
    --target bytecode --path "${MODULE_DIR}" -o StringOwner.mx)
run_check("running bytecode" "${MXVMC}" --run StringOwner.mx --path "${MODULE_DIR}")
