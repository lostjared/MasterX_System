program Columns;

{ A small Columns-style falling-gem game using the MXVM SDL module.
  Move: Left/Right    Rotate: Up    Soft drop: Down    Quit: Escape }

const
  BOARD_W = 6;
  BOARD_H = 13;
  CELL = 42;
  BOARD_X = 40;
  BOARD_Y = 20;
  WIN_W = 520;
  WIN_H = 610;
  FRAME_MS = 16;
  DROP_MS = 650;
  SDL_QUIT_EVENT = 256;
  SDL_KEYDOWN = 768;
  KEY_ESCAPE = 27;
  KEY_LEFT = 1073741904;
  KEY_RIGHT = 1073741903;
  KEY_DOWN = 1073741905;
  KEY_UP = 1073741906;

var
  window_id, renderer_id, font_id: integer;
  running, game_over: integer;
  board: array[0..77] of integer;
  marked: array[0..77] of integer;
  piece_x, piece_y: integer;
  gem0, gem1, gem2: integer;
  next_gem0, next_gem1, next_gem2: integer;
  score, last_drop: integer;

function InBounds(cx, cy: integer): integer;
begin
  if (cx >= 0) and (cx < BOARD_W) and (cy >= 0) and (cy < BOARD_H) then
    InBounds := 1
  else
    InBounds := 0;
end;

procedure ClearBoard;
var
  i: integer;
begin
  for i := 0 to BOARD_W * BOARD_H - 1 do
  begin
    board[i] := 0;
    marked[i] := 0;
  end;
end;

function CellAt(cx, cy: integer): integer;
begin
  if InBounds(cx, cy) = 0 then
    CellAt := -1
  else
    CellAt := board[cy * BOARD_W + cx];
end;

procedure NewColumn;
begin
  piece_x := BOARD_W div 2;
  piece_y := 0;
  gem0 := next_gem0;
  gem1 := next_gem1;
  gem2 := next_gem2;
  next_gem0 := (rand() mod 5) + 1;
  next_gem1 := (rand() mod 5) + 1;
  next_gem2 := (rand() mod 5) + 1;
  if (CellAt(piece_x, 0) <> 0) or
     (CellAt(piece_x, 1) <> 0) or
     (CellAt(piece_x, 2) <> 0) then
    game_over := 1;
end;

function CanMove(nx, ny: integer): integer;
begin
  if (ny < 0) or (ny + 2 >= BOARD_H) then
  begin
    CanMove := 0;
    exit;
  end;
  if CellAt(nx, ny) <> 0 then
  begin
    CanMove := 0;
    exit;
  end;
  if CellAt(nx, ny + 1) <> 0 then
  begin
    CanMove := 0;
    exit;
  end;
  if CellAt(nx, ny + 2) <> 0 then
  begin
    CanMove := 0;
    exit;
  end;
  CanMove := 1;
end;

procedure MarkDirection(sx, sy, dx, dy: integer);
var
  color, count, nx, ny, i, mx, my: integer;
begin
  color := CellAt(sx, sy);
  if color <= 0 then
    exit;

  count := 1;
  nx := sx + dx;
  ny := sy + dy;
  while CellAt(nx, ny) = color do
  begin
    count := count + 1;
    nx := nx + dx;
    ny := ny + dy;
  end;

  nx := sx - dx;
  ny := sy - dy;
  while CellAt(nx, ny) = color do
  begin
    count := count + 1;
    nx := nx - dx;
    ny := ny - dy;
  end;

  if count >= 3 then
  begin
    i := -count + 1;
    while i <= count - 1 do
    begin
      mx := sx + i * dx;
      my := sy + i * dy;
      if InBounds(mx, my) <> 0 then
        marked[my * BOARD_W + mx] := 1;
      i := i + 1;
    end;
  end;
end;

procedure DropBoard;
var
  cx, cy, write_y, value: integer;
begin
  for cx := 0 to BOARD_W - 1 do
  begin
    write_y := BOARD_H - 1;
    cy := BOARD_H - 1;
    while cy >= 0 do
    begin
      value := board[cy * BOARD_W + cx];
      if value <> 0 then
      begin
        board[write_y * BOARD_W + cx] := value;
        write_y := write_y - 1;
      end;
      cy := cy - 1;
    end;
    while write_y >= 0 do
    begin
      board[write_y * BOARD_W + cx] := 0;
      write_y := write_y - 1;
    end;
  end;
end;

