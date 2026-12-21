program NotTest;
var
    x, y: boolean;
    frames: integer;
begin
    x := true;
    y := false;
    
    if not x then
        writeln('x is false')
    else
        writeln('x is true');

    if x = false then halt(1);
        
    if not (x and y) then
        writeln('not (x and y) is true');
        
    if (not x) or y then
        halt(2);

    if (not 0) <> 1 then halt(3);
    if (not 1) <> 0 then halt(4);

    frames := 0;
    while frames < 3 do
    begin
        if not x then break;
        frames := frames + 1;
    end;
    if frames <> 3 then halt(5);
end.
