unit KongFiles;

interface

const
  MapWidth = 64;
  MapHeight = 48;
  LevelCount = 9;
  ScoreCount = 10;

var
  HeroStartX, HeroStartY, GrandmaStartX, GrandmaStartY, OrbGoal: integer;

function LoadLevel(number: integer): boolean;
function CurrentLevelName: string;
function TileAt(x, y: integer): integer;
function SolidAt(x, y: integer): boolean;
procedure LoadScores;
function ScoreName(index: integer): string;
function ScoreValue(index: integer): integer;
function SaveScore(name: string; points: integer): boolean;

implementation

const
  MapHeader = 16;
  NameBytes = 255;
  MapOrbOffset = MapHeader + MapWidth * MapHeight * 4;
  MapNameOffset = MapOrbOffset + 4;
  MapFileSize = MapNameOffset + NameBytes + 1;
  ScoreOffset = NameBytes + 1;
  ScoreStride = ScoreOffset + 4;
  StoredScores = 11;
  ScoreFileSize = StoredScores * ScoreStride;

var
  LevelName: string;
  { MXVM stores integer array elements as native 64-bit little-endian words. }
  BinaryWords: array of integer;
  ByteShift: array of integer;
  Tiles: array of integer;
  Scores: array of integer;
  ScoreNames: array of integer;

procedure InitBuffers;
var i: integer;
begin
  if length(ByteShift) <> 0 then exit;
  SetLength(ByteShift, 8);
  SetLength(BinaryWords, (MapFileSize + 7) div 8);
  SetLength(Tiles, MapWidth * MapHeight);
  SetLength(Scores, StoredScores);
  SetLength(ScoreNames, StoredScores * NameBytes);
  ByteShift[0] := 1;
  for i := 1 to 7 do
    ByteShift[i] := ByteShift[i - 1] * 256;
end;

function ReadByte(offset: integer): integer;
var wordValue, part, byteValue: integer;
begin
  wordValue := BinaryWords[offset div 8];
  part := offset mod 8;
  byteValue := wordValue div ByteShift[part] mod 256;
  { Integer division rounds toward zero, so adjust negative partial words. }
  if (wordValue < 0) and (wordValue mod ByteShift[part] <> 0) then
    byteValue := byteValue - 1;
  if byteValue < 0 then byteValue := byteValue + 256;
  ReadByte := byteValue;
end;

procedure WriteByte(offset, value: integer);
var index, part, previous, wordValue: integer;
begin
  index := offset div 8;
  part := offset mod 8;
  previous := ReadByte(offset);
  if part = 7 then
  begin
    if previous >= 128 then previous := previous - 256;
    if value >= 128 then value := value - 256;
  end;
  wordValue := BinaryWords[index] - previous * ByteShift[part];
  BinaryWords[index] := wordValue + value * ByteShift[part];
end;

function ReadInt32(offset: integer): integer;
var wordValue, value: integer;
begin
  { All 32-bit fields in the original files start at a four-byte boundary. }
  wordValue := BinaryWords[offset div 8];
  value := wordValue mod 4294967296;
  if offset mod 8 = 4 then
  begin
    if (wordValue < 0) and (value <> 0) then
      value := wordValue div 4294967296 - 1
    else
      value := wordValue div 4294967296;
  end;
  if value < 0 then value := value + 4294967296;
  if value >= 2147483648 then value := value - 4294967296;
  ReadInt32 := value;
end;

procedure WriteInt32(offset, value: integer);
var i: integer;
begin
  if value < 0 then value := value + 4294967296;
  for i := 0 to 3 do
  begin
    WriteByte(offset + i, value mod 256);
    value := value div 256;
  end;
end;

function ReadName(offset: integer; fromScores: boolean): string;
var i, value: integer;
    name: string;
begin
  name := '';
  i := 0;
  while i < NameBytes do
  begin
    if fromScores then value := ScoreNames[offset + i]
    else value := ReadByte(offset + i);
    if value = 0 then break;
    if (value < 32) or (value > 126) then value := 63;
    name := format_text('%s%c', name, value);
    i := i + 1;
  end;
  ReadName := name;
end;

procedure SetScoreName(index: integer; name: string);
var i, count: integer;
begin
  count := length(name);
  if count >= NameBytes then count := NameBytes - 1;
  for i := 0 to count - 1 do
    ScoreNames[index * NameBytes + i] := strat(name, i);
  for i := count to NameBytes - 1 do ScoreNames[index * NameBytes + i] := 0;
end;

