program Win64StringOwnership;

procedure Process(value: integer);
var
    fragment, characterText, command, argument: string;
    index: integer;
begin
    fragment := '';
    if value >= 0 then
        fragment := 'shaders/' + inttostr(value);

    command := copy('command', 1, 7);
    argument := '';
    index := 1;
    while index <= 2 do
    begin
        characterText := copy(command, index, 1);
        index := index + 1;
    end;
    argument := copy(command, 2, 3);
    mxvk_console_print('Unknown command: ' + command);
end;

begin
    Process(1);
end.
