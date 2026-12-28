program AsteroidsCheck;

uses AsteroidsFlight, AsteroidsRound, AsteroidsCamera, AsteroidsDisplay;

var
  TestView: Camera;
  TestShip: Pilot;
  Sight: Vector3;
  Frame: integer;

procedure Require(Condition: boolean; Code: integer);
begin
  if not Condition then
  begin
    writeln('Asteroids check failed at step ', Code);
    mxvk_close();
    halt(Code);
  end;
end;

procedure CheckCannon;
var I, Count: integer;
    Shot: Projectile;
begin
  srand(244);
  ResetRound();
  Count := 0;
  for I := 1 to 600 do
  begin
    StepRound(0.0, 0.0, 0.0, -1.0, true);
    if ShotFired() then Count := Count + 1;
  end;
  { Five shots every 20 ticks, well beyond the 64 projectile slots. }
  Require(Count = 150, 27);
  for I := 1 to ShotLifetime do
  begin
    StepRound(0.0, 0.0, 0.0, -1.0, false);
    Require(not ShotFired(), 28);
  end;
  for I := 0 to ShotCapacity - 1 do Require(not ReadShot(I, Shot), 29);
end;

procedure CheckSteering;
var I: integer;
begin
  srand(244);
  ResetRound();
  for I := 1 to 180 do
  begin
    StepRound(1.0, 1.0, -1.0, -1.0, false);
    ReadShip(TestShip);
    Require(fabs(TestShip.Roll) <= 0.781, 30);
  end;
  Require(TestShip.Pitch > 1.30, 31);
  for I := 1 to 60 do StepRound(0.0, 0.0, 0.0, 0.0, false);
  ReadShip(TestShip);
  Require(fabs(TestShip.Roll) < 0.002, 32);
  Require(fabs(TestShip.Speed - 5.0) < 0.001, 33);
end;

procedure RenderFrame;
begin
  Require(DrawFrame(Frame / 60.0), 4);
  Require(mxvk_present() >= 0, 5);
  Frame := Frame + 1;
end;

begin
  if mxvk_open_headless(1280, 720) = 0 then halt(1);
  Require(mxvk_readback(1) <> 0, 2);
  Require(InitDisplay(), 3);
  StartIntro();
  Frame := 0;
  RenderFrame;
  Require(mxvk_snapshot('intro.png') <> 0, 6);
  SkipIntro();
  while (not ReadyToPlay()) and (Frame < 40) do RenderFrame;
  Require(ReadyToPlay(), 7);

  srand(244);
  ResetRound();
  ResetCamera();
  ReadShip(TestShip);
  UpdateCamera(TestView, TestShip, 0.0);
  Require(fabs(TestView.Eye.Y - 1.6) < 0.001, 8);
  Require(fabs(TestView.Eye.Z - 6.0) < 0.001, 9);
  Require(fabs(TestView.Target.Z + 6.0) < 0.001, 10);
  Require(ScreenAim(TestView, TestShip, 1280, 720, Sight), 11);
  Require(fabs(Sight.X - 640.0) < 0.01, 12);
  Require(fabs(Sight.Y - 267.0) < 1.0, 13);
  RenderFrame;
  Require(mxvk_snapshot('chase.png') <> 0, 14);

  ToggleCamera();
  UpdateCamera(TestView, TestShip, 0.375);
  Require(TestView.Transition, 15);
  Require(fabs(TestView.Eye.Z - 2.5074) < 0.001, 16);
  UpdateCamera(TestView, TestShip, 0.375);
  Require(TestView.Cockpit and not TestView.Transition, 17);
  Require(fabs(TestView.Eye.Y - 0.52542) < 0.001, 18);
  Require(fabs(TestView.Eye.Z + 0.98517) < 0.001, 19);
  Require(ScreenAim(TestView, TestShip, 1280, 720, Sight), 20);
  Require(fabs(Sight.Y - 363.4) < 0.2, 21);
  RenderFrame;
  Require(mxvk_snapshot('cockpit.png') <> 0, 22);

  ToggleCamera();
  ToggleHUD();
  for Frame := 60 to 119 do
    StepRound(0.6, 0.4, 0.2, 1.0, true);
  ReadShip(TestShip);
  Require((TestShip.Position.X < 0.0) and (TestShip.Position.Y > 0.0), 23);
  UpdateCamera(TestView, TestShip, 0.75);
  Require(not TestView.Cockpit and not TestView.Transition, 24);
  Require(fabs(TestView.Eye.X - TestShip.Position.X + TestShip.Forward.X * 6.0) < 0.001, 25);
  RenderFrame;
  Require(mxvk_snapshot('turn.png') <> 0, 26);
  CheckCannon;
  CheckSteering;
  mxvk_close();
  writeln('Asteroids 3D camera and rendering checks passed.');
end.
