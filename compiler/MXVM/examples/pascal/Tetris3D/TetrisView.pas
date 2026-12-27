unit TetrisView;

interface

const
  TitleScreen = 0;
  PlayScreen = 1;
  ScoresScreen = 2;
  CreditsScreen = 3;
  OverScreen = 4;
  IntroScreen = 5;
  IntroDuration = 6000;

function LoadView: boolean;
procedure MoveView(Tilt, Turn, Roll, ZoomDelta: real);
procedure ResetView;
function DrawView(Screen, Selection: integer; NameEntry: string; Delta, IntroTime: real): boolean;
procedure SetBestScore(Name: string; Score: integer);

implementation

uses TetrisBoard;

const
  PoolSize = 208;

var
  Backdrops: array[0..4] of integer;
  Cubes: array[0..1663] of integer;
  Used: array[0..7] of integer;
  Tux, Border, IntroArt, LastLevel: integer;
  WebGL: boolean;
  Preview: array[0..6] of integer;
  RippleTime: real;
  Width, Height, BestScore: integer;
  BestName: string;
  Pitch, Yaw, Bank, Distance, Clock: real;
  FrameOK: boolean;

function ColorManifest(Color: integer): string;
begin
  case Color of
    0: result := './data/manifest_cyan.txt';
    1: result := './data/manifest_blue.txt';
    2: result := './data/manifest_orange.txt';
    3: result := './data/manifest_yellow.txt';
    4: result := './data/manifest_green.txt';
    5: result := './data/manifest_purple.txt';
    6: result := './data/manifest_red.txt';
    7: result := './data/manifest_gray.txt';
  end;
end;

function LoadBackdrop(Name: string): integer;
begin
  result := mxvk_model_load_ex('./data/screen.obj', './data/model.vert.spv',
      './data/background.frag.spv', Name, './data/', 0, 0);
end;

function LoadPreview(Color: integer): integer;
var FileName: string;
begin
  case Color of
    0: FileName := './data/block_ltblue.png';
    1: FileName := './data/block_dblue.png';
    2: FileName := './data/block_orange.png';
    3: FileName := './data/block_yellow.png';
    4: FileName := './data/block_green.png';
    5: FileName := './data/block_purple.png';
    6: FileName := './data/block_red.png';
  end;
  result := mxvk_sprite_load(FileName, './data/sprite.vert.spv', './data/preview.frag.spv');
end;

function LoadView: boolean;
var I: integer;
    ShaderFile: pointer;
begin
  result := false;
  mxvk_clear_color(5, 6, 18, 255);
  if mxvk_font('./data/font.ttf', 22) = 0 then exit;
  Border := mxvk_sprite_create(1, 1, './data/sprite.vert.spv', './data/preview.frag.spv');
  if Border = 0 then exit;
  if mxvk_sprite_fill(Border, 255, 255, 255, 255) = 0 then exit;
  for I := 0 to 6 do
  begin
    Preview[I] := LoadPreview(I);
    if Preview[I] = 0 then exit;
  end;
  Backdrops[TitleScreen] := LoadBackdrop('./data/menu.tex');
  Backdrops[PlayScreen] := LoadBackdrop('./data/play.tex');
  Backdrops[ScoresScreen] := LoadBackdrop('./data/scores.tex');
  Backdrops[CreditsScreen] := LoadBackdrop('./data/credits.tex');
  Backdrops[OverScreen] := LoadBackdrop('./data/over.tex');
  IntroArt := mxvk_sprite_load('./data/intro.png', './data/sprite.vert.spv', './data/intro.frag.spv');
  if IntroArt = 0 then exit;
  { Only the WebGL build ships translated GLES shader files. }
  ShaderFile := fopen('./data/intro.frag.spv.gles', 'rb');
  WebGL := ShaderFile <> nil;
  if WebGL then fclose(ShaderFile);
  for I := TitleScreen to OverScreen do
    if Backdrops[I] = 0 then exit;
  Tux := mxvk_model_load_ex('./data/tux.obj', './data/model.vert.spv',
        './data/model.frag.spv', './data/tux.tex', './data/', 0, 0);
  if Tux = 0 then exit;
  ResetView;
  result := true;
end;

procedure ResetView;
begin
  Pitch := 0.0;
  Yaw := 0.0;
  Bank := 0.0;
  Distance := 2.45;
  LastLevel := 1;
  RippleTime := 2.5;
end;

procedure MoveView(Tilt, Turn, Roll, ZoomDelta: real);
begin
  Pitch := Pitch + Tilt * 1.57079632679;
  if Pitch > 1.2217304764 then Pitch := 1.2217304764;
  if Pitch < -1.2217304764 then Pitch := -1.2217304764;
  Yaw := Yaw + Turn * 2.00712863979;
  Bank := Bank + Roll * 1.74532925199;
  Distance := Distance - ZoomDelta * 3.2;
  if Distance < 1.65 then Distance := 1.65;
  if Distance > 9.0 then Distance := 9.0;