function RemoveMatches: integer;
var
  cx, cy, i, removed: integer;
begin
  for i := 0 to BOARD_W * BOARD_H - 1 do
    marked[i] := 0;

  for cy := 0 to BOARD_H - 1 do
    for cx := 0 to BOARD_W - 1 do
    begin
      MarkDirection(cx, cy, 1, 0);
      MarkDirection(cx, cy, 0, 1);
      MarkDirection(cx, cy, 1, 1);
      MarkDirection(cx, cy, 1, -1);
    end;

  removed := 0;
  for i := 0 to BOARD_W * BOARD_H - 1 do
    if marked[i] <> 0 then
    begin
      board[i] := 0;
      removed := removed + 1;
    end;
  if removed > 0 then
    DropBoard;
  RemoveMatches := removed;
end;

procedure ResolveMatches;
var
  removed: integer;
begin
  removed := RemoveMatches;
  while removed > 0 do
  begin
    score := score + removed * 10;
    removed := RemoveMatches;
  end;
end;

procedure LockColumn;
begin
  board[piece_y * BOARD_W + piece_x] := gem0;
  board[(piece_y + 1) * BOARD_W + piece_x] := gem1;
  board[(piece_y + 2) * BOARD_W + piece_x] := gem2;
  ResolveMatches;
  NewColumn;
end;

procedure DropColumn;
begin
  if CanMove(piece_x, piece_y + 1) <> 0 then
    piece_y := piece_y + 1
  else
    LockColumn;
end;

procedure DrawGem(cx, cy, color: integer);
var
  px, py, r, g, b, inset: integer;
begin
  if color = 1 then begin r := 235; g := 70; b := 75; end
  else if color = 2 then begin r := 75; g := 135; b := 245; end
  else if color = 3 then begin r := 80; g := 210; b := 115; end
  else if color = 4 then begin r := 245; g := 205; b := 65; end
  else begin r := 190; g := 90; b := 225; end;
  px := BOARD_X + cx * CELL;
  py := BOARD_Y + cy * CELL;
  inset := 3;
  sdl_set_draw_color(renderer_id, r, g, b, 255);
  sdl_fill_rect(renderer_id, px + inset, py + inset, CELL - inset * 2, CELL - inset * 2);
  sdl_set_draw_color(renderer_id, 255, 255, 255, 70);
  sdl_fill_rect(renderer_id, px + 8, py + 8, 8, 8);
end;

procedure DrawPreviewGem(px, py, color: integer);
var
  r, g, b: integer;
begin
  if color = 1 then begin r := 235; g := 70; b := 75; end
  else if color = 2 then begin r := 75; g := 135; b := 245; end
  else if color = 3 then begin r := 80; g := 210; b := 115; end
  else if color = 4 then begin r := 245; g := 205; b := 65; end
  else begin r := 190; g := 90; b := 225; end;
  sdl_set_draw_color(renderer_id, r, g, b, 255);
  sdl_fill_rect(renderer_id, px + 3, py + 3, 30, 30);
  sdl_set_draw_color(renderer_id, 255, 255, 255, 70);
  sdl_fill_rect(renderer_id, px + 8, py + 8, 7, 7);
end;

procedure Render;
var
  cx, cy, value: integer;
