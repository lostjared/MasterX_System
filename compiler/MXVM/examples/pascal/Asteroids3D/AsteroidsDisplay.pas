unit AsteroidsDisplay;

interface

uses AsteroidsFlight, AsteroidsRound, AsteroidsCamera;

procedure StartIntro;
procedure SkipIntro;
function ReadyToPlay: boolean;
procedure SetControls(Inverted, MouseLook, PadOpen: boolean);
procedure ToggleHUD;
function InitDisplay: boolean;
function DrawFrame(Seconds: real): boolean;
function ToggleCRT: boolean;

implementation

const
  ModelCapacity = 14;

var
  ExplosionModels: array[0..ExplosionCapacity - 1] of integer;
  RockModels: array[0..ModelCapacity - 1] of integer;
  View: Camera;
  ViewShip: Pilot;
  DebugHUD, CRTEnabled, InvertPitch, MouseControls, Controller: boolean;
  FontSize, Rain, LoadStep, FadeTicks, FadeTimer, IntroStart: integer;
  RainAlpha, LastFrame, FrameDelta: real;
  Loaded, Ready: boolean;
  IntroImage, Pixel, ShipModel, StarField, FlameModel, ProjectileSprite: integer;
  Width, Height: integer;
  FrameOK: boolean;
  DataPath, BillboardVertex, BillboardFragment: string;

procedure SetControls(Inverted, MouseLook, PadOpen: boolean);
begin
  InvertPitch := Inverted;
  MouseControls := MouseLook;
  Controller := PadOpen;
end;

procedure SetFont(Size: integer);
begin
  if FontSize = Size then exit;
  if mxvk_font('./data/font.ttf', Size) = 0 then FrameOK := false
  else FontSize := Size;
end;

procedure CenterLabel(Text: string; Y, R, G, B: integer);
begin
  if mxvk_text(Text, (Width - mxvk_text_width(Text)) div 2, Y, R, G, B, 255) = 0 then
    FrameOK := false;
end;

procedure LabelAt(Text: string; X, Y, R, G, B: integer);
begin
  if mxvk_text(Text, X, Y, R, G, B, 255) = 0 then FrameOK := false;
end;

procedure Rect(X, Y, W, H, R, G, B, A: integer);
begin
  if mxvk_sprite_params(Pixel, R / 255.0, G / 255.0, B / 255.0, A / 255.0) = 0 then
    FrameOK := false;
  if mxvk_sprite_draw(Pixel, X, Y, W, H) = 0 then FrameOK := false;
end;

function LoadModel(FileName, Manifest: string): integer;
begin
  result := mxvk_model_load_ex(DataPath + FileName, './data/model.vert.spv', './data/model.frag.spv',
                               DataPath + Manifest, DataPath, 0, 1);
end;

function InitDisplay: boolean;
begin
  result := false;
  DataPath := './data/';
  BillboardVertex := './data/sprite3d.vert.spv';
  BillboardFragment := './data/sprite3d.frag.spv';
  if mxvk_clear_color(0, 0, 0, 255) = 0 then exit;
  FontSize := 0;
  IntroImage := mxvk_sprite_load('./data/intro.png', './data/sprite.vert.spv', './data/intro.frag.spv');
  Rain := mxvk_sprite_load('./data/rain.png', './data/sprite.vert.spv', './data/rain.frag.spv');
  Pixel := mxvk_sprite_create(1, 1, './data/sprite.vert.spv', './data/tint.frag.spv');
  if (IntroImage = 0) or (Rain = 0) or (Pixel = 0) then exit;
  if mxvk_sprite_fill(Pixel, 255, 255, 255, 255) = 0 then exit;
  result := true;
end;

procedure StartIntro;
begin
  ReturnToIntro();
  Ready := false;
  FadeTicks := 100;
  IntroStart := mxvk_ticks();
  FadeTimer := IntroStart;
  RainAlpha := 1.0;
end;

procedure SkipIntro;
begin
  FadeTicks := 0;
end;

function ReadyToPlay: boolean;
begin
  result := Ready;