end;

procedure Cube(Color: integer; X, Y: real);
var Slot, Handle: integer;
    Scale, TintIndex: real;
begin
  Slot := Color * PoolSize + Used[Color];
  Used[Color] := Used[Color] + 1;
  Handle := Cubes[Slot];
  if Handle = 0 then
  begin
    Handle := mxvk_model_load_ex('./data/cube.obj', './data/model.vert.spv',
        './data/tetris_piece.frag.spv', ColorManifest(Color), './data/', 0, 0);
    Cubes[Slot] := Handle;
  end;
  if Handle = 0 then
  begin
    FrameOK := false;
    exit;
  end;
  Scale := 0.085;
  if Color = 7 then Scale := Scale * 0.82;
  TintIndex := Color + 1;
  if mxvk_model_params(Handle, Pitch, Yaw, Bank, TintIndex) = 0 then FrameOK := false;
  if mxvk_model_draw(Handle, X, Y, 0.0, 0.0, 0.0, 0.0, Scale) = 0 then FrameOK := false;
end;

procedure TextAt(Value: string; X, Y: integer);
begin
  if mxvk_text(Value, X, Y, 255, 255, 255, 255) = 0 then FrameOK := false;
end;

procedure Center(Value: string; Y: integer);
begin
  TextAt(Value, (Width - mxvk_text_width(Value)) div 2, Y);
end;

procedure Highlight(Value: string; Y: integer);
begin
  if mxvk_text(Value, (Width - mxvk_text_width(Value)) div 2, Y, 255, 255, 0, 255) = 0 then FrameOK := false;
end;

procedure SetBestScore(Name: string; Score: integer);
begin
  BestName := Name;
  BestScore := Score;
end;

procedure DrawRect(Sprite, X, Y, W, H: integer);
begin
  if mxvk_sprite_draw(Sprite, X, Y, W, H) = 0 then FrameOK := false;
end;

procedure DrawPreview;
var P: Piece;
    Pos: BlockPosition;
    Size, Left, Top, MinX, MinY, MaxX, MaxY, Step, Span, X, Y, I: integer;
begin
  Size := 220;
  if Width * 28 div 100 < Size then Size := Width * 28 div 100;
  if Height * 34 div 100 < Size then Size := Height * 34 div 100;
  if Size <= 56 then exit;
  Left := Width - Size - 24;
  Top := 88;
  DrawRect(Border, Left, Top, Size, 4);
  DrawRect(Border, Left, Top + Size - 4, Size, 4);
  DrawRect(Border, Left, Top, 4, Size);
  DrawRect(Border, Left + Size - 4, Top, 4, Size);
  TextAt('Next', Left + 12, Top - 28);
  NextPiece(P);
  MinX := 0;
  MaxX := 0;
  MinY := 0;
  MaxY := 0;
  for I := 0 to 3 do
  begin
    BlockAt(P, I, Pos);
    if Pos.X < MinX then MinX := Pos.X;
    if Pos.X > MaxX then MaxX := Pos.X;
    if Pos.Y < MinY then MinY := Pos.Y;
    if Pos.Y > MaxY then MaxY := Pos.Y;
  end;
  Span := MaxX - MinX + 1;
  if MaxY - MinY + 1 > Span then Span := MaxY - MinY + 1;
  Step := (Size - 56) div Span;
  if Step > 34 then Step := 34;
  Left := Left + (Size - (MaxX - MinX + 1) * Step) div 2;
  Top := Top + (Size - (MaxY - MinY + 1) * Step) div 2;
  for I := 0 to 3 do
  begin
    BlockAt(P, I, Pos);
    X := Left + (Pos.X - MinX) * Step;
    Y := Top + (Pos.Y - MinY) * Step;
    DrawRect(Preview[P.Kind], X, Y, Step, Step);
  end;
end;

procedure DrawPlay;
var P: Piece;
    Pos: BlockPosition;
    X, Y, C, I: integer;
    DrawX, DrawY: real;
