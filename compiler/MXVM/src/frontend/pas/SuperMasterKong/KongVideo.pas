unit KongVideo;

interface

const
  ScreenWidth = 1024;
  ScreenHeight = 768;
  TileSize = 16;
  FacingLeft = -1;
  FacingRight = 1;

  KeyEnter = 13;
  KeyBackspace = 8;
  KeyUp = 1073741906;
  KeyDown = 1073741905;
  ScanLeft = 80;
  ScanRight = 79;

function OpenVideo: boolean;
procedure CloseVideo;
procedure BeginFrame;
procedure EndFrame;
procedure DrawIntro;
procedure DrawTitle;
procedure DrawPanel;
procedure DrawCreditsImages;
procedure DrawTile(tile, x, y: integer);
procedure DrawHero(frame, direction, x, y: integer);
procedure DrawGrandma(frame, direction, x, y: integer);
procedure DrawBullet(x, y: integer);
procedure DrawOrb(x, y, shade: integer);
procedure LabelAt(msg: string; x, y, r, g, b: integer);

implementation

var
  WindowID, RendererID, FontID: integer;
  IntroID, TitleID, PortraitID, LogoID, BulletID: integer;
  TileIDs: array of integer;
  HeroIDs, GrandmaIDs: array of integer;
  TextReady, SDLReady, ImagesReady: boolean;

function Image(name: string; transparent: boolean): integer;
var path: string;
    texture: integer;
begin
  path := format_text('assets/images/%s.bmp', name);
  if transparent then
    texture := sdl_load_texture_color_key_rgb(RendererID, path, 255, 255, 255)
  else
    texture := sdl_load_texture(RendererID, path);
  if texture < 0 then
  begin
    writeln('Could not load image ', path);
    ImagesReady := false;
  end;
  Image := texture;
end;

function OpenVideo: boolean;
var i, facing, index: integer;
    suffix, name: string;
begin
  OpenVideo := false;
  WindowID := -1;
  RendererID := -1;
  SDLReady := sdl_init() = 0;
  if not SDLReady then
  begin
    writeln('Could not initialize SDL.');
    exit;
  end;
  { A jumps, B shoots, Start selects or enters a level. }
  sdl_bind_gamepad(0, 4);
  sdl_bind_gamepad(1, 22);
  sdl_bind_gamepad(6, 40);
  sdl_bind_gamepad(4, 42);
  WindowID := sdl_create_window('SuperMasterKong', 100, 100, ScreenWidth, ScreenHeight, 0);
  if WindowID < 0 then
  begin
    writeln('Could not open the game window.');
    exit;
  end;
  RendererID := sdl_create_renderer(WindowID, -1, 0);
  if RendererID < 0 then
  begin
    writeln('Could not create the SDL renderer.');
    exit;
  end;
  TextReady := sdl_init_text() <> 0;
  if not TextReady then
  begin
    writeln('Could not initialize SDL_ttf.');
    exit;
  end;
  FontID := sdl_load_font('assets/Hack-Regular.ttf', 16);
  if FontID < 0 then
  begin
    writeln('Could not load assets/Hack-Regular.ttf.');
    exit;
  end;

  SetLength(TileIDs, 14);
  SetLength(HeroIDs, 20);
  SetLength(GrandmaIDs, 20);
  ImagesReady := true;
  IntroID := Image('intro', false);
  TitleID := Image('start', false);
  PortraitID := Image('jared', false);
  LogoID := Image('mx', false);
  BulletID := Image('shot', true);

  TileIDs[0] := Image('black', false);
  TileIDs[1] := Image('bluebrick', false);
  TileIDs[2] := Image('sand1', false);
  TileIDs[3] := Image('sand2', false);
  TileIDs[4] := Image('stone', false);
  TileIDs[5] := Image('stone2', false);
  TileIDs[6] := Image('stone3', false);
  TileIDs[7] := Image('stone4', false);
  TileIDs[8] := Image('snow', false);
  TileIDs[9] := Image('bluesky', false);
  TileIDs[10] := Image('eblock', false);
  TileIDs[11] := Image('red_brick', false);
  TileIDs[12] := Image('grass', false);
  TileIDs[13] := Image('brick', false);

  for facing := 0 to 1 do
  begin
    suffix := '';
    if facing = 1 then suffix := '_l';
    for i := 0 to 9 do
    begin
      index := i + facing * 10;
      if i < 4 then name := format_text('hero%lld%s', i + 1, suffix)
      else if i = 4 then name := format_text('hero_jump1%s', suffix)
      else name := format_text('hero_shot%lld%s', i - 4, suffix);
      HeroIDs[index] := Image(name, true);
      if i < 5 then name := format_text('grandma_%lld%s', i + 1, suffix)
      else name := format_text('grandma_die%lld%s', i - 4, suffix);
      GrandmaIDs[index] := Image(name, true);
    end;
  end;
  sdl_show_cursor(0);
  OpenVideo := ImagesReady;
end;

procedure CloseVideo;
begin
  if TextReady then sdl_quit_text();
  { The SDL module releases all textures before it destroys their renderer. }
  if SDLReady then sdl_quit();
end;

procedure BeginFrame;
begin
  sdl_set_draw_color(RendererID, 0, 0, 0, 255);
  sdl_clear(RendererID);
end;

procedure EndFrame;
begin
  sdl_present(RendererID);
end;

procedure Blit(texture, x, y, w, h: integer);
begin
  sdl_render_texture(RendererID, texture, -1, -1, -1, -1, x, y, w, h);
end;

procedure DrawIntro;
begin
  Blit(IntroID, 0, 0, ScreenWidth, ScreenHeight);
end;

procedure DrawTitle;
begin
  Blit(TitleID, 0, 0, ScreenWidth, ScreenHeight);
end;

procedure DrawPanel;
begin
  DrawTitle;
  sdl_set_draw_color(RendererID, 0, 0, 0, 255);
  sdl_fill_rect(RendererID, 10, 100, 1004, 658);
end;

procedure DrawCreditsImages;
begin
  Blit(PortraitID, 500, 250, 320, 240);
  Blit(LogoID, 500, 500, 440, 90);
end;

procedure DrawTile(tile, x, y: integer);
begin
  Blit(TileIDs[tile], x, y, TileSize, TileSize);
end;

procedure DrawHero(frame, direction, x, y: integer);
begin
  if direction = FacingLeft then frame := frame + 10;
  Blit(HeroIDs[frame], x, y, 32, 64);
end;

procedure DrawGrandma(frame, direction, x, y: integer);
begin
  if direction = FacingLeft then frame := frame + 10;
  Blit(GrandmaIDs[frame], x, y, 32, 64);
end;

procedure DrawBullet(x, y: integer);
begin
  Blit(BulletID, x, y, 11, 13);
end;

procedure DrawOrb(x, y, shade: integer);
var row, span: integer;
begin
  sdl_set_draw_color(RendererID, (shade * 47) mod 255, (shade * 73) mod 255,
                     (shade * 101) mod 255, 255);
  span := 0;
  for row := -10 to 10 do
  begin
    while span * span + row * row > 100 do span := span - 1;
    while (span + 1) * (span + 1) + row * row <= 100 do span := span + 1;
    sdl_draw_line(RendererID, x + 10 - span, y + 10 + row, x + 10 + span, y + 10 + row);
  end;
end;

procedure LabelAt(msg: string; x, y, r, g, b: integer);
begin
  sdl_draw_text(RendererID, FontID, msg, x, y, r, g, b, 255);
end;

end.
