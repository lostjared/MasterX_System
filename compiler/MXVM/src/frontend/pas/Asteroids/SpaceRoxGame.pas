unit SpaceRoxGame;

interface

const
  GameWidth = 640;
  GameHeight = 360;
  RockCount = 30;
  ShotCount = 50;
  ParticleCount = 40;
  RockCorners = 8;
  Countdown = 0;
  Launch = 1;
  Playing = 2;
  GameOver = 3;

type
  ShipState = record
    X, Y, VX, VY, Angle: real;
    Lives, Score, Cooldown, Burst, Heat, Recovery, Explosion: integer;
    Overheated: boolean;
  end;
  MovingPoint = record
    X, Y, VX, VY: real;
    Life: integer;
  end;
  Rock = record
    X, Y, VX, VY, Radius, Angle, Spin: real;
  end;

var
  Ship: ShipState;
  Rocks: array[0..RockCount - 1] of Rock;
  RockShape: array[0..RockCount * RockCorners - 1] of real;
  Shots: array[0..ShotCount - 1] of MovingPoint;
  Particles: array[0..ParticleCount - 1] of MovingPoint;

function GamePhase: integer;
function GamePhaseTime: integer;
procedure ResetGame;
procedure StepGame(TurnLeft, TurnRight, Thrust, Fire: boolean);

function GetShipX: real;
function GetShipY: real;
function GetShipAngle: real;
function GetShipHeat: integer;
function GetShipExplosion: integer;
function GetShipLives: integer;
function GetShipScore: integer;
function GetShipOverheated: boolean;
function GetRockX(Index: integer): real;
function GetRockY(Index: integer): real;
function GetRockAngle(Index: integer): real;
function GetRockRadius(Index: integer): real;
function GetShotX(Index: integer): real;
function GetShotY(Index: integer): real;
function GetShotVX(Index: integer): real;
function GetShotVY(Index: integer): real;
function GetShotLife(Index: integer): integer;
function GetParticleX(Index: integer): real;
function GetParticleY(Index: integer): real;
function GetParticleLife(Index: integer): integer;
function CornerRadius(Index, Corner: integer): real;

implementation

const
  OverheatTicks = 180;
  RecoveryTicks = 180;

var
  Phase, PhaseTime: integer;

function GamePhase: integer;
begin
  result := Phase;
end;

function GamePhaseTime: integer;
begin
  result := PhaseTime;
end;

function GetShipX: real;
begin
  result := Ship.X;
end;

function GetShipY: real;
begin
  result := Ship.Y;
end;

function GetShipAngle: real;
begin
  result := Ship.Angle;
end;

function GetShipHeat: integer;
begin
  result := Ship.Heat;
end;

function GetShipExplosion: integer;
begin
  result := Ship.Explosion;
end;

function GetShipLives: integer;
begin
  result := Ship.Lives;
end;

function GetShipScore: integer;
begin
  result := Ship.Score;
end;

function GetShipOverheated: boolean;
begin
  result := Ship.Overheated;
end;

function GetRockX(Index: integer): real;
begin
  result := Rocks[Index].X;
end;

function GetRockY(Index: integer): real;
begin
  result := Rocks[Index].Y;
end;

function GetRockAngle(Index: integer): real;
begin
  result := Rocks[Index].Angle;
end;

function GetRockRadius(Index: integer): real;
begin
  result := Rocks[Index].Radius;
end;

function GetShotX(Index: integer): real;
begin
  result := Shots[Index].X;
end;

function GetShotY(Index: integer): real;
begin
  result := Shots[Index].Y;
end;

function GetShotVX(Index: integer): real;
begin
  result := Shots[Index].VX;
end;

function GetShotVY(Index: integer): real;
begin
  result := Shots[Index].VY;
end;

function GetShotLife(Index: integer): integer;
begin
  result := Shots[Index].Life;
end;

function GetParticleX(Index: integer): real;
begin
  result := Particles[Index].X;
end;

function GetParticleY(Index: integer): real;
begin
  result := Particles[Index].Y;
end;

function GetParticleLife(Index: integer): integer;
begin
  result := Particles[Index].Life;
end;

function CornerRadius(Index, Corner: integer): real;
begin
  result := RockShape[Index * RockCorners + Corner];
end;

function Wrap(Value: real; Limit: integer): real;
begin
  if Value < 0.0 then Value := Value + Limit;
  if Value >= Limit then Value := Value - Limit;
  result := Value;
end;

function DistanceSquared(DX, DY: real): real;
begin
  result := DX * DX + DY * DY;
end;

