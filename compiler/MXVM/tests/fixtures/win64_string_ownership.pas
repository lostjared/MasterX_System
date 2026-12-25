program Win64StringOwnership;

procedure Touch;
begin
end;

procedure Process(value: integer);
var
    fragment, characterText, command, argument, staticLabel: string;
    index: integer;
begin
    fragment := '';
    staticLabel := 'Console: ';
    if value >= 0 then
        fragment := 'shaders/' + inttostr(value);
    Touch;

    command := copy('command', 1, 7);
    argument := '';
    index := 1;
    while index <= 2 do
    begin
        characterText := copy(command, index, 1);
        index := index + 1;
    end;
    argument := copy(command, 2, 3);
    mxvk_console_print(staticLabel + command);
end;

procedure Recursive(value: integer);
var
    text: string;
begin
    text := inttostr(value);
    if value > 0 then
        Recursive(value - 1);
end;

begin
    Process(1);
    Recursive(1);
end.
