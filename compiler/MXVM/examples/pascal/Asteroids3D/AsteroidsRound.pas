unit AsteroidsRound;

interface

uses AsteroidsFlight;

const
  RockCapacity = 64;
  ShotCapacity = 64;
  ExplosionCapacity = 5;
  ExplosionTicks = 240;
  Intro = 0;
  Playing = 1;
  GameOver = 2;
  Complete = 3;

function RoundMode: integer;
function RoundTicks: integer;
function ActiveRocks: integer;
function ShotFired: boolean;
procedure ReturnToIntro;
procedure ReadShip(var State: Pilot);
function ReadRock(Index: integer; var Rock: Asteroid): boolean;
function ReadShot(Index: integer; var Shot: Projectile): boolean;
function ReadExplosion(Index: integer; var Effect: Explosion): boolean;
function DestroyedRocks: integer;
function Crashed: boolean;
procedure RandomizeRocks;
procedure MouseSteer(DX, DY: real);
procedure SetObserver(var Position: Vector3);
procedure ResetRound;
procedure StepRound(Yaw, Pitch, Roll, Throttle: real; Fire: boolean);

implementation

var
  Ship: Pilot;
  Rocks: array[0..RockCapacity - 1] of Asteroid;
  Shots: array[0..ShotCapacity - 1] of Projectile;
  Explosions: array[0..ExplosionCapacity - 1] of Explosion;
  EffectSeed: integer;
  Mode, TimeLeft, RocksLeft: integer;
  Fired, CrashEvent: boolean;
  Destroyed: integer;
  Cooldown, Burst, Recovery: integer;
  SmoothYaw, SmoothPitch, SmoothRoll: real;
  Observer, PreviousShip, Wing, Roof: Vector3;

function RoundMode: integer;
begin
  result := Mode;
end;

function RoundTicks: integer;
begin
  result := TimeLeft;
end;

function ActiveRocks: integer;
begin
  result := RocksLeft;
end;

function ShotFired: boolean;
begin
  result := Fired;
end;

procedure ReturnToIntro;
begin
  Mode := Intro;
end;

procedure SetObserver(var Position: Vector3);
begin
  Observer.X := Position.X;
  Observer.Y := Position.Y;
  Observer.Z := Position.Z;
end;

procedure MouseSteer(DX, DY: real);
begin
  if (Mode <> Playing) or (Ship.Explosion > 0) then exit;
  Ship.Yaw := Ship.Yaw + DX * 0.04 * Tau / 360.0;
  Ship.Pitch := Clamp(Ship.Pitch + DY * 0.04 * Tau / 360.0, -1.309, 1.309);
end;

procedure ResetShip;
begin
  SetVector(Ship.Position, 0.0, 0.0, 0.0);
  SetVector(Ship.Forward, 0.0, 0.0, -1.0);
  SetVector(PreviousShip, 0.0, 0.0, 0.0);
  SetVector(Observer, 0.0, 1.6, 6.0);
  Ship.Yaw := 0.0;
  Ship.Pitch := 0.0;
  Ship.Roll := 0.0;
  Ship.Speed := 1.0;
  Ship.Explosion := 0;
  Ship.Returning := false;
  SmoothYaw := 0.0;
  SmoothPitch := 0.0;
  SmoothRoll := 0.0;
end;

procedure SpawnRock(X, Y, Z, VX, VY, VZ, Radius: real; Kind, Generation: integer);
var I: integer;
begin
  for I := 0 to RockCapacity - 1 do
    if not Rocks[I].Active then
    begin
      SetVector(Rocks[I].Position, X, Y, Z);
      SetVector(Rocks[I].Velocity, VX, VY, VZ);
      SetVector(Rocks[I].Rotation, RandomRange(0.0, Tau), RandomRange(0.0, Tau), RandomRange(0.0, Tau));
      SetVector(Rocks[I].Spin, RandomRange(-0.8, 0.8), RandomRange(-0.8, 0.8), RandomRange(-0.8, 0.8));
      Rocks[I].Radius := Radius;
      Rocks[I].Kind := Kind;
      Rocks[I].Generation := Generation;
      Rocks[I].Active := true;
      RocksLeft := RocksLeft + 1;
      exit;
    end;
end;

