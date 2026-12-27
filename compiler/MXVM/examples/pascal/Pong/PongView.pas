unit PongView;

interface

uses PongBoard;

function LoadView: boolean;
procedure ResetView(ResetZoom: boolean);
procedure ResetBursts;
procedure DragView(PitchChange, YawChange: real);
procedure RotateView(PitchChange, YawChange, ZoomChange: real);
procedure ToggleWireframe;
function DrawView(Delta: real; PadReady: boolean): boolean;

implementation

const
  BurstCount = 4;
  BurstDuration = 0.4;

type
  Burst = record
    Age, X, Y, Seed: real;
  end;

var
  Player, Opponent, Ball, WirePlayer, WireOpponent, WireBall, Stars, NextBurst: integer;
  BurstModels: array[0..BurstCount - 1] of integer;
  Bursts: array[0..BurstCount - 1] of Burst;
  Pitch, Yaw, CameraZ, Clock, FpsTime, Fps: real;
  Frames: integer;
  FrameOK, Wireframe: boolean;

function OpenModel(Mesh, Shader, Texture: string; Blend: integer): integer;
begin
  result := mxvk_model_load_ex('./data/' + Mesh + '.obj',
    './data/' + Shader + '.vert.spv', './data/' + Shader + '.frag.spv',
    './data/' + Texture + '.tex', './data/', Blend, 0);
end;

procedure ResetView(ResetZoom: boolean);
begin
  Pitch := 0.0;
  Yaw := 0.0;
  if ResetZoom then CameraZ := 5.0;
end;

procedure ResetBursts;
var I: integer;
begin
  for I := 0 to BurstCount - 1 do Bursts[I].Age := 1.0;
  NextBurst := 0;
end;

function LoadView: boolean;
var I: integer;
begin
  result := false;
  mxvk_clear_color(0, 0, 0, 255);
  if mxvk_font('./data/font.ttf', 24) = 0 then exit;
  Player := OpenModel('paddle', 'model', 'paddle', 0);
  Opponent := OpenModel('paddle', 'model', 'paddle', 0);
  Ball := OpenModel('better_sphere', 'model', 'ball', 0);
  WirePlayer := OpenModel('paddle_wire', 'model', 'paddle', 0);
  WireOpponent := OpenModel('paddle_wire', 'model', 'paddle', 0);
  WireBall := OpenModel('better_sphere_wire', 'model', 'ball', 0);
  Stars := OpenModel('stars', 'stars', 'star', 1);
  if (Player = 0) or (Opponent = 0) or (Ball = 0) or (Stars = 0) then exit;
  if (WirePlayer = 0) or (WireOpponent = 0) or (WireBall = 0) then exit;
  for I := 0 to BurstCount - 1 do
  begin
    BurstModels[I] := OpenModel('burst', 'burst', 'ball', 1);
    if BurstModels[I] = 0 then exit;
  end;
  ResetView(true);
  ResetBursts;
  result := true;
end;

procedure DragView(PitchChange, YawChange: real);
begin
  Pitch := Limit(Pitch + PitchChange, -89.0, 89.0);
  Yaw := Yaw + YawChange;
end;

procedure RotateView(PitchChange, YawChange, ZoomChange: real);
begin
  Pitch := Pitch + PitchChange;
  Yaw := Yaw + YawChange;
  if Yaw >= 360.0 then Yaw := Yaw - 360.0;
  if Yaw <= -360.0 then Yaw := Yaw + 360.0;
  CameraZ := Limit(CameraZ + ZoomChange, 1.0, 20.0);
end;

procedure ToggleWireframe;
begin
  Wireframe := not Wireframe;
end;

procedure DrawObject(Handle, WireHandle: integer; X, Y, RX, RY, RZ: real; Kind: integer);
begin
  if Wireframe then
  begin
    Handle := WireHandle;
    Kind := Kind + 4;
  end;
  if mxvk_model_params(Handle, Pitch * Radians, Yaw * Radians, 0.0, Kind) = 0 then FrameOK := false;
  if mxvk_model_draw(Handle, X, Y, 0.0, RX, RY, RZ, 1.0) = 0 then FrameOK := false;
end;

function AngleOf(Y, X: real): real;
begin
  result := 0.0;
  if X <> 0.0 then result := atan(Y / X);
  if X < 0.0 then
  begin
    if Y < 0.0 then result := result - 3.141592653589793
    else result := result + 3.141592653589793;
  end;
  if X = 0.0 then
  begin
    if Y > 0.0 then result := 1.570796326794897;
    if Y < 0.0 then result := -1.570796326794897;
  end;
end;

