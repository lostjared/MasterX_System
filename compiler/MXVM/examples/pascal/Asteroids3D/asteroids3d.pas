program Asteroids3D;

uses AsteroidsFlight, AsteroidsRound, AsteroidsCamera, AsteroidsDisplay;

const
  KeyLeft = 1073741904;
  KeyRight = 1073741903;
  KeyUp = 1073741906;
  KeyDown = 1073741905;
  KeyF1 = 1073741882;
  KeyF2 = 1073741883;
  KeyF5 = 1073741886;
  KeyF7 = 1073741888;
  KeyF8 = 1073741889;

var
  InputRunning, Inverted, MouseLook, ConsoleReady, InputFire, Start, PadEast: boolean;
  WasStart, WasEast, PadOpen, PadSouth, PadWest, PadNorth: boolean;
  WasPadWest, WasPadNorth, Dragging: boolean;
  PadCount, Music, Cannon, Impact, Crash, BeforeHits, InputKey, Status, Previous, Now, Pending, Elapsed: integer;
  InputYaw, InputPitch, InputRoll, InputThrottle, LastX, LastY, InputX, InputY, StartSeconds: real;
  InputLine: string;
  KeyboardYaw, KeyboardPitch, KeyboardRoll: real;

function Held(Code: integer): integer;
begin
  result := mxvk_key_down(Code);
end;

function Pad(Button: integer): integer;
begin
  result := 0;
  if PadOpen then result := mxvk_gamepad_button(Button);
end;

function Axis(Code: integer): real;
var Raw: integer;
begin
  result := 0.0;
  if PadOpen then
  begin
    Raw := mxvk_gamepad_axis(Code);
    if Raw > 8000 then result := (Raw - 8000) / 24767.0;
    if Raw < -8000 then result := (Raw + 8000) / 24768.0;
  end;
end;

procedure BeginRound;
begin
  ResetRound;
  ResetCamera;
  MouseLook := false;
  Dragging := false;
  KeyboardYaw := 0.0;
  KeyboardPitch := 0.0;
  KeyboardRoll := 0.0;
  Pending := 0;
  if ConsoleReady then mxvk_console_log('Round started.');
end;

procedure ToggleMouseLook;
begin
  MouseLook := not MouseLook;
  Dragging := false;
  LastX := mxvk_mouse_x();
  LastY := mxvk_mouse_y();
end;

procedure UpdatePad;
var Count, I: integer;
begin
  Count := mxvk_gamepads();
  if Count <> PadCount then
  begin
    mxvk_gamepad_close();
    PadOpen := false;
    PadCount := Count;
    I := 0;
    while (I < Count) and (not PadOpen) do
    begin
      PadOpen := mxvk_gamepad_open(I) <> 0;
      I := I + 1;
    end;
  end;
end;

function Command(Name: string): boolean;
begin
  result := mxvk_console_text_equal(InputLine, Name) <> 0;
end;

procedure ShowCommands;
begin
  mxvk_console_print('Commands: status, intro, play, restart, debug, controls, input, camera, crt, about, quit');
end;

procedure ReadConsole;
var Info: Pilot;
begin
  if not ConsoleReady then exit;
  InputLine := mxvk_console_line();
  if length(InputLine) = 0 then exit;
  if Command('quit') or Command('exit') then InputRunning := false
  else if Command('intro') then StartIntro()
  else if Command('about') then mxvk_console_print('MXVK Asteroids v1.0')
  else if Command('status') then
  begin
    ReadShip(Info);
    mxvk_console_print('Score: ' + inttostr(Info.Score) + '  Lives: ' + inttostr(Info.Lives));
    mxvk_console_print('Asteroids: ' + inttostr(ActiveRocks()) + '  Time left: ' + inttostr(RoundTicks() div 60));
  end
  else if Command('restart') or (Command('play') and (RoundMode() <> Playing)) then
  begin
    if ReadyToPlay() then BeginRound else SkipIntro();
  end
  else if Command('play') then mxvk_console_print('Playing.')
  else if Command('debug') or Command('hud') then ToggleHUD()
  else if Command('input') then ToggleMouseLook
  else if Command('controls') or Command('invert') then Inverted := not Inverted
  else if Command('camera') then ToggleCamera()
  else if Command('crt') then
  begin
    if not ToggleCRT() then mxvk_console_print('Could not toggle the CRT shader.');
  end
  else ShowCommands;
