program Mutatris;

uses MutatrisAssets;

const
  CanvasWidth = 1280;
  CanvasHeight = 720;
  Stride = 25;
  GridSize = 700;
  CellCount = 2800;
  ScreenColumns = 80;
  ScreenRows = 45;
  ClearTime = 400;
  Startup = 0;
  TitleScreen = 1;
  DifficultyScreen = 2;
  Playing = 3;
  GameOver = 4;
  KeyLeft = 1073741904;
  KeyRight = 1073741903;
  KeyUp = 1073741906;
  KeyDown = 1073741905;
  KeyF8 = 1073741889;

var
  Cells, ClearUntil, Visual: array[0..2799] of integer;
  Logical: array[0..3599] of integer;
  MatchCells: array[0..79] of integer;
  Columns, Rows, PieceX, PieceY, Rotation: array[0..3] of integer;
  PieceColor: array[0..11] of integer;
  BlockSprite: array[0..7] of integer;
  TitleText, StartText, FontSize: integer;
  PadHeld: array[0..8] of integer;
  PadButtons: array[0..8] of integer;
  FontPath, SpriteVertex, FadeShader, ConsoleLine: string;
  LogoOne, LogoTwo, TitleArt, DifficultyArt, GameOverArt, HighScoreArt: integer;
  FramePixel, ActivePixel, Background, BackgroundNumber, EffectNumber: integer;
  Music, ClearSound, OpenSound, RenderWidth, RenderHeight: integer;
  Screen, Focus, Difficulty, Score, Clears, DropTime, Level: integer;
  NowTick, StartupTick, LastDrop, NextArrow, NextPadCheck, PadCount: integer;
  Running, Settling, CrtEnabled, ConsoleReady: boolean;

function CellIndex(Side, X, Y: integer): integer;
begin
  result := Side * GridSize + Y * Stride + X;
end;

function ScreenIndex(Side, X, Y: integer): integer;
begin
  case Side of
    0: result := Y * ScreenColumns + 28 + X;
    1: result := (10 + X) * ScreenColumns + Y;
    2: result := (44 - Y) * ScreenColumns + 28 + X;
    3: result := (34 - X) * ScreenColumns + 79 - Y;
  end;
end;

function OffsetX(Direction, Index: integer): integer;
begin
  result := 0;
  if Direction = 1 then result := Index;
  if Direction = 2 then result := -Index;
end;

function OffsetY(Direction, Index: integer): integer;
begin
  result := 0;
  if Direction = 0 then result := Index;
  if Direction = 3 then result := -Index;
end;

procedure InitLayout;
var Side, X, Y, Cell, Position: integer;
begin
  Columns[0] := 24; Columns[1] := 25; Columns[2] := 24; Columns[3] := 25;
  Rows[0] := 23; Rows[1] := 28; Rows[2] := 22; Rows[3] := 28;
  for Position := 0 to 3599 do Logical[Position] := -1;
  for Cell := 0 to CellCount - 1 do Visual[Cell] := -1;
  for Side := 0 to 3 do
    for Y := 0 to Rows[Side] - 1 do
      for X := 0 to Columns[Side] - 1 do
      begin
        Cell := CellIndex(Side, X, Y);
        Position := ScreenIndex(Side, X, Y);
        Visual[Cell] := Position;
        Logical[Position] := Cell;
      end;
  PadButtons[0] := 0; PadButtons[1] := 1; PadButtons[2] := 3;
  PadButtons[3] := 4; PadButtons[4] := 6; PadButtons[5] := 11;
  PadButtons[6] := 12; PadButtons[7] := 13; PadButtons[8] := 14;
end;

procedure ResetPiece(Side: integer);
var Base: integer;
begin
  Base := Side * 3;
  PieceX[Side] := Columns[Side] div 2;
  PieceY[Side] := 0;
  Rotation[Side] := 0;
  repeat
    PieceColor[Base] := 1 + rand_number(7);
    PieceColor[Base + 1] := 1 + rand_number(7);
    PieceColor[Base + 2] := 1 + rand_number(7);
  until (PieceColor[Base] <> PieceColor[Base + 1]) or
        (PieceColor[Base] <> PieceColor[Base + 2]);
