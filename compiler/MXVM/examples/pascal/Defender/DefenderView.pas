unit DefenderView;

interface

uses DefenderWorld;

function LoadView: boolean;
procedure ResetView;
procedure ToggleDisplay;
procedure ToggleFPS;
function Render(Stage, CountLeft: integer; Clock, FrameTime: real; Engine: boolean): boolean;

implementation

var
  ShipModel, StarField, FlameModel, IntroArt, Rain, Pixel, Dot, Bullet: integer;
  Rocks: array[0..4] of integer;
  Saucers: array[0..23] of integer;
  Explosions: array[0..BurstCount - 1] of integer;
  Player: Craft;
  ScreenW, ScreenH, FontSize: integer;
  CameraX, TargetX, Zoom, CurrentTime: real;
  FrameOK, CRT, FPS: boolean;

function Sprite3D(Name, Fragment: string): integer;
begin
  result := mxvk_sprite3d_load(Name, './data/sprite3d.vert.spv', Fragment);
  if result > 0 then mxvk_sprite3d_depth(result, 1, 0);
end;

function Model(Name, Shader, Manifest: string; Blend, Normalize: integer): integer;
begin
  result := mxvk_model_load_ex('./data/' + Name + '.obj', './data/' + Shader + '.vert.spv',
        './data/' + Shader + '.frag.spv', './data/' + Manifest + '.tex', './data/', Blend, Normalize);
end;

procedure ToggleDisplay;
begin
  if CRT then
  begin
    mxvk_post_clear();
    CRT := false;
  end
  else if mxvk_post_shader('./data/crt.frag.spv') <> 0 then
  begin
    mxvk_post_params(0.0, 3.0, 0.5, 0.002);
    mxvk_post_time(1);
    CRT := true;
  end;
end;

procedure ToggleFPS;
begin
  FPS := not FPS;
end;

function LoadView: boolean;
var I: integer;
begin
  result := false;
  mxvk_clear_color(0, 0, 3, 255);
  IntroArt := mxvk_sprite_load('./data/intro.png', './data/sprite.vert.spv', './data/intro.frag.spv');
  Rain := mxvk_sprite_load('./data/rain.png', './data/sprite.vert.spv', './data/rain.frag.spv');
  Pixel := mxvk_sprite_create(1, 1, './data/sprite.vert.spv', './data/tint.frag.spv');
  if (IntroArt = 0) or (Rain = 0) or (Pixel = 0) then exit;
  if mxvk_sprite_fill(Pixel, 255, 255, 255, 255) = 0 then exit;
  ShipModel := Model('starship', 'model', 'starship', 0, 1);
  StarField := Model('stars', 'stars', 'stars', 1, 0);
  FlameModel := Model('flame', 'flame', 'stars', 1, 0);
  Dot := Sprite3D('./data/white.png', './data/sprite3d.frag.spv');
  Bullet := Sprite3D('./data/particle_projectile.png', './data/sprite3d.frag.spv');
  if (ShipModel = 0) or (StarField = 0) or (FlameModel = 0) or (Dot = 0) or (Bullet = 0) then exit;
  for I := 0 to 4 do
  begin
    Rocks[I] := Model('asteroid', 'model', 'rock', 0, 1);
    if Rocks[I] = 0 then exit;
  end;
  for I := 0 to BurstCount - 1 do
  begin
    Explosions[I] := Model('explosion', 'explosion', 'explosion', 1, 0);
    if Explosions[I] = 0 then exit;
  end;
  for I := 0 to 7 do
  begin
    Saucers[I] := Sprite3D('./data/ufo_lights_0' + inttostr(I) + '.png', './data/saucer.frag.spv');
    Saucers[I + 8] := Sprite3D('./data/ufox' + inttostr(I + 1) + '.png', './data/alien.frag.spv');
    Saucers[I + 16] := Sprite3D('./data/alien' + inttostr(I + 1) + '.png', './data/alien.frag.spv');
    if (Saucers[I] = 0) or (Saucers[I + 8] = 0) or (Saucers[I + 16] = 0) then exit;
  end;
  ToggleDisplay;
  result := true;