begin
  sdl_set_draw_color(renderer_id, 12, 14, 28, 255);
  sdl_clear(renderer_id);
  sdl_set_draw_color(renderer_id, 35, 38, 65, 255);
  sdl_fill_rect(renderer_id, BOARD_X - 5, BOARD_Y - 5,
    BOARD_W * CELL + 10, BOARD_H * CELL + 10);

  for cy := 0 to BOARD_H - 1 do
    for cx := 0 to BOARD_W - 1 do
    begin
      value := board[cy * BOARD_W + cx];
      if value = 0 then
      begin
        sdl_set_draw_color(renderer_id, 22, 24, 44, 255);
        sdl_fill_rect(renderer_id, BOARD_X + cx * CELL + 2,
          BOARD_Y + cy * CELL + 2, CELL - 4, CELL - 4);
      end
      else
        DrawGem(cx, cy, value);
    end;

  if game_over = 0 then
  begin
    DrawGem(piece_x, piece_y, gem0);
    DrawGem(piece_x, piece_y + 1, gem1);
    DrawGem(piece_x, piece_y + 2, gem2);
  end;

  sdl_set_draw_color(renderer_id, 80, 85, 125, 255);
  sdl_fill_rect(renderer_id, 325, 120, 150, 4);
  sdl_fill_rect(renderer_id, 325, 124, 4, 240);
  sdl_draw_text(renderer_id, font_id, 'COLUMNS', 325, 35, 255, 255, 255, 255);
  sdl_draw_text(renderer_id, font_id, 'Score: ' + inttostr(score), 325, 65, 255, 220, 100, 255);
  sdl_draw_text(renderer_id, font_id, 'Next:', 325, 100, 220, 220, 220, 255);
  DrawPreviewGem(385, 135, next_gem0);
  DrawPreviewGem(385, 168, next_gem1);
  DrawPreviewGem(385, 201, next_gem2);
  if game_over <> 0 then
  begin
    sdl_draw_text(renderer_id, font_id, 'GAME OVER', 325, 390, 255, 90, 90, 255);
    sdl_draw_text(renderer_id, font_id, 'Press Up to restart', 325, 420, 220, 220, 220, 255);
  end
  else
  begin
    sdl_draw_text(renderer_id, font_id, 'Arrows: move/drop', 325, 390, 220, 220, 220, 255);
    sdl_draw_text(renderer_id, font_id, 'Up: rotate', 325, 420, 220, 220, 220, 255);
  end;
  sdl_present(renderer_id);
end;

procedure ResetGame;
begin
  ClearBoard;
  score := 0;
  game_over := 0;
  next_gem0 := (rand() mod 5) + 1;
  next_gem1 := (rand() mod 5) + 1;
  next_gem2 := (rand() mod 5) + 1;
  NewColumn;
  last_drop := sdl_get_ticks();
end;

procedure HandleInput;
var
  event_value, key_value, temp: integer;
begin
  event_value := sdl_poll_event();
  while event_value <> 0 do
  begin
    if sdl_get_event_type() = SDL_QUIT_EVENT then
      running := 0;
    if sdl_get_event_type() = SDL_KEYDOWN then
    begin
      key_value := sdl_get_key_code();
      if key_value = KEY_ESCAPE then
        running := 0
      else if (game_over <> 0) and (key_value = KEY_UP) then
        ResetGame
      else if game_over = 0 then
      begin
        if (key_value = KEY_LEFT) and (CanMove(piece_x - 1, piece_y) <> 0) then
          piece_x := piece_x - 1
        else if (key_value = KEY_RIGHT) and (CanMove(piece_x + 1, piece_y) <> 0) then
          piece_x := piece_x + 1
        else if key_value = KEY_DOWN then
          DropColumn
        else if key_value = KEY_UP then
        begin
          temp := gem0;
          gem0 := gem1;
          gem1 := gem2;
          gem2 := temp;
        end;
      end;
    end;
    event_value := sdl_poll_event();
  end;
end;

var
  frame_start, frame_time, wait_time: integer;
begin
  if sdl_init() <> 0 then
    halt(1);
  { A cycles colors or restarts. Start also restarts. }
  sdl_bind_gamepad(0, 82);
  sdl_bind_gamepad(6, 82);
  sdl_bind_gamepad(4, 41);
  window_id := sdl_create_window('MXVM Columns', 100, 100, WIN_W, WIN_H, 4);
  renderer_id := sdl_create_renderer(window_id, -1, 2);
  if (window_id = -1) or (renderer_id = -1) then
  begin
    sdl_quit();
    halt(1);
  end;

  if sdl_init_text() <> 1 then
  begin
    sdl_destroy_renderer(renderer_id);
    sdl_destroy_window(window_id);
    sdl_quit();
    halt(1);
  end;
  font_id := sdl_load_font('font.ttf', 16);
  if font_id = -1 then
  begin
    sdl_quit_text();
    sdl_destroy_renderer(renderer_id);
    sdl_destroy_window(window_id);
    sdl_quit();
    halt(1);
  end;

  seed_random();
  running := 1;
  ResetGame;
  while running = 1 do
  begin
    frame_start := sdl_get_ticks();
    HandleInput;
    if (game_over = 0) and (frame_start - last_drop >= DROP_MS) then
    begin
      last_drop := frame_start;
      DropColumn;
    end;
    Render;
    frame_time := sdl_get_ticks() - frame_start;
    wait_time := FRAME_MS - frame_time;
    if wait_time > 0 then
      sdl_delay(wait_time);
  end;

  sdl_quit_text();
  sdl_destroy_renderer(renderer_id);
  sdl_destroy_window(window_id);
  sdl_quit();
end.
