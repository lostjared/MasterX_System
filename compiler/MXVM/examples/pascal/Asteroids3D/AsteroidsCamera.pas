unit AsteroidsCamera;

interface

uses AsteroidsFlight;

procedure ResetCamera;
procedure ToggleCamera;
procedure UpdateCamera(var View: Camera; var Player: Pilot; Delta: real);
function ScreenAim(var View: Camera; var Player: Pilot; ViewportW, ViewportH: integer;
                   var Screen: Vector3): boolean;

implementation

var
  Eye, Target, StartEye, StartTarget: Vector3;
  FirstPerson: boolean;
  BlendTime, CurrentBank, StartBank: real;

procedure ResetCamera;
begin
  FirstPerson := false;
  CurrentBank := 0.0;
  BlendTime := 0.75;
  Eye.X := 0.0;
  Eye.Y := 1.6;
  Eye.Z := 6.0;
  SetVector(Target, 0.0, 0.0, -6.0);
end;

procedure ToggleCamera;
begin
  FirstPerson := not FirstPerson;
  BlendTime := 0.0;
  StartBank := CurrentBank;
  StartEye.X := Eye.X;
  StartEye.Y := Eye.Y;
  StartEye.Z := Eye.Z;
  SetVector(StartTarget, Target.X, Target.Y, Target.Z);
end;

procedure Interpolate(var Dest, A, B: Vector3; T: real);
begin
  Dest.X := A.X + (B.X - A.X) * T;
  Dest.Y := A.Y + (B.Y - A.Y) * T;
  Dest.Z := A.Z + (B.Z - A.Z) * T;
end;

procedure UpdateCamera(var View: Camera; var Player: Pilot; Delta: real);
var Desired, Aim, LocalUp: Vector3;
    C, S, T, D, Scale, DesiredBank: real;
begin
  SetVector(Desired, Player.Position.X, Player.Position.Y, Player.Position.Z);
  SetVector(Aim, Player.Position.X, Player.Position.Y, Player.Position.Z);
  DesiredBank := 0.0;
  if FirstPerson then
  begin
    DesiredBank := Player.Roll;
    { Yaw * pitch * roll applied to the cockpit's local up vector. }
    C := cos(Player.Roll);
    S := sin(Player.Roll);
    SetVector(LocalUp, sin(Player.Yaw) * sin(Player.Pitch) * C - cos(Player.Yaw) * S,
              cos(Player.Pitch) * C, cos(Player.Yaw) * sin(Player.Pitch) * C + sin(Player.Yaw) * S);
    Scale := 1.55 * 2.5 / 1.18;
    AddScaled(Desired, Player.Forward, 0.30 * Scale);
    AddScaled(Desired, LocalUp, 0.16 * Scale);
    SetVector(Aim, Desired.X, Desired.Y, Desired.Z);
    AddScaled(Aim, Player.Forward, 8.0);
  end
  else
  begin
    AddScaled(Desired, Player.Forward, -6.0);
    Desired.Y := Desired.Y + 1.6;
    AddScaled(Aim, Player.Forward, 6.0);
  end;

  if BlendTime < 0.75 then
  begin
    BlendTime := BlendTime + Delta;
    T := Clamp(BlendTime / 0.75, 0.0, 1.0);
    T := T * T * (3.0 - 2.0 * T);
    CurrentBank := StartBank + (DesiredBank - StartBank) * T;
    Interpolate(Eye, StartEye, Desired, T);
    Interpolate(Target, StartTarget, Aim, T);
  end
  else
  begin
    CurrentBank := DesiredBank;
    T := 1.0;
    if not FirstPerson then T := 1.0 - exp(-10.0 * Delta);
    Interpolate(Eye, Eye, Desired, T);
    SetVector(Target, Aim.X, Aim.Y, Aim.Z);
  end;
  View.Bank := CurrentBank;
  View.Cockpit := FirstPerson;
  View.Transition := BlendTime < 0.75;
  SetVector(View.Eye, Eye.X, Eye.Y, Eye.Z);
  SetVector(View.Target, Target.X, Target.Y, Target.Z);
  D := sqrt(DistanceSquared(Target, Eye));
  if D < 0.0001 then
  begin
    AddScaled(View.Target, Player.Forward, 1.0);
    SetVector(Target, View.Target.X, View.Target.Y, View.Target.Z);
    D := 1.0;
  end;
  SetVector(View.Forward, (Target.X - Eye.X) / D, (Target.Y - Eye.Y) / D, (Target.Z - Eye.Z) / D);
  D := sqrt(View.Forward.X * View.Forward.X + View.Forward.Z * View.Forward.Z);
  if D < 0.0001 then
  begin
    View.Forward.Z := -0.0001;
    View.Target.Z := View.Eye.Z - 0.0001;
    D := 0.0001;
  end;
  SetVector(View.Right, -View.Forward.Z / D, 0.0, View.Forward.X / D);
  SetVector(View.Up, -View.Right.Z * View.Forward.Y, D, View.Right.X * View.Forward.Y);
end;

function Dot(var A, B: Vector3): real;
begin
  result := A.X * B.X + A.Y * B.Y + A.Z * B.Z;
end;

function ScreenAim(var View: Camera; var Player: Pilot; ViewportW, ViewportH: integer;
                   var Screen: Vector3): boolean;
var Aim: Vector3;
    Depth, Focal, X, Y: real;
begin
  result := false;
  Aim.X := Player.Position.X - View.Eye.X;
  Aim.Y := Player.Position.Y - View.Eye.Y;
  Aim.Z := Player.Position.Z - View.Eye.Z;
  AddScaled(Aim, Player.Forward, 120.08);
  Depth := Dot(Aim, View.Forward);
  if Depth <= 0.1 then exit;
  Focal := ViewportH * 0.5 / tan(25.0 * Tau / 360.0);
  X := Dot(Aim, View.Right) * Focal / Depth;
  Y := Dot(Aim, View.Up) * Focal / Depth;
  Screen.X := Clamp(ViewportW * 0.5 + X * cos(View.Bank) + Y * sin(View.Bank), 20.0, ViewportW - 20.0);
  Screen.Y := Clamp(ViewportH * 0.5 - Y * cos(View.Bank) + X * sin(View.Bank), 20.0, ViewportH - 20.0);
  result := true;
end;

end.