end;

function Ramp(Value, Desired, Rate: real): real;
var StepSize: real;
begin
  if fabs(Desired) <= fabs(Value) then Rate := 8.0;
  StepSize := Rate * Elapsed / 1000.0;
  result := Value + Clamp(Desired - Value, -StepSize, StepSize);
end;

procedure ReadInput;
var PitchKey, MousePitch, YawKey, RollKey: real;
begin
  UpdatePad;
  InputKey := mxvk_key();
  PadSouth := Pad(0) <> 0;
  PadWest := Pad(2) <> 0;
  PadNorth := Pad(3) <> 0;
  if Pad(4) <> 0 then InputRunning := false;
  Start := (Held(32) <> 0) or (Held(13) <> 0) or PadSouth;
  PadEast := Pad(1) <> 0;
  if (Held(27) <> 0) or (InputKey = 27) then InputRunning := false;
  if InputKey = KeyF8 then if not ToggleCRT() then writeln('Asteroids 3D: CRT shader failed.');
  if RoundMode() = Intro then
  begin
    if (Start and not WasStart) or (InputKey = 13) or (InputKey = 32) then SkipIntro();
  end
  else if RoundMode() <> Playing then
  begin
    { Require a fresh Fire press so holding it through the last shot won't restart. }
    if (InputKey = 13) or (InputKey = 1073741912) or (Pad(6) <> 0) or
       ((PadSouth or (Held(32) <> 0) or (InputKey = 32)) and not WasStart) then
      StartIntro();
  end
  else
  begin
    if PadEast and not WasEast then BeginRound;
    if InputKey = 13 then RandomizeRocks();
    if (InputKey = KeyF1) or (PadWest and not WasPadWest) then ToggleHUD();
    if (InputKey = KeyF2) or (PadNorth and not WasPadNorth) then Inverted := not Inverted;
    if InputKey = KeyF5 then ToggleMouseLook;
    if InputKey = KeyF7 then ToggleCamera();
  end;
  WasStart := Start;
  WasEast := PadEast;
  WasPadWest := PadWest;
  WasPadNorth := PadNorth;

  if RoundMode() <> Playing then exit;
  PitchKey := 0.0;
  YawKey := Held(KeyLeft) - Held(KeyRight);
  RollKey := 0.0;
  if MouseLook then RollKey := Held(100) - Held(97)
  else
  begin
    YawKey := Clamp(YawKey + Held(97) - Held(100), -1.0, 1.0);
    PitchKey := Clamp(Held(KeyUp) - Held(KeyDown) + Held(119) - Held(115), -1.0, 1.0);
  end;
  KeyboardYaw := Ramp(KeyboardYaw, YawKey, 6.0);
  KeyboardRoll := Ramp(KeyboardRoll, RollKey, 6.0);
  KeyboardPitch := Ramp(KeyboardPitch, PitchKey, 6.0);
  InputYaw := KeyboardYaw + Pad(13) - Pad(14) - Axis(0);
  InputRoll := KeyboardRoll + Axis(2);
  InputPitch := KeyboardPitch - Axis(1) - Axis(3);
  InputThrottle := Held(101) - Held(113) + Pad(9) - Pad(10) + Pad(11) - Pad(12);
  InputFire := (Held(32) <> 0) or PadSouth or (Axis(5) > 0.0) or (mxvk_mouse_button_down(1) <> 0);
  if MouseLook then
  begin
    InputX := mxvk_mouse_x();
    InputY := mxvk_mouse_y();
    MousePitch := LastY - InputY;
    if Inverted then MousePitch := -MousePitch;
    MouseSteer(LastX - InputX, MousePitch);
    LastX := InputX;
    LastY := InputY;
    InputThrottle := InputThrottle + Held(119) - Held(115);
  end
  else if mxvk_mouse_button_down(1) <> 0 then
  begin
    { Drag from the press point like a thumbstick. Hold still to fire straight. }
    InputX := mxvk_mouse_x();
    InputY := mxvk_mouse_y();
    if not Dragging then
    begin
      LastX := InputX;
      LastY := InputY;
      Dragging := true;
    end;
    InputYaw := InputYaw + (LastX - InputX) / 140.0;
    InputPitch := InputPitch + (LastY - InputY) / 140.0;
  end
  else Dragging := false;
  if Inverted then InputPitch := -InputPitch;
  InputYaw := Clamp(InputYaw, -1.0, 1.0);
  InputPitch := Clamp(InputPitch, -1.0, 1.0);
  InputRoll := Clamp(InputRoll, -1.0, 1.0);
  InputThrottle := Clamp(InputThrottle, -1.0, 1.0);
end;

begin
  if mxvk_open_window('Asteroids 3D', 1280, 720, 0, 1) = 0 then
  begin
    writeln('Asteroids 3D: could not open the MXVK window.');
    halt(1);
  end;
  srand(mxvk_ticks());
  if not InitDisplay() then
  begin
    writeln('Asteroids 3D: could not load the display assets from data/.');
    mxvk_close();
    halt(2);
  end;

  ConsoleReady := mxvk_console_attach_layout('./data/font.ttf', 17, 'asteroids> ', 0) <> 0;
  if ConsoleReady then ShowCommands;
  Music := -1;
  Cannon := -1;
  Crash := -1;
  Impact := -1;
  if mxvk_has_audio() <> 0 then
  begin
    Music := mxvk_audio_load('./data/music.ogg', 1);
    Crash := mxvk_audio_load('./data/crash.wav', 0);
    Impact := mxvk_audio_load('./data/asteroid.wav', 0);
    Cannon := mxvk_audio_load('./data/cannon.wav', 0);
    if Music >= 0 then mxvk_audio_play(Music, 1, -1);
  end;

  StartIntro();
  PadCount := -1;
  InputRunning := true;
  Previous := mxvk_ticks();
  StartSeconds := Previous / 1000.0;
  Status := 0;
  while InputRunning and (mxvk_running() <> 0) do
  begin
    Now := mxvk_ticks();
    Elapsed := Now - Previous;
    if Elapsed < 16 then
    begin
      mxvk_delay(16 - Elapsed);
      Now := mxvk_ticks();
      Elapsed := Now - Previous;
    end;
    Previous := Now;
    if Elapsed > 100 then Elapsed := 100;
    Pending := Pending + Elapsed * 60;
    if (RoundMode() = Intro) and ReadyToPlay() then BeginRound;
    ReadConsole;
    if mxvk_console_visible() = 0 then
    begin
      ReadInput;
      while (RoundMode() <> Intro) and (Pending >= 1000) do
      begin
        BeforeHits := DestroyedRocks();
        StepRound(InputYaw, InputPitch, InputRoll, InputThrottle, InputFire);
        if ShotFired() and (Cannon >= 0) then mxvk_audio_play(Cannon, 0, 0);
        if Crashed() and (Crash >= 0) then mxvk_audio_play(Crash, 0, 0);
        if (DestroyedRocks() > BeforeHits) and (Impact >= 0) then mxvk_audio_play(Impact, 0, 0);
        Pending := Pending - 1000;
      end;
    end;
    Pending := Pending mod 1000;
    if not InputRunning then break;
    SetControls(Inverted, MouseLook, PadOpen);
    if (not DrawFrame(Now / 1000.0 - StartSeconds)) or (mxvk_present() < 0) then
    begin
      writeln('Asteroids 3D: frame rendering failed.');
      Status := 3;
      break;
    end;
  end;
  mxvk_gamepad_close();
  mxvk_close();
  halt(Status);
end.