procedure ReadShip(var State: Pilot);
begin
  SetVector(State.Position, Ship.Position.X, Ship.Position.Y, Ship.Position.Z);
  SetVector(State.Forward, Ship.Forward.X, Ship.Forward.Y, Ship.Forward.Z);
  State.Yaw := Ship.Yaw;
  State.Pitch := Ship.Pitch;
  State.Roll := Ship.Roll;
  State.Speed := Ship.Speed;
  State.Lives := Ship.Lives;
  State.Score := Ship.Score;
  State.Heat := Ship.Heat;
  State.Explosion := Ship.Explosion;
  State.Overheated := Ship.Overheated;
  State.Returning := Ship.Returning;
end;

function ReadRock(Index: integer; var Rock: Asteroid): boolean;
begin
  result := Rocks[Index].Active;
  if not result then exit;
  SetVector(Rock.Position, Rocks[Index].Position.X, Rocks[Index].Position.Y, Rocks[Index].Position.Z);
  SetVector(Rock.Rotation, Rocks[Index].Rotation.X, Rocks[Index].Rotation.Y, Rocks[Index].Rotation.Z);
  Rock.Radius := Rocks[Index].Radius;
  Rock.Kind := Rocks[Index].Kind;
end;

function ReadShot(Index: integer; var Shot: Projectile): boolean;
begin
  Shot.Life := Shots[Index].Life;
  result := Shot.Life > 0;
  if not result then exit;
  SetVector(Shot.Position, Shots[Index].Position.X, Shots[Index].Position.Y, Shots[Index].Position.Z);
end;

function ReadExplosion(Index: integer; var Effect: Explosion): boolean;
begin
  Effect.Ticks := Explosions[Index].Ticks;
  result := Effect.Ticks > 0;
  if not result then exit;
  Effect.Seed := Explosions[Index].Seed;
  SetVector(Effect.Position, Explosions[Index].Position.X, Explosions[Index].Position.Y,
            Explosions[Index].Position.Z);
end;

function DestroyedRocks: integer;
begin
  result := Destroyed;
end;

function Crashed: boolean;
begin
  result := CrashEvent;
end;

procedure RandomizeRocks;
var I: integer;
    X, Y, Z: real;
begin
  Destroyed := 0;
  for I := 0 to RockCapacity - 1 do Rocks[I].Active := false;
  RocksLeft := 0;
  for I := 0 to 6 do
  begin
    repeat
      X := RandomRange(-90.0, 90.0);
      Y := RandomRange(-50.0, 50.0);
      Z := RandomRange(-90.0, 90.0);
    until (X - Ship.Position.X) * (X - Ship.Position.X) +
          (Y - Ship.Position.Y) * (Y - Ship.Position.Y) +
          (Z - Ship.Position.Z) * (Z - Ship.Position.Z) >= 28.0 * 28.0;
    SpawnRock(X, Y, Z, RandomRange(-0.8, 0.8), RandomRange(-0.8, 0.8),
              RandomRange(-0.8, 0.8), RandomRange(2.8, 7.0), I mod 3, 0);
  end;
end;

procedure ResetRound;
var I: integer;
begin
  ResetShip;
  Ship.Lives := 5;
  Ship.Score := 0;
  Ship.Heat := 0;
  Ship.Overheated := false;
  Cooldown := 0;
  Burst := 0;
  Recovery := 0;
  TimeLeft := 270 * 60;
  for I := 0 to ShotCapacity - 1 do Shots[I].Life := 0;
  EffectSeed := 0;
  for I := 0 to ExplosionCapacity - 1 do Explosions[I].Ticks := 0;
  RandomizeRocks;
  Mode := Playing;
end;

procedure Explode(var Position: Vector3);
var I: integer;
begin
  for I := 0 to ExplosionCapacity - 1 do
    if Explosions[I].Ticks = 0 then
    begin
      SetVector(Explosions[I].Position, Position.X, Position.Y, Position.Z);
      Explosions[I].Ticks := ExplosionTicks;
      EffectSeed := (EffectSeed + 1) mod 65536;
      Explosions[I].Seed := EffectSeed;
      exit;
    end;
end;

procedure BreakRock(Index: integer);
var X, Y, Z, Radius, DX, DZ, Span, Speed: real;
    Toward, Offset: Vector3;
    Kind, Generation, I: integer;