end;

procedure ResetView;
begin
  CameraX := 0.0;
  TargetX := 0.0;
end;

procedure TextSize(Size: integer);
begin
  if FontSize = Size then exit;
  if mxvk_font('./data/font.ttf', Size) = 0 then begin writeln('Defender: mxvk_font failed'); FrameOK := false; end
  else FontSize := Size;
end;

procedure LabelAt(Text: string; X, Y, R, G, B: integer);
begin
  if mxvk_text(Text, X, Y, R, G, B, 255) = 0 then begin writeln('Defender: mxvk_text failed'); FrameOK := false; end;
end;

procedure Center(Text: string; Y, R, G, B: integer);
begin
  LabelAt(Text, (ScreenW - mxvk_text_width(Text)) div 2, Y, R, G, B);
end;

procedure Rect(X, Y, W, H, R, G, B, A: integer);
begin
  if mxvk_sprite_params(Pixel, R / 255.0, G / 255.0, B / 255.0, A / 255.0) = 0 then begin writeln('Defender: mxvk_sprite_params failed'); FrameOK := false; end;
  if mxvk_sprite_draw(Pixel, X, Y, W, H) = 0 then begin writeln('Defender: mxvk_sprite_draw failed'); FrameOK := false; end;
end;

procedure DrawIntro;
var Fade: real;
begin
  Fade := Limit(1.0 - CurrentTime / 4.6, 0.0, 1.0);
  mxvk_sprite_params(IntroArt, CurrentTime, 0.0, 0.0, Fade);
  if mxvk_sprite_draw(IntroArt, 0, 0, ScreenW, ScreenH) = 0 then begin writeln('Defender: mxvk_sprite_draw failed'); FrameOK := false; end;
  mxvk_sprite_params(Rain, CurrentTime, 0.0, 0.0, Fade);
  if mxvk_sprite_draw(Rain, 0, 0, ScreenW, ScreenH) = 0 then begin writeln('Defender: mxvk_sprite_draw failed'); FrameOK := false; end;
  TextSize(24);
  LabelAt('Press Enter', 24, ScreenH - 52, 255, 230, 80);
end;

function NearX(Position: real): real;
begin
  result := CameraX + WrapX(Position - CameraX);
end;

procedure UpdateView(Dt: real; Thrusting: boolean);
var Half, Difference, Edge, Aim, Top: real;
begin
  Zoom := ScreenH / (2.0 * 26.0 * 0.466307658);
  Half := ScreenW / (2.0 * Zoom);
  Top := 1.6 + (ScreenH * 0.5 - 154.0) / Zoom;
  SetCeiling(Top);
  Edge := Half * 0.68;
  Difference := WrapX(Player.X - TargetX);
  if Difference > Edge then TargetX := WrapX(Player.X - Edge);
  if Difference < -Edge then TargetX := WrapX(Player.X + Edge);
  if Thrusting then
  begin
    Aim := WrapX(Player.X + Player.Facing * Half * 0.18 - TargetX);
    TargetX := WrapX(TargetX + Aim * 0.04);
  end;
  Difference := WrapX(TargetX - CameraX);
  CameraX := WrapX(CameraX + Difference * (1.0 - exp(-Dt * 10.0)));
  if mxvk_camera(CameraX, 1.6, 26.0, CameraX, 1.6, 0.0, 50.0, 0.1, 200.0) = 0 then begin writeln('Defender: mxvk_camera failed'); FrameOK := false; end;
end;

procedure DrawMesh(Handle: integer; PX, PY, PZ, RX, RY, RZ, Size, Param: real);
begin
  if mxvk_model_params(Handle, CameraX, 1.6, 26.0, Param) = 0 then begin writeln('Defender: mxvk_model_params failed'); FrameOK := false; end;
  if mxvk_model_draw(Handle, PX, PY, PZ, RX, RY, RZ, Size) = 0 then begin writeln('Defender: mxvk_model_draw failed'); FrameOK := false; end;
end;