end;

function Fits(Side, X, Y, Direction: integer): boolean;
var I, Col, Row, Cell: integer;
begin
  result := false;
  for I := 0 to 2 do
  begin
    Col := X + OffsetX(Direction, I);
    Row := Y + OffsetY(Direction, I);
    if (Col < 0) or (Col >= Columns[Side]) or (Row < 0) or (Row >= Rows[Side]) then exit;
    Cell := CellIndex(Side, Col, Row);
    if Cells[Cell] <> 0 then exit;
  end;
  result := true;
end;

procedure CycleColors;
var Base, Last: integer;
begin
  Base := Focus * 3;
  Last := PieceColor[Base + 2];
  PieceColor[Base + 2] := PieceColor[Base + 1];
  PieceColor[Base + 1] := PieceColor[Base];
  PieceColor[Base] := Last;
end;

procedure RotatePiece;
var Direction: integer;
begin
  Direction := (Rotation[Focus] + 1) mod 4;
  if Fits(Focus, PieceX[Focus], PieceY[Focus], Direction) then Rotation[Focus] := Direction;
end;

procedure Slide(Distance: integer);
var X: integer;
begin
  X := PieceX[Focus] + Distance;
  if Fits(Focus, X, PieceY[Focus], Rotation[Focus]) then PieceX[Focus] := X;
end;

function ColorAt(X, Y: integer): integer;
var Cell: integer;
begin
  result := 0;
  if (X < 0) or (X >= ScreenColumns) or (Y < 0) or (Y >= ScreenRows) then exit;
  Cell := Logical[Y * ScreenColumns + X];
  if Cell >= 0 then result := Cells[Cell];
end;

procedure RecordClear(Bonus: integer);
begin
  Score := Score + 1 + Bonus;
  Clears := Clears + 1;
  if (Clears mod 8 = 0) and (DropTime > 125) then
  begin
    DropTime := DropTime - 100;
    if DropTime < 125 then DropTime := 125;
  end;
  if ClearSound >= 0 then mxvk_audio_play(ClearSound, 0, 0);
end;

function FindRun(X, Y, DX, DY, Color: integer): boolean;
var Count, Col, Row, Cell, I, Bonus: integer;
begin
  result := false;
  if ColorAt(X - DX, Y - DY) = Color then exit;
  Count := 0;
  Col := X;
  Row := Y;
  while ColorAt(Col, Row) = Color do
  begin
    MatchCells[Count] := Logical[Row * ScreenColumns + Col];
    Count := Count + 1;
    Col := Col + DX;
    Row := Row + DY;
  end;
  if Count < 3 then exit;
  Bonus := 0;
  if (DX = 0) and (X >= 28) and (X < 52) and (Y <= 21) and (Row >= 25) then Bonus := 10;
  for I := 0 to Count - 1 do
  begin
    Cell := MatchCells[I];
    Cells[Cell] := -1;
    ClearUntil[Cell] := NowTick + ClearTime;
  end;
  RecordClear(Bonus);
  result := true;
end;

function FindMatch: boolean;
var I, Position, X, Y, Color: integer;
begin
  result := false;
  for I := 0 to CellCount - 1 do
  begin
    Color := Cells[I];
    if Color > 0 then
    begin
      Position := Visual[I];
      X := Position mod ScreenColumns;
      Y := Position div ScreenColumns;
      if FindRun(X, Y, 1, 0, Color) then begin result := true; exit; end;
      if FindRun(X, Y, 0, 1, Color) then begin result := true; exit; end;
      if FindRun(X, Y, 1, 1, Color) then begin result := true; exit; end;
      if FindRun(X, Y, -1, 1, Color) then begin result := true; exit; end;
    end;
  end;
end;

