unit TetrisBoard;

interface

const
  Columns = 10;
  Rows = 20;

type
  BlockPosition = record
    X, Y: integer;
  end;
  Piece = record
    X, Y, Kind, Rotation: integer;
  end;

procedure ResetBoard;
procedure MovePiece(Direction: integer);
procedure RotatePiece;
procedure DropPiece(Hard: boolean);
procedure StepBoard(Milliseconds: integer);
function CellColor(X, Y: integer): integer;
procedure CurrentPiece(var Value: Piece);
procedure NextPiece(var Value: Piece);
procedure BlockAt(Value: Piece; Index: integer; var Position: BlockPosition);
function BoardScore: integer;
function LinesCleared: integer;
function BoardLevel: integer;
function BoardOver: boolean;

implementation

var
  Grid: array[0..199] of integer;
  FullRows: array[0..19] of boolean;
  Active: Piece;
  Upcoming, Score, Lines, FallClock, ClearClock: integer;
  Over: boolean;

procedure BlockAt(Value: Piece; Index: integer; var Position: BlockPosition);
var U, V, I, Swap: integer;
begin
  U := Index - 1;
  V := 0;
  case Value.Kind of
    1: if Index = 3 then begin U := -1; V := 1; end;
    2: if Index = 3 then begin U := 1; V := 1; end;
    3: begin U := Index mod 2; V := Index div 2; end;
    4: begin U := Index mod 2 + Index div 2 - 1; V := Index div 2; end;
    5: if Index = 3 then begin U := 0; V := 1; end;
    6: begin U := Index - 1; if Index >= 2 then U := U - 1; if Index < 2 then V := 1; end;
  end;
  if Value.Kind <> 3 then
    for I := 1 to Value.Rotation do
    begin
      Swap := U;
      U := V;
      V := -Swap;
    end;
  Position.X := Value.X + U;
  Position.Y := Value.Y + V;
end;

function Collision(Test: Piece): boolean;
var I, X, Y: integer;
    Pos: BlockPosition;
begin
  result := true;
  for I := 0 to 3 do
  begin
    BlockAt(Test, I, Pos);
    X := Pos.X;
    Y := Pos.Y;
    if (X < 0) or (X >= Columns) or (Y < 0) then exit;
    if Y < Rows then
      if Grid[Y * Columns + X] >= 0 then exit;
  end;
  result := false;
end;

procedure Spawn;
begin
  Active.X := Columns div 2;
  Active.Y := Rows - 2;
  Active.Kind := Upcoming;
  Active.Rotation := 0;
  Upcoming := rand() mod 7;
  Over := Collision(Active);
  FallClock := 0;
end;

procedure ResetBoard;
var I: integer;
begin
  for I := 0 to Columns * Rows - 1 do Grid[I] := -1;
  for I := 0 to Rows - 1 do FullRows[I] := false;
  Score := 0;
  Lines := 0;
  ClearClock := 0;
  Upcoming := rand() mod 7;
  Spawn;
end;

procedure MovePiece(Direction: integer);
var Test: Piece;
begin
  if Over or (ClearClock > 0) then exit;
  CurrentPiece(Test);
  Test.X := Test.X + Direction;
  if not Collision(Test) then Active.X := Test.X;
end;

procedure RotatePiece;
var Test: Piece;
    Kick: integer;
begin
  if Over or (ClearClock > 0) then exit;
  CurrentPiece(Test);
  Test.Rotation := (Test.Rotation + 1) mod 4;
  for Kick := 0 to 2 do
  begin
    Test.X := Active.X;
    if Kick = 1 then Test.X := Test.X - 1;
    if Kick = 2 then Test.X := Test.X + 1;
    if not Collision(Test) then
    begin
      Active.X := Test.X;
      Active.Rotation := Test.Rotation;
      exit;
    end;
  end;
end;

procedure LockPiece;
var I, X, Y: integer;
    Pos: BlockPosition;
    Clearing: boolean;
begin
  for I := 0 to 3 do
  begin
    BlockAt(Active, I, Pos);
    X := Pos.X;
    Y := Pos.Y;
    if Y >= Rows then
    begin
      Over := true;
      exit;
    end;
    Grid[Y * Columns + X] := Active.Kind;
  end;
  Clearing := false;
  for Y := 0 to Rows - 1 do
  begin
    FullRows[Y] := true;
    for X := 0 to Columns - 1 do
      if Grid[Y * Columns + X] < 0 then FullRows[Y] := false;
    if FullRows[Y] then Clearing := true;
  end;
  if Clearing then ClearClock := 1000 else Spawn;
end;

procedure DropPiece(Hard: boolean);
var Test: Piece;
begin
  if Over or (ClearClock > 0) then exit;
  CurrentPiece(Test);
  Test.Y := Test.Y - 1;
  while not Collision(Test) do
  begin
    Active.Y := Test.Y;
    FallClock := 0;
    if not Hard then exit;
    Test.Y := Test.Y - 1;
  end;
  LockPiece;
end;

procedure ClearLines;
var ReadY, WriteY, X, Count: integer;
begin
  WriteY := 0;
  for ReadY := 0 to Rows - 1 do
    if not FullRows[ReadY] then
    begin
      for X := 0 to Columns - 1 do
        Grid[WriteY * Columns + X] := Grid[ReadY * Columns + X];
      WriteY := WriteY + 1;
    end;
  Count := Rows - WriteY;
  for X := WriteY * Columns to Columns * Rows - 1 do Grid[X] := -1;
  Lines := Lines + Count;
  Score := Score + Count * 10;
  if Count > 1 then Score := Score + 5;
  ClearClock := 0;
  Spawn;
end;

procedure StepBoard(Milliseconds: integer);
var Interval: integer;
begin
  if Over then exit;
  if ClearClock > 0 then
  begin
    ClearClock := ClearClock - Milliseconds;
    if ClearClock <= 0 then ClearLines;
    exit;
  end;
  case Lines div 8 of
     0: Interval := 720;
     1: Interval := 660;
     2: Interval := 600;
     3: Interval := 540;
     4: Interval := 480;
     5: Interval := 430;
     6: Interval := 380;
     7: Interval := 340;
     8: Interval := 300;
     9: Interval := 260;
    10: Interval := 230;
    11: Interval := 200;
    12: Interval := 180;
    13: Interval := 160;
    14: Interval := 140;
    else Interval := 120;
  end;
  FallClock := FallClock + Milliseconds;
  if FallClock >= Interval then DropPiece(false);
end;

function CellColor(X, Y: integer): integer;
begin
  result := Grid[Y * Columns + X];
  if ClearClock > 0 then
    if FullRows[Y] and (ClearClock div 125 mod 2 = 0) then result := -1;
end;

procedure CurrentPiece(var Value: Piece);
begin
  Value.X := Active.X;
  Value.Y := Active.Y;
  Value.Kind := Active.Kind;
  Value.Rotation := Active.Rotation;
  if ClearClock > 0 then Value.Kind := -1;
end;

procedure NextPiece(var Value: Piece);
begin
  Value.X := 0;
  Value.Y := 0;
  Value.Rotation := 0;
  Value.Kind := Upcoming;
end;

function BoardScore: integer;
begin result := Score; end;
function LinesCleared: integer;
begin result := Lines; end;
function BoardLevel: integer;
begin result := Lines div 8 + 1; end;
function BoardOver: boolean;
begin result := Over; end;

end.