begin
  for I := 0 to 7 do Used[I] := 0;
  for Y := 0 to Rows - 1 do
  begin
    DrawY := (Y - 9.5) * 0.085;
    DrawX := -0.4675;
    Cube(7, DrawX, DrawY);
    DrawX := 0.4675;
    Cube(7, DrawX, DrawY);
  end;
  DrawY := -0.8925;
  for X := -1 to Columns do
  begin
    DrawX := (X - 4.5) * 0.085;
    Cube(7, DrawX, DrawY);
  end;
  for Y := 0 to Rows - 1 do
    for X := 0 to Columns - 1 do
    begin
      C := CellColor(X, Y);
      if C >= 0 then
      begin
        DrawX := (X - 4.5) * 0.085;
        DrawY := (Y - 9.5) * 0.085;
        Cube(C, DrawX, DrawY);
      end;
    end;
  CurrentPiece(P);
  if P.Kind >= 0 then
    for I := 0 to 3 do
    begin
      BlockAt(P, I, Pos);
      X := Pos.X;
      Y := Pos.Y;
      if Y < Rows then
      begin
        DrawX := (X - 4.5) * 0.085;
        DrawY := (Y - 9.5) * 0.085;
        Cube(P.Kind, DrawX, DrawY);
      end;
    end;
  DrawPreview;
  TextAt('Score: ' + inttostr(BoardScore()), 15, 15);
  if mxvk_text('Lines Cleared: ' + inttostr(LinesCleared()), 15, 45, 255, 220, 120, 255) = 0 then FrameOK := false;
  if mxvk_text('Level: ' + inttostr(BoardLevel()), 15, 75, 120, 220, 255, 255) = 0 then FrameOK := false;
end;

function MenuLabel(Index: integer): string;
begin
  case Index of
    0: result := 'New Game';
    1: result := 'High Scores';
    2: result := 'Credits';
    3: result := 'Quit';
  end;
end;

function DrawView(Screen, Selection: integer; NameEntry: string; Delta, IntroTime: real): boolean;
var I, Back: integer;
    Fade: real;
    LabelText: string;
begin
  FrameOK := true;
  Width := mxvk_width();
  Height := mxvk_height();
  Clock := Clock + Delta;
  if Clock > 3600.0 then Clock := 0.0;
  if Screen = IntroScreen then Back := Backdrops[TitleScreen]
  else Back := Backdrops[Screen];
  if Screen = CreditsScreen then
  begin
    if mxvk_camera(0.0, 0.25, 2.8, 0.0, 0.05, 0.0, 40.0, 0.1, 100.0) = 0 then FrameOK := false;
  end
  else if mxvk_camera(0.0, 0.2, Distance, 0.0, 0.1, 0.0, 46.0, 0.1, 100.0) = 0 then FrameOK := false;
  if (Screen = PlayScreen) and (BoardLevel() > LastLevel) then
  begin
    LastLevel := BoardLevel();
    RippleTime := 0.0;
  end;
  if Screen <> PlayScreen then RippleTime := 2.5;
  RippleTime := RippleTime + Delta;
  if mxvk_model_params(Back, RippleTime, 0.0, 0.0, -1.0) = 0 then FrameOK := false;
  if mxvk_model_draw(Back, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0) = 0 then FrameOK := false;
  case Screen of
    IntroScreen:
      begin
        Fade := IntroDuration / 1000.0 - IntroTime;
        if Fade > 1.0 then Fade := 1.0;
        if Fade < 0.0 then Fade := 0.0;
        if mxvk_sprite_params(IntroArt, IntroTime, 0.0, 0.0, Fade) = 0 then FrameOK := false;
        DrawRect(IntroArt, 0, 0, Width, Height);
      end;
    TitleScreen:
      begin
        Highlight('MXVK 3D Tetris', Height * 18 div 100);
        Center('Choose a mode', Height * 18 div 100 + 42);
        for I := 0 to 3 do
        begin
          LabelText := MenuLabel(I);
          if Selection = I then Highlight(LabelText, Height * 40 div 100 + I * (Height * 7 div 100))
          else Center(LabelText, Height * 40 div 100 + I * (Height * 7 div 100));
        end;
        Center('Use arrows and Enter', Height * 86 div 100);
      end;
    PlayScreen: DrawPlay;
    ScoresScreen:
      begin
        if BestScore > 0 then Center(BestName + '   ' + inttostr(BestScore), Height div 2)
        else Center('No scores yet', Height div 2);
        Center('Enter or Esc to return', Height - 45);
      end;
    CreditsScreen:
      begin
        if mxvk_model_params(Tux, Clock, 0.0, 0.0, 0.0) = 0 then FrameOK := false;
        if mxvk_model_draw(Tux, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0) = 0 then FrameOK := false;
        Highlight('Credits', Height div 5);
        Center('MXVK 3D Tetris', Height div 5 + 48);
        if WebGL then Center('Built with MXVM / WebGL', Height div 5 + 84)
        else Center('Built with Vulkan and SDL3', Height div 5 + 84);
        Center('Press Enter or Escape to return', Height * 82 div 100);
      end;
    OverScreen:
      begin
        Center('Score ' + inttostr(BoardScore()), Height div 2);
        if BoardScore() > BestScore then
        begin
          Center('Name: ' + NameEntry, Height div 2 + 40);
          Center('Up/Down: letter   Space: add   Enter: save', Height - 76);
        end
        else Center('Enter or Esc to return', Height - 45);
      end;
  end;
  result := FrameOK;
end;

end.
