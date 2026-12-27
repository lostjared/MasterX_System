unit DefenderWorld;

interface

const
  UFOCount = 6;
  EnemyCount = 11;
  ShotCount = 64;
  BurstCount = 5;

type
  Craft = record
    X, Y, VX, VY, Facing, Roll: real;
    Lives, Score, Level, Shield: integer;
  end;
  Enemy = record
    X, Y, Z, VX, VY, Size, Phase, Spin: real;
    Kind: integer;
    Active: boolean;
  end;
  Beam = record
    X, Y, Previous, Direction: real;
    Life: integer;
  end;
  Burst = record
    X, Y, Z: real;
    Life, Seed: integer;
  end;

procedure NewMission;
procedure Advance(Vertical, Spin: real; Thrust, Boost, Reverse, Fire: boolean);
procedure ReadCraft(var State: Craft);
function ReadEnemy(Slot: integer; var Body: Enemy): boolean;
function ReadBeam(Slot: integer; var Shot: Beam): boolean;
function ReadBurst(Slot: integer; var Blast: Burst): boolean;
function FlightEvent: integer;
function WrapX(Value: real): real;
function TerrainHeight(Position: real): real;
function Limit(Value, Low, High: real): real;
procedure SetCeiling(Value: real);

implementation

var
  Ship: Craft;
  Targets: array[0..EnemyCount - 1] of Enemy;
  Beams: array[0..ShotCount - 1] of Beam;
  Bursts: array[0..BurstCount - 1] of Burst;
  Ceiling: real;
  Cooldown, EventCode, BlastSeed: integer;

function Limit(Value, Low, High: real): real;
begin
  result := Value;
  if Value < Low then result := Low;
  if Value > High then result := High;
end;

function WrapX(Value: real): real;
begin
  while Value < -80.0 do Value := Value + 160.0;
  while Value >= 80.0 do Value := Value - 160.0;
  result := Value;
end;

function TerrainHeight(Position: real): real;
var Cell, Next: integer;
    T, A, B: real;
begin
  T := (WrapX(Position) + 80.0) / 8.0;
  Cell := trunc(T);
  Next := (Cell + 1) mod 20;
  A := -7.5 + ((Cell * 97 + Cell * Cell * 3) mod 7) * 0.26;
  B := -7.5 + ((Next * 97 + Next * Next * 3) mod 7) * 0.26;
  result := A + (B - A) * (T - Cell);
end;

function RandomBetween(Low, High: real): real;
begin
  result := Low + (High - Low) * (rand() mod 10000) / 10000.0;
end;

procedure SetCeiling(Value: real);
begin
  Ceiling := Value;
end;

procedure ResetShip;
begin
  Ship.X := 0.0;
  Ship.Y := 0.0;
  Ship.VX := 0.0;
  Ship.VY := 0.0;
  Ship.Facing := 1.0;
  Ship.Roll := 0.0;
  Ship.Shield := 120;
  Cooldown := 0;
end;

procedure SpawnWave;
var I, Saucers, Rocks: integer;
    Side, RangeX, GapX, GapY: real;
    Attempt, J: integer;
    Clear: boolean;
begin
  Saucers := Ship.Level + 2;
  if Saucers > UFOCount then Saucers := UFOCount;
  Rocks := Ship.Level;
  if Rocks > EnemyCount - UFOCount then Rocks := EnemyCount - UFOCount;
  for I := 0 to EnemyCount - 1 do
  begin
    Targets[I].Active := (I < Saucers) or ((I >= UFOCount) and (I < UFOCount + Rocks));
    if Targets[I].Active then
    begin
      Side := 1.0;
      if rand() mod 2 = 0 then Side := -1.0;
      RangeX := RandomBetween(31.0, 65.0);
      Targets[I].Z := RandomBetween(-1.2, 1.2);
      Targets[I].Phase := RandomBetween(0.0, 6.283185);
      Targets[I].Spin := RandomBetween(0.7, 2.8);
      if I < UFOCount then
      begin
        Targets[I].Kind := rand() mod 3;
        Targets[I].Size := RandomBetween(3.6, 4.4);
        Targets[I].VX := -Side * RandomBetween(3.5, 8.5);
      end
      else
      begin
        Targets[I].Kind := 3;
        Targets[I].Size := RandomBetween(0.72, 2.15);
        Targets[I].VX := -Side * RandomBetween(1.8, 5.6);
      end;
      Targets[I].VY := RandomBetween(-0.6, 0.6);
      Attempt := 0;
      repeat
        Targets[I].X := WrapX(Ship.X + Side * RangeX);
        Targets[I].Y := RandomBetween(-6.0, Ceiling - 2.0);
        Clear := true;
        for J := 0 to I - 1 do
          if Targets[J].Active then
          begin
            GapX := WrapX(Targets[J].X - Targets[I].X);
            GapY := Targets[J].Y - Targets[I].Y;
            if GapX * GapX + GapY * GapY < 16.0 then Clear := false;
          end;
        RangeX := RandomBetween(31.0, 65.0);
        Attempt := Attempt + 1;
      until Clear or (Attempt = 16);
    end;
  end;