procedure Billboard(Handle: integer; X, Y, Z, W, H, Angle: real; R, G, B, A: integer);
begin
  if mxvk_sprite3d_draw(Handle, X, Y, Z, W, H, Angle, R, G, B, A) = 0 then begin writeln('Defender: mxvk_sprite3d_draw failed'); FrameOK := false; end;
end;

procedure DrawTerrain;
var I, First: integer;
    X, Y, NextY, DY, Span, Angle: real;
begin
  First := trunc(CameraX / 8.0) - 8;
  for I := First to First + 16 do
  begin
    X := I * 8.0;
    Y := TerrainHeight(X);
    NextY := TerrainHeight(X + 8.0);
    DY := NextY - Y;
    Span := sqrt(64.0 + DY * DY);
    Angle := atan(DY / 8.0);
    Billboard(Dot, X + 4.0, (Y + NextY) * 0.5, 0.0, Span, 0.07, Angle, 46, 219, 102, 235);
  end;
end;

procedure DrawScene(Engine: boolean; Stage: integer);
var I, Frame, SpriteIndex: integer;
    Face, Bank, ScrollX, Size, Age, ParticleSeed: real;
    Body: Enemy;
    Shot: Beam;
    Blast: Burst;
begin
  DrawMesh(StarField, CameraX, 1.6, 26.0, 0.0, 0.0, 0.0, 1.0, CurrentTime);
  Face := -Player.Facing * 1.57079632679;
  Bank := Limit(-Player.VY * 0.0349, -0.384, 0.384);
  if Engine then Bank := Bank - Player.Facing * 0.122;
  ScrollX := NearX(Player.X);
  if (Stage <> 3) and ((Stage = 1) or (Player.Shield mod 12 < 8)) then
  begin
    DrawMesh(ShipModel, ScrollX, Player.Y, 0.0, Bank, Face, Player.Roll, 1.65, 0.0);
    if Engine or (fabs(Player.VX) > 2.0) then
      DrawMesh(FlameModel, ScrollX, Player.Y, 0.0, Bank, Face, Player.Roll, 3.495763, CurrentTime);
  end;
  DrawTerrain;
  if Stage = 1 then exit;
  for I := 0 to EnemyCount - 1 do
    if ReadEnemy(I, Body) then
    begin
      ScrollX := NearX(Body.X);
      if Body.Kind = 3 then
        DrawMesh(Rocks[I - UFOCount], ScrollX, Body.Y, Body.Z, Body.Phase * 0.8,
                 Body.Phase * 1.25, Body.Phase * 0.62, Body.Size, 0.0)
      else
      begin
        Frame := trunc(CurrentTime * 12.0 + Body.Phase);
        Frame := Frame mod 8;
        SpriteIndex := Body.Kind * 8 + Frame;
        Size := Body.Size * (1.0 + sin(Body.Phase * 1.7) * 0.045);
        Billboard(Saucers[SpriteIndex], ScrollX, Body.Y, Body.Z, Size, Size, 0.0, 249, 252, 255, 255);
      end;
    end;
  for I := 0 to ShotCount - 1 do
    if ReadBeam(I, Shot) then
    begin
      ScrollX := NearX(Shot.X);
      Billboard(Bullet, ScrollX, Shot.Y, 0.0, 7.4, 0.52, 0.0, 255, 244, 110, 255);
    end;
  for I := 0 to BurstCount - 1 do
    if ReadBurst(I, Blast) then
    begin
      ScrollX := NearX(Blast.X);
      Age := (240 - Blast.Life) / 60.0;
      ParticleSeed := Blast.Seed;
      if mxvk_model_params(Explosions[I], Age, ParticleSeed, 0.0, 0.0) = 0 then begin writeln('Defender: mxvk_model_params failed'); FrameOK := false; end;
      if mxvk_model_draw(Explosions[I], ScrollX, Blast.Y, Blast.Z, 0.0, 0.0, 0.0, 0.48) = 0 then begin writeln('Defender: mxvk_model_draw failed'); FrameOK := false; end;
    end;
end;