function ApplyGravity: boolean;
var Side, X, Y, Cell, Below: integer;
begin
  result := false;
  for Side := 0 to 3 do
    for X := 0 to Columns[Side] - 1 do
      for Y := Rows[Side] - 2 downto 0 do
      begin
        Cell := CellIndex(Side, X, Y);
        Below := Cell + Stride;
        if (Cells[Cell] > 0) and (Cells[Below] = 0) then
        begin
          Cells[Below] := Cells[Cell];
          Cells[Cell] := 0;
          result := true;
          exit;
        end;
      end;
end;

procedure ResolveBoard;
var I, Step: integer;
    Animating: boolean;
begin
  Animating := false;
  for I := 0 to CellCount - 1 do
    if Cells[I] < 0 then
    begin
      if NowTick >= ClearUntil[I] then Cells[I] := 0
      else Animating := true;
    end;
  for Step := 1 to 4 do
  begin
    if FindMatch() then Animating := true
    else if not ApplyGravity() then
    begin
      Settling := Animating;
      exit;
    end;
  end;
end;

procedure MoveDown(Hard: boolean);
var X, Y, Direction, I, Cell: integer;
begin
  X := PieceX[Focus];
  Y := PieceY[Focus];
  Direction := Rotation[Focus];
  if not Fits(Focus, X, Y, Direction) then
  begin
    Screen := GameOver;
    exit;
  end;
  if Fits(Focus, X, Y + 1, Direction) then
  begin
    Y := Y + 1;
    if not Hard then
    begin
      PieceY[Focus] := Y;
      exit;
    end;
    while Fits(Focus, X, Y + 1, Direction) do Y := Y + 1;
  end;
  for I := 0 to 2 do
  begin
    Cell := CellIndex(Focus, X + OffsetX(Direction, I), Y + OffsetY(Direction, I));
    Cells[Cell] := PieceColor[Focus * 3 + I];
  end;
  ResetPiece(Focus);
  Focus := (Focus + 3) mod 4;
  LastDrop := NowTick;
  Settling := true;
end;

{ MXVK batches by sprite creation order. Rebuild the small foreground
  sprites after replacing the background, including console shader changes. }
function LoadBoardSprites: boolean;
var I: integer;
begin
  result := false;
  for I := 0 to 7 do
    if BlockSprite[I] <> 0 then mxvk_sprite_destroy(BlockSprite[I]);
  if FramePixel <> 0 then mxvk_sprite_destroy(FramePixel);
  if ActivePixel <> 0 then mxvk_sprite_destroy(ActivePixel);
  BlockSprite[0] := mxvk_sprite_load('./data/block_black.png', '', '');
  BlockSprite[1] := mxvk_sprite_load('./data/block_clear.png', '', '');
  BlockSprite[2] := mxvk_sprite_load('./data/block_dblue.png', '', '');
  BlockSprite[3] := mxvk_sprite_load('./data/block_green.png', '', '');
  BlockSprite[4] := mxvk_sprite_load('./data/block_ltblue.png', '', '');
  BlockSprite[5] := mxvk_sprite_load('./data/block_orange.png', '', '');
  BlockSprite[6] := mxvk_sprite_load('./data/block_red.png', '', '');
  BlockSprite[7] := mxvk_sprite_load('./data/block_yellow.png', '', '');
  for I := 0 to 7 do if BlockSprite[I] = 0 then exit;
  FramePixel := mxvk_sprite_create(1, 1, '', '');
  ActivePixel := mxvk_sprite_create(1, 1, '', '');
  if (FramePixel = 0) or (ActivePixel = 0) then exit;
  if mxvk_sprite_fill(FramePixel, 32, 32, 46, 255) = 0 then exit;
  if mxvk_sprite_fill(ActivePixel, 255, 230, 64, 255) = 0 then exit;
  result := true;
end;

procedure ChangeBackground;
var Path, Fragment: string;
    Sprite, Number, Effect: integer;