begin
  X := Rocks[Index].Position.X;
  Y := Rocks[Index].Position.Y;
  Z := Rocks[Index].Position.Z;
  Radius := Rocks[Index].Radius;
  Kind := Rocks[Index].Kind;
  Generation := Rocks[Index].Generation;
  Explode(Rocks[Index].Position);
  Rocks[Index].Active := false;
  RocksLeft := RocksLeft - 1;
  Destroyed := Destroyed + 1;
  if Generation <> 0 then
    Ship.Score := Ship.Score + 100
  else
  begin
    Ship.Score := Ship.Score + 50;
    Toward.X := Observer.X - X;
    Toward.Y := Observer.Y - Y;
    Toward.Z := Observer.Z - Z;
    Span := sqrt(Toward.X * Toward.X + Toward.Z * Toward.Z);
    DX := 1.0;
    DZ := 0.0;
    if Span > 0.0001 then
    begin
      DX := Toward.Z / Span;
      DZ := -Toward.X / Span;
    end;
    Span := sqrt(Span * Span + Toward.Y * Toward.Y);
    for I := 0 to 1 do
    begin
      SetVector(Offset, DX, 0.0, DZ);
      if Span > 0.0001 then AddScaled(Offset, Toward, 0.12 / Span);
      Speed := RandomRange(5.0, 9.0) / sqrt(1.0 + 0.12 * 0.12);
      SpawnRock(X + Offset.X * Radius * 0.45, Y + Offset.Y * Radius * 0.45, Z + Offset.Z * Radius * 0.45,
                Offset.X * Speed, Offset.Y * Speed, Offset.Z * Speed, Radius * 0.18, Kind, 1);
      DX := -DX;
      DZ := -DZ;
    end;
  end;
end;

procedure LaunchShot;
var I: integer;
begin
  for I := 0 to ShotCapacity - 1 do
    if Shots[I].Life = 0 then
    begin
      SetVector(Shots[I].Position, Ship.Position.X, Ship.Position.Y, Ship.Position.Z);
      AddScaled(Shots[I].Position, Ship.Forward, 0.08);
      SetVector(Shots[I].Velocity, Ship.Forward.X * 52.0, Ship.Forward.Y * 52.0, Ship.Forward.Z * 52.0);
      Shots[I].Life := 180;
      Fired := true;
      exit;
    end;
end;

procedure UpdateCannon(Fire: boolean);
begin
  if Cooldown > 0 then Cooldown := Cooldown - 1;
  if Fire then
  begin
    Recovery := 0;
    if not Ship.Overheated then
    begin
      Ship.Heat := Ship.Heat + 1;
      if Ship.Heat >= 180 then
      begin
        Ship.Overheated := true;
        Burst := 0;
      end
      else if Cooldown = 0 then
      begin
        Cooldown := 3;
        Burst := Burst + 1;
        LaunchShot;
        if Burst = 5 then
        begin
          Burst := 0;
          Cooldown := 8;
        end;
      end;
    end;
  end
  else if Ship.Overheated then
  begin
    Recovery := Recovery + 1;
    if Recovery >= 180 then
    begin
      Ship.Overheated := false;
      Ship.Heat := 0;
    end;
  end
  else if Ship.Heat > 0 then Ship.Heat := Ship.Heat - 1;
end;

procedure Bounce(var Position, Velocity: Vector3);
var Bounced: boolean;
begin
  Bounced := false;
  if fabs(Position.X) > 150.0 then
  begin
    Velocity.X := -Velocity.X * 1.2;
    Bounced := true;
    Position.X := Clamp(Position.X, -150.0, 150.0);
  end;
  if fabs(Position.Y) > 100.0 then
  begin
    Velocity.Y := -Velocity.Y * 1.2;
    Bounced := true;
    Position.Y := Clamp(Position.Y, -100.0, 100.0);
  end;
  if fabs(Position.Z) > 150.0 then
  begin
    Velocity.Z := -Velocity.Z * 1.2;
    Bounced := true;
    Position.Z := Clamp(Position.Z, -150.0, 150.0);
  end;
  if Bounced then
  begin
    Velocity.X := Velocity.X + RandomRange(-0.5, 0.5);
    Velocity.Y := Velocity.Y + RandomRange(-0.5, 0.5);
    Velocity.Z := Velocity.Z + RandomRange(-0.5, 0.5);
  end;
  if Velocity.X * Velocity.X + Velocity.Y * Velocity.Y + Velocity.Z * Velocity.Z > 0.0001 then
  begin
    Velocity.X := Velocity.X * 0.995;
    Velocity.Y := Velocity.Y * 0.995;
    Velocity.Z := Velocity.Z * 0.995;
  end;
end;

procedure ReturnAssist;
var I: integer;
    DX, DY, DZ, D, Nearest, Delta, PitchTarget, Horizontal, Blend: real;
    Outside: boolean;