procedure DrawBall(var State: MatchState);
var X, Y, Z, W, RX, RY, RZ, SinY: real;
begin
  X := State.RollX;
  Y := State.RollY;
  Z := State.RollZ;
  W := State.RollW;
  { Convert the orientation to the MXVK bridge's X * Y * Z rotation order. }
  SinY := Limit(2.0 * (X * Z + W * Y), -1.0, 1.0);
  RY := asin(SinY);
  if fabs(SinY) > 0.9999999 then
  begin
    RX := AngleOf(2.0 * (W * X + Y * Z), 1.0 - 2.0 * (X * X + Z * Z));
    RZ := 0.0;
  end
  else
  begin
    RX := AngleOf(2.0 * (W * X - Y * Z), 1.0 - 2.0 * (X * X + Y * Y));
    RZ := AngleOf(2.0 * (W * Z - X * Y), 1.0 - 2.0 * (Y * Y + Z * Z));
  end;
  DrawObject(Ball, WireBall, State.BallX, State.BallY, RX, RY, RZ, 3);
end;

procedure DrawBursts(Delta: real; Side: integer; Y: real);
var I, Handle, Seed: integer;
begin
  if Side <> 0 then
  begin
    Bursts[NextBurst].Age := 0.0;
    Bursts[NextBurst].Y := Y;
    Bursts[NextBurst].X := PaddleCenter - PaddleHalfWidth;
    Seed := rand() mod 97 + 1;
    Bursts[NextBurst].Seed := -Seed;
    if Side = 1 then
    begin
      Bursts[NextBurst].X := -Bursts[NextBurst].X;
      Bursts[NextBurst].Seed := -Bursts[NextBurst].Seed;
    end;
    NextBurst := (NextBurst + 1) mod BurstCount;
  end;
  for I := 0 to BurstCount - 1 do
  begin
    if Bursts[I].Age < BurstDuration then
    begin
      Bursts[I].Age := Bursts[I].Age + Delta;
      Handle := BurstModels[I];
      if mxvk_model_params(Handle, Pitch * Radians, Yaw * Radians,
                           Bursts[I].Age, Bursts[I].Seed) = 0 then FrameOK := false;
      { The billboard shader uses the scale slot for the viewport height. }
      if mxvk_model_draw(Handle, Bursts[I].X, Bursts[I].Y, 0.0,
                         0.0, 0.0, 0.0, mxvk_height()) = 0 then FrameOK := false;
    end;
  end;
end;

procedure LabelAt(Value: string; Y, B: integer);
begin
  if mxvk_text(Value, 50, Y, 255, 255, B, 255) = 0 then FrameOK := false;
end;

function DrawView(Delta: real; PadReady: boolean): boolean;
var
  State: MatchState;
  Tenths: integer;
  Aspect, Distance, Width, Height: real;
  Mode, Controller: string;
begin
  result := true;
  Width := mxvk_width();
  Height := mxvk_height();
  if (Width <= 0.0) or (Height <= 0.0) then exit;
  Clock := Clock + Delta;
  Aspect := Width / Height;
  Distance := CameraZ;
  if Aspect < 1.35 then Distance := CameraZ * 1.35 / Aspect;
  FrameOK := mxvk_camera(0.0, 0.0, Distance, 0.0, 0.0, 0.0, 35.0, 0.1, 100.0) <> 0;
  ReadMatch(State);
  if mxvk_model_params(Stars, Pitch * Radians, Yaw * Radians, Clock, Height) = 0 then FrameOK := false;
  if mxvk_model_draw(Stars, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0) = 0 then FrameOK := false;
  DrawObject(Player, WirePlayer, State.LeftX, State.LeftY, 0.0, -State.LeftSpin * Radians, 0.0, 1);
  DrawObject(Opponent, WireOpponent, State.RightX, State.RightY, 0.0, -State.RightSpin * Radians, 0.0, 2);
  DrawBall(State);
  DrawBursts(Delta, State.HitSide, State.ImpactY);

  FpsTime := FpsTime + Delta;
  Frames := Frames + 1;
  if FpsTime >= 0.2 then
  begin
    Fps := Frames / FpsTime;
    FpsTime := 0.0;
    Frames := 0;
  end;
  Mode := 'SOLID';
  if Wireframe then Mode := 'WIREFRAME';
  Controller := 'None';
  if PadReady then Controller := 'Connected';
  LabelAt('MXVM Pong', 50, 255);
  LabelAt('Player 1: ' + inttostr(State.LeftScore) + ' : Player 2: ' + inttostr(State.RightScore), 80, 0);
  Tenths := trunc(Fps * 10.0 + 0.5);
  LabelAt('FPS: ' + inttostr(Tenths div 10) + '.' + inttostr(Tenths mod 10) +
          ' | Mode: ' + Mode, 110, 255);
  LabelAt('Controller: ' + Controller, 140, 255);
  result := FrameOK;
end;

end.