begin
  repeat Number := rand_number(11) until Number <> BackgroundNumber;
  Effect := -1;
  if MutatrisEffectCount > 0 then
  begin
    Effect := rand_number(MutatrisEffectCount);
    if (MutatrisEffectCount > 1) and (Effect = EffectNumber) then
      Effect := (Effect + 1 + rand_number(MutatrisEffectCount - 1)) mod MutatrisEffectCount;
  end;
  case Number of
    0: Path := './data/blocks.png';
    1: Path := './data/blocks1.png';
    2: Path := './data/blocks2.png';
    3: Path := './data/blocks3.png';
    4: Path := './data/blocks4.png';
    5: Path := './data/blocks5.png';
    6: Path := './data/blocks6.png';
    7: Path := './data/blocks7.png';
    8: Path := './data/blocks8.png';
    9: Path := './data/blocks9.png';
    10: Path := './data/blocks10.png';
  end;
  if Effect < 0 then Fragment := './shaders/background.frag.spv'
  else Fragment := './shaders/effects/' + inttostr(Effect) + '.spv';
  Sprite := mxvk_sprite_load(Path, SpriteVertex, Fragment);
  if Sprite = 0 then Sprite := mxvk_sprite_load(Path, SpriteVertex, './shaders/background.frag.spv');
  if Sprite <> 0 then
  begin
    if Background <> 0 then mxvk_sprite_destroy(Background);
    Background := Sprite;
    BackgroundNumber := Number;
    EffectNumber := Effect;
    mxvk_sprite_effects(Background, 1);
    if not LoadBoardSprites() then
    begin
      writeln('Mutatris: failed to load board sprites.');
      mxvk_close();
      halt(2);
    end;
  end
  else if Background = 0 then
  begin
    writeln('Mutatris: failed to load the background.');
    mxvk_close();
    halt(2);
  end;
end;

procedure StartGame;
var I: integer;
begin
  for I := 0 to CellCount - 1 do Cells[I] := 0;
  for I := 0 to 3 do ResetPiece(I);
  Focus := 0;
  Score := 0;
  Clears := 0;
  Settling := false;
  case Difficulty of
    0: DropTime := 1200;
    1: DropTime := 900;
    2: DropTime := 650;
  end;
  Level := (1200 - DropTime) div 100;
  LastDrop := NowTick;
  ChangeBackground;
  Screen := Playing;
  if OpenSound >= 0 then mxvk_audio_play(OpenSound, 0, 0);
end;

procedure Confirm;
begin
  case Screen of
    Startup: Screen := TitleScreen;
    TitleScreen: Screen := DifficultyScreen;
    DifficultyScreen: StartGame;
    GameOver: Screen := TitleScreen;
  end;
end;

procedure DirectionKey(Key: integer);
var MoveLeft, MoveRight, Cycle, Drop: integer;
begin
  if Screen = DifficultyScreen then
  begin
    if (Key = KeyLeft) and (Difficulty > 0) then Difficulty := Difficulty - 1;
    if (Key = KeyRight) and (Difficulty < 2) then Difficulty := Difficulty + 1;
    exit;
  end;
  if Screen <> Playing then exit;
  case Focus of
    0: begin MoveLeft := KeyLeft; MoveRight := KeyRight; Cycle := KeyUp; Drop := KeyDown; end;
    1: begin MoveLeft := KeyUp; MoveRight := KeyDown; Cycle := KeyLeft; Drop := KeyRight; end;
    2: begin MoveLeft := KeyLeft; MoveRight := KeyRight; Cycle := KeyDown; Drop := KeyUp; end;
    3: begin MoveLeft := KeyDown; MoveRight := KeyUp; Cycle := KeyRight; Drop := KeyLeft; end;
  end;
  if Key = MoveLeft then Slide(-1);
  if Key = MoveRight then Slide(1);
  if Key = Cycle then CycleColors;
  if Key = Drop then begin MoveDown(false); LastDrop := NowTick; end;
end;

procedure ToggleCrt;
begin
  if CrtEnabled then
  begin
    mxvk_post_clear();
    CrtEnabled := false;
  end
  else if mxvk_post_shader('./shaders/crt.frag.spv') <> 0 then
  begin
    mxvk_post_params(0.0, 3.0, 0.5, 0.002);
    CrtEnabled := true;
  end;
