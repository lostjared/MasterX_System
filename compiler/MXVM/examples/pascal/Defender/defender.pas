program Defender;

uses DefenderWorld, DefenderView;

const
  KeyUp = 1073741906;
  KeyDown = 1073741905;
  KeyF4 = 1073741885;
  KeyF8 = 1073741889;

var
  Running, Thrusting, Boosting, Firing, Turning, TurnHeld, TurnPending, StartHeld, StartNow: boolean;
  PadReady, HasConsole: boolean;
  Previous, Now, StartAt, Elapsed, Carry, Key, Stage, Countdown, Status, Pads: integer;
  Music, ShootSound, RockSound, UfoSound, CrashSound, Takeoff: integer;
  Vertical, RollInput, Clock, FrameTime: real;
  ShipState: Craft;
  CommandLine: string;

function Pad(Button: integer): integer;
begin
  result := 0;
  if PadReady then result := mxvk_gamepad_button(Button);
end;

function Stick(Axis: integer): real;
var Value: integer;
begin
  result := 0.0;
  if not PadReady then exit;
  Value := mxvk_gamepad_axis(Axis);
  if Value > 8000 then result := (Value - 8000) / 24767.0;
  if Value < -8000 then result := (Value + 8000) / 24768.0;
end;

procedure RefreshPad;
var Connected, Index: integer;
begin
  Connected := mxvk_gamepads();
  if Connected = Pads then exit;
  Pads := Connected;
  mxvk_gamepad_close();
  PadReady := false;
  Index := 0;
  while (Index < Connected) and not PadReady do
  begin
    PadReady := mxvk_gamepad_open(Index) <> 0;
    Index := Index + 1;
  end;
end;

procedure PlaySound(Sample: integer);
begin
  if Sample >= 0 then mxvk_audio_play(Sample, 0, 0);
end;

procedure StartCountdown;
begin
  NewMission;
  ResetView;
  Stage := 1;
  StartAt := Now;
  TurnPending := false;
  Carry := 0;
end;

procedure ReadConsole;
begin
  if not HasConsole then exit;
  CommandLine := mxvk_console_line();
  if length(CommandLine) = 0 then exit;
  if mxvk_console_text_equal(CommandLine, 'restart') <> 0 then StartCountdown
  else if mxvk_console_text_equal(CommandLine, 'quit') <> 0 then Running := false
  else if mxvk_console_text_equal(CommandLine, 'crt') <> 0 then ToggleDisplay()
  else if mxvk_console_text_equal(CommandLine, 'fps') <> 0 then ToggleFPS()
  else if mxvk_console_text_equal(CommandLine, 'status') <> 0 then
  begin
    ReadCraft(ShipState);
    mxvk_console_print('Score ' + inttostr(ShipState.Score) + '  Level ' + inttostr(ShipState.Level));
  end
  else mxvk_console_print('Commands: restart, status, crt, fps, quit');
end;

procedure ReadFlightInput;
begin
  Vertical := mxvk_key_down(KeyUp) - mxvk_key_down(KeyDown);
  if mxvk_key_down(119) <> 0 then Vertical := 1.0;
  Vertical := Limit(Vertical - Stick(1) + Pad(11) - Pad(12), -1.0, 1.0);
  RollInput := mxvk_key_down(115) - mxvk_key_down(97) + mxvk_key_down(1073741903)
               - mxvk_key_down(1073741904) + Pad(10) - Pad(9);
  Thrusting := (mxvk_key_down(122) <> 0) or (Pad(0) <> 0) or (Stick(5) > 0.15);
  Boosting := (mxvk_key_down(100) <> 0) or (Pad(3) <> 0);
  Firing := (mxvk_key_down(32) <> 0) or (Pad(2) <> 0);
  Turning := (mxvk_key_down(120) <> 0) or (Pad(1) <> 0);
  if Turning and not TurnHeld then TurnPending := true;
  TurnHeld := Turning;
end;

