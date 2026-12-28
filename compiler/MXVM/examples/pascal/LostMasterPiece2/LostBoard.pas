unit LostBoard;

interface

const
  Columns = 15;
  Rows = 18;
  EffectCount = 25;

type
  BoardState = record
    Cells: array[0..269] of integer;
    Colors: array[0..2] of integer;
    X, Y, Direction, Score, Clears, Effect, FallTime, SpinTime: integer;
    Over: boolean;
  end;

procedure NewGame(var Game: BoardState);
procedure UpdateBoard(var Game: BoardState; Milliseconds: integer);
procedure Control(var Game: BoardState; Key: integer);
function PieceIndex(X, Y, Direction, Part: integer): integer;
function Level(Clears: integer): integer;

implementation

function PieceIndex(X, Y, Direction, Part: integer): integer;
begin
  case Direction of
    0: Y := Y + Part;
    1: X := X + Part;
    2: X := X - Part;
    3: Y := Y - Part;
  end;
  result := -1;
  if (X >= 0) and (Y >= 0) and (X < Columns) and (Y < Rows) then
    result := Y * Columns + X;
end;

function Fits(var Game: BoardState; X, Y, Direction: integer): boolean;
var I, Index: integer;
begin
  result := false;
  for I := 0 to 2 do
  begin
    Index := PieceIndex(X, Y, Direction, I);
    if Index < 0 then exit;
    if Game.Cells[Index] <> 0 then exit;
  end;
  result := true;
end;

procedure Spawn(var Game: BoardState);
var I: integer;
begin
  Game.X := Columns div 2;
  Game.Y := 0;
  Game.Direction := 0;
  Game.FallTime := 0;
  repeat
    for I := 0 to 2 do Game.Colors[I] := 1 + rand() mod 4;
  until (Game.Colors[0] <> Game.Colors[1]) or (Game.Colors[1] <> Game.Colors[2]);
  Game.Over := not Fits(Game, Game.X, 0, 0);
end;

procedure NewGame(var Game: BoardState);
var I: integer;
begin
  for I := 0 to 269 do Game.Cells[I] := 0;
  Game.Score := 0;
  Game.Clears := 0;
  Game.Effect := rand() mod EffectCount;
  Game.SpinTime := 0;
  Spawn(Game);
end;

function Level(Clears: integer): integer;
begin
  result := Clears div 16;
  if result > 10 then result := 10;
end;

{ Resolve one group at a time, including the optional fourth block. }
function Match(var Game: BoardState; Start, Stride, Available: integer): boolean;
var Color, I, Offset: integer;
begin
  result := false;
  if Available < 3 then exit;
  Color := Game.Cells[Start];
  if Game.Cells[Start + Stride] <> Color then exit;
  if Game.Cells[Start + 2 * Stride] <> Color then exit;
  if Available >= 4 then
    if Game.Cells[Start + 3 * Stride] = Color then
    begin
      Game.Cells[Start + 3 * Stride] := -1;
      Game.Score := Game.Score + 10;
    end;
  for I := 0 to 2 do Game.Cells[Start + I * Stride] := -1;
  Game.Score := Game.Score + 1;
  Game.Clears := Game.Clears + 1;
  if Game.Clears mod 5 = 0 then
  begin
    { A nonzero cyclic offset excludes the currently displayed shader. }
    Offset := 1 + rand() mod (EffectCount - 1);
    Game.Effect := (Game.Effect + Offset) mod EffectCount;
  end;
  result := true;
end;

procedure Resolve(var Game: BoardState);
var X, Y, I, Remaining: integer;
begin
  for X := 0 to Columns - 1 do
    for Y := 0 to Rows - 1 do
    begin
      I := Y * Columns + X;
      if Game.Cells[I] > 0 then
      begin
        Remaining := Rows - Y;
        if Match(Game, I, Columns, Remaining) then exit;
        if Match(Game, I, 1, Columns - X) then exit;
        if Columns - X < Remaining then Remaining := Columns - X;
        if Match(Game, I, Columns + 1, Remaining) then exit;
        Remaining := Rows - Y;
        if X + 1 < Remaining then Remaining := X + 1;
        if Match(Game, I, Columns - 1, Remaining) then exit;
      end;
    end;
  for I := 254 downto 0 do
    if (Game.Cells[I] > 0) and (Game.Cells[I + Columns] = 0) then
    begin
      Game.Cells[I + Columns] := Game.Cells[I];
      Game.Cells[I] := 0;
    end;
end;

procedure Descend(var Game: BoardState);
var I, Index: integer;
begin
  if Fits(Game, Game.X, Game.Y + 1, Game.Direction) then
    Game.Y := Game.Y + 1
  else
  begin
    for I := 0 to 2 do
    begin
      Index := PieceIndex(Game.X, Game.Y, Game.Direction, I);
      Game.Cells[Index] := Game.Colors[I];
    end;
    Resolve(Game);
    Spawn(Game);
  end;
end;

procedure Control(var Game: BoardState; Key: integer);
var Next, Temp: integer;
begin
  if Game.Over then exit;
  case Key of
    1073741904: if Fits(Game, Game.X - 1, Game.Y, Game.Direction) then Game.X := Game.X - 1;
    1073741903: if Fits(Game, Game.X + 1, Game.Y, Game.Direction) then Game.X := Game.X + 1;
    1073741905: Descend(Game);
    1073741906:
      begin
        Temp := Game.Colors[2];
        Game.Colors[2] := Game.Colors[1];
        Game.Colors[1] := Game.Colors[0];
        Game.Colors[0] := Temp;
      end;
    32:
      begin
        Next := (Game.Direction + 1) mod 4;
        if Fits(Game, Game.X, Game.Y, Next) then Game.Direction := Next;
      end;
    13:
      begin
        while Fits(Game, Game.X, Game.Y + 1, Game.Direction) do Game.Y := Game.Y + 1;
        Descend(Game);
      end;
  end;
end;

procedure UpdateBoard(var Game: BoardState; Milliseconds: integer);
var Delay, I: integer;
begin
  if Game.Over then exit;
  Game.SpinTime := Game.SpinTime + Milliseconds;
  while Game.SpinTime >= 25 do
  begin
    Game.SpinTime := Game.SpinTime - 25;
    for I := 0 to 269 do
      if Game.Cells[I] < 0 then
      begin
        Game.Cells[I] := Game.Cells[I] - 1;
        if Game.Cells[I] < -18 then Game.Cells[I] := 0;
      end;
    Resolve(Game);
  end;
  Game.FallTime := Game.FallTime + Milliseconds;
  Delay := 1200 - (Game.Clears div 4) * 25;
  if Delay < 100 then Delay := 100;
  if Game.FallTime >= Delay then
  begin
    Game.FallTime := Game.FallTime - Delay;
    Descend(Game);
  end;
end;

end.