begin
  if RocksLeft = 0 then exit;
  Nearest := 1000000.0;
  DX := 0.0;
  DY := 0.0;
  DZ := 0.0;
  for I := 0 to RockCapacity - 1 do
    if Rocks[I].Active then
    begin
      D := DistanceSquared(Ship.Position, Rocks[I].Position);
      if D < Nearest then Nearest := D;
      DX := DX + Rocks[I].Position.X;
      DY := DY + Rocks[I].Position.Y;
      DZ := DZ + Rocks[I].Position.Z;
    end;
  Outside := (fabs(Ship.Position.X) > 168.0) or (fabs(Ship.Position.Y) > 118.0) or
             (fabs(Ship.Position.Z) > 168.0);
  if Outside or (Nearest > 145.0 * 145.0) then Ship.Returning := true
  else if Nearest < 92.0 * 92.0 then Ship.Returning := false;
  if not Ship.Returning then exit;
  DX := Ship.Position.X - DX / RocksLeft;
  DY := DY / RocksLeft - Ship.Position.Y;
  DZ := Ship.Position.Z - DZ / RocksLeft;
  Horizontal := sqrt(DX * DX + DZ * DZ);
  Delta := AngleOf(DX, DZ) - Ship.Yaw;
  if Delta > Tau * 0.5 then Delta := Delta - Tau;
  if Delta < -Tau * 0.5 then Delta := Delta + Tau;
  PitchTarget := AngleOf(DY, Horizontal);
  Blend := 1.0 - exp(-1.8 * Tick);
  Ship.Yaw := Ship.Yaw + Delta * Blend;
  Ship.Pitch := Clamp(Ship.Pitch + (PitchTarget - Ship.Pitch) * Blend, -1.309, 1.309);
  Ship.Roll := Ship.Roll * (1.0 - Blend * 0.8);
  if Ship.Speed < 8.0 then Ship.Speed := 8.0;
end;

procedure Fly(Yaw, Pitch, Roll, Throttle: real);
begin
  SetVector(PreviousShip, Ship.Position.X, Ship.Position.Y, Ship.Position.Z);
  SmoothYaw := SmoothYaw + (Yaw - SmoothYaw) * 8.0 * Tick;
  SmoothPitch := SmoothPitch + (Pitch - SmoothPitch) * 8.0 * Tick;
  SmoothRoll := SmoothRoll + (Roll - SmoothRoll) * 8.0 * Tick;
  if fabs(SmoothYaw) > 0.01 then Ship.Yaw := Ship.Yaw + SmoothYaw * 140.0 * Tau / 360.0 * Tick;
  if Ship.Yaw > Tau * 0.5 then Ship.Yaw := Ship.Yaw - Tau;
  if Ship.Yaw < -Tau * 0.5 then Ship.Yaw := Ship.Yaw + Tau;
  if fabs(SmoothPitch) > 0.01 then
    Ship.Pitch := Clamp(Ship.Pitch + SmoothPitch * 77.0 * Tau / 360.0 * Tick, -1.309, 1.309);
  if fabs(Roll) > 0.01 then Ship.Roll := Ship.Roll + SmoothRoll * 2.44 * Tick
  else if fabs(SmoothYaw) > 0.01 then Ship.Roll := Ship.Roll + (-SmoothYaw * 0.61 - Ship.Roll) * 5.0 * Tick
  else Ship.Roll := Ship.Roll * (1.0 - 3.0 * Tick);
  if Ship.Roll > Tau * 0.5 then Ship.Roll := Ship.Roll - Tau;
  if Ship.Roll < -Tau * 0.5 then Ship.Roll := Ship.Roll + Tau;
  if Throttle = 0.0 then
  begin
    if Ship.Speed > 5.0 then Throttle := -0.5;
    if Ship.Speed < 5.0 then Throttle := 0.5;
  end;
  Ship.Speed := Clamp(Ship.Speed + Throttle * 28.0 * Tick, 0.1, 25.0);
  ReturnAssist;
  AimVector(Ship.Forward, Ship.Yaw, Ship.Pitch);
  AddScaled(Ship.Position, Ship.Forward, Ship.Speed * Tick);
end;

{ The samples use the same center, scale and Y-X-Z rotation as starship.obj. }
procedure CollisionAxes;
var CY, SY, SP, CP, CR, SR: real;
begin
  CY := cos(Ship.Yaw);
  SY := sin(Ship.Yaw);
  SP := sin(Ship.Pitch);
  CP := cos(Ship.Pitch);
  CR := cos(Ship.Roll);
  SR := sin(Ship.Roll);
  Wing.X := CY * CR + SY * SP * SR;
  Wing.Y := CP * SR;
  Wing.Z := -SY * CR + CY * SP * SR;
  Roof.X := SY * SP * CR - CY * SR;
  Roof.Y := CP * CR;
  Roof.Z := CY * SP * CR + SY * SR;
