program LostCheck;
uses LostBoard;
var G: BoardState;
    I, J, Previous: integer;
begin
  srand(20);
  NewGame(G);
  Control(G, 13);
  if G.Cells[262] = 0 then halt(1);
  NewGame(G);
  for I := 1 to 50 do
  begin
    Previous := G.Effect;
    for J := 0 to 2 do G.Cells[255 + J] := 2;
    UpdateBoard(G, 25);
    if G.Clears <> I then halt(2);
    if (G.Effect <> Previous) <> (I mod 5 = 0) then halt(3);
    if (G.Effect < 0) or (G.Effect >= 25) then halt(4);
  end;
  NewGame(G);
  for J := 0 to 3 do G.Cells[269 - 16 * J] := 4;
  UpdateBoard(G, 25);
  if (G.Score <> 11) or (G.Clears <> 1) then halt(5);
  writeln('Drop, 50 clears, shader switches and diagonal bonus passed.');
end.