procedure SpawnRock(X, Y, VX, VY, Radius: real);
var I, J: integer;
begin
  for I := 0 to RockCount - 1 do
    if Rocks[I].Radius = 0.0 then
    begin
      Rocks[I].X := X;
      Rocks[I].Y := Y;
      Rocks[I].VX := VX;
      Rocks[I].VY := VY;
      Rocks[I].Radius := Radius;
      Rocks[I].Angle := 0.0;
      Rocks[I].Spin := ((rand() mod 100) - 50) / 1000.0;
      for J := 0 to RockCorners - 1 do
        RockShape[I * RockCorners + J] := Radius * (0.7 + (rand() mod 30) / 100.0);
      exit;
    end;
end;

procedure FillRocks(Initial: boolean);
var I, Missing, Attempts, Roll: integer;
    X, Y, VX, VY, Radius: real;
begin
  Missing := 3;
  if Initial then Missing := 4;
  for I := 0 to RockCount - 1 do
    if Rocks[I].Radius > 0.0 then Missing := Missing - 1;
  for I := 1 to Missing do
  begin
    Attempts := 0;
    repeat
      X := rand() mod GameWidth;
      Y := rand() mod GameHeight;
      if not Initial then
      begin
        if rand() mod 2 = 0 then
        begin
          X := 30.0;
          if rand() mod 2 = 0 then X := GameWidth - 30.0;
        end
        else
        begin
          Y := 30.0;
          if rand() mod 2 = 0 then Y := GameHeight - 30.0;
        end;
      end;
      Attempts := Attempts + 1;
    until ((not Initial) and (Attempts >= 10)) or
          (DistanceSquared(X - Ship.X, Y - Ship.Y) >= 10000.0);
    VX := ((rand() mod 100) - 50) / 50.0;
    VY := ((rand() mod 100) - 50) / 50.0;
    Roll := rand() mod 100;
    if Initial then Radius := 20 + rand() mod 20
    else if Roll < 20 then Radius := 30 + rand() mod 15
    else if Roll < 60 then Radius := 20 + rand() mod 10
    else Radius := 12 + rand() mod 8;
    SpawnRock(X, Y, VX, VY, Radius);
  end;
end;

procedure Respawn;
begin
  Ship.X := GameWidth / 2.0;
  Ship.Y := GameHeight / 2.0;
  Ship.VX := 0.0;
  Ship.VY := 0.0;
  Ship.Angle := 0.0;
  Ship.Cooldown := 0;
  Ship.Burst := 0;
  Ship.Heat := 0;
  Ship.Recovery := 0;
  Ship.Explosion := 0;
  Ship.Overheated := false;
  Phase := Countdown;
  PhaseTime := 0;
end;

procedure ResetGame;
var I: integer;
begin
  Respawn;
  Ship.Lives := 3;
  Ship.Score := 0;
  for I := 0 to ShotCount - 1 do Shots[I].Life := 0;
  for I := 0 to ParticleCount - 1 do Particles[I].Life := 0;
  for I := 0 to RockCount - 1 do Rocks[I].Radius := 0.0;
  FillRocks(true);
end;

procedure FireShot;
var I: integer;
    DX, DY: real;
begin
  if Ship.Overheated then exit;
  if Ship.Cooldown > 0 then exit;
  if Ship.Burst = 5 then
  begin
    Ship.Burst := 0;
    Ship.Cooldown := 5;
    exit;
  end;
  Ship.Burst := Ship.Burst + 1;
  Ship.Cooldown := 3;
  DX := sin(Ship.Angle);
  DY := 0.0 - cos(Ship.Angle);
  for I := 0 to ShotCount - 1 do
    if Shots[I].Life = 0 then
    begin
      Shots[I].X := Ship.X + DX * 12.0;
      Shots[I].Y := Ship.Y + DY * 12.0;
      Shots[I].VX := DX * 5.0;
      Shots[I].VY := DY * 5.0;
      Shots[I].Life := 60;
      exit;
    end;
end;

procedure UpdateHeat(Fire: boolean);
begin
  if Ship.Overheated then
  begin
    if Fire then Ship.Recovery := 0
    else Ship.Recovery := Ship.Recovery + 1;
    if Ship.Recovery >= RecoveryTicks then
    begin
      Ship.Overheated := false;
      Ship.Recovery := 0;
    end;
  end
  else if Fire then
  begin
    Ship.Heat := Ship.Heat + 1;
    if Ship.Heat >= OverheatTicks then
    begin
      Ship.Overheated := true;
      Ship.Heat := 0;
      Ship.Recovery := 0;
      Ship.Burst := 0;
    end;
  end
  else if Ship.Heat > 0 then Ship.Heat := Ship.Heat - 1;
