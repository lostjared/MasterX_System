unit SpaceRoxView;

interface

uses SpaceRoxGame;

const
  StarsPerLayer = 480;
  StarCount = 3 * StarsPerLayer;
  CornerAngle = 0.7853981633974483;

type
  Star = record
    X, Y, Speed, Size, Brightness, PhaseOffset, Twinkle: real;
    R, G, B: real;
  end;

var
  Stars: array[0..StarCount - 1] of Star;
  HullX, HullY: array[0..14] of real;
  RockX, RockY: array[0..RockCorners - 1] of real;

function InitView: boolean;
function DrawFrame(Thrust: boolean): boolean;

implementation

var
  Pixel, ScreenWidth, ScreenHeight, FontSize, LineSize: integer;
  ScaleX, ScaleY, Scale: real;
  DrawOK, ShipOverheated: boolean;
  Phase, PhaseTime: integer;
  CountdownDigit: string;
  ShipX, ShipY, ShipAngle: real;
  ShipHeat, ShipExplosion, ViewLives, ViewScore: integer;

procedure InitStars;
var I, Layer, Tint: integer;
begin
  for I := 0 to StarCount - 1 do
  begin
    Layer := I div StarsPerLayer;
    Stars[I].X := rand() mod GameWidth;
    Stars[I].Y := rand() mod GameHeight;
    Stars[I].Speed := 0.15 + Layer * 0.3 + (rand() mod (40 + Layer * 70)) / 100.0;
    Stars[I].Size := 0.8 + Layer * 0.5 + (rand() mod (12 + Layer * 6)) / 20.0;
    Stars[I].Brightness := 0.25 + Layer * 0.2 + (rand() mod (45 - Layer * 5)) / 100.0;
    Stars[I].PhaseOffset := (rand() mod 628) / 100.0;
    Stars[I].Twinkle := 0.4 + Layer * 0.4 + (rand() mod (150 + Layer * 100)) / 100.0;
    Tint := rand() mod 100;
    Stars[I].R := 1.0;
    Stars[I].G := 1.0;
    Stars[I].B := 1.0;
    if Tint < 35 then Stars[I].R := 0.9
    else if Tint < 55 then
    begin
      Stars[I].R := 0.6;
      Stars[I].G := 0.8;
    end
    else if Tint < 70 then Stars[I].B := 0.75
    else if Tint < 82 then
    begin
      Stars[I].G := 0.7;
      Stars[I].B := 0.35;
    end
    else if Tint < 90 then
    begin
      Stars[I].G := 0.4;
      Stars[I].B := 0.25;
    end;
  end;
end;

function UpdateFont(Height: integer): boolean;
var Size: integer;
begin
  result := false;
  Size := trunc(Height / 24.0);
  if Size < 12 then Size := 12;
  if Size <> FontSize then
  begin
    if mxvk_font('data/font.ttf', Size) = 0 then exit;
    FontSize := Size;
  end;
  result := true;
end;

function InitView: boolean;
begin
  result := false;
  if mxvk_clear_color(0, 0, 0, 255) = 0 then exit;
  if not UpdateFont(mxvk_height()) then exit;
  Pixel := mxvk_sprite_create(2, 2, 'data/sprite_vert.spv', 'data/space_rox.frag.spv');
  if Pixel = 0 then exit;
  if mxvk_sprite_fill(Pixel, 255, 255, 255, 255) = 0 then exit;
  InitStars;
  result := true;
end;

procedure Color(R, G, B, A: real);
begin
  if mxvk_sprite_params(Pixel, R, G, B, A) = 0 then DrawOK := false;
end;

procedure Rect(X, Y, W, H: real);
var Width, Height: integer;
begin
  Width := trunc(W * ScaleX);
  Height := trunc(H * ScaleY);
  if Width < 1 then Width := 1;
  if Height < 1 then Height := 1;
  if mxvk_sprite_draw(Pixel, trunc(X * ScaleX), trunc(Y * ScaleY), Width, Height) = 0 then
    DrawOK := false;
end;

