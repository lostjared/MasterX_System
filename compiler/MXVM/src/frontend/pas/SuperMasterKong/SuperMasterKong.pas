program SuperMasterKong;

uses KongVideo, KongMenus, KongGame;

const
  SDLQuit = 256;
  SDLKeyDown = 768;
  KeyEscape = 27;
  FrameMillis = 33;

var
  Running, InGame: boolean;
  EventType, Key, Action, FrameStart, Remaining, Status: integer;

begin
  if not OpenVideo() then
  begin
    CloseVideo();
    halt(1);
  end;
  seed_random();
  OpenMenus();
  Running := true;
  InGame := false;
  Status := 0;

  while Running do
  begin
    FrameStart := sdl_get_ticks();
    while sdl_poll_event() <> 0 do
    begin
      EventType := sdl_get_event_type();
      if EventType = SDLQuit then Running := false;
      if EventType = SDLKeyDown then
      begin
        Key := sdl_get_key_code();
        if Key = KeyEscape then Running := false
        else if InGame then GameKey(Key)
        else MenuKey(Key);
      end;
    end;
    if not Running then break;

    if InGame then StepGame()
    else
    begin
      Action := StepMenus();
      if Action = MenuPlay then
      begin
        StartGame();
        InGame := true;
      end;
      if Action = MenuQuit then break;
    end;

    if InGame then
    begin
      if RunEnded() then
      begin
        FinishRun(RunWon(), KongGame.GameScore, KongGame.UsedCheat);
        InGame := false;
      end;
      if RunFailed() then
      begin
        Status := 2;
        break;
      end;
    end;

    BeginFrame();
    if InGame then DrawGame() else DrawMenus();
    EndFrame();
    Remaining := FrameMillis - (sdl_get_ticks() - FrameStart);
    if Remaining > 0 then sdl_delay(Remaining);
  end;
  CloseVideo();
  halt(Status);
end.