end;

procedure MoveShip(TurnLeft, TurnRight, Thrust: boolean);
var Speed: real;
begin
  if TurnLeft then Ship.Angle := Ship.Angle - 0.15;
  if TurnRight then Ship.Angle := Ship.Angle + 0.15;
  if Thrust then
  begin
    Ship.VX := Ship.VX + sin(Ship.Angle) * 0.2;
    Ship.VY := Ship.VY - cos(Ship.Angle) * 0.2;
    Speed := sqrt(DistanceSquared(Ship.VX, Ship.VY));
    if Speed > 4.0 then
    begin
      Ship.VX := Ship.VX * 4.0 / Speed;
      Ship.VY := Ship.VY * 4.0 / Speed;
    end;
  end;
  Ship.VX := Ship.VX * 0.98;
  Ship.VY := Ship.VY * 0.98;
  Ship.X := Wrap(Ship.X + Ship.VX, GameWidth);
  Ship.Y := Wrap(Ship.Y + Ship.VY, GameHeight);
  if Ship.Cooldown > 0 then Ship.Cooldown := Ship.Cooldown - 1;
end;

procedure Scatter(X, Y: real; ShipHit: boolean);
var I, Left: integer;
    Angle, Speed: real;
begin
  Left := 15 + rand() mod 10;
  if ShipHit then Left := ParticleCount;
  for I := 0 to ParticleCount - 1 do
    if ShipHit or (Particles[I].Life = 0) then
    begin
      Angle := (rand() mod 628) / 100.0;
      Speed := 1.0 + (rand() mod 20) / 10.0;
      Particles[I].X := X + (rand() mod 16) - 8;
      Particles[I].Y := Y + (rand() mod 16) - 8;
      Particles[I].Life := 15 + rand() mod 25;
      if ShipHit then
      begin
        Speed := Speed - 0.5;
        Particles[I].Life := 30 + rand() mod 60;
      end;
      Particles[I].VX := cos(Angle) * Speed;
      Particles[I].VY := sin(Angle) * Speed;
      Left := Left - 1;
      if Left = 0 then exit;
    end;
end;

procedure BreakRock(Index: integer);
var Count, I: integer;
    X, Y, VX, VY, Radius, Angle, Speed, DX, DY: real;
begin
  X := Rocks[Index].X;
  Y := Rocks[Index].Y;
  VX := Rocks[Index].VX;
  VY := Rocks[Index].VY;
  Radius := Rocks[Index].Radius;
  Rocks[Index].Radius := 0.0;
  Scatter(X, Y, false);
  if Radius >= 20.0 then Ship.Score := Ship.Score + 20
  else if Radius >= 8.0 then Ship.Score := Ship.Score + 50
  else Ship.Score := Ship.Score + 100;
  Radius := Radius / 2.0;
  if Radius < 8.0 then
  begin
    Ship.Score := Ship.Score + 100;
    exit;
  end;
  if Radius >= 25.0 then Ship.Score := Ship.Score + 20
  else Ship.Score := Ship.Score + 50;
  Count := 2 + rand() mod 2;
  for I := 1 to Count do
  begin
    Angle := (rand() mod 628) / 100.0;
    Speed := 0.5 + (rand() mod 15) / 10.0;
    DX := cos(Angle);
    DY := sin(Angle);
    SpawnRock(X + DX * Radius * 0.5, Y + DY * Radius * 0.5,
              VX * 0.3 + DX * Speed, VY * 0.3 + DY * Speed, Radius);
  end;
end;

procedure MoveRocks;
var I, J: integer;
    DX, DY, Distance, Limit, Overlap, Approach, Impulse: real;
