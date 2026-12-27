program RealCalls;
uses RealArguments;
var Elapsed, Key: integer;
    Delta: real;

procedure CheckLocal(A, B, C: real);
begin
  if (A <> 1.0) or (B <> 0.125) or (C <> 0.75) then halt(4);
end;

begin
  Elapsed := 16;
  Key := 2;
  CheckLocal(Key - 1, 0.125, 0.75);
  Delta := Limit(Elapsed / 1000.0, 0.0, 0.05);
  if Delta <> 0.016 then halt(1);
  CheckView(0.25, -0.5, Key - 1, Delta);
  if Limit(Key - 1, 0.0, 0.75) <> 0.75 then halt(5);
  writeln('Real argument checks passed');
end.
