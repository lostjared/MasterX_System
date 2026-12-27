program Tetris3D;

uses TetrisBoard, TetrisView;

const
  KeyLeft = 1073741904;
  KeyRight = 1073741903;
  KeyUp = 1073741906;
  KeyDown = 1073741905;
  KeyPageUp = 1073741899;
  KeyPageDown = 1073741902;
  Letters = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789';

var
  Screen, Selection, Key, Previous, Current, Elapsed, IntroStarted, Music, Best: integer;
  PadCount, Buttons, OldButtons, RepeatClock, LastDirection, Direction: integer;
  Entry, BestName, NameDisplay: string;
  Letter: integer;
  IntroTime, Delta, Tilt, Turn, Roll, Zoom: real;
  Running, PadReady: boolean;
  SaveData: array[0..11] of integer;

procedure ReadScore;
var F: pointer;
    Count, Index, Code: integer;
begin
  F := fopen('tetris-score.dat', 'rb');
  if F = nil then exit;
  Count := fread(SaveData, 8, 12, F);
  fclose(F);
  if (Count <> 12) or (SaveData[0] < 0) or (SaveData[1] < 1) or (SaveData[1] > 10) then exit;
  BestName := '';
  for Index := 0 to SaveData[1] - 1 do
  begin
    Code := SaveData[Index + 2];
    if (Code < 1) or (Code > 36) then exit;
    BestName := BestName + copy(Letters, Code, 1);
  end;
  Best := SaveData[0];
  SetBestScore(BestName, Best);
end;

procedure SaveScore;
var F: pointer;
    Index, CharacterIndex: integer;
begin
  Best := BoardScore();
  BestName := Entry;
  if length(BestName) = 0 then BestName := 'PLAYER';
  SaveData[0] := Best;
  SaveData[1] := length(BestName);
  for Index := 0 to 9 do
  begin
    SaveData[Index + 2] := 0;
    if Index < length(BestName) then
      for CharacterIndex := 1 to 36 do
        if copy(Letters, CharacterIndex, 1) = copy(BestName, Index + 1, 1) then
          SaveData[Index + 2] := CharacterIndex;
  end;
  F := fopen('tetris-score.dat', 'wb');
  if F <> nil then
  begin
    fwrite(SaveData, 8, 12, F);
    fclose(F);
  end;
  SetBestScore(BestName, Best);
end;

function Held(Code: integer): integer;
begin result := mxvk_key_down(Code); end;

function Pad(Button: integer): integer;
begin
  result := 0;
  if PadReady then result := mxvk_gamepad_button(Button);
end;

procedure ReadPad;
var Count, Index, Mask: integer;
begin
  Count := mxvk_gamepads();
  if Count <> PadCount then
  begin
    PadCount := Count;
    mxvk_gamepad_close();
    PadReady := false;
    Index := 0;
    while (Index < Count) and not PadReady do
    begin
      PadReady := mxvk_gamepad_open(Index) <> 0;
      Index := Index + 1;
    end;
    OldButtons := 0;
  end;
  Buttons := 0;
  Mask := 1;
  for Index := 0 to 14 do
  begin
    Buttons := Buttons + Pad(Index) * Mask;
    Mask := Mask * 2;
  end;
end;

function Pressed(Mask: integer): boolean;
begin
  result := (Buttons div Mask mod 2 = 1) and (OldButtons div Mask mod 2 = 0);
end;

function Axis(Index: integer): real;
var Value: integer;
begin
  result := 0.0;
  if not PadReady then exit;
  Value := mxvk_gamepad_axis(Index);
  if (Value < -8000) or (Value > 8000) then result := Value / 32768.0;
end;

procedure StartRound;
begin
  ResetBoard;
  ResetView;
  Screen := PlayScreen;
  RepeatClock := 0;
  LastDirection := 0;
end;

procedure Input;
var Confirm, Back: boolean;
    Horizontal, Vertical: real;
