unit RealArguments;

interface

function Limit(Value, Low, High: real): real;
procedure CheckView(Pitch, Yaw, Zoom, Delta: real);
function Ninth(A, B, C, D, E, F, G, H, I: real): real;

implementation

function Ninth(A, B, C, D, E, F, G, H, I: real): real;
begin
  result := I;
end;

function Limit(Value, Low, High: real): real;
begin
  result := Value;
  if Value < Low then result := Low;
  if Value > High then result := High;
end;

procedure CheckView(Pitch, Yaw, Zoom, Delta: real);
begin
  if (Pitch <> 0.25) or (Yaw <> -0.5) then halt(2);
  if (Zoom <> 1.0) or (Delta <> 0.016) then halt(3);
end;

end.