end;

procedure ConsoleCommand;
var CommandLength, I: integer;
begin
  if ConsoleLine = 'switch_shader' then ChangeBackground
  else if (ConsoleLine = 'quit') or (ConsoleLine = 'exit') then Running := false
  else if ConsoleLine = 'help' then mxvk_console_print('help, clear, echo <text>, switch_shader, about, quit, exit')
  else if ConsoleLine = 'about' then mxvk_console_print('Mutatris for MXVM Pascal and MXVK')
  else if ConsoleLine = 'clear' then
  begin
    for I := 1 to 40 do mxvk_console_print(' ');
  end
  else
  begin
    CommandLength := length(ConsoleLine);
    if copy(ConsoleLine, 1, 5) = 'echo ' then
      mxvk_console_print(copy(ConsoleLine, 6, CommandLength - 5))
    else if CommandLength > 0 then mxvk_console_print('Unknown command. Type help.');
  end;
  ConsoleLine := '';
end;

procedure PollInput;
var Key, Arrow, Click, I, Held, Button, Connected: integer;
begin
  Key := mxvk_key();
  Click := mxvk_mouse_button();
  if ConsoleReady then
  begin
    ConsoleLine := mxvk_console_line();
    if length(ConsoleLine) <> 0 then ConsoleCommand;
    if mxvk_console_visible() <> 0 then
    begin
      LastDrop := NowTick;
      exit;
    end;
  end;

  if Key = 27 then
  begin
    if Screen = Playing then Screen := DifficultyScreen
    else Running := false;
  end
  else if Key = KeyF8 then ToggleCrt
  else if (Screen = Startup) and ((Key <> 0) or (Click <> 0)) then Confirm
  else if Screen <> Playing then
  begin
    if (Key = 13) or (Key = 32) or (Key = 1073741912) or (Click <> 0) then Confirm
    else if (Key = KeyLeft) or (Key = KeyRight) then DirectionKey(Key);
  end
  else
  begin
    if Key = 119 then CycleColors;
    if (Key = 97) or (Key = 32) then RotatePiece;
    if Key = 115 then MoveDown(true);
    Arrow := 0;
    if mxvk_key_down(KeyLeft) <> 0 then Arrow := KeyLeft
    else if mxvk_key_down(KeyRight) <> 0 then Arrow := KeyRight
    else if mxvk_key_down(KeyUp) <> 0 then Arrow := KeyUp
    else if mxvk_key_down(KeyDown) <> 0 then Arrow := KeyDown;
    if Arrow = 0 then NextArrow := NowTick
    else if NowTick >= NextArrow then
    begin
      DirectionKey(Arrow);
      NextArrow := NowTick + 120;
    end;
  end;

  if NowTick >= NextPadCheck then
  begin
    NextPadCheck := NowTick + 1000;
    Connected := mxvk_gamepads();
    if Connected <> PadCount then
    begin
      mxvk_gamepad_close();
      PadCount := 0;
      I := 0;
      while I < Connected do
      begin
        if mxvk_gamepad_open(I) <> 0 then
        begin
          PadCount := Connected;
          break;
        end;
        I := I + 1;
      end;
    end;
  end;
  for I := 0 to 8 do
  begin
    Button := PadButtons[I];
    Held := mxvk_gamepad_button(Button);
    if (Held <> 0) and (PadHeld[I] = 0) then
    begin
      if I = 3 then Running := false
      else if Screen = Startup then Confirm
      else if (Screen <> Playing) and ((I = 0) or (I = 4)) then Confirm
      else if (I = 0) and (Screen = Playing) then CycleColors
      else if (I = 1) and (Screen = Playing) then RotatePiece
      else if (I = 2) and (Screen = Playing) then MoveDown(true)
      else if I = 5 then DirectionKey(KeyUp)
      else if I = 6 then DirectionKey(KeyDown)
      else if I = 7 then DirectionKey(KeyLeft)
      else if I = 8 then DirectionKey(KeyRight);
    end;
    PadHeld[I] := Held;
  end;