begin
  Key := mxvk_key();
  Confirm := (Key = 13) or Pressed(1) or Pressed(64);
  Back := (Key = 27) or Pressed(16);
  case Screen of
    TitleScreen:
      begin
        if (Key = KeyUp) or Pressed(2048) then Selection := (Selection + 3) mod 4;
        if (Key = KeyDown) or Pressed(4096) then Selection := (Selection + 1) mod 4;
        if Confirm then
          case Selection of
            0: StartRound;
            1: Screen := ScoresScreen;
            2: Screen := CreditsScreen;
            3: Running := false;
          end;
        if Back then Running := false;
      end;
    ScoresScreen, CreditsScreen:
      if Confirm or Back or Pressed(2) then Screen := TitleScreen;
    IntroScreen:
      begin
        if (Current - IntroStarted >= IntroDuration) or Confirm or Back or (Key = 32) then
          Screen := TitleScreen;
      end;
    PlayScreen:
      begin
        if Back then begin Screen := TitleScreen; exit; end;
        if Key = 114 then begin StartRound; exit; end;
        if (Key = KeyUp) or Pressed(1) or Pressed(2048) then RotatePiece;
        if (Key = 122) or Pressed(2) then DropPiece(true);
        Horizontal := Axis(0);
        Vertical := Axis(1);
        Direction := Held(KeyRight) + Pad(14) - Held(KeyLeft) - Pad(13);
        if Key = KeyLeft then Direction := -1;
        if Key = KeyRight then Direction := 1;
        if Horizontal > 0.5 then Direction := 1;
        if Horizontal < -0.5 then Direction := -1;
        RepeatClock := RepeatClock - Elapsed;
        if (Direction <> 0) and ((Direction <> LastDirection) or (RepeatClock <= 0)) then
        begin
          MovePiece(Direction);
          RepeatClock := 95;
        end;
        LastDirection := Direction;
        if (Key = KeyDown) or Pressed(4096) then DropPiece(false)
        else if (Held(KeyDown) <> 0) or (Pad(12) <> 0) or (Vertical > 0.5) then StepBoard(Elapsed * 8);
        Tilt := Held(119) - Held(115) + Axis(3);
        Turn := Held(100) - Held(97) + Axis(2);
        Roll := Held(101) - Held(113);
        Zoom := Held(KeyPageUp) - Held(KeyPageDown) + Pad(10) - Pad(9);
        Tilt := Tilt * Delta;
        Turn := Turn * Delta;
        Roll := Roll * Delta;
        Zoom := Zoom * Delta;
        MoveView(Tilt, Turn, Roll, Zoom);
        StepBoard(Elapsed);
        if BoardOver() then
        begin
          Screen := OverScreen;
          Entry := '';
          Letter := 0;
        end;
      end;
    OverScreen:
      begin
        if BoardScore() > Best then
        begin
          if (Key = KeyUp) or Pressed(2048) then Letter := (Letter + 1) mod 36;
          if (Key = KeyDown) or Pressed(4096) then Letter := (Letter + 35) mod 36;
          if ((Key = 32) or Pressed(2)) and (length(Entry) < 10) then Entry := Entry + copy(Letters, Letter + 1, 1);
          if (Key = 8) and (length(Entry) > 0) then Entry := copy(Entry, 1, length(Entry) - 1);
          if Confirm then SaveScore;
        end;
        if Confirm or Back then Screen := TitleScreen;
      end;
  end;
end;

begin
  if mxvk_open_window('MXVK 3D Tetris', 1280, 720, 0, 1) = 0 then halt(1);
  if not LoadView() then
  begin
    writeln('Tetris 3D could not load the data directory.');
    mxvk_close();
    halt(2);
  end;
  srand(mxvk_ticks());
  Entry := '';
  BestName := '';
  ReadScore;
  if mxvk_has_audio() <> 0 then
  begin
    Music := mxvk_audio_load('./data/music.ogg', 1);
    if Music < 0 then writeln('Unable to load Tetris music.')
    else if mxvk_audio_play(Music, 1, -1) = 0 then writeln('Unable to start Tetris music.');
  end;
  Screen := IntroScreen;
  PadCount := -1;
  Previous := mxvk_ticks();
  IntroStarted := Previous;
  Running := true;
  while Running and (mxvk_running() <> 0) do
  begin
    Current := mxvk_ticks();
    Elapsed := Current - Previous;
    Previous := Current;
    if Elapsed < 0 then Elapsed := 0;
    if Elapsed > 50 then Elapsed := 50;
    Delta := Elapsed / 1000.0;
    ReadPad;
    Input;
    OldButtons := Buttons;
    if Running then
    begin
      if Screen = OverScreen then
        NameDisplay := Entry + ' | ' + copy(Letters, Letter + 1, 1)
      else
        NameDisplay := '';
      if Screen = IntroScreen then IntroTime := (Current - IntroStarted) / 1000.0;
      if not DrawView(Screen, Selection, NameDisplay, Delta, IntroTime) or (mxvk_present() < 0) then
      begin
        mxvk_close();
        halt(3);
      end;
    end;
  end;
  mxvk_close();
end.
