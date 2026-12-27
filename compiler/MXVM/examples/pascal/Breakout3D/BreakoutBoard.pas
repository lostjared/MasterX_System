unit BreakoutBoard;

interface

const
  BoardLeft = -5.0;
  BoardRight = 5.0;
  BrickRows = 5;
  BrickColumns = 11;
  BrickCount = 55;
  PaddleY = -3.5;
  IntroScreen = 0;
  PlayScreen = 1;
  EndScreen = 2;
  PaddleHit = 1;
  BrickHit = 2;
  BallLost = 3;

type
  BoardState = record
    Screen, Score, Misses: integer;
    PaddleX, PaddleAngle, BallX, BallY, BallAngle: real;
    BallHeld: boolean;
  end;
  BrickState = record
    X, Y, Angle: real;
    Visible, Spinning: boolean;
  end;

procedure ResetBoard;
procedure ShowIntro;
procedure LaunchBall;
procedure MovePaddle(Amount: real);
procedure PositionPaddle(Value: real);
procedure StepBoard(Delta: real);
procedure ReadBoard(var State: BoardState);
procedure ReadBrick(Index: integer; var State: BrickState);
function BoardEvent: integer;
function Clamp(Value, Low, High: real): real;

implementation

const
  BoardFloor = -3.75;
  BoardCeiling = 3.75;
  BallRadius = 0.25;
  PaddleHalfWidth = 1.0;
  PaddleHalfHeight = 0.25;
  BallSpeed = 4.0;
  BallDegrees = 229.1831180523;
  MaxMisses = 3;

var
  Board: BoardState;
  Bricks: array[0..BrickCount - 1] of BrickState;
  BallVX, BallVY: real;
  PaddleSpinning: boolean;
  LastEvent: integer;

function Clamp(Value, Low, High: real): real;
begin
  if Value < Low then result := Low
  else if Value > High then result := High
  else result := Value;
end;

procedure ResetBall;
begin
  Board.BallHeld := true;
  Board.BallX := Board.PaddleX;
  Board.BallY := PaddleY + 0.5;
  Board.BallAngle := 0.0;
  BallVX := 2.5;
  BallVY := 2.5;
end;

procedure ResetBoard;
var I: integer;
begin
  Board.Screen := PlayScreen;
  Board.Score := 0;
  Board.Misses := 0;
  Board.PaddleX := 0.0;
  Board.PaddleAngle := 0.0;
  PaddleSpinning := false;
  LastEvent := 0;
  ResetBall;
  for I := 0 to BrickCount - 1 do
  begin
    Bricks[I].X := BoardLeft + I mod BrickColumns;
    Bricks[I].Y := 3.0 - (I div BrickColumns) * 0.6;
    Bricks[I].Angle := 0.0;
    Bricks[I].Spinning := false;
    Bricks[I].Visible := true;
  end;
end;

procedure ShowIntro;
begin
  Board.Screen := IntroScreen;
end;

procedure LaunchBall;
begin
  if Board.Screen = PlayScreen then Board.BallHeld := false;
end;

procedure PositionPaddle(Value: real);
begin
  Board.PaddleX := Clamp(Value, BoardLeft, BoardRight);
end;

procedure MovePaddle(Amount: real);
begin
  PositionPaddle(Board.PaddleX + Amount);
end;

function Overlaps(X, Y, HalfWidth, HalfHeight: real): boolean;
var DX, DY: real;
begin
  DX := Board.BallX - X;
  DY := Board.BallY - Y;
  DX := DX - Clamp(DX, -HalfWidth, HalfWidth);
  DY := DY - Clamp(DY, -HalfHeight, HalfHeight);
  result := DX * DX + DY * DY < BallRadius * BallRadius;
end;

procedure AdvanceBall(Delta: real);
var I: integer;
    Speed: real;