end;

function LoadNext: boolean;
var I: integer;
begin
  result := false;
  if LoadStep = 0 then
  begin
    ShipModel := LoadModel('starship.obj', 'starship.tex');
    result := ShipModel <> 0;
    exit;
  end;
  { The Vulkan ABI queues one transform per model handle. Reserve two
    handles for every initial rock so both fragments can appear together. }
  if LoadStep <= ModelCapacity then
  begin
    I := LoadStep - 1;
    if I < 6 then RockModels[I] := LoadModel('asteroid.obj', 'rock.tex')
    else if I < 10 then RockModels[I] := LoadModel('asteroid2.obj', 'rock2.tex')
    else RockModels[I] := LoadModel('asteroid3.obj', 'rock.tex');
    result := RockModels[I] <> 0;
    exit;
  end;
  StarField := mxvk_model_load_ex('./data/stars.obj', './data/stars.vert.spv', './data/stars.frag.spv',
                                 './data/stars.tex', DataPath, 1, 0);
  FlameModel := mxvk_model_load_ex('./data/flame.obj', './data/flame.vert.spv', './data/flame.frag.spv',
                                  './data/stars.tex', DataPath, 1, 0);
  ProjectileSprite := mxvk_sprite3d_load('./data/particle_projectile.png', BillboardVertex, BillboardFragment);
  if (StarField = 0) or (FlameModel = 0) or (ProjectileSprite = 0) then exit;
  if mxvk_sprite3d_depth(ProjectileSprite, 1, 0) = 0 then exit;
  for I := 0 to ExplosionCapacity - 1 do
  begin
    ExplosionModels[I] := mxvk_model_load_ex('./data/explosion.obj', './data/explosion.vert.spv',
                                            './data/explosion.frag.spv', './data/explosion.tex', DataPath, 1, 0);
    if ExplosionModels[I] = 0 then exit;
  end;
  result := true;
end;

procedure DrawIntro;
var Now, Percent: integer;
    Seconds: real;
begin
  Now := mxvk_ticks();
  Seconds := (Now - IntroStart) / 1000.0;
  if (FadeTicks > 0) and (Now - FadeTimer > 35) then
  begin
    FadeTimer := Now;
    FadeTicks := FadeTicks - 1;
  end;
  if FadeTicks > 0 then
  begin
    if mxvk_sprite_params(IntroImage, Now / 1000.0, 0.0, 0.0, FadeTicks / 100.0) = 0 then FrameOK := false;
    if mxvk_sprite_draw(IntroImage, 0, 0, Width, Height) = 0 then FrameOK := false;
  end
  else
  begin
    if Loaded or (LoadStep > ModelCapacity + 2) then
    begin
      Loaded := true;
      Ready := true;
      exit;
    end;
    Percent := LoadStep * 100 div (ModelCapacity + 2);
    RainAlpha := RainAlpha + (1.0 - Percent / 100.0 - RainAlpha) * 0.25;
  end;
  if mxvk_sprite_params(Rain, Seconds, 0.0, 0.0, RainAlpha) = 0 then FrameOK := false;
  if mxvk_sprite_draw(Rain, 0, 0, Width, Height) = 0 then FrameOK := false;
  if FadeTicks = 0 then
  begin
    SetFont(40);
    LabelAt('Loading ' + inttostr(Percent) + '%', 25, 25, 255, 255, 255);
    if LoadStep < ModelCapacity + 2 then
      if not LoadNext() then
      begin
        writeln('Scene resource load failed at step ', LoadStep);
        FrameOK := false;
      end;
    LoadStep := LoadStep + 1;
  end;
end;

procedure ToggleHUD;
begin
  DebugHUD := not DebugHUD;
end;

function ToggleCRT: boolean;
begin
  result := false;
  if CRTEnabled then
  begin
    if mxvk_post_clear() = 0 then exit;
    CRTEnabled := false;
  end
  else
  begin
    if mxvk_post_shader('./data/crt.frag.spv') = 0 then exit;
    if (mxvk_post_params(0.0, 3.0, 0.5, 0.002) = 0) or (mxvk_post_time(1) = 0) then
    begin
      mxvk_post_clear();
      exit;
    end;
    CRTEnabled := true;
  end;
  result := true;
