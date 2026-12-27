unit BreakoutDisplay;

interface

uses BreakoutBoard;

function LoadDisplay: boolean;
procedure ShuffleBricks;
procedure ResetView;
procedure AdjustView(PitchInput, YawInput, ZoomInput, Delta: real);
procedure PresetView(Index: integer);
function DrawBoard(Delta: real): boolean;

implementation

const
  Radians = 0.0174532925199433;

var
  IntroBack, GameBack, IntroCube, Paddle, Ball: integer;
  BrickModels: array[0..BrickCount - 1] of integer;
  BrickOrder: array[0..BrickCount - 1] of integer;
  Pitch, Yaw, Zoom, Clock, IntroAngle: real;
  Width, Height: integer;
  FrameOK: boolean;

function LoadModel(Geometry, Texture: string): integer;
begin
  result := mxvk_model_load_ex('./data/' + Geometry + '.obj', './data/model.vert.spv',
                               './data/model.frag.spv', './data/' + Texture + '.tex', './data/', 0, 0);
end;

function LoadBackground(Manifest: string): integer;
begin
  result := mxvk_model_load_ex('./data/screen.obj', './data/model.vert.spv',
                               './data/background.frag.spv', './data/' + Manifest + '.tex', './data/', 0, 0);
end;

function LoadDisplay: boolean;
var I: integer;
begin
  result := false;
  mxvk_clear_color(0, 0, 0, 255);
  if mxvk_font('./data/font.ttf', 24) = 0 then exit;
  if mxvk_camera(0.0, 0.0, 10.0, 0.0, 0.0, 0.0, 10.0, 0.1, 100.0) = 0 then exit;
  IntroBack := LoadBackground('intro_back');
  GameBack := LoadBackground('game_back');
  IntroCube := LoadModel('cube', 'intro');
  Paddle := LoadModel('brick', 'paddle');
  Ball := LoadModel('better_sphere', 'moon');
  if (IntroBack = 0) or (GameBack = 0) or (IntroCube = 0) or (Paddle = 0) or (Ball = 0) then exit;

  { The Vulkan bridge queues one transform per model handle. }
  for I := 0 to BrickCount - 1 do
  begin
    BrickModels[I] := LoadModel('brick', 'block' + inttostr(rand() mod 4));
    if BrickModels[I] = 0 then exit;
    BrickOrder[I] := I;
  end;
  ResetView;
  result := true;
end;

procedure ShuffleBricks;
var I, J, Swap: integer;
begin
  for I := BrickCount - 1 downto 1 do
  begin
    J := rand() mod (I + 1);
    Swap := BrickOrder[I];
    BrickOrder[I] := BrickOrder[J];
    BrickOrder[J] := Swap;
  end;
end;

procedure ResetView;
begin
  Pitch := 0.0;
  Yaw := 0.0;
  Zoom := 0.8;
end;

procedure AdjustView(PitchInput, YawInput, ZoomInput, Delta: real);
begin
  Pitch := Pitch + PitchInput * 50.0 * Delta;
  Yaw := Yaw + YawInput * 50.0 * Delta;
  if Pitch >= 360.0 then Pitch := Pitch - 360.0;
  if Pitch <= -360.0 then Pitch := Pitch + 360.0;
  if Yaw >= 360.0 then Yaw := Yaw - 360.0;
  if Yaw <= -360.0 then Yaw := Yaw + 360.0;
  Zoom := Clamp(Zoom + ZoomInput * 0.8 * Delta, 0.45, 1.6);
end;

procedure PresetView(Index: integer);
begin
  case Index of
    1: begin Pitch := -33.4; Yaw := -18.4; end;
    2: begin Pitch := -21.4; Yaw := 31.15; end;
    3: begin Pitch := -47.25; Yaw := 0.85; end;
  end;
end;

procedure DrawModel(Handle: integer; X, Y, Angle, Scale, BoardWidthScale: real);
begin
  if mxvk_model_params(Handle, Pitch * Radians, Yaw * Radians, Zoom, BoardWidthScale) = 0 then FrameOK := false;
  if mxvk_model_draw(Handle, X, Y, 0.0, Angle * Radians, 0.0, 0.0, Scale) = 0 then FrameOK := false;
end;

procedure TextAt(Text: string; X, Y: integer);
begin
  if mxvk_text(Text, X, Y, 255, 255, 255, 255) = 0 then FrameOK := false;
end;

procedure CenterText(Text: string; Y: integer);
begin
  TextAt(Text, (Width - mxvk_text_width(Text)) div 2, Y);
end;

function DrawBoard(Delta: real): boolean;
var Board: BoardState;
    Brick: BrickState;
    Back, I: integer;
    Caption: string;
    PaddlePositionY: real;
begin
  ReadBoard(Board);
  Width := mxvk_width();
  Height := mxvk_height();
  result := true;
  if (Width <= 0) or (Height <= 0) then exit;
  FrameOK := true;
  Clock := Clock + Delta;
  if Board.Screen = IntroScreen then Back := IntroBack else Back := GameBack;
  if mxvk_model_params(Back, Clock, 0.0, 0.0, -1.0) = 0 then FrameOK := false;
  if mxvk_model_draw(Back, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0) = 0 then FrameOK := false;
  if Board.Screen = IntroScreen then
  begin
    IntroAngle := IntroAngle + Delta * 50.0;
    if IntroAngle >= 360.0 then IntroAngle := IntroAngle - 360.0;
    DrawModel(IntroCube, 0.0, 0.0, IntroAngle, 1.0, 0.0);
    TextAt('Press Enter or Tap to Start', 25, 25);
  end
  else
  begin
    PaddlePositionY := PaddleY;
    DrawModel(Paddle, Board.PaddleX, PaddlePositionY, Board.PaddleAngle, 1.0, 2.0);
    DrawModel(Ball, Board.BallX, Board.BallY, Board.BallAngle, 0.025, 1.0);
    for I := 0 to BrickCount - 1 do
    begin
      ReadBrick(I, Brick);
      if Brick.Visible then DrawModel(BrickModels[BrickOrder[I]], Brick.X, Brick.Y, Brick.Angle, 1.0, 1.0);
    end;
    if Board.Screen = EndScreen then
    begin
      Caption := 'Game Over - Press Enter to Restart';
      CenterText(Caption, (Height - mxvk_text_height(Caption)) div 2);
    end
    else
    begin
      CenterText('Score: ' + inttostr(Board.Score), 0);
      TextAt('Tries: ' + inttostr(3 - Board.Misses), 25, 0);
    end;
  end;
  result := FrameOK;
end;

end.