procedure Scanner(Stage: integer);
var X, W, Y, H, I, SX, SY: integer;
    DX: real;
    Body: Enemy;
    Shot: Beam;
begin
  W := ScreenW * 54 div 100;
  X := (ScreenW - W) div 2;
  Y := 42; H := 104;
  Rect(X, Y, W, H, 2, 19, 12, 230);
  Rect(X, Y, W, 2, 52, 233, 136, 220);
  Rect(X, Y + H - 2, W, 2, 52, 233, 136, 220);
  Rect(X, Y, 2, H, 52, 233, 136, 220);
  Rect(X + W - 2, Y, 2, H, 52, 233, 136, 220);
  Rect(ScreenW div 2 - trunc(ScreenW / (2.0 * Zoom) * W / 160.0),
       Y + 3, trunc(ScreenW / Zoom * W / 160.0), H - 6, 24, 93, 52, 85);
  if Stage <> 1 then
  begin
    for I := 0 to EnemyCount - 1 do
      if ReadEnemy(I, Body) then
      begin
        DX := WrapX(Body.X - CameraX);
        SX := ScreenW div 2 + trunc(DX / 160.0 * W);
        SY := Y + H div 2 - trunc(Body.Y * H / 23.0);
        if Body.Kind = 3 then Rect(SX - 2, SY - 2, 5, 5, 195, 166, 117, 255)
        else Rect(SX - 2, SY - 2, 5, 4, 255, 98, 96, 255);
      end;
    for I := 0 to ShotCount - 1 do
      if ReadBeam(I, Shot) then
      begin
        SX := ScreenW div 2 + trunc(WrapX(Shot.X - CameraX) / 160.0 * W);
        SY := Y + H div 2 - trunc(Shot.Y * H / 23.0);
        Rect(SX, SY, 3, 1, 255, 225, 100, 220);
      end;
  end;
  SX := ScreenW div 2 + trunc(WrapX(Player.X - CameraX) / 160.0 * W);
  SY := Y + H div 2 - trunc(Player.Y * H / 23.0);
  Rect(SX - 4, SY - 2, 9, 5, 70, 255, 148, 255);
end;

function Render(Stage, CountLeft: integer; Clock, FrameTime: real; Engine: boolean): boolean;
begin
  CurrentTime := Clock;
  ScreenW := mxvk_width();
  ScreenH := mxvk_height();
  FrameOK := true;
  if Stage = 0 then DrawIntro
  else
  begin
    ReadCraft(Player);
    UpdateView(FrameTime, Engine);
    DrawScene(Engine, Stage);
    Scanner(Stage);
    if Stage = 1 then
    begin
      TextSize(48);
      case CountLeft of
        3: Center('3', ScreenH div 2 - 100, 255, 240, 96);
        2: Center('2', ScreenH div 2 - 100, 255, 240, 96);
        1: Center('1', ScreenH div 2 - 100, 255, 240, 96);
      else
        Center('LAUNCH', ScreenH div 2 - 100, 255, 240, 96);
      end;
    end;
    if Stage = 2 then
    begin
      TextSize(24);
      LabelAt('SCORE ' + inttostr(Player.Score), 24, 10, 255, 231, 115);
      Center('LEVEL ' + inttostr(Player.Level), 10, 176, 245, 192);
      LabelAt('LIVES ' + inttostr(Player.Lives), ScreenW - 150, 48, 255, 231, 115);
    end;
    if Stage = 3 then
    begin
      TextSize(32);
      Center('GAME OVER', ScreenH div 2 - 58, 255, 82, 84);
      Center('Final score ' + inttostr(Player.Score), ScreenH div 2 - 24, 255, 231, 115);
      Center('Press Enter to restart', ScreenH div 2 + 10, 255, 237, 156);
    end;
  end;
  if FPS and (Stage = 2) and (FrameTime > 0.0) then
  begin
    LabelAt('FPS ' + inttostr(trunc(1.0 / FrameTime)), 24, 43, 190, 230, 220);
  end;
  result := FrameOK;
end;

end.
