unit PongBoard;

interface

const
  BallRadius = 0.05;
  PaddleCenter = 1.5;
  PaddleHalfWidth = 0.05;
  PaddleHalfHeight = 0.2;
  Radians = 0.0174532925199433;

type
  MatchState = record
    BallX, BallY, VelocityX, VelocityY, RollX, RollY, RollZ, RollW: real;
    LeftX, LeftY, RightX, RightY, LeftSpin, RightSpin: real;
    LeftScore, RightScore, HitSide: integer;
    ImpactY: real;
  end;

function Limit(Value, Low, High: real): real;
procedure ResetMatch;
procedure MovePlayer(Distance: real);
procedure PositionPlayer(Position: real);
procedure StepMatch(Delta: real);
procedure ReadMatch(var State: MatchState);

implementation

var
  Court: MatchState;

function Limit(Value, Low, High: real): real;
begin
  result := Value;
  if Value < Low then result := Low;
  if Value > High then result := High;
end;

procedure Serve;
var Angle: real; Degrees: integer;
begin
  Court.BallX := 0.0;
  Court.BallY := 0.0;
  Court.RollX := 0.0;
  Court.RollY := 0.0;
  Court.RollZ := 0.0;
  Court.RollW := 1.0;
  Degrees := rand() mod 120 - 60;
  Angle := Degrees * Radians;
  Court.VelocityX := cos(Angle);
  Court.VelocityY := sin(Angle);
  if rand() mod 2 = 0 then Court.VelocityX := -Court.VelocityX;
end;

procedure ResetMatch;
begin
  Court.LeftX := 0.0 - PaddleCenter;
  Court.RightX := -Court.LeftX;
  Court.LeftY := 0.0;
  Court.RightY := 0.0;
  Court.LeftSpin := 0.0;
  Court.RightSpin := 0.0;
  Court.LeftScore := 0;
  Court.RightScore := 0;
  Court.ImpactY := 0.0;
  Court.HitSide := 0;
  Serve;
end;

procedure PositionPlayer(Position: real);
begin
  Court.LeftY := Limit(Position, -1.0 + PaddleHalfHeight, 1.0 - PaddleHalfHeight);
end;

procedure MovePlayer(Distance: real);
begin
  PositionPlayer(Court.LeftY + Distance);
end;

procedure BouncePaddle(X, Y, Facing: real; Side: integer);
var
  ClosestX, ClosestY, NormalX, NormalY, Distance, AlongNormal, Speed: real;
begin
  if Court.VelocityX * Facing >= 0.0 then exit;
  ClosestX := Limit(Court.BallX, X - PaddleHalfWidth, X + PaddleHalfWidth);
  ClosestY := Limit(Court.BallY, Y - PaddleHalfHeight, Y + PaddleHalfHeight);
  NormalX := Court.BallX - ClosestX;
  NormalY := Court.BallY - ClosestY;
  Distance := sqrt(NormalX * NormalX + NormalY * NormalY);
  if Distance >= BallRadius then exit;
  if Distance > 0.0001 then
  begin
    NormalX := NormalX / Distance;
    NormalY := NormalY / Distance;
  end
  else
  begin
    NormalX := Facing;
    NormalY := 0.0;
  end;

  AlongNormal := Court.VelocityX * NormalX + Court.VelocityY * NormalY;
  if AlongNormal >= 0.0 then exit;
  Court.BallX := Court.BallX + NormalX * (BallRadius - Distance);
  Court.BallY := Court.BallY + NormalY * (BallRadius - Distance);
  Court.VelocityX := Court.VelocityX - 2.0 * AlongNormal * NormalX;
  Court.VelocityY := Limit(Court.VelocityY - 2.0 * AlongNormal * NormalY +
                           (Court.BallY - Y) * 5.0, -0.75, 0.75);
  Speed := sqrt(Court.VelocityX * Court.VelocityX + Court.VelocityY * Court.VelocityY);
  if Speed > 0.0001 then
  begin
    Court.VelocityX := Court.VelocityX / Speed;
    Court.VelocityY := Court.VelocityY / Speed;
  end
  else Court.VelocityX := Facing;

  Court.ImpactY := Court.BallY;
  Court.HitSide := Side;
  if (Side = 1) and (Court.LeftSpin = 0.0) then Court.LeftSpin := 360.0;
  if (Side = 2) and (Court.RightSpin = 0.0) then Court.RightSpin := 360.0;