begin
  if mxvk_open_window('Defender', 1280, 720, 0, 1) = 0 then halt(1);
  if not LoadView() then
  begin
    writeln('Defender could not load the data directory.');
    mxvk_close();
    halt(2);
  end;
  srand(mxvk_ticks());
  HasConsole := mxvk_console_attach_layout('./data/font.ttf', 17, 'defender> ', 0) <> 0;
  if HasConsole then mxvk_console_print('Commands: restart, status, crt, fps, quit');
  Music := -1; ShootSound := -1; RockSound := -1;
  UfoSound := -1; CrashSound := -1; Takeoff := -1;
  if mxvk_has_audio() <> 0 then
  begin
    Music := mxvk_audio_load('./data/background.ogg', 1);
    ShootSound := mxvk_audio_load('./data/shoot.wav', 0);
    RockSound := mxvk_audio_load('./data/asteroid.wav', 0);
    UfoSound := mxvk_audio_load('./data/ufo.wav', 0);
    CrashSound := mxvk_audio_load('./data/crash.wav', 0);
    Takeoff := mxvk_audio_load('./data/takeoff.wav', 0);
    if Music >= 0 then mxvk_audio_play(Music, 1, -1);
  end;
  NewMission();
  Running := true;
  Pads := -1;
  Previous := mxvk_ticks();
  StartAt := Previous;
  while Running and (mxvk_running() <> 0) do
  begin
    Now := mxvk_ticks();
    if Now - Previous < 16 then
    begin
      mxvk_delay(16 - (Now - Previous));
      Now := mxvk_ticks();
    end;
    Elapsed := Now - Previous;
    Previous := Now;
    if Elapsed > 100 then Elapsed := 100;
    FrameTime := Elapsed / 1000.0;
    RefreshPad;
    ReadConsole;
    if mxvk_console_visible() = 0 then
    begin
      Key := mxvk_key();
      if (Key = 27) or (Pad(4) <> 0) then Running := false;
      if Key = KeyF4 then ToggleFPS();
      if Key = KeyF8 then ToggleDisplay();
      StartNow := (Pad(0) <> 0) or (Pad(6) <> 0);
      if (Stage = 0) and ((Now - StartAt >= 4600) or (Key = 32) or (Key = 13) or
         (StartNow and not StartHeld)) then StartCountdown;
      if (Stage = 3) and ((Key = 13) or (Key = 32) or (StartNow and not StartHeld)) then StartCountdown;
      StartHeld := StartNow;
      if Stage = 1 then
      begin
        Countdown := 3 - (Now - StartAt) div 1000;
        if Now - StartAt >= 4000 then
        begin
          Stage := 2;
          writeln('Defender mission started.');
          PlaySound(Takeoff);
        end;
      end;
      if Stage = 2 then
      begin
        ReadFlightInput;
        Carry := Carry + Elapsed * 60;
        while Carry >= 1000 do
        begin
          Advance(Vertical, RollInput, Thrusting, Boosting, TurnPending, Firing);
          TurnPending := false;
          case FlightEvent() of
            1: PlaySound(ShootSound);
            2: PlaySound(RockSound);
            3: PlaySound(UfoSound);
            4: PlaySound(CrashSound);
          end;
          Carry := Carry - 1000;
        end;
        ReadCraft(ShipState);
        if ShipState.Lives = 0 then
        begin
          Stage := 3;
          Thrusting := false;
          Boosting := false;
        end;
      end;
    end
    else
    begin
      Carry := 0;
      TurnPending := false;
      Thrusting := false;
      Boosting := false;
    end;
    if not Running then break;
    Clock := (Now - StartAt) / 1000.0;
    if not Render(Stage, Countdown, Clock, FrameTime, Thrusting or Boosting) then
    begin
      Status := 3;
      break;
    end;
    if mxvk_present() < 0 then
    begin
      Status := 3;
      break;
    end;
  end;
  mxvk_gamepad_close();
  mxvk_close();
  halt(Status);
end.