procedure Line(X0, Y0, X1, Y1: real);
var AX, AY, BX, BY, DX, DY, SX, SY, Error, Twice: integer;
begin
  AX := trunc(X0 * ScaleX);
  AY := trunc(Y0 * ScaleY);
  BX := trunc(X1 * ScaleX);
  BY := trunc(Y1 * ScaleY);
  DX := abs(BX - AX);
  DY := abs(BY - AY);
  SX := 1;
  SY := 1;
  if BX < AX then SX := -1;
  if BY < AY then SY := -1;
  Error := DX - DY;
  while true do
  begin
    if (AX >= 0) and (AX < ScreenWidth) and (AY >= 0) and (AY < ScreenHeight) then
      if mxvk_sprite_draw(Pixel, AX, AY, LineSize, LineSize) = 0 then DrawOK := false;
    if (AX = BX) and (AY = BY) then exit;
    Twice := Error * 2;
    if Twice > -DY then
    begin
      Error := Error - DY;
      AX := AX + SX;
    end;
    if Twice < DX then
    begin
      Error := Error + DX;
      AY := AY + SY;
    end;
  end;
end;

procedure DrawStars;
var I, Size: integer;
    Drift, Bright: real;
begin
  Drift := 1.0;
  if Phase = Countdown then Drift := 0.3;
  if Phase = Launch then Drift := 0.5;
  if Phase = GameOver then Drift := 0.2;
  for I := 0 to StarCount - 1 do
  begin
    Stars[I].Y := Stars[I].Y + Stars[I].Speed * Drift;
    if Stars[I].Y >= GameHeight then
    begin
      Stars[I].Y := Stars[I].Y - GameHeight;
      Stars[I].X := rand() mod GameWidth;
    end;
    Stars[I].PhaseOffset := Stars[I].PhaseOffset + Stars[I].Twinkle * 0.016;
    if Stars[I].PhaseOffset > 6.2831853 then
      Stars[I].PhaseOffset := Stars[I].PhaseOffset - 6.2831853;
    Bright := Stars[I].Brightness * (0.7 + 0.3 * sin(Stars[I].PhaseOffset));
    Size := trunc(Stars[I].Size * Scale);
    if Size < 1 then Size := 1;
    { A negative alpha selects radial falloff in the sprite shader. }
    Color(Stars[I].R, Stars[I].G, Stars[I].B, 0.0 - Bright * 0.65);
    if mxvk_sprite_draw(Pixel, trunc(Stars[I].X * ScaleX), trunc(Stars[I].Y * ScaleY),
                        Size, Size) = 0 then DrawOK := false;
  end;
end;

procedure HullPoint(Index, LX, LY: integer; X, Y, C, S: real);
begin
  HullX[Index] := X + LX * C - LY * S;
  HullY[Index] := Y + LX * S + LY * C;
end;

procedure HullLine(A, B: integer);
begin
  Line(HullX[A], HullY[A], HullX[B], HullY[B]);
end;

procedure DrawShip(Y: real; Thrust: boolean);
var X, C, S, Heat: real;
begin
  if ShipExplosion > 0 then exit;
  X := ShipX;
  C := cos(ShipAngle);
  S := sin(ShipAngle);
  HullPoint(0, 0, -15, X, Y, C, S);
  HullPoint(1, -12, 8, X, Y, C, S);
  HullPoint(2, 12, 8, X, Y, C, S);
  HullPoint(3, -8, 12, X, Y, C, S);
  HullPoint(4, 8, 12, X, Y, C, S);
  HullPoint(5, 0, 10, X, Y, C, S);
  HullPoint(6, -6, 2, X, Y, C, S);
  HullPoint(7, 6, 2, X, Y, C, S);
  HullPoint(8, -3, -8, X, Y, C, S);
  HullPoint(9, 3, -8, X, Y, C, S);
  HullPoint(10, 0, -5, X, Y, C, S);

  Heat := 1.0 - (ShipHeat - 120) / 64.0;
  if ShipOverheated then Color(1.0, 0.0, 0.0, 1.0)
  else if ShipHeat > 120 then Color(1.0, Heat, 0.0, 1.0)
  else Color(1.0, 1.0, 1.0, 1.0);
  HullLine(0, 1); HullLine(0, 2); HullLine(1, 2);
  HullLine(1, 3); HullLine(2, 4); HullLine(3, 5); HullLine(4, 5);
  if ShipOverheated then Color(0.78, 0.0, 0.0, 1.0)
  else if ShipHeat > 120 then Color(0.78, Heat * 0.78, 0.0, 1.0)
  else Color(0.78, 0.78, 0.78, 1.0);
  HullLine(0, 6); HullLine(0, 7); HullLine(6, 7);
  HullLine(6, 1); HullLine(7, 2);
  if ShipOverheated then Color(0.0, 0.5, 0.5, 1.0)
  else Color(0.0, 1.0, 1.0, 1.0);
  HullLine(8, 9); HullLine(8, 10); HullLine(9, 10);
  Color(0.59, 0.59, 0.59, 1.0);
  HullLine(10, 5);
  if Thrust then
  begin
    HullPoint(11, -6, 18, X, Y, C, S);
    HullPoint(12, 0, 22, X, Y, C, S);
    HullPoint(13, 6, 18, X, Y, C, S);
    HullPoint(14, 0, 20, X, Y, C, S);
    Color(1.0, 0.39, 0.0, 1.0);
    HullLine(3, 11); HullLine(5, 12); HullLine(4, 13);
    Color(1.0, 1.0, 0.0, 1.0);
    HullLine(5, 14);
  end;