end;

procedure DrawSprite(Sprite, X, Y, Width, Height: integer);
var Left, Top, Right, Bottom: integer;
begin
  Left := X * RenderWidth div CanvasWidth;
  Top := Y * RenderHeight div CanvasHeight;
  Right := (X + Width) * RenderWidth div CanvasWidth;
  Bottom := (Y + Height) * RenderHeight div CanvasHeight;
  if (Right > Left) and (Bottom > Top) then
    mxvk_sprite_draw(Sprite, Left, Top, Right - Left, Bottom - Top);
end;

procedure DrawText(Text: string; X, Y, Red, Green, Blue, Alpha: integer);
begin
  mxvk_text(Text, X * RenderWidth div CanvasWidth, Y * RenderHeight div CanvasHeight,
            Red, Green, Blue, Alpha);
end;

procedure DrawFullscreen(Sprite: integer);
begin
  if Sprite <> 0 then DrawSprite(Sprite, 0, 0, CanvasWidth, CanvasHeight);
end;

procedure DrawFade(Sprite: integer; Alpha: real);
begin
  mxvk_sprite_params(Sprite, Alpha, 0.0, 0.0, 0.0);
  DrawFullscreen(Sprite);
end;

procedure DrawFrame(Side: integer);
var Pixel, Thick: integer;
begin
  Pixel := FramePixel;
  Thick := 2;
  if Side = Focus then begin Pixel := ActivePixel; Thick := 4; end;
  case Side of
    0: begin
      DrawSprite(Pixel, 448, 0, 384, Thick);
      DrawSprite(Pixel, 448 - Thick, 0, Thick, 160);
      DrawSprite(Pixel, 832, 0, Thick, 160);
    end;
    1: begin
      DrawSprite(Pixel, 0, 160 - Thick, 448, Thick);
      DrawSprite(Pixel, 0, 560, 448, Thick);
      DrawSprite(Pixel, 0, 160, Thick, 400);
    end;
    2: begin
      DrawSprite(Pixel, 448, 720 - Thick, 384, Thick);
      DrawSprite(Pixel, 448 - Thick, 560, Thick, 160);
      DrawSprite(Pixel, 832, 560, Thick, 160);
    end;
    3: begin
      DrawSprite(Pixel, 832, 160 - Thick, 448, Thick);
      DrawSprite(Pixel, 832, 560, 448, Thick);
      DrawSprite(Pixel, 1280 - Thick, 160, Thick, 400);
    end;
  end;
end;

procedure DrawCell(Position, Color, Deadline: integer);
var X, Y, Sprite: integer;
    Angle: real;