end;

procedure Billboard(Handle: integer; X, Y, Z, Size, Angle: real; R, G, B, A: integer);
var DX, DY, DZ, U, V, ShiftX, ShiftY: real;
begin
  { The bridge camera uses world up. Apply the cockpit bank in view space
    to billboards, just as the vertex shaders do for stars and meshes. }
  if View.Bank <> 0.0 then
  begin
    DX := X - View.Eye.X;
    DY := Y - View.Eye.Y;
    DZ := Z - View.Eye.Z;
    U := DX * View.Right.X + DZ * View.Right.Z;
    V := DX * View.Up.X + DY * View.Up.Y + DZ * View.Up.Z;
    ShiftX := U * (cos(View.Bank) - 1.0) + V * sin(View.Bank);
    ShiftY := V * (cos(View.Bank) - 1.0) - U * sin(View.Bank);
    X := X + View.Right.X * ShiftX + View.Up.X * ShiftY;
    Y := Y + View.Up.Y * ShiftY;
    Z := Z + View.Right.Z * ShiftX + View.Up.Z * ShiftY;
  end;
  if mxvk_sprite3d_draw(Handle, X, Y, Z, Size, Size, Angle, R, G, B, A) = 0 then FrameOK := false;
end;

procedure DrawModel(Handle: integer; var Position: Vector3; RX, RY, RZ, Scale, Seconds: real);
begin
  if (Handle <> StarField) and (Handle <> FlameModel) then Seconds := View.Bank;
  if mxvk_model_params(Handle, View.Eye.X, View.Eye.Y, View.Eye.Z, Seconds) = 0 then FrameOK := false;
  if mxvk_model_draw(Handle, Position.X, Position.Y, Position.Z, RX, RY, RZ, Scale) = 0 then
    FrameOK := false;
end;

procedure DrawScene(Seconds: real);
var I, ModelIndex, ShotAlpha: integer;
    RX, RY, RZ, C, S, PitchSin, PitchCos, RollSin: real;
    Rock: Asteroid;
    Shot: Projectile;
    Effect: Explosion;
    Age, Seed: real;
    Used: array[0..2] of integer;
