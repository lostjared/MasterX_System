program Pong;

uses PongBoard, PongView;

const
  KeyUp = 1073741906;
  KeyDown = 1073741905;
  KeyPageUp = 1073741899;
  KeyPageDown = 1073741902;

var
  Running, PadReady, Dragging, WasReset, WasView, WasWire: boolean;
  Key, Previous, Current, Elapsed, Status, Ping, Pads: integer;
  PreviousX, PreviousY, Delta: real;
  State: MatchState;

procedure RefreshPad;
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
end;

function Button(Index: integer): integer;
begin
  result := 0;
  if PadReady then result := mxvk_gamepad_button(Index);
end;

function Axis(Index: integer): real;
var Value: integer;
begin
  result := 0.0;
  if not PadReady then exit;
  Value := mxvk_gamepad_axis(Index);
  if Index >= 4 then
  begin
    if Value > 8000 then result := Value / 32767.0;
    exit;
  end;
  if Value > 8000 then result := (Value - 8000) / 24767.0;
  if Value < -8000 then result := (Value + 8000) / 24768.0;
end;

procedure HandlePointer;
var X, Y, PitchChange, YawChange, PaddleY: real; Held: boolean;
begin
  X := mxvk_mouse_x();
  Y := mxvk_mouse_y();
  Held := (mxvk_mouse_button_down(1) <> 0) or (mxvk_mouse_button_down(3) <> 0);
  if (X <> PreviousX) or (Y <> PreviousY) then
  begin
    if Held and Dragging then
    begin
      PitchChange := (Y - PreviousY) * 0.5;
      YawChange := (X - PreviousX) * 0.5;
      DragView(PitchChange, YawChange);
    end
    else if not Held and (mxvk_height() > 0) then
    begin
      PaddleY := 1.0 - 2.0 * Y / mxvk_height();
      PositionPlayer(PaddleY);
    end;
  end;
  PreviousX := X;
  PreviousY := Y;
  Dragging := Held;
end;

procedure HandleInput;
var Reset, View, Wire: boolean;
begin
  RefreshPad;
  Reset := Button(6) <> 0;
  View := Button(0) <> 0;
  Wire := Button(2) <> 0;
  if Reset and not WasReset then begin ResetMatch; ResetBursts; end;
  if View and not WasView then ResetView(true);
  if Wire and not WasWire then ToggleWireframe;
  WasReset := Reset;
  WasView := View;
  WasWire := Wire;
  Key := mxvk_key();
  case Key of
    27: Running := false;
    13: ResetView(true);
    32: ToggleWireframe;
    113: ResetView(false);
    114: begin ResetMatch; ResetBursts; end;
  end;
  if Button(4) <> 0 then Running := false;
  HandlePointer;
  MovePlayer((mxvk_key_down(KeyUp) - mxvk_key_down(KeyDown) +
              Button(11) - Button(12) - Axis(1)) * 2.0 * Delta);
  RotateView((mxvk_key_down(100) - mxvk_key_down(97) + Axis(2)) * 50.0 * Delta,
             (mxvk_key_down(119) - mxvk_key_down(115) - Axis(3)) * 50.0 * Delta,
             (mxvk_key_down(KeyPageDown) - mxvk_key_down(KeyPageUp) +
              Button(9) - Button(10) + Axis(4) - Axis(5)) * 3.0 * Delta -
              mxvk_mouse_wheel_y() * 0.5);
end;

begin
  if mxvk_open_window('MXVM Pong', 1280, 720, 0, 1) = 0 then halt(1);
  srand(mxvk_ticks());
  if not LoadView() then
  begin
    writeln('Pong could not initialize the display. Check the data directory.');
    mxvk_close();
    halt(2);
  end;
  Ping := -1;
  if mxvk_has_audio() <> 0 then Ping := mxvk_audio_load('./data/ping.wav', 0);
  ResetMatch;
  Pads := -1;
  Running := true;
  Previous := mxvk_ticks();
  PreviousX := mxvk_mouse_x();
  PreviousY := mxvk_mouse_y();
  while Running and (mxvk_running() <> 0) do
  begin
    Current := mxvk_ticks();
    Elapsed := Current - Previous;
    Previous := Current;
    if Elapsed < 0 then Elapsed := 0;
    if Elapsed > 100 then Elapsed := 100;
    Delta := Elapsed / 1000.0;
    HandleInput;
    if not Running then break;
    StepMatch(Delta);
    ReadMatch(State);
    if (State.HitSide <> 0) and (Ping >= 0) then mxvk_audio_play(Ping, 0, 0);
    if not DrawView(Delta, PadReady) then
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
