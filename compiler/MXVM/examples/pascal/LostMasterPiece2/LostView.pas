unit LostView;

interface
uses LostBoard;
const
  Intro = 0;
  Title = 1;
  Playing = 2;
  Finished = 3;

function LoadView: boolean;
procedure ResetCamera;
procedure AdjustCamera(Key: integer);
function DrawGame(var G: BoardState; Screen, Elapsed, Total: integer): boolean;

implementation
var
  Art: array[0..3] of integer;
  Cubes: array[0..1079] of integer;
  Used: array[0..3] of integer;
  Effects: array[0..EffectCount - 1] of integer;
  Pitch, Yaw, Roll, Zoom: real;
  FrameOK: boolean;

function Backdrop(TexturePath, ShaderPath: string): integer;
begin
  result := mxvk_model_load_ex('./data/screen.obj', './data/screen.vert.spv',
    ShaderPath, TexturePath, './data/', 0, 0);
end;

procedure ResetCamera;
begin
  Pitch := 0.0;
  Yaw := 0.0;
  Roll := -0.00872664626;
  Zoom := -14.0;
end;

function LoadView: boolean;
begin
  result := false;
  if mxvk_font('./data/font.ttf', 24) = 0 then exit;
  Art[Intro] := Backdrop('./data/intro.tex', './data/screen.frag.spv');
  Art[Title] := Backdrop('./data/start.tex', './data/screen.frag.spv');
  Art[Finished] := Backdrop('./data/mp_wall.tex', './data/screen.frag.spv');
  ResetCamera;
  result := (Art[Intro] <> 0) and (Art[Title] <> 0) and (Art[Finished] <> 0);
end;

procedure AdjustCamera(Key: integer);
begin
  case Key of
    119: Pitch := Pitch + 0.00872664626;
    115: Pitch := Pitch - 0.00872664626;
    97: Yaw := Yaw - 0.00872664626;
    100: Yaw := Yaw + 0.00872664626;
    122: Roll := Roll - 0.00872664626;
    120: Roll := Roll + 0.00872664626;
    43, 61: if Zoom < -6.0 then Zoom := Zoom + 0.5;
    45: if Zoom > -40.0 then Zoom := Zoom - 0.5;
    113: ResetCamera;
  end;
end;

function Manifest(Color: integer): string;
begin
  case Color of
    1: result := './data/punk.tex';
    2: result := './data/block_ltblue.tex';
    3: result := './data/block_yellow.tex';
    4: result := './data/block_purple.tex';
  end;
end;

procedure DrawBlock(Index, Color: integer);
var Slot, Handle, Kind: integer;
    Spin, X, Y: real;
begin
  Spin := 0.0;
  if Color < 0 then
  begin
    Spin := -0.34906585 * Color;
    Color := 1 + (Index - Color) mod 3;
  end;
  Kind := Color - 1;
  Slot := Kind * 270 + Used[Kind];
  Used[Kind] := Used[Kind] + 1;
  Handle := Cubes[Slot];
  if Handle = 0 then
  begin
    Handle := mxvk_model_load_ex('./data/cube.obj', './data/model.vert.spv',
      './data/model.frag.spv', Manifest(Color), './data/', 0, 0);
    Cubes[Slot] := Handle;
  end;
  if Handle = 0 then
  begin
    FrameOK := false;
    exit;
  end;
  X := (Index mod Columns) * 1.2 - 9.0;
  Y := (Index div Columns) * (-1.2);
  if mxvk_model_params(Handle, Pitch, Yaw, Roll, 0.0) = 0 then FrameOK := false;
  if mxvk_model_draw(Handle, X, Y, Zoom, 0.0, Spin, 0.0, 1.0) = 0 then FrameOK := false;
end;

procedure Center(Text: string; Y: integer);
var Left: integer;
begin
  Left := (mxvk_width() - mxvk_text_width(Text)) div 2;
  if mxvk_text(Text, Left, Y, 255, 255, 255, 255) = 0 then FrameOK := false;
end;

function DrawGame(var G: BoardState; Screen, Elapsed, Total: integer): boolean;
var I, Index, Back, EffectIndex: integer;
    ShaderPath: string;
    Fade: real;
begin
  result := false;
  FrameOK := true;
  if Screen = Playing then
  begin
    EffectIndex := G.Effect;
    if Effects[EffectIndex] = 0 then
    begin
      ShaderPath := './data/effect' + inttostr(EffectIndex) + '.frag.spv';
      Effects[EffectIndex] := Backdrop('./data/bg.tex', ShaderPath);
    end;
    Art[Playing] := Effects[EffectIndex];
    if Art[Playing] = 0 then exit;
  end;
  if mxvk_camera(0.0, 3.0, 5.0, 0.0, 0.0, 0.0, 49.0, 0.1, 1000.0) = 0 then exit;
  Back := Art[Screen];
  Fade := 1.0;
  if Screen = Intro then Fade := 1.0 - Elapsed / 2500.0;
  if (Screen = Title) and (Elapsed < 500) then Fade := Elapsed / 500.0;
  if Screen = Playing then
  begin
    Fade := 0.5;
    if Elapsed < 250 then Fade := Elapsed / 500.0;
  end;
  if mxvk_model_params(Back, Total / 1000.0, mxvk_width(), mxvk_height(), Fade) = 0 then exit;
  if mxvk_model_draw(Back, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0) = 0 then exit;
  if Screen = Playing then
  begin
    for I := 0 to 3 do Used[I] := 0;
    for I := 0 to 269 do
      if G.Cells[I] <> 0 then DrawBlock(I, G.Cells[I]);
    for I := 0 to 2 do
    begin
      Index := PieceIndex(G.X, G.Y, G.Direction, I);
      DrawBlock(Index, G.Colors[I]);
    end;
    if mxvk_text('Score: ' + inttostr(G.Score), 25, 25, 255, 255, 255, 255) = 0 then FrameOK := false;
    if mxvk_text('Level: ' + inttostr(Level(G.Clears)), 25, 60, 255, 255, 255, 255) = 0 then FrameOK := false;
    if mxvk_text('Clears: ' + inttostr(G.Clears), 25, 95, 255, 255, 255, 255) = 0 then FrameOK := false;
  end;
  if Screen = Finished then
  begin
    Center('Game Over Your Score: ' + inttostr(G.Score), mxvk_height() div 2);
    Center('Tap or Enter to play again', mxvk_height() div 2 + 80);
  end;
  result := FrameOK;
end;

end.