end;

procedure DrawRocks;
var I, J, Next: integer;
    X, Y, Rotation, Angle, Radius: real;
begin
  for I := 0 to RockCount - 1 do
  begin
    Radius := GetRockRadius(I);
    if Radius > 0.0 then
    begin
      X := GetRockX(I);
      Y := GetRockY(I);
      Rotation := GetRockAngle(I);
      for J := 0 to RockCorners - 1 do
      begin
        Angle := Rotation + J * CornerAngle;
        Radius := CornerRadius(I, J);
        RockX[J] := cos(Angle) * Radius;
        RockY[J] := sin(Angle) * Radius;
      end;
      for J := 0 to RockCorners - 1 do
      begin
        Next := (J + 1) mod RockCorners;
        Color(1.0, 1.0, 1.0, 1.0);
        Line(X + RockX[J], Y + RockY[J], X + RockX[Next], Y + RockY[Next]);
        Color(0.59, 0.59, 0.59, 1.0);
        Line(X + 0.6 * RockX[J], Y + 0.6 * RockY[J],
             X + 0.6 * RockX[Next], Y + 0.6 * RockY[Next]);
        if J mod 2 = 0 then
        begin
          Color(0.39, 0.39, 0.39, 1.0);
          Line(X + RockX[J], Y + RockY[J], X + 0.6 * RockX[J], Y + 0.6 * RockY[J]);
          Color(0.71, 0.71, 0.71, 1.0);
          Line(X + RockX[J], Y + RockY[J], X + 0.6 * RockX[Next], Y + 0.6 * RockY[Next]);
        end;
      end;
    end;
  end;
end;

procedure DrawEffects;
var I, Life: integer;
    X, Y, VX, VY: real;
begin
  Color(1.0, 1.0, 0.0, 1.0);
  for I := 0 to ShotCount - 1 do
  begin
    if GetShotLife(I) > 0 then
    begin
      X := GetShotX(I);
      Y := GetShotY(I);
      VX := GetShotVX(I);
      VY := GetShotVY(I);
      Line(X, Y, X - VX * 0.5, Y - VY * 0.5);
    end;
  end;
  for I := 0 to ParticleCount - 1 do
  begin
    Life := GetParticleLife(I);
    if Life > 0 then
    begin
      if Life > 35 then Color(1.0, 1.0, 1.0, 1.0)
      else if Life > 25 then Color(1.0, 1.0, 0.0, 1.0)
      else if Life > 10 then Color(1.0, 0.5, 0.0, 1.0)
      else Color(1.0, 0.0, 0.0, 1.0);
      Rect(GetParticleX(I), GetParticleY(I), 2.0, 2.0);
    end;
  end;
end;

procedure LabelAt(Message: string; X, Y, R, G, B: integer);
begin
  if mxvk_text(Message, X, Y, R, G, B, 255) = 0 then DrawOK := false;
end;

procedure CenterLabel(Message: string; Y: real; R, G, B: integer);
var Width: integer;
begin
  Width := mxvk_text_width(Message);
  if mxvk_text(Message, (ScreenWidth - Width) div 2, trunc(Y * ScaleY), R, G, B, 255) = 0 then
    DrawOK := false;