begin
  X := 16 * (Position mod ScreenColumns);
  Y := 16 * (Position div ScreenColumns);
  if Color >= 0 then DrawSprite(BlockSprite[Color], X, Y, 14, 14)
  else
  begin
    Sprite := BlockSprite[1 + (((NowTick + ClearTime - Deadline) * 24 div ClearTime) mod 6)];
    { MXVK's sprite vertex shader converts degrees to radians. }
    Angle := ((NowTick + ClearTime - Deadline) * 24 div ClearTime) * 15.0;
    mxvk_sprite_rotate(Sprite, X * RenderWidth div CanvasWidth, Y * RenderHeight div CanvasHeight,
                       (14.0 * RenderWidth / CanvasWidth) / mxvk_sprite_width(Sprite),
                       (14.0 * RenderHeight / CanvasHeight) / mxvk_sprite_height(Sprite), Angle);
  end;
end;

procedure DrawBoard;
var I, Side, Direction, X, Y: integer;
begin
  if Background <> 0 then
  begin
    mxvk_sprite_params(Background, NowTick / 1000.0, 0.0, 0.0, 0.0);
    DrawFullscreen(Background);
  end;
  for Side := 0 to 3 do DrawFrame(Side);
  for I := 0 to CellCount - 1 do
    if Visual[I] >= 0 then DrawCell(Visual[I], Cells[I], ClearUntil[I]);
  Direction := Rotation[Focus];
  for I := 0 to 2 do
  begin
    X := PieceX[Focus] + OffsetX(Direction, I);
    Y := PieceY[Focus] + OffsetY(Direction, I);
    DrawCell(ScreenIndex(Focus, X, Y), PieceColor[Focus * 3 + I], 0);
  end;
  { Keep all text inside the unused corners of the cross. }
  DrawSprite(FramePixel, 12, 12, 416, 116);
  DrawText('Level:', 25, 25, 255, 255, 255, 255);
  DrawText(inttostr(Level + 1), 130, 25, 255, 255, 255, 255);
  DrawText('Timeout:', 205, 25, 255, 255, 255, 255);
  DrawText(inttostr(DropTime), 345, 25, 255, 255, 255, 255);
  DrawText('Score:', 25, 55, 255, 255, 255, 255);
  DrawText(inttostr(Score), 130, 55, 255, 255, 255, 255);
  DrawText('Direction:', 25, 85, 255, 255, 255, 255);
  DrawText(inttostr(Focus), 185, 85, 255, 255, 255, 255);
  DrawText('Clears:', 230, 85, 255, 255, 255, 255);
  DrawText(inttostr(Clears), 345, 85, 255, 255, 255, 255);
  DrawSprite(FramePixel, 12, 590, 416, 116);
  DrawText('Arrows move    W shift', 25, 600, 255, 255, 255, 255);
  DrawText('A rotate       S drop', 25, 630, 255, 255, 255, 255);
  DrawText('F3 console     F8 CRT', 25, 660, 255, 255, 255, 255);
end;

procedure SetUiFont(Size: integer);
var Scaled: integer;
begin
  if RenderWidth * CanvasHeight < RenderHeight * CanvasWidth then
    Scaled := (Size * RenderWidth + 640) div CanvasWidth
  else Scaled := (Size * RenderHeight + 360) div CanvasHeight;
  if Scaled < 1 then Scaled := 1;
  if Scaled <> FontSize then
  begin
    if mxvk_font(FontPath, Scaled) <> 0 then FontSize := Scaled;
  end;
end;

procedure DrawTitle(Alpha: real);
begin
  DrawFade(TitleArt, Alpha);
  DrawFade(TitleText, Alpha);
end;

procedure DrawScreen;
var Elapsed, I: integer;
    LabelText: string;
begin
  RenderWidth := mxvk_width();
  RenderHeight := mxvk_height();
  if (RenderWidth <= 0) or (RenderHeight <= 0) then exit;
  Elapsed := NowTick - StartupTick;
  if (Screen = Startup) and (Elapsed >= 13500) then Screen := TitleScreen;
  case Screen of
    Startup:
      if Elapsed < 2520 then DrawFade(LogoOne, Elapsed / 2520.0)
      else if Elapsed < 5040 then DrawFade(LogoOne, (5040 - Elapsed) / 2520.0)
      else if Elapsed < 7560 then DrawFade(LogoTwo, (Elapsed - 5040) / 2520.0)
      else if Elapsed < 8460 then DrawFade(LogoTwo, 1.0)
      else if Elapsed < 10980 then DrawFade(LogoTwo, (10980 - Elapsed) / 2520.0)
      else DrawTitle((Elapsed - 10980) / 2520.0);
    TitleScreen: DrawTitle(1.0);
    DifficultyScreen: begin
      SetUiFont(30);
      DrawFullscreen(DifficultyArt);
      DrawFullscreen(StartText);
      for I := 0 to 2 do
      begin
        case I of
          0: LabelText := 'Easy';
          1: LabelText := 'Medium';
          2: LabelText := 'Hard';
        end;
        if I = Difficulty then DrawText(LabelText, 430 + I * 180, 475, 255, 230, 64, 255)
        else DrawText(LabelText, 430 + I * 180, 475, 255, 255, 255, 255);
      end;
    end;
    Playing: begin SetUiFont(24); DrawBoard; end;
    GameOver: begin
      SetUiFont(24);
      if Score >= 200 then begin DrawFullscreen(HighScoreArt); LabelText := 'High Score: '; end
      else begin DrawFullscreen(GameOverArt); LabelText := 'Game Over Score: '; end;
      DrawText(LabelText, 25, 25, 255, 255, 255, 255);
      DrawText(inttostr(Score), 290, 25, 255, 255, 255, 255);
      DrawText('Clears:', 505, 25, 255, 255, 255, 255);
      DrawText(inttostr(Clears), 625, 25, 255, 255, 255, 255);
      if Score >= 200 then DrawText('[ Press Space ]', 25, 400, 255, 255, 255, 255)
      else DrawText('[ Press Space ]', 25, 100, 255, 255, 255, 255);
    end;
  end;
end;

function LoadAssets: boolean;
begin
  result := false;
  FontPath := './data/font.ttf';
  SpriteVertex := './shaders/background.vert.spv';
  FadeShader := './shaders/fade.frag.spv';
  FontSize := 24;
  if mxvk_font(FontPath, FontSize) = 0 then exit;
  LogoOne := mxvk_sprite_load('./data/lostlogo.png', SpriteVertex, FadeShader);
  LogoTwo := mxvk_sprite_load('./data/jblogo.png', SpriteVertex, FadeShader);
  TitleArt := mxvk_sprite_load('./data/intro.png', SpriteVertex, FadeShader);
  DifficultyArt := mxvk_sprite_load('./data/start.png', '', '');
  GameOverArt := mxvk_sprite_load('./data/gameover.png', '', '');
  HighScoreArt := mxvk_sprite_load('./data/highscore.png', '', '');
  TitleText := mxvk_sprite_load('./data/title_text.png', SpriteVertex, FadeShader);
  StartText := mxvk_sprite_load('./data/start_text.png', '', '');
  if (TitleText = 0) or (StartText = 0) then exit;
  if (LogoOne = 0) or (LogoTwo = 0) or (TitleArt = 0) or (DifficultyArt = 0) or
     (GameOverArt = 0) or (HighScoreArt = 0) then exit;
  ConsoleReady := mxvk_console_attach(FontPath, 22, 'mutatris> ') <> 0;
  Music := -1;
  ClearSound := -1;
  OpenSound := -1;
  if mxvk_has_audio() <> 0 then
  begin
    Music := mxvk_audio_load('./data/music.ogg', 1);
    ClearSound := mxvk_audio_load('./data/line.wav', 0);
    OpenSound := mxvk_audio_load('./data/open.wav', 0);
    if Music >= 0 then mxvk_audio_play(Music, 1, -1);
  end;
  result := true;
end;

procedure UpdateGame;
var NewLevel: integer;
begin
  if Settling then ResolveBoard;
  NewLevel := (1200 - DropTime) div 100;
  if NewLevel > 10 then NewLevel := 10;
  if NewLevel <> Level then
  begin
    Level := NewLevel;
    ChangeBackground;
  end;
  if NowTick - LastDrop >= DropTime then
  begin
    MoveDown(false);
    LastDrop := NowTick;
  end;
end;

begin
  InitLayout;
  seed_random();
  if mxvk_open_window('Mutatris', CanvasWidth, CanvasHeight, 0, 1) = 0 then halt(1);
  mxvk_clear_color(0, 0, 0, 255);
  if not LoadAssets() then
  begin
    writeln('Mutatris: could not load the assets. Run from the staged example directory.');
    mxvk_close();
    halt(2);
  end;
  BackgroundNumber := -1;
  EffectNumber := -1;
  StartupTick := mxvk_ticks();
  Screen := Startup;
  Running := true;
  while Running and (mxvk_running() <> 0) do
  begin
    NowTick := mxvk_ticks();
    PollInput;
    if not Running then break;
    if Screen = Playing then UpdateGame;
    DrawScreen;
    if mxvk_present() < 0 then
    begin
      mxvk_close();
      halt(3);
    end;
  end;
  mxvk_close();
end.