end;

procedure NewMission;
var I: integer;
begin
  if Ceiling = 0.0 then Ceiling := 8.0;
  Ship.Lives := 5;
  Ship.Score := 0;
  Ship.Level := 1;
  ResetShip;
  EventCode := 0;
  for I := 0 to ShotCount - 1 do Beams[I].Life := 0;
  for I := 0 to BurstCount - 1 do Bursts[I].Life := 0;
  SpawnWave;
end;

procedure MakeBurst(BX, BY, BZ: real);
var I: integer;
begin
  for I := 0 to BurstCount - 1 do
    if Bursts[I].Life = 0 then
    begin
      BlastSeed := (BlastSeed + 1) mod 65536;
      Bursts[I].X := BX; Bursts[I].Y := BY; Bursts[I].Z := BZ;
      Bursts[I].Life := 240;
      Bursts[I].Seed := BlastSeed;
      exit;
    end;
end;

procedure Shoot;
var I: integer;
begin
  for I := 0 to ShotCount - 1 do
    if Beams[I].Life = 0 then
    begin
      Beams[I].X := WrapX(Ship.X + Ship.Facing * 1.7);
      Beams[I].Y := Ship.Y;
      Beams[I].Direction := Ship.Facing;
      Beams[I].Life := 43;
      EventCode := 1;
      exit;
    end;
end;

function Radius(var ObjectState: Enemy): real;
begin
  result := ObjectState.Size * 1.25;
  if ObjectState.Kind < 3 then result := ObjectState.Size * 0.34;
end;

procedure ResolveOverlaps;
var I, J: integer;
    DX, DY, Dist, SpaceNeeded, Push, SwapSpeed: real;
begin
  for I := 0 to EnemyCount - 2 do
    if Targets[I].Active then
      for J := I + 1 to EnemyCount - 1 do
        if Targets[J].Active then
        begin
          DX := WrapX(Targets[J].X - Targets[I].X);
          DY := Targets[J].Y - Targets[I].Y;
          Dist := sqrt(DX * DX + DY * DY);
          SpaceNeeded := Radius(Targets[I]) + Radius(Targets[J]);
          if (Dist > 0.001) and (Dist < SpaceNeeded) then
          begin
            Push := (SpaceNeeded - Dist) * 0.5 / Dist;
            Targets[I].X := WrapX(Targets[I].X - DX * Push);
            Targets[J].X := WrapX(Targets[J].X + DX * Push);
            Targets[I].Y := Limit(Targets[I].Y - DY * Push, -7.5, Ceiling - 1.0);
            Targets[J].Y := Limit(Targets[J].Y + DY * Push, -7.5, Ceiling - 1.0);
            if DX * (Targets[J].VX - Targets[I].VX) < 0.0 then
            begin
              SwapSpeed := Targets[I].VX;
              Targets[I].VX := Targets[J].VX;
              Targets[J].VX := SwapSpeed;
            end;
          end;
        end;
end;

procedure Advance(Vertical, Spin: real; Thrust, Boost, Reverse, Fire: boolean);
var I, J, Remaining: integer;
    TopSpeed, DX, DY, R, Span: real;