end;

procedure DrawCountdown;
var Left, Top, Width, Height: real;
begin
  if PhaseTime < 180 then
  begin
    CountdownDigit := inttostr(3 - PhaseTime div 60);
    Width := mxvk_text_width(CountdownDigit) / ScaleX + 30.0;
    Height := mxvk_text_height(CountdownDigit) / ScaleY + 30.0;
    Left := (GameWidth - Width) / 2.0;
    Top := 180.0 - Height / 2.0;
    if (PhaseTime div 10) mod 2 = 1 then
    begin
      Color(1.0, 1.0, 0.0, 0.5);
      Rect(Left, Top, Width, 3.0);
      Rect(Left, Top + Height - 3.0, Width, 3.0);
      Rect(Left, Top, 3.0, Height);
      Rect(Left + Width - 3.0, Top, 3.0, Height);
    end;
    CenterLabel(CountdownDigit, 165.0, 255, 255, 0);
  end
  else CenterLabel('LAUNCH!', 165.0, 0, 255, 0);
  CenterLabel('PREPARE FOR MISSION', 215.0, 255, 255, 255);
  CenterLabel('Lives: ' + inttostr(ViewLives), 244.0, 255, 255, 255);
  CenterLabel('Score: ' + inttostr(ViewScore), 273.0, 255, 255, 255);
end;

procedure DrawLaunch;
var Y, TrailY: real;
    I: integer;
begin
  if PhaseTime > 15 then DrawRocks;
  Y := ShipY;
  if PhaseTime < 30 then
  begin
    Y := GameHeight - PhaseTime * (GameHeight - ShipY) / 30.0;
    Color(1.0, 0.39, 0.0, 1.0);
    for I := 0 to 11 do
    begin
      TrailY := Y + 15.0 + I * 2.0;
      if TrailY < GameHeight then Rect(ShipX + rand() mod 8 - 4, TrailY, 2.0, 2.0);
    end;
  end;
  DrawShip(Y, PhaseTime < 30);
  if PhaseTime >= 30 then CenterLabel('MISSION START!', 145.0, 0, 255, 255);
end;

function DrawFrame(Thrust: boolean): boolean;
begin
  result := false;
  ScreenWidth := mxvk_width();
  ScreenHeight := mxvk_height();
  if (ScreenWidth <= 0) or (ScreenHeight <= 0) then
  begin
    result := true;
    exit;
  end;
  ScaleX := ScreenWidth / 640.0;
  ScaleY := ScreenHeight / 360.0;
  Scale := ScaleX;
  if ScaleY < Scale then Scale := ScaleY;
  LineSize := trunc(1.5 * Scale);
  if LineSize < 1 then LineSize := 1;
  if not UpdateFont(ScreenHeight) then exit;

  Phase := GamePhase();
  PhaseTime := GamePhaseTime();
  DrawOK := true;
  ShipX := GetShipX();
  ShipY := GetShipY();
  ShipAngle := GetShipAngle();
  ShipHeat := GetShipHeat();
  ShipExplosion := GetShipExplosion();
  ViewLives := GetShipLives();
  ViewScore := GetShipScore();
  ShipOverheated := GetShipOverheated();
  DrawStars;
  case Phase of
    Countdown: DrawCountdown;
    Launch: DrawLaunch;
    Playing:
      begin
        DrawShip(ShipY, Thrust);
        DrawRocks;
        DrawEffects;
        LabelAt('Score: ' + inttostr(ViewScore), trunc(10.0 * ScaleX), trunc(10.0 * ScaleY), 255, 255, 255);
        LabelAt('Lives: ' + inttostr(ViewLives), trunc(10.0 * ScaleX), trunc(30.0 * ScaleY), 255, 255, 255);
      end;
    GameOver:
      begin
        CenterLabel('GAME OVER', 130.0, 255, 0, 0);
        CenterLabel('Final Score: ' + inttostr(ViewScore), 165.0, 255, 255, 255);
        CenterLabel('Press SPACE to begin', 195.0, 255, 255, 0);
      end;
  end;
  result := DrawOK;
end;

end.
