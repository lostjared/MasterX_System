program DarksideDemo;

const
  Width = 1280;
  Height = 720;
  RadiansPerDegree = 0.01745329252;
  KeyLeft = 1073741904;
  KeyRight = 1073741903;
  KeyUp = 1073741906;
  KeyDown = 1073741905;
  KeyMinus = 45;
  KeyEqual = 61;

var
  Root, Font, BeamObj, BeamVert, BeamFrag, PrismObj, PrismVert, PrismFrag, Gradient: string;
  Beam, Prism: integer;
  StartTicks, PreviousTicks, NowTicks: integer;
  Elapsed, FrameSeconds, Spin, YawDegrees, PitchDegrees, Distance: real;
  LastX, LastY, X, Y, Yaw, Pitch, Horizontal, EyeX, EyeY, EyeZ: real;
  Held, Dragging, TitleWidth, TitleX: integer;
  PadCount: integer;
  PadReady: boolean;

function Clamp(Value, Low, High: real): real;
begin
  result := Value;
  if result < Low then result := Low;
  if result > High then result := High;
end;

function DrawFrame: integer;
var Count, StickX, StickY: integer;
begin
  X := mxvk_mouse_x();
  Y := mxvk_mouse_y();
  Held := mxvk_mouse_button_down(1);
  if (Dragging <> 0) and (Held <> 0) then
  begin
    YawDegrees := YawDegrees + (X - LastX) * 0.35;
    PitchDegrees := Clamp(PitchDegrees + (Y - LastY) * 0.35, -55.0, 55.0);
  end;
  LastX := X;
  LastY := Y;
  Dragging := Held;
  Distance := Distance - 0.35 * mxvk_mouse_wheel_y();

  NowTicks := mxvk_ticks();
  FrameSeconds := Clamp((NowTicks - PreviousTicks) / 1000.0, 0.0, 0.1);
  PreviousTicks := NowTicks;
  Count := mxvk_gamepads();
  if Count <> PadCount then
  begin
    mxvk_gamepad_close();
    PadCount := Count;
    PadReady := false;
    if Count > 0 then PadReady := mxvk_gamepad_open(0) <> 0;
  end;
  if PadReady then
  begin
    StickX := mxvk_gamepad_axis(0);
    StickY := mxvk_gamepad_axis(1);
    if (StickX < -16000) or (mxvk_gamepad_button(13) <> 0) then YawDegrees := YawDegrees - 75.0 * FrameSeconds;
    if (StickX > 16000) or (mxvk_gamepad_button(14) <> 0) then YawDegrees := YawDegrees + 75.0 * FrameSeconds;
    if (StickY < -16000) or (mxvk_gamepad_button(11) <> 0) then PitchDegrees := PitchDegrees - 60.0 * FrameSeconds;
    if (StickY > 16000) or (mxvk_gamepad_button(12) <> 0) then PitchDegrees := PitchDegrees + 60.0 * FrameSeconds;
    if mxvk_gamepad_button(0) <> 0 then Distance := Distance - 2.5 * FrameSeconds;
    if mxvk_gamepad_button(1) <> 0 then Distance := Distance + 2.5 * FrameSeconds;
  end;
  if mxvk_key_down(KeyLeft) <> 0 then YawDegrees := YawDegrees - 75.0 * FrameSeconds;
  if mxvk_key_down(KeyRight) <> 0 then YawDegrees := YawDegrees + 75.0 * FrameSeconds;
  if mxvk_key_down(KeyUp) <> 0 then PitchDegrees := PitchDegrees - 60.0 * FrameSeconds;
  if mxvk_key_down(KeyDown) <> 0 then PitchDegrees := PitchDegrees + 60.0 * FrameSeconds;
  if mxvk_key_down(KeyMinus) <> 0 then Distance := Distance + 2.5 * FrameSeconds;
  if mxvk_key_down(KeyEqual) <> 0 then Distance := Distance - 2.5 * FrameSeconds;
  PitchDegrees := Clamp(PitchDegrees, -55.0, 55.0);
  Distance := Clamp(Distance, 2.0, 10.0);
  Elapsed := (NowTicks - StartTicks) / 1000.0;
  Spin := Elapsed * 0.55;
  Yaw := YawDegrees * RadiansPerDegree;
  Pitch := PitchDegrees * RadiansPerDegree;
  Horizontal := Distance * cos(Pitch);
  EyeX := Horizontal * sin(Yaw);
  EyeY := 0.35 + Distance * sin(Pitch);
  EyeZ := Horizontal * cos(Yaw);
  TitleX := (mxvk_width() - TitleWidth) div 2;
  if TitleX < 0 then TitleX := 0;

  if mxvk_camera(EyeX, EyeY, EyeZ, 0.0, 0.35, 0.0, 48.0, 0.1, 100.0) = 0 then
  begin result := 3; exit; end;
  if mxvk_model_params(Beam, Elapsed, Spin, 1.0, 1.0) = 0 then
  begin result := 3; exit; end;
  if mxvk_model_draw(Beam, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0) = 0 then
  begin result := 3; exit; end;
  if mxvk_model_params(Prism, Elapsed, 0.0, 0.0, 0.42) = 0 then
  begin result := 3; exit; end;
  if mxvk_model_draw(Prism, 0.0, 0.0, 0.0, 0.0, Spin, 0.0, 1.18) = 0 then
  begin result := 3; exit; end;
  if mxvk_text('MXVM Prism', TitleX, 24, 255, 255, 255, 255) = 0 then
  begin result := 3; exit; end;
  if mxvk_present() < 0 then
  begin result := 3; exit; end;
  result := 0;
end;

begin
  Root := '.';
  Font := './data/font.ttf';
  BeamObj := './data/beam.obj';
  BeamVert := './data/beam3d.vert.spv';
  BeamFrag := './data/beam3d.frag.spv';
  PrismObj := './data/pyramid.obj';
  PrismVert := './data/dark.vert.spv';
  PrismFrag := './data/dark.frag.spv';
  Gradient := './data/gradient_mix.frag.spv';

  if mxvk_open_window('MXVK Dark Crystal Pyramid', Width, Height, 0, 0) = 0 then
    halt(1);
  if mxvk_clear_color(0, 0, 0, 255) = 0 then
  begin mxvk_close(); halt(2); end;
  if mxvk_font(Font, 48) = 0 then
  begin mxvk_close(); halt(2); end;

  Beam := mxvk_model_load_ex(BeamObj, BeamVert, BeamFrag, '', '', 1, 0);
  if Beam = 0 then
  begin mxvk_close(); halt(2); end;
  Prism := mxvk_model_load_ex(PrismObj, PrismVert, PrismFrag, '', '', 1, 1);
  if Prism = 0 then
  begin mxvk_close(); halt(2); end;
  if mxvk_post_shader(Gradient) = 0 then
  begin mxvk_close(); halt(2); end;
  if mxvk_post_time(1) = 0 then
  begin mxvk_close(); halt(2); end;

  TitleWidth := mxvk_text_width('MXVM Prism');
  YawDegrees := 0.0;
  PitchDegrees := 0.0;
  Distance := 5.35;
  LastX := 0.0;
  LastY := 0.0;
  Dragging := 0;
  StartTicks := mxvk_ticks();
  PreviousTicks := StartTicks;
  while mxvk_running() <> 0 do
  begin
    if DrawFrame <> 0 then break;
  end;
  mxvk_gamepad_close();
  mxvk_close();
end.