end;

function SampleHit(var Center: Vector3; Radius, X, Y, Z, Size: real): boolean;
var A, B, Offset: Vector3;
    Scale, Limit: real;
begin
  Scale := 1.55 * 2.5 / 1.18;
  SetVector(Offset, 0.0, 0.0, 0.0);
  AddScaled(Offset, Wing, X * Scale);
  AddScaled(Offset, Roof, (Y - 0.1325) * Scale);
  AddScaled(Offset, Ship.Forward, (-Z - 0.01) * Scale);
  SetVector(A, PreviousShip.X + Offset.X, PreviousShip.Y + Offset.Y, PreviousShip.Z + Offset.Z);
  SetVector(B, Ship.Position.X + Offset.X, Ship.Position.Y + Offset.Y, Ship.Position.Z + Offset.Z);
  Limit := Radius + Size * Scale;
  result := SegmentDistanceSquared(A, B, Center) <= Limit * Limit;
end;

function ShipHit(var Center: Vector3; Radius: real): boolean;
begin
  result := false;
  if DistanceSquared(Ship.Position, Center) > (Radius + 3.0) * (Radius + 3.0) then exit;
  result := SampleHit(Center, Radius, 0.0, 0.0, -0.55, 0.055) or
            SampleHit(Center, Radius, 0.0, 0.06, -0.16, 0.16) or
            SampleHit(Center, Radius, 0.0, 0.08, 0.34, 0.125) or
            SampleHit(Center, Radius, -0.42, 0.03, -0.02, 0.085) or
            SampleHit(Center, Radius, 0.42, 0.03, -0.02, 0.085);
end;

procedure StepRound(Yaw, Pitch, Roll, Throttle: real; Fire: boolean);
var I, J: integer;
    Radius, DeltaTime: real;
    Previous: Vector3;
begin
  DeltaTime := Tick;
  Fired := false;
  CrashEvent := false;
  for I := 0 to ExplosionCapacity - 1 do
    if Explosions[I].Ticks > 0 then Explosions[I].Ticks := Explosions[I].Ticks - 1;
  if Mode <> Playing then exit;
  TimeLeft := TimeLeft - 1;
  if TimeLeft <= 0 then
  begin
    Mode := GameOver;
    exit;
  end;
  if Ship.Explosion > 0 then
  begin
    Ship.Explosion := Ship.Explosion - 1;
    if Ship.Explosion = 0 then
    begin
      if Ship.Lives = 0 then Mode := GameOver
      else ResetShip;
    end;
  end
  else
  begin
    Fly(Yaw, Pitch, Roll, Throttle);
    UpdateCannon(Fire);
    CollisionAxes;
  end;

  for I := 0 to RockCapacity - 1 do
    if Rocks[I].Active then
    begin
      AddScaled(Rocks[I].Position, Rocks[I].Velocity, DeltaTime);
      AddScaled(Rocks[I].Rotation, Rocks[I].Spin, DeltaTime);
      Bounce(Rocks[I].Position, Rocks[I].Velocity);
      Radius := Rocks[I].Radius * 1.08;
      if (Mode = Playing) and (Ship.Explosion = 0) and
         ShipHit(Rocks[I].Position, Radius) then
      begin
        CrashEvent := true;
        Ship.Heat := 0;
        Ship.Overheated := false;
        Burst := 0;
        Recovery := 0;
        Ship.Lives := Ship.Lives - 1;
        Ship.Explosion := 90;
        Explode(Ship.Position);
      end;
    end;
  for I := 0 to ShotCapacity - 1 do
    if Shots[I].Life > 0 then
    begin
      SetVector(Previous, Shots[I].Position.X, Shots[I].Position.Y, Shots[I].Position.Z);
      AddScaled(Shots[I].Position, Shots[I].Velocity, DeltaTime);
      Shots[I].Life := Shots[I].Life - 1;
      for J := 0 to RockCapacity - 1 do
        if Rocks[J].Active then
        begin
          Radius := Rocks[J].Radius * 1.18;
          if SegmentDistanceSquared(Previous, Shots[I].Position, Rocks[J].Position) < Radius * Radius then
          begin
            Shots[I].Life := 0;
            BreakRock(J);
            break;
          end;
        end;
    end;
  if (RocksLeft = 0) and (Ship.Lives > 0) then Mode := Complete;
end;

end.
