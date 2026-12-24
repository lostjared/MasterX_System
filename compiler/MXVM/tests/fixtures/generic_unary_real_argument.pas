program GenericUnaryRealArgument;

var Value: real;

function Clamp(Value, Low, High: real): real;
begin
  result := Value;
  if result < Low then result := Low;
  if result > High then result := High;
end;

begin
  Value := Clamp(80.0, -55.0, 55.0);
  if Value <> 55.0 then halt(1);
  Value := Clamp(-80.0, -55.0, 55.0);
  if Value <> -55.0 then halt(2);
  Value := Clamp(12.5, -55.0, 55.0);
  if Value <> 12.5 then halt(3);
end.
