program RandomPixels;
const
    WIDTH = 640;
    HEIGHT = 480;
    SDL_PIXELFORMAT_ARGB8888 = 372645892;
    SDL_TEXTUREACCESS_STREAMING = 1;
    SDL_QUIT = 256;
    SDL_KEYDOWN = 768;
    SDLK_ESCAPE = 27;
var
    window_id, renderer, texture_id, event_type: integer;
    running, failed: boolean;
begin
    if sdl_init() <> 0 then
    begin
        writeln('Failed to initialize SDL');
        halt(1);
    end;

    window_id := sdl_create_window('Random Pixels', 100, 100, WIDTH, HEIGHT, 0);
    if window_id = -1 then
    begin
        writeln('Failed to create window');
        sdl_quit();
        halt(1);
    end;

    renderer := sdl_create_renderer(window_id, -1, 2);
    if renderer = -1 then
    begin
        writeln('Failed to create renderer');
        sdl_destroy_window(window_id);
        sdl_quit();
        halt(1);
    end;

    texture_id := sdl_create_texture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                     SDL_TEXTUREACCESS_STREAMING, WIDTH, HEIGHT);
    if texture_id = -1 then
    begin
        writeln('Failed to create streaming texture');
        sdl_destroy_renderer(renderer);
        sdl_destroy_window(window_id);
        sdl_quit();
        halt(1);
    end;

    failed := false;
    running := true;
    while running do
    begin
        while sdl_poll_event() <> 0 do
        begin
            event_type := sdl_get_event_type();
            if event_type = SDL_QUIT then
                running := false;
            if (event_type = SDL_KEYDOWN) and (sdl_get_key_code() = SDLK_ESCAPE) then
                running := false;
        end;
        if running then
        begin
            if sdl_fill_noise_texture(texture_id) = 1 then
            begin
                sdl_render_texture(renderer, texture_id, -1, -1, -1, -1, -1, -1, -1, -1);
                sdl_present(renderer);
                sdl_delay(16);
            end
            else
            begin
                writeln('Failed to fill streaming texture');
                failed := true;
                running := false;
            end;
        end;
    end;

    sdl_destroy_texture(texture_id);
    sdl_destroy_renderer(renderer);
    sdl_destroy_window(window_id);
    sdl_quit();
    if failed then
        halt(1);
end.