begin
  Board.BallX := Board.BallX + BallVX * Delta;
  Board.BallY := Board.BallY + BallVY * Delta;
  Board.BallAngle := Board.BallAngle + BallVY * Delta * BallDegrees;
  if Board.BallAngle < 0.0 then Board.BallAngle := Board.BallAngle + 360.0;
  if Board.BallAngle >= 360.0 then Board.BallAngle := Board.BallAngle - 360.0;

  if Board.BallX <= BoardLeft + BallRadius then
  begin
    Board.BallX := BoardLeft + BallRadius;
    if BallVX < 0.0 then BallVX := -BallVX;
  end;
  if Board.BallX >= BoardRight - BallRadius then
  begin
    Board.BallX := BoardRight - BallRadius;
    if BallVX > 0.0 then BallVX := -BallVX;
  end;
  if Board.BallY >= BoardCeiling - BallRadius then
  begin
    Board.BallY := BoardCeiling - BallRadius;
    if BallVY > 0.0 then BallVY := -BallVY;
  end;

  if (BallVY < 0.0) and Overlaps(Board.PaddleX, PaddleY, PaddleHalfWidth, PaddleHalfHeight) then
  begin
    BallVX := Clamp((Board.BallX - Board.PaddleX) / PaddleHalfWidth, -1.0, 1.0) * BallSpeed;
    BallVY := -BallVY;
    Board.BallY := PaddleY + PaddleHalfHeight + BallRadius;
    Speed := sqrt(BallVX * BallVX + BallVY * BallVY);
    if Speed > 0.001 then
    begin
      BallVX := BallVX * BallSpeed / Speed;
      BallVY := BallVY * BallSpeed / Speed;
    end;
    if not PaddleSpinning then
    begin
      Board.PaddleAngle := 0.0;
      PaddleSpinning := true;
    end;
    LastEvent := PaddleHit;
  end;

  for I := 0 to BrickCount - 1 do
    if Bricks[I].Visible and not Bricks[I].Spinning and Overlaps(Bricks[I].X, Bricks[I].Y, 0.5, 0.25) then
    begin
      Bricks[I].Spinning := true;
      Bricks[I].Angle := 0.0;
      Board.Score := Board.Score + 10;
      BallVY := -BallVY;
      if Board.BallY > Bricks[I].Y then Board.BallY := Board.BallY + BallRadius
      else Board.BallY := Board.BallY - BallRadius;
      LastEvent := BrickHit;
      break;
    end;

  if Board.BallY <= BoardFloor then
  begin
    Board.Misses := Board.Misses + 1;
    LastEvent := BallLost;
    if Board.Misses >= MaxMisses then
    begin
      Board.BallHeld := true;
      Board.Screen := EndScreen;
    end
    else ResetBall;
  end;
end;

procedure StepBoard(Delta: real);
var I: integer;
    AllCleared: boolean;
begin
  LastEvent := 0;
  if Board.Screen <> PlayScreen then exit;
  if PaddleSpinning then
  begin
    Board.PaddleAngle := Board.PaddleAngle + 360.0 * Delta;
    if Board.PaddleAngle >= 360.0 then
    begin
      Board.PaddleAngle := 0.0;
      PaddleSpinning := false;
    end;
  end;
  if Board.BallHeld then
  begin
    Board.BallX := Board.PaddleX;
    Board.BallY := PaddleY + 0.5;
  end
  else AdvanceBall(Delta);

  AllCleared := true;
  for I := 0 to BrickCount - 1 do
  begin
    if Bricks[I].Spinning then
    begin
      Bricks[I].Angle := Bricks[I].Angle + 360.0 * Delta;
      if Bricks[I].Angle >= 360.0 then
      begin
        Bricks[I].Spinning := false;
        Bricks[I].Visible := false;
      end;
    end;
    if Bricks[I].Visible then AllCleared := false;
  end;
  if AllCleared and (Board.Screen = PlayScreen) then ShowIntro;
end;

procedure ReadBoard(var State: BoardState);
begin
  State.Screen := Board.Screen;
  State.Score := Board.Score;
  State.Misses := Board.Misses;
  State.PaddleX := Board.PaddleX;
  State.PaddleAngle := Board.PaddleAngle;
  State.BallX := Board.BallX;
  State.BallY := Board.BallY;
  State.BallAngle := Board.BallAngle;
  State.BallHeld := Board.BallHeld;
end;

procedure ReadBrick(Index: integer; var State: BrickState);
begin
  State.X := Bricks[Index].X;
  State.Y := Bricks[Index].Y;
  State.Angle := Bricks[Index].Angle;
  State.Visible := Bricks[Index].Visible;
  State.Spinning := Bricks[Index].Spinning;
end;

function BoardEvent: integer;
begin
  result := LastEvent;
end;

end.