begin
  EventCode := 0;
  for I := 0 to BurstCount - 1 do
    if Bursts[I].Life > 0 then Bursts[I].Life := Bursts[I].Life - 1;
  if Ship.Lives = 0 then exit;
  if Ship.Shield > 0 then Ship.Shield := Ship.Shield - 1;
  if Reverse then Ship.Facing := -Ship.Facing;
  TopSpeed := 28.0;
  if Boost then TopSpeed := 56.0;
  if Thrust or Boost then Ship.VX := Ship.VX + Ship.Facing * 58.0 / 60.0
  else Ship.VX := Ship.VX * 0.960789;
  Ship.VX := Limit(Ship.VX, -TopSpeed, TopSpeed);
  Ship.VY := Ship.VY + (Vertical * 19.0 - Ship.VY) * 0.181269;
  Ship.X := WrapX(Ship.X + Ship.VX / 60.0);
  Ship.Y := Limit(Ship.Y + Ship.VY / 60.0, -8.5, Ceiling);
  if fabs(Spin) > 0.01 then Ship.Roll := Ship.Roll + Spin * 0.1611
  else Ship.Roll := Ship.Roll * 0.89;
  if Ship.Roll > 6.283185 then Ship.Roll := Ship.Roll - 6.283185;
  if Ship.Roll < -6.283185 then Ship.Roll := Ship.Roll + 6.283185;
  if Cooldown > 0 then Cooldown := Cooldown - 1;
  if Fire and (Cooldown = 0) then
  begin
    Shoot;
    Cooldown := 4;
  end;
  for I := 0 to EnemyCount - 1 do
    if Targets[I].Active then
    begin
      Targets[I].Phase := Targets[I].Phase + Targets[I].Spin / 60.0;
      Targets[I].X := WrapX(Targets[I].X + Targets[I].VX / 60.0);
      Targets[I].Y := Targets[I].Y + (Targets[I].VY + sin(Targets[I].Phase) * 1.35) / 60.0;
      if (Targets[I].Y < -7.5) or (Targets[I].Y > Ceiling - 1.0) then
      begin
        Targets[I].VY := -Targets[I].VY;
        Targets[I].Y := Limit(Targets[I].Y, -7.5, Ceiling - 1.0);
      end;
    end;
  ResolveOverlaps;
  for I := 0 to ShotCount - 1 do
    if Beams[I].Life > 0 then
    begin
      Beams[I].Previous := Beams[I].X;
      Beams[I].X := WrapX(Beams[I].X + Beams[I].Direction * 118.0 / 60.0);
      Beams[I].Life := Beams[I].Life - 1;
      for J := 0 to EnemyCount - 1 do
        if Targets[J].Active then
        begin
          DX := WrapX(Targets[J].X - Beams[I].Previous) * Beams[I].Direction;
          DY := Targets[J].Y - Beams[I].Y;
          R := Radius(Targets[J]);
          Span := DX - Limit(DX, -3.7, 5.6667);
          if (Span * Span + DY * DY < R * R) then
          begin
            Targets[J].Active := false;
            Beams[I].Life := 0;
            MakeBurst(Targets[J].X, Targets[J].Y, Targets[J].Z);
            if Targets[J].Kind = 3 then begin Ship.Score := Ship.Score + 10; EventCode := 2; end
            else begin Ship.Score := Ship.Score + 5; EventCode := 3; end;
            break;
          end;
        end;
    end;
  Remaining := 0;
  for I := 0 to EnemyCount - 1 do
    if Targets[I].Active then
    begin
      Remaining := Remaining + 1;
      if Ship.Shield = 0 then
      begin
        DX := WrapX(Targets[I].X - Ship.X);
        DY := Targets[I].Y - Ship.Y;
        R := Radius(Targets[I]) + 0.8;
        if DX * DX + DY * DY < R * R then
        begin
          MakeBurst(Ship.X, Ship.Y, 0.0);
          Ship.Lives := Ship.Lives - 1;
          ResetShip;
          EventCode := 4;
        end;
      end;
    end;
  if (Remaining = 0) and (Ship.Lives > 0) then
  begin
    Ship.Level := Ship.Level + 1;
    SpawnWave;
  end;
end;

procedure ReadCraft(var State: Craft);
begin
  State.X := Ship.X; State.Y := Ship.Y;
  State.VX := Ship.VX; State.VY := Ship.VY;
  State.Facing := Ship.Facing; State.Roll := Ship.Roll;
  State.Lives := Ship.Lives; State.Score := Ship.Score;
  State.Level := Ship.Level; State.Shield := Ship.Shield;
end;

function ReadEnemy(Slot: integer; var Body: Enemy): boolean;
begin
  result := Targets[Slot].Active;
  if not result then exit;
  Body.X := Targets[Slot].X; Body.Y := Targets[Slot].Y; Body.Z := Targets[Slot].Z;
  Body.Size := Targets[Slot].Size; Body.Phase := Targets[Slot].Phase;
  Body.Kind := Targets[Slot].Kind;
end;

function ReadBeam(Slot: integer; var Shot: Beam): boolean;
begin
  Shot.Life := Beams[Slot].Life;
  result := Shot.Life > 0;
  if not result then exit;
  Shot.X := Beams[Slot].X; Shot.Y := Beams[Slot].Y;
end;

function ReadBurst(Slot: integer; var Blast: Burst): boolean;
begin
  Blast.Life := Bursts[Slot].Life;
  result := Blast.Life > 0;
  if not result then exit;
  Blast.X := Bursts[Slot].X; Blast.Y := Bursts[Slot].Y; Blast.Z := Bursts[Slot].Z;
  Blast.Seed := Bursts[Slot].Seed;
end;

function FlightEvent: integer;
begin
  result := EventCode;
end;

end.
