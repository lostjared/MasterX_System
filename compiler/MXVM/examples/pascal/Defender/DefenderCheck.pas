program DefenderCheck;

uses DefenderWorld, DefenderView;

var
  I, TargetsAlive: integer;
  ProbeShip: Craft;
  ProbeTarget: Enemy;
  ProbeShot: Beam;

procedure Require(Condition: boolean; Code: integer);
begin
  if not Condition then
  begin
    writeln('Defender check failed at step ', Code);
    mxvk_close();
    halt(Code);
  end;
end;

procedure Frame(TestStage, TimeStep: integer);
begin
  Require(Render(TestStage, 3, TimeStep / 60.0, 0.016666667, true), 9);
  Require(mxvk_present() >= 0, 10);
end;

begin
  if mxvk_open_headless(1280, 720) = 0 then halt(1);
  Require(LoadView(), 2);
  srand(177);
  NewMission();
  TargetsAlive := 0;
  for I := 0 to EnemyCount - 1 do
    if ReadEnemy(I, ProbeTarget) then TargetsAlive := TargetsAlive + 1;
  Require(TargetsAlive = 4, 3);
  Frame(0, 60);
  Frame(1, 60);
  Advance(1.0, 0.0, true, false, false, true);
  Require(ReadBeam(0, ProbeShot), 4);
  Require(FlightEvent() = 1, 5);
  for I := 2 to 25 do
    Advance(1.0, 0.0, true, false, false, false);
  ReadCraft(ProbeShip);
  Require((ProbeShip.X > 0.0) and (ProbeShip.Y > 0.0) and (ProbeShip.Lives = 5), 6);
  Advance(0.0, 1.0, true, false, true, false);
  ReadCraft(ProbeShip);
  Require((ProbeShip.Facing < 0.0) and (ProbeShip.Roll > 0.0), 7);
  Require(fabs(WrapX(81.0) + 79.0) < 0.001, 8);
  Frame(2, 30);
  ToggleDisplay();
  Frame(2, 31);
  Frame(3, 31);
  mxvk_close();
  writeln('Defender simulation and rendering checks passed.');
end.