end;

procedure RollBall(Delta: real);
var
  HalfAngle, S, C, AxisX, AxisY, X, Y, Z, W, Magnitude: real;
begin
  { Compose each roll about velocity cross the court normal. Speed is one. }
  HalfAngle := Delta / (2.0 * BallRadius);
  S := sin(HalfAngle);
  C := cos(HalfAngle);
  AxisX := Court.VelocityY * S;
  AxisY := -Court.VelocityX * S;
  X := C * Court.RollX + AxisX * Court.RollW + AxisY * Court.RollZ;
  Y := C * Court.RollY + AxisY * Court.RollW - AxisX * Court.RollZ;
  Z := C * Court.RollZ + AxisX * Court.RollY - AxisY * Court.RollX;
  W := C * Court.RollW - AxisX * Court.RollX - AxisY * Court.RollY;
  Magnitude := sqrt(X * X + Y * Y + Z * Z + W * W);
  Court.RollX := X / Magnitude;
  Court.RollY := Y / Magnitude;
  Court.RollZ := Z / Magnitude;
  Court.RollW := W / Magnitude;
end;

procedure AdvanceBall(Delta: real);
begin
  RollBall(Delta);
  Court.BallX := Court.BallX + Court.VelocityX * Delta;
  Court.BallY := Court.BallY + Court.VelocityY * Delta;
  if Court.BallY > 1.0 - BallRadius then
  begin
    Court.BallY := 1.0 - BallRadius;
    Court.VelocityY := -Court.VelocityY;
  end;
  if Court.BallY < -1.0 + BallRadius then
  begin
    Court.BallY := -1.0 + BallRadius;
    Court.VelocityY := -Court.VelocityY;
  end;

  BouncePaddle(Court.LeftX, Court.LeftY, 1.0, 1);
  BouncePaddle(Court.RightX, Court.RightY, -1.0, 2);
  if Court.BallX - BallRadius < -1.8 then
  begin
    Court.RightScore := Court.RightScore + 1;
    Serve;
  end;
  if Court.BallX + BallRadius > 1.8 then
  begin
    Court.LeftScore := Court.LeftScore + 1;
    Serve;
  end;
end;

procedure StepMatch(Delta: real);
begin
  Court.HitSide := 0;
  if Court.BallY > Court.RightY + 0.1 then Court.RightY := Court.RightY + Delta * 0.9;
  if Court.BallY < Court.RightY - 0.1 then Court.RightY := Court.RightY - Delta * 0.9;
  Court.RightY := Limit(Court.RightY, -0.8, 0.8);
  Court.LeftSpin := Limit(Court.LeftSpin - Delta * 360.0, 0.0, 360.0);
  Court.RightSpin := Limit(Court.RightSpin - Delta * 360.0, 0.0, 360.0);
  { Small steps keep the ball from crossing a paddle between collision checks. }
  while Delta > 0.01 do
  begin
    AdvanceBall(0.01);
    Delta := Delta - 0.01;
  end;
  if Delta > 0.0 then AdvanceBall(Delta);
end;

procedure ReadMatch(var State: MatchState);
begin
  State.BallX := Court.BallX;
  State.BallY := Court.BallY;
  State.VelocityX := Court.VelocityX;
  State.VelocityY := Court.VelocityY;
  State.RollX := Court.RollX;
  State.RollY := Court.RollY;
  State.RollZ := Court.RollZ;
  State.RollW := Court.RollW;
  State.LeftX := Court.LeftX;
  State.RightX := Court.RightX;
  State.LeftY := Court.LeftY;
  State.RightY := Court.RightY;
  State.LeftSpin := Court.LeftSpin;
  State.RightSpin := Court.RightSpin;
  State.LeftScore := Court.LeftScore;
  State.RightScore := Court.RightScore;
  State.HitSide := Court.HitSide;
  State.ImpactY := Court.ImpactY;
end;

end.
