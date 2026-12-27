unit AsteroidsFlight;

interface

const
  Tau = 6.28318530718;
  Tick = 0.01666666667;

type
  Vector3 = record
    X, Y, Z: real;
  end;

  Camera = record
    Eye, Target, Forward, Right, Up: Vector3;
    Cockpit, Transition: boolean;
    Bank: real;
  end;

  Asteroid = record
    Position, Velocity, Rotation, Spin: Vector3;
    Radius: real;
    Kind, Generation: integer;
    Active: boolean;
  end;
  Projectile = record
    Position, Velocity: Vector3;
    Life: integer;
  end;
  Explosion = record
    Position: Vector3;
    Ticks, Seed: integer;
  end;
  Pilot = record
    Position, Forward: Vector3;
    Yaw, Pitch, Roll, Speed: real;
    Lives, Score, Heat, Explosion: integer;
    Overheated, Returning: boolean;
  end;

procedure SetVector(var V: Vector3; X, Y, Z: real);
procedure AddScaled(var V, Direction: Vector3; Scale: real);
procedure AimVector(var Forward: Vector3; Yaw, Pitch: real);
function Clamp(Value, Low, High: real): real;
function RandomRange(Low, High: real): real;
function AngleOf(Y, X: real): real;
function DistanceSquared(var A, B: Vector3): real;
function SegmentDistanceSquared(var A, B, Point: Vector3): real;

implementation

procedure SetVector(var V: Vector3; X, Y, Z: real);
begin
  V.X := X;
  V.Y := Y;
  V.Z := Z;
end;

procedure AddScaled(var V, Direction: Vector3; Scale: real);
begin
  V.X := V.X + Direction.X * Scale;
  V.Y := V.Y + Direction.Y * Scale;
  V.Z := V.Z + Direction.Z * Scale;
end;

procedure AimVector(var Forward: Vector3; Yaw, Pitch: real);
var Horizontal: real;
begin
  Horizontal := cos(Pitch);
  Forward.X := -sin(Yaw) * Horizontal;
  Forward.Y := sin(Pitch);
  Forward.Z := -cos(Yaw) * Horizontal;
end;

function Clamp(Value, Low, High: real): real;
begin
  result := Value;
  if Value < Low then result := Low;
  if Value > High then result := High;
end;

function RandomRange(Low, High: real): real;
begin
  result := Low + (High - Low) * (rand() mod 10000) / 10000.0;
end;

function AngleOf(Y, X: real): real;
begin
  result := 0.0;
  if fabs(X) >= fabs(Y) then
  begin
    if X <> 0.0 then result := atan(Y / X);
    if X < 0.0 then
    begin
      if Y < 0.0 then result := result - Tau * 0.5
      else result := result + Tau * 0.5;
    end;
  end
  else if Y > 0.0 then result := Tau * 0.25 - atan(X / Y)
  else result := -Tau * 0.25 - atan(X / Y);
end;

function DistanceSquared(var A, B: Vector3): real;
var X, Y, Z: real;
begin
  X := A.X - B.X;
  Y := A.Y - B.Y;
  Z := A.Z - B.Z;
  result := X * X + Y * Y + Z * Z;
end;

function SegmentDistanceSquared(var A, B, Point: Vector3): real;
var DX, DY, DZ, PX, PY, PZ, Span, T: real;
begin
  DX := B.X - A.X;
  DY := B.Y - A.Y;
  DZ := B.Z - A.Z;
  PX := Point.X - A.X;
  PY := Point.Y - A.Y;
  PZ := Point.Z - A.Z;
  Span := DX * DX + DY * DY + DZ * DZ;
  T := 0.0;
  if Span > 0.000001 then T := Clamp((PX * DX + PY * DY + PZ * DZ) / Span, 0.0, 1.0);
  PX := PX - DX * T;
  PY := PY - DY * T;
  PZ := PZ - DZ * T;
  result := PX * PX + PY * PY + PZ * PZ;
end;

end.