begin
  ReadShip(ViewShip);
  UpdateCamera(View, ViewShip, FrameDelta);
  SetObserver(View.Eye);
  if mxvk_camera(View.Eye.X, View.Eye.Y, View.Eye.Z, View.Target.X, View.Target.Y, View.Target.Z,
                 50.0, 0.1, 500.0) = 0 then FrameOK := false;
  DrawModel(StarField, View.Eye, 0.0, 0.0, -View.Bank, 1.0, Seconds);
  if (ViewShip.Explosion = 0) and (ViewShip.Lives > 0) and (not View.Cockpit) and (not View.Transition) then
  begin
    { Convert yaw-pitch-roll (Y*X*Z) to the bridge's X*Y*Z convention. }
    C := cos(ViewShip.Yaw);
    S := sin(ViewShip.Yaw);
    PitchSin := sin(ViewShip.Pitch);
    PitchCos := cos(ViewShip.Pitch);
    RollSin := -S * PitchSin;
    RX := AngleOf(PitchSin, C * PitchCos);
    RY := asin(Clamp(S * PitchCos, -1.0, 1.0));
    RZ := ViewShip.Roll + AngleOf(RollSin, C);
    DrawModel(ShipModel, ViewShip.Position, RX, RY, RZ, 1.55, Seconds);
    if ViewShip.Speed > 0.12 then
      DrawModel(FlameModel, ViewShip.Position, RX, RY, RZ, 3.283898, Seconds);
  end;
  Used[0] := 0;
  Used[1] := 6;
  Used[2] := 10;
  for I := 0 to RockCapacity - 1 do
    if ReadRock(I, Rock) then
    begin
      ModelIndex := Used[Rock.Kind];
      Used[Rock.Kind] := ModelIndex + 1;
      DrawModel(RockModels[ModelIndex], Rock.Position, Rock.Rotation.X,
                Rock.Rotation.Y, Rock.Rotation.Z, Rock.Radius, Seconds);
    end;
  for I := 0 to ShotCapacity - 1 do
    if ReadShot(I, Shot) then
    begin
      ShotAlpha := 166 + Shot.Life div 2;
      if Shot.Life < 30 then ShotAlpha := ShotAlpha * Shot.Life div 30;
      Billboard(ProjectileSprite, Shot.Position.X, Shot.Position.Y, Shot.Position.Z,
                (0.55 + 0.22 * (1.0 - Shot.Life / ShotLifetime)) * (0.9 + 0.1 * sin(Seconds * 12.0)),
                0.0, 255, 148, 31, ShotAlpha);
    end;
  for I := 0 to ExplosionCapacity - 1 do
    if ReadExplosion(I, Effect) then
    begin
      Age := (ExplosionTicks - Effect.Ticks) / 60.0;
      Seed := Effect.Seed;
      if mxvk_model_params(ExplosionModels[I], Age, Seed, View.Bank, 0.0) = 0 then FrameOK := false;
      if mxvk_model_draw(ExplosionModels[I], Effect.Position.X, Effect.Position.Y, Effect.Position.Z,
                         0.0, 0.0, 0.0, 1.0) = 0 then FrameOK := false;
    end;
end;

function TargetLocked: boolean;
var I: integer;
    Rock: Asteroid;
    V: Vector3;
    Along, Radius: real;
begin
  result := false;
  for I := 0 to RockCapacity - 1 do
    if ReadRock(I, Rock) then
    begin
      V.X := Rock.Position.X - ViewShip.Position.X;
      V.Y := Rock.Position.Y - ViewShip.Position.Y;
      V.Z := Rock.Position.Z - ViewShip.Position.Z;
      Along := V.X * ViewShip.Forward.X + V.Y * ViewShip.Forward.Y + V.Z * ViewShip.Forward.Z;
      if (Along >= 0.08) and (Along <= 156.08) then
      begin
        AddScaled(V, ViewShip.Forward, -Along);
        Radius := Rock.Radius * 1.18 * 1.04;
        if V.X * V.X + V.Y * V.Y + V.Z * V.Z <= Radius * Radius then
        begin
          result := true;
          exit;
        end;
      end;
    end;
end;

procedure Arms(X, Y, Border, R, G, B, A: integer);
var W, H: integer;
begin
  W := 12 + Border * 2;
  H := 2 + Border * 2;
  Rect(X - 18 - Border, Y - 1 - Border, W, H, R, G, B, A);
  Rect(X + 6 - Border, Y - 1 - Border, W, H, R, G, B, A);
  Rect(X - 1 - Border, Y - 18 - Border, H, W, R, G, B, A);
  Rect(X - 1 - Border, Y + 6 - Border, H, W, R, G, B, A);
  if Border = 0 then Rect(X - 1, Y - 1, 3, 3, R, G, B, A);
end;

procedure DrawCrosshair;
var X, Y: integer;
    Screen: Vector3;
begin
  if (ViewShip.Explosion > 0) or (Width < 160) or (Height < 120) then exit;
  if not ScreenAim(View, ViewShip, Width, Height, Screen) then exit;
  X := trunc(Screen.X);
  Y := trunc(Screen.Y);
  if TargetLocked() then
  begin
    Arms(X, Y, 1, 0, 5, 18, 179);
    Arms(X, Y, 0, 31, 148, 255, 250);
  end
  else
  begin
    Arms(X, Y, 1, 13, 0, 0, 179);
    Arms(X, Y, 0, 255, 8, 5, 245);
  end;
end;

procedure DrawRadar;
var Size, Inner, Y, X0, Y0, R, G, B, I, XDot, YDot, DotSize: integer;
    DX, DZ, Dist, Scale: real;
    Rock: Asteroid;
begin
  if (Width < 360) or (Height < 280) then exit;
  Size := Height;
  if Width < Height then Size := Width;
  Size := trunc(Clamp(Size / 4.0, 150.0, 220.0));
  Inner := Size - 4;
  { Keep the radar above the steering thumb. Debug text needs this corner. }
  Y := 46;
  if DebugHUD then Y := Height - Size - 24;
  X0 := 26 + Inner div 2;
  Y0 := Y + 2 + Inner div 2;
  if ViewShip.Returning then
  begin
    R := 255; G := 163; B := 46;
    LabelAt('RADAR RETURN', 24, Y - 22, 255, 180, 80);
  end
  else
  begin
    R := 41; G := 168; B := 209;
    LabelAt('RADAR', 24, Y - 22, 120, 220, 255);
  end;
  Rect(24, Y, Size, Size, 3, 6, 11, 189);
  Rect(24, Y, Size, 2, R, G, B, 230);
  Rect(24, Y + Size - 2, Size, 2, R, G, B, 230);
  Rect(24, Y, 2, Size, R, G, B, 230);
  Rect(22 + Size, Y, 2, Size, R, G, B, 230);
  Rect(X0, Y + 2, 1, Inner, 26, 77, 97, 179);
  Rect(26, Y0, Inner, 1, 26, 77, 97, 179);
  Rect(X0 - Inner div 4, Y + 2, 1, Inner, 20, 56, 71, 115);
  Rect(X0 + Inner div 4, Y + 2, 1, Inner, 20, 56, 71, 115);
  Rect(26, Y0 - Inner div 4, Inner, 1, 20, 56, 71, 115);
  Rect(26, Y0 + Inner div 4, Inner, 1, 20, 56, 71, 115);
  for I := 0 to RockCapacity - 1 do
    if ReadRock(I, Rock) then
    begin
      DX := Rock.Position.X - ViewShip.Position.X;
      DZ := Rock.Position.Z - ViewShip.Position.Z;
      Dist := sqrt(DX * DX + DZ * DZ);
      Scale := Inner / 360.0;
      if Dist > 180.0 then Scale := Inner * 0.5 / Dist;
      DotSize := trunc(Clamp(Rock.Radius * 0.55, 3.0, 8.0));
      XDot := X0 + trunc(DX * Scale) - DotSize div 2;
      YDot := Y0 + trunc(DZ * Scale) - DotSize div 2;
      G := trunc(176.0 + Rock.Position.Y * 0.357);
      if Dist > 180.0 then G := 97;
      Rect(XDot, YDot, DotSize, DotSize, 255, G, 46, 255);
    end;
  Rect(X0 - 5, Y0, 11, 2, 242, 255, 255, 255);
  Rect(X0, Y0 - 5, 2, 11, 242, 255, 255, 255);
end;

procedure White(Text: string; X, Y: integer);
begin
  LabelAt(Text, X, Y, 255, 255, 255);
end;

procedure DrawDebug;
var I, FPS: integer;
    Rock: Asteroid;
    D, Nearest, Farthest: real;
begin
  Nearest := 1000.0;
  Farthest := 0.0;
  for I := 0 to RockCapacity - 1 do
    if ReadRock(I, Rock) then
    begin
      D := sqrt(DistanceSquared(Rock.Position, ViewShip.Position));
      if D < Nearest then Nearest := D;
      if D > Farthest then Farthest := D;
    end;
  FPS := 0;
  if FrameDelta > 0.0001 then FPS := trunc(1.0 / FrameDelta);
  White('Ship X,Y,Z: ' + inttostr(trunc(ViewShip.Position.X)) + ', ' +
        inttostr(trunc(ViewShip.Position.Y)) + ', ' + inttostr(trunc(ViewShip.Position.Z)), 25, 25);
  White('Velocity X,Y,Z: ' + inttostr(trunc(ViewShip.Forward.X * ViewShip.Speed)) + ', ' +
        inttostr(trunc(ViewShip.Forward.Y * ViewShip.Speed)) + ', ' +
        inttostr(trunc(ViewShip.Forward.Z * ViewShip.Speed)), 25, 50);
  White('FPS: ' + inttostr(FPS), 25, 75);
  White('Asteroids destroyed: ' + inttostr(DestroyedRocks()), 25, 100);
  if MouseControls then White('Mouse look, W/S speed, A/D bank, click or SPACE to fire', 25, 125)
  else White('Steer: WASD, arrows or stick   Q/E: brake/boost   SPACE: fire', 25, 125);
  White('Nearest Object: ' + inttostr(trunc(Nearest)), 25, 150);
  White('Farthest Object: ' + inttostr(trunc(Farthest)), 25, 175);
  White('Speed: ' + inttostr(trunc(ViewShip.Speed)) + ' / 25', 25, 200);
  if Controller then White('Controller: connected', 25, 225) else White('Controller: none', 25, 225);
  if MouseControls then White('Input: Mouse look', 25, 250) else White('Input: Direct steering', 25, 250);
  if View.Cockpit then White('Camera: First person', 25, 275) else White('Camera: Chase', 25, 275);
  White('Press ENTER to randomize asteroids', 25, 300);
end;

procedure ClockLabel(Text: string; X: integer);
begin
  if RoundTicks() <= 1800 then LabelAt(Text, X, 125, 255, 220, 120)
  else White(Text, X, 125);
end;

procedure DrawHUD;
var X, Left, StatsX: integer;
begin
  SetFont(18);
  DrawCrosshair;
  DrawRadar;
  X := Width - 250;
  if X < 25 then X := 25;
  StatsX := X;
  if (not DebugHUD) and (Width >= 800) then StatsX := 265;
  LabelAt('MXVK Asteroids v1.0', StatsX, 25, 220, 60, 60);
  White('Score: ' + inttostr(ViewShip.Score), StatsX, 50);
  White('Lives: ' + inttostr(ViewShip.Lives), StatsX, 75);
  White('Asteroids: ' + inttostr(ActiveRocks()), StatsX, 100);
  Left := (RoundTicks() + 59) div 60;
  if Left mod 60 < 10 then
    ClockLabel('Time Left: 0' + inttostr(Left div 60) + ':0' + inttostr(Left mod 60), StatsX)
  else
    ClockLabel('Time Left: 0' + inttostr(Left div 60) + ':' + inttostr(Left mod 60), StatsX);
  White('[F1 for Debug]', X, 150);
  if InvertPitch then White('[Inverted] F2/Y', X, 175) else White('[Arcade] F2/Y', X, 175);
  White('[F3 for Console]', X, 200);
  if MouseControls then White('[Mouse Look] F5', X, 225) else White('[Steer] F5', X, 225);
  if View.Cockpit then White('[First Person] F7', X, 250) else White('[Chase View] F7', X, 250);
  if DebugHUD then DrawDebug;
end;

procedure DrawEnd;
var Middle: integer;
begin
  SetFont(32);
  ReadShip(ViewShip);
  Middle := Height div 2;
  if RoundMode() = Complete then
    CenterLabel('Mission complete', Middle - mxvk_text_height('Mission complete'), 255, 220, 120)
  else CenterLabel('Game over', Middle - mxvk_text_height('Game over'), 235, 60, 60);
  CenterLabel('Final Score: ' + inttostr(ViewShip.Score), Middle + 10, 255, 255, 255);
  CenterLabel('Press ENTER or FIRE to start over', Middle + mxvk_text_height('Final Score: 0') + 28, 255, 220, 120);
end;

function DrawFrame(Seconds: real): boolean;
begin
  Width := mxvk_width();
  Height := mxvk_height();
  FrameOK := true;
  FrameDelta := Clamp(Seconds - LastFrame, 0.0, 0.1);
  LastFrame := Seconds;
  if RoundMode() = Intro then DrawIntro
  else if RoundMode() = Playing then
  begin
    DrawScene(Seconds);
    DrawHUD;
  end
  else DrawEnd;
  result := FrameOK;
end;

end.
