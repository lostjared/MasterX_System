program Breakout3D;

uses BreakoutBoard, BreakoutDisplay;

const
  KeyLeft = 1073741904;
  KeyRight = 1073741903;
  KeyPageUp = 1073741899;
  KeyPageDown = 1073741902;

var
  Board: BoardState;
  Pads, LastPad, PadState: integer;
  PadReady, Running, MouseHeld: boolean;
  Previous, Current, Elapsed, Key, Click, Status: integer;
  Music, Ping, Pop, Die: integer;
  Delta, MouseStart, MousePosition: real;

function Pad(Button: integer): integer;
begin
  result := 0;
  if PadReady then result := mxvk_gamepad_button(Button);
end;

function Axis(Index: integer): real;
var Value: integer;
begin
  result := 0.0;
  if not PadReady then exit;
  Value := mxvk_gamepad_axis(Index);
  if Value < -8000 then result := Value / 32768.0;
  if Value > 8000 then result := Value / 32767.0;
end;

procedure RefreshGamepad;
var Count, Index: integer;
begin
  Count := mxvk_gamepads();
  if Count = Pads then exit;
  Pads := Count;
  mxvk_gamepad_close();
  PadReady := false;
  Index := 0;
  while (Index < Count) and not PadReady do
  begin
    PadReady := mxvk_gamepad_open(Index) <> 0;
    Index := Index + 1;
  end;
  LastPad := 0;
end;

function PadPressed(Button: integer): boolean;
var Mask, I: integer;
begin
  Mask := 1;
  for I := 1 to Button do Mask := Mask * 2;
  result := (PadState div Mask mod 2 = 1) and (LastPad div Mask mod 2 = 0);
end;

function Held(Code: integer): integer;
begin
  result := mxvk_key_down(Code);
end;

procedure StartRound;
begin
  ResetBoard;
  ShuffleBricks;
end;

procedure HandleInput;
var StartPressed, PointerDown: boolean;
    Index: integer;
    Horizontal, PitchInput, YawInput, ZoomInput: real;
begin
  RefreshGamepad;
  PadState := 0;
  for Index := 6 downto 0 do PadState := PadState * 2 + Pad(Index);
  Key := mxvk_key();
  Click := mxvk_mouse_button();
  StartPressed := (Key = 13) or (Key = 32) or PadPressed(0) or PadPressed(6);
  if Key = 27 then
  begin
    Running := false;
    exit;
  end;

  ReadBoard(Board);
  if Board.Screen = IntroScreen then
  begin
    if StartPressed or (Click = 1) then StartRound;
    exit;
  end;
  if Board.Screen = EndScreen then
  begin
    if (Key = 13) or PadPressed(0) or PadPressed(6) then ShowIntro;
    exit;
  end;
  if (Key = 8) or PadPressed(4) then
  begin
    ShowIntro;
    exit;
  end;
  if (Key = 114) or PadPressed(1) then StartRound;

  if StartPressed or (Click = 1) then LaunchBall;
  if (Key >= 49) and (Key <= 51) then PresetView(Key - 48);
  Horizontal := Axis(0) + Pad(14) - Pad(13);
  if (Held(KeyLeft) <> 0) or (Held(104) <> 0) then Horizontal := Horizontal - 1.0;
  if (Held(KeyRight) <> 0) or (Held(108) <> 0) then Horizontal := Horizontal + 1.0;
  MovePaddle(Horizontal * 5.0 * Delta);

  PointerDown := mxvk_mouse_button_down(1) <> 0;
  if PointerDown and (mxvk_width() > 0) then
  begin
    MousePosition := mxvk_mouse_x();
    if not MouseHeld then MouseStart := MousePosition;
    if (MousePosition <= MouseStart - 2.0) or (MousePosition >= MouseStart + 2.0) then
      PositionPaddle(BoardLeft + (BoardRight - BoardLeft) * MousePosition / mxvk_width());
  end;
  MouseHeld := PointerDown;

  PitchInput := Axis(3) + Held(115) - Held(119);
  YawInput := Axis(2) + Held(100) - Held(97);
  ZoomInput := Held(KeyPageUp) - Held(KeyPageDown) + Pad(10) - Pad(9);
  AdjustView(PitchInput, YawInput, ZoomInput, Delta);
  if (Held(113) <> 0) or PadPressed(3) then ResetView;
end;

procedure PlaySample(Sample: integer);
begin
  if Sample >= 0 then mxvk_audio_play(Sample, 0, 0);
end;

begin
  if mxvk_open_window('MXVK 3D Breakout', 1280, 720, 0, 1) = 0 then halt(1);
  srand(mxvk_ticks());
  if not LoadDisplay() then
  begin
    writeln('Breakout 3D could not load the data directory.');
    mxvk_close();
    halt(2);
  end;
  Music := -1;
  Ping := -1;
  Pop := -1;
  Die := -1;
  if mxvk_has_audio() <> 0 then
  begin
    Music := mxvk_audio_load('./data/breakout.ogg', 1);
    Ping := mxvk_audio_load('./data/ping.wav', 0);
    Pop := mxvk_audio_load('./data/pop.wav', 0);
    Die := mxvk_audio_load('./data/die.wav', 0);
    if Music >= 0 then mxvk_audio_play(Music, 1, -1);
  end;

  ShowIntro;
  Pads := -1;
  Running := true;
  Previous := mxvk_ticks();
  while Running and (mxvk_running() <> 0) do
  begin
    Current := mxvk_ticks();
    Elapsed := Current - Previous;
    Previous := Current;
    if Elapsed < 0 then Elapsed := 0;
    if Elapsed > 50 then Elapsed := 50;
    Delta := Elapsed / 1000.0;
    HandleInput;
    LastPad := PadState;
    if not Running then break;
    StepBoard(Delta);
    case BoardEvent() of
      PaddleHit: PlaySample(Ping);
      BrickHit: PlaySample(Pop);
      BallLost: PlaySample(Die);
    end;
    if not DrawBoard(Delta) then
    begin
      Status := 3;
      break;
    end;
    if mxvk_present() < 0 then
    begin
      Status := 4;
      break;
    end;
  end;
  mxvk_gamepad_close();
  mxvk_close();
  halt(Status);
end.
