program LostMasterPiece2;
uses LostBoard, LostView;

var
  Game: BoardState;
  Screen, Key, Previous, Now, Delta, Elapsed, Status: integer;
  Held, PreviousButton, StartX, StartY, LastTap, PadCount: integer;
  Running, Pad: boolean;

procedure SwitchTo(Value: integer);
begin
  Screen := Value;
  Elapsed := 0;
  if Screen = Playing then
  begin
    NewGame(Game);
    ResetCamera;
  end;
end;

function PadKey: integer;
var Count: integer;
begin
  result := 0;
  Count := mxvk_gamepads();
  if Count <> PadCount then
  begin
    mxvk_gamepad_close();
    PadCount := Count;
    Pad := false;
    if Count > 0 then Pad := mxvk_gamepad_open(0) <> 0;
  end;
  if not Pad then exit;
  if mxvk_gamepad_button(11) <> 0 then result := 1073741906;
  if mxvk_gamepad_button(12) <> 0 then result := 1073741905;
  if mxvk_gamepad_button(13) <> 0 then result := 1073741904;
  if mxvk_gamepad_button(14) <> 0 then result := 1073741903;
  if (mxvk_gamepad_button(0) <> 0) or (mxvk_gamepad_button(6) <> 0) then result := 13;
  if mxvk_gamepad_button(1) <> 0 then result := 32;
  if mxvk_gamepad_button(4) <> 0 then result := 27;
end;

procedure PointerInput;
var Down, DX, DY: integer;
begin
  Down := mxvk_mouse_button_down(1);
  if (Down <> 0) and (Held = 0) then
  begin
    StartX := trunc(mxvk_mouse_x());
    StartY := trunc(mxvk_mouse_y());
  end;
  if (Down = 0) and (Held <> 0) then
  begin
    DX := trunc(mxvk_mouse_x()) - StartX;
    DY := trunc(mxvk_mouse_y()) - StartY;
    if Screen <> Playing then Key := 13
    else if (abs(DX) > 25) and (abs(DX) > abs(DY)) then
    begin
      if DX < 0 then Key := 1073741904 else Key := 1073741903;
    end
    else if DY < -25 then Key := 1073741906
    else if DY > 25 then Key := 32
    else if Now - LastTap < 250 then
    begin
      Key := 13;
      LastTap := -1000;
    end
    else LastTap := Now;
  end;
  Held := Down;
end;

procedure Input;
var Button: integer;
begin
  Key := mxvk_key();
  Button := PadKey();
  if (Button <> 0) and (Button <> PreviousButton) then Key := Button;
  PreviousButton := Button;
  PointerInput;
  if Key = 27 then
  begin
    if Screen = Playing then SwitchTo(Title) else Running := false;
    exit;
  end;
  case Screen of
    Intro: if (Elapsed >= 2250) or (Key <> 0) then SwitchTo(Title);
    Title: if Key <> 0 then SwitchTo(Playing);
    Playing:
      begin
        AdjustCamera(Key);
        Control(Game, Key);
        UpdateBoard(Game, Delta);
        if Game.Over then SwitchTo(Finished);
      end;
    Finished: if Key = 13 then SwitchTo(Intro);
  end;
end;

begin
  if mxvk_open_window('LostMasterPiece2', 1280, 720, 0, 1) = 0 then halt(1);
  if not LoadView() then
  begin
    writeln('LostMasterPiece2 could not load its data directory.');
    mxvk_close();
    halt(2);
  end;
  Previous := mxvk_ticks();
  srand(Previous);
  LastTap := -1000;
  SwitchTo(Intro);
  Running := true;
  while Running and (mxvk_running() <> 0) do
  begin
    Now := mxvk_ticks();
    Delta := Now - Previous;
    Previous := Now;
    if Delta < 0 then Delta := 0;
    if Delta > 100 then Delta := 100;
    Elapsed := Elapsed + Delta;
    Input;
    if not Running then break;
    if not DrawGame(Game, Screen, Elapsed, Now) then
    begin
      writeln('LostMasterPiece2 draw failed for effect ', Game.Effect);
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
