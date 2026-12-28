program Asteroids;

uses SpaceRoxGame, SpaceRoxView;

const
  KeyEscape = 27;
  KeySpace = 32;
  KeyLeft = 1073741904;
  KeyRight = 1073741903;
  KeyUp = 1073741906;
  PadSouth = 0;
  PadStart = 6;
  AxisLeftX = 0;
  AxisLeftY = 1;
  AxisRightTrigger = 5;

var
  TurnLeft, TurnRight, Thrust, Fire, Restart, WasRestart, Quit: boolean;
  PadOpen, WasStart: boolean;
  PadCount, CenterFrames, RestX, RestY, RawX, RawY, I: integer;
  PreviousTicks, NowTicks, Pending, Elapsed, Status: integer;

procedure ReadControls;
var Count, Index: integer;
    Start: boolean;
begin
  Count := mxvk_gamepads();
  if Count <> PadCount then
  begin
    if PadOpen then mxvk_gamepad_close();
    PadOpen := false;
    PadCount := Count;
    RestX := 0;
    RestY := 0;
    CenterFrames := 0;
    WasStart := false;
    Index := 0;
    while (Index < Count) and (not PadOpen) do
    begin
      PadOpen := mxvk_gamepad_open(Index) <> 0;
      Index := Index + 1;
    end;
  end;

  Quit := false;
  if mxvk_key_down(KeyEscape) <> 0 then Quit := true;
  TurnLeft := mxvk_key_down(KeyLeft) <> 0;
  TurnRight := mxvk_key_down(KeyRight) <> 0;
  Thrust := mxvk_key_down(KeyUp) <> 0;
  Fire := mxvk_key_down(KeySpace) <> 0;
  Restart := Fire;
  if PadOpen then
  begin
    Start := mxvk_gamepad_button(PadStart) <> 0;
    if Start and (not WasStart) and (GamePhase() <> GameOver) then Quit := true;
    WasStart := Start;
    RawX := mxvk_gamepad_axis(AxisLeftX);
    RawY := mxvk_gamepad_axis(AxisLeftY);
    if (abs(RawX) < 8000) and (abs(RawY) < 8000) then
    begin
      CenterFrames := CenterFrames + 1;
      if CenterFrames >= 12 then
      begin
        RestX := RawX;
        RestY := RawY;
        CenterFrames := 12;
      end;
    end
    else CenterFrames := 0;
    TurnLeft := TurnLeft or (RawX - RestX < -16000) or (mxvk_gamepad_button(13) <> 0);
    TurnRight := TurnRight or (RawX - RestX > 16000) or (mxvk_gamepad_button(14) <> 0);
    Thrust := Thrust or (RawY - RestY < -12000) or (mxvk_gamepad_button(11) <> 0);
    Restart := Restart or Start or (mxvk_gamepad_button(PadSouth) <> 0);
    Fire := Fire or (mxvk_gamepad_button(PadSouth) <> 0) or
                   (mxvk_gamepad_axis(AxisRightTrigger) > 12000);
  end;
end;

begin
  if mxvk_open_window('Space Rox', 1280, 720, 0, 1) = 0 then
  begin
    writeln('Space Rox: could not open the MXVK window.');
    halt(1);
  end;
  PreviousTicks := mxvk_ticks();
  srand(PreviousTicks);
  ResetGame();
  if not InitView() then
  begin
    writeln('Space Rox: could not load the MXVK font or sprite assets from data/.');
    mxvk_close();
    halt(2);
  end;

  PreviousTicks := mxvk_ticks();
  Status := 0;
  while mxvk_running() <> 0 do
  begin
    NowTicks := mxvk_ticks();
    Elapsed := NowTicks - PreviousTicks;
    if Elapsed < 16 then
    begin
      mxvk_delay(16 - Elapsed);
      NowTicks := mxvk_ticks();
      Elapsed := NowTicks - PreviousTicks;
    end;
    PreviousTicks := NowTicks;
    { A fixed 60 Hz simulation with bounded catch-up after a stalled frame. }
    if Elapsed > 100 then Elapsed := 100;
    Pending := Pending + Elapsed * 60;
    ReadControls;
    if Quit then break;
    if (GamePhase() = GameOver) and Restart and (not WasRestart) then ResetGame();
    WasRestart := Restart;
    I := Pending div 1000;
    Pending := Pending mod 1000;
    while I > 0 do
    begin
      StepGame(TurnLeft, TurnRight, Thrust, Fire);
      I := I - 1;
    end;
    if not DrawFrame(Thrust) then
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
  mxvk_close();
  if Status <> 0 then writeln('Space Rox: MXVK could not render the frame.');
  halt(Status);
end.
