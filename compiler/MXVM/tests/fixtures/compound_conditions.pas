program CompoundConditions;

var A, B, C, Attempts: integer;

function Missing: boolean;
begin
  result := false;
  if (A = 0) or (B = 0) or (C = 0) then result := true;
end;

begin
  for A := 0 to 1 do
    for B := 0 to 1 do
      for C := 0 to 1 do
        if Missing() then
        begin
          if A * B * C <> 0 then halt(1);
        end
        else if A * B * C = 0 then halt(2);
  A := 1;
  B := 1;
  C := 1;
  Attempts := 0;
  repeat
    Attempts := Attempts + 1;
    if Attempts = 2 then A := 2;
    if Attempts > 2 then halt(3);
  until (A <> B) or (B <> C);
  if Attempts <> 2 then halt(4);
end.