begin
  for I := 0 to RockCount - 1 do
    if Rocks[I].Radius > 0.0 then
    begin
      Rocks[I].X := Wrap(Rocks[I].X + Rocks[I].VX, GameWidth);
      Rocks[I].Y := Wrap(Rocks[I].Y + Rocks[I].VY, GameHeight);
      Rocks[I].Angle := Rocks[I].Angle + Rocks[I].Spin;
    end;
  for I := 0 to RockCount - 2 do
    if Rocks[I].Radius > 0.0 then
      for J := I + 1 to RockCount - 1 do
        if Rocks[J].Radius > 0.0 then
        begin
          DX := Rocks[I].X - Rocks[J].X;
          DY := Rocks[I].Y - Rocks[J].Y;
          Distance := DistanceSquared(DX, DY);
          Limit := Rocks[I].Radius + Rocks[J].Radius;
          if (Distance > 0.0) and (Distance < Limit * Limit) then
          begin
            Distance := sqrt(Distance);
            DX := DX / Distance;
            DY := DY / Distance;
            Overlap := (Limit - Distance) * 0.5;
            Rocks[I].X := Rocks[I].X + DX * Overlap;
            Rocks[I].Y := Rocks[I].Y + DY * Overlap;
            Rocks[J].X := Rocks[J].X - DX * Overlap;
            Rocks[J].Y := Rocks[J].Y - DY * Overlap;
            Approach := (Rocks[I].VX - Rocks[J].VX) * DX +
                        (Rocks[I].VY - Rocks[J].VY) * DY;
            if Approach < 0.0 then
            begin
              Impulse := 0.0 - 0.9 * Approach;
              Rocks[I].VX := Rocks[I].VX + Impulse * DX;
              Rocks[I].VY := Rocks[I].VY + Impulse * DY;
              Rocks[J].VX := Rocks[J].VX - Impulse * DX;
              Rocks[J].VY := Rocks[J].VY - Impulse * DY;
            end;
          end;
        end;
end;

procedure CheckShipHit;
var I: integer;
    DX, DY, Distance, Limit: real;
begin
  for I := 0 to RockCount - 1 do
    if Rocks[I].Radius > 0.0 then
    begin
      DX := Ship.X - Rocks[I].X;
      DY := Ship.Y - Rocks[I].Y;
      Distance := DistanceSquared(DX, DY);
      Limit := Rocks[I].Radius + 8.0;
      if Distance < Limit * Limit then
      begin
        Ship.Lives := Ship.Lives - 1;
        Ship.Explosion := 90;
        Scatter(Ship.X, Ship.Y, true);
        if Distance > 0.0 then
        begin
          Distance := sqrt(Distance);
          Rocks[I].VX := Rocks[I].VX - 2.0 * DX / Distance;
          Rocks[I].VY := Rocks[I].VY - 2.0 * DY / Distance;
        end;
        exit;
      end;
    end;
end;

procedure MoveShots;
var I, J: integer;
    X, Y, Radius: real;
begin
  for I := 0 to ShotCount - 1 do
    if Shots[I].Life > 0 then
    begin
      X := Shots[I].X + Shots[I].VX;
      Y := Shots[I].Y + Shots[I].VY;
      Shots[I].X := X;
      Shots[I].Y := Y;
      Shots[I].Life := Shots[I].Life - 1;
      if (X < 0.0) or (X >= GameWidth) or (Y < 0.0) or (Y >= GameHeight) then
        Shots[I].Life := 0;
      J := 0;
      while (Shots[I].Life > 0) and (J < RockCount) do
      begin
        Radius := Rocks[J].Radius;
        if (Radius > 0.0) and
           (DistanceSquared(X - Rocks[J].X, Y - Rocks[J].Y) < Radius * Radius) then
        begin
          Shots[I].Life := 0;
          BreakRock(J);
        end;
        J := J + 1;
      end;
    end;
end;

procedure MoveParticles;
var I: integer;
begin
  for I := 0 to ParticleCount - 1 do
    if Particles[I].Life > 0 then
    begin
      Particles[I].X := Wrap(Particles[I].X + Particles[I].VX, GameWidth);
      Particles[I].Y := Wrap(Particles[I].Y + Particles[I].VY, GameHeight);
      Particles[I].VX := Particles[I].VX * 0.97;
      Particles[I].VY := Particles[I].VY * 0.97;
      Particles[I].Life := Particles[I].Life - 1;
    end;
end;

procedure StepGame(TurnLeft, TurnRight, Thrust, Fire: boolean);
begin
  PhaseTime := PhaseTime + 1;
  if Phase = Countdown then
  begin
    if PhaseTime >= 240 then
    begin
      Phase := Launch;
      PhaseTime := 0;
    end;
    exit;
  end;
  if Phase = Launch then
  begin
    if PhaseTime >= 60 then
    begin
      Phase := Playing;
      PhaseTime := 0;
    end;
    exit;
  end;
  if Phase <> Playing then exit;

  if Ship.Explosion = 0 then
  begin
    if Fire then FireShot;
    MoveShip(TurnLeft, TurnRight, Thrust);
    UpdateHeat(Fire);
  end;
  MoveRocks;
  MoveParticles;
  if Ship.Explosion = 0 then CheckShipHit
  else
  begin
    Ship.Explosion := Ship.Explosion - 1;
    if Ship.Explosion = 0 then
    begin
      if Ship.Lives > 0 then Respawn
      else Phase := GameOver;
    end;
  end;
  MoveShots;
  FillRocks(false);
end;

end.
