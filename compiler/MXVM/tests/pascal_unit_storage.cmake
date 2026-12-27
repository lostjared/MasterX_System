file(MAKE_DIRECTORY "${WORK_DIR}")
file(WRITE "${WORK_DIR}/PrivateStorage.pas" [=[
unit PrivateStorage;
interface
function SaveAndRead: integer;
implementation
type
  Item = record
    Count: integer;
  end;
var
  Counter: Item;
  Values: array[0..1] of integer;
function SaveAndRead: integer;
begin
  Counter.Count := Counter.Count + 1;
  Values[1] := Values[1] + Counter.Count;
  result := Values[1];
end;
end.
]=])
file(WRITE "${WORK_DIR}/StorageTest.pas" [=[
program StorageTest;
uses PrivateStorage;
begin
  if SaveAndRead() <> 1 then halt(1);
  if SaveAndRead() <> 3 then halt(2);
end.
]=])

execute_process(COMMAND "${MXX}" -c PrivateStorage.pas StorageTest.pas
    WORKING_DIRECTORY "${WORK_DIR}" RESULT_VARIABLE compile_result)
if(NOT compile_result EQUAL 0)
    message(FATAL_ERROR "Compiling the Pascal unit storage regression failed: ${compile_result}")
endif()

execute_process(COMMAND "${MXVMC}" StorageTest.mxvm --object-path "${WORK_DIR}" --path "${MODULE_DIR}"
    WORKING_DIRECTORY "${WORK_DIR}" RESULT_VARIABLE run_result)
if(NOT run_result EQUAL 0)
    message(FATAL_ERROR "The Pascal unit storage regression failed: ${run_result}")
endif()