function ReadFile(path: string; expected: integer): boolean;
var handle: pointer;
    size, count, status: integer;
begin
  ReadFile := false;
  handle := fopen(path, 'rb');
  if handle = nil then exit;
  size := fsize(handle);
  count := 0;
  if size = expected then count := fread(BinaryWords, 1, expected, handle);
  status := fclose(handle);
  ReadFile := (count = expected) and (status = 0);
end;

function LoadLevel(number: integer): boolean;
var i, tile: integer;
    path: string;
begin
  LoadLevel := false;
  InitBuffers;
  path := format_text('assets/level%lld.smk', number);
  if not ReadFile(path, MapFileSize) then
  begin
    writeln('Could not read level file ', path);
    exit;
  end;
  HeroStartX := ReadInt32(0);
  HeroStartY := ReadInt32(4);
  GrandmaStartX := ReadInt32(8);
  GrandmaStartY := ReadInt32(12);
  OrbGoal := ReadInt32(MapOrbOffset);
  if (HeroStartX < 0) or (HeroStartX >= MapWidth - 1) or
     (GrandmaStartX < 0) or (GrandmaStartX >= MapWidth - 1) or
     (HeroStartY < 0) or (HeroStartY >= MapHeight - 4) or
     (GrandmaStartY < 0) or (GrandmaStartY >= MapHeight - 4) or (OrbGoal < 2) then
  begin
    writeln('Invalid spawn position or orb goal in ', path);
    exit;
  end;
  for i := 0 to MapWidth * MapHeight - 1 do
  begin
    tile := ReadInt32(MapHeader + i * 4);
    if (tile < 0) or (tile > 13) then
    begin
      writeln('Invalid tile in ', path);
      exit;
    end;
    Tiles[i] := tile;
  end;
  LevelName := ReadName(MapNameOffset, false);
  LoadLevel := true;
end;

function CurrentLevelName: string;
begin
  CurrentLevelName := LevelName;
end;

function TileAt(x, y: integer): integer;
begin
  TileAt := 0;
  if (x >= 0) and (x < MapWidth) and (y >= 0) and (y < MapHeight) then
    TileAt := Tiles[x * MapHeight + y];
end;

function SolidAt(x, y: integer): boolean;
var tile: integer;
begin
  if (x < 0) or (x >= MapWidth) or (y < 0) then
    SolidAt := true
  else
  begin
    tile := TileAt(x, y);
    SolidAt := (tile <> 0) and (tile <> 9);
  end;
end;

procedure LoadScores;
var i, j: integer;
    loaded: boolean;
begin
  InitBuffers;
  loaded := ReadFile('scores.dat', ScoreFileSize);
  if not loaded then loaded := ReadFile('assets/scores.dat', ScoreFileSize);
  for i := 0 to StoredScores - 1 do
  begin
    if loaded then
    begin
      for j := 0 to NameBytes - 1 do
        ScoreNames[i * NameBytes + j] := ReadByte(i * ScoreStride + j);
      Scores[i] := ReadInt32(i * ScoreStride + ScoreOffset);
    end
    else
    begin
      SetScoreName(i, 'Null User');
      Scores[i] := 0;
    end;
  end;
end;

function ScoreName(index: integer): string;
begin
  ScoreName := ReadName(index * NameBytes, true);
end;

function ScoreValue(index: integer): integer;
begin
  ScoreValue := Scores[index];
end;

function SaveScore(name: string; points: integer): boolean;
var i, j, written, status: integer;
    handle: pointer;
begin
  i := ScoreCount - 1;
  while i > 0 do
  begin
    if Scores[i - 1] >= points then break;
    Scores[i] := Scores[i - 1];
    for j := 0 to NameBytes - 1 do
      ScoreNames[i * NameBytes + j] := ScoreNames[(i - 1) * NameBytes + j];
    i := i - 1;
  end;
  Scores[i] := points;
  SetScoreName(i, name);

  for i := 0 to (ScoreFileSize - 1) div 8 do BinaryWords[i] := 0;
  for i := 0 to StoredScores - 1 do
  begin
    for j := 0 to NameBytes - 1 do
      WriteByte(i * ScoreStride + j, ScoreNames[i * NameBytes + j]);
    WriteInt32(i * ScoreStride + ScoreOffset, Scores[i]);
  end;

  SaveScore := false;
  handle := fopen('scores.dat', 'wb');
  if handle = nil then exit;
  written := fwrite(BinaryWords, 1, ScoreFileSize, handle);
  status := fclose(handle);
  SaveScore := (written = ScoreFileSize) and (status = 0);
end;

end.
