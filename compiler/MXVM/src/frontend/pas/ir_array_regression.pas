program ArrayIR;
var
  data: array[3..5] of integer;
  i, x, y: integer;
begin
  data[3] := 7;
  data[2 + 2] := 11;
  data[5] := 19;
  for i := 3 to 5 do
    writeln(data[i]);
  x := data[3];
  y := data[5];
  x := y - x;
  writeln(x);
  { Expected output on separate lines: 7, 11, 19, 12. }
end.
