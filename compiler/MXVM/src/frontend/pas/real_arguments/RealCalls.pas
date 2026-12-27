program RealCalls;
uses RealArguments;
var Elapsed, Key: integer;
    Delta: real;

function Identity(X: real): real;
begin
  result := X;
end;

procedure CheckNine(A, B, C, D, E, F, G, H, I: real);
begin
  if (H <> 8.0) or (I <> 9.0) then halt(6);
end;

procedure CheckLocal(A, B, C: real);
begin
  if (A <> 1.0) or (B <> 0.125) or (C <> 0.75) then halt(4);
end;

begin
  CheckNine(1, 2, 3, 4, 5, 6, 7, 8, 9);
  if Ninth(1, 2, 3, 4, 5, 6, 7, 8, 9) <> 9.0 then halt(7);
  Delta := 0.25 + Identity(0.5);
  if Delta <> 0.75 then halt(8);
  CheckLocal(1.0, 0.125, Identity(0.75));
  Delta := 1.0 / 3.0;
  if Delta * 3000000.0 <> 1000000.0 then halt(9);
  Delta := 1.0 / 10000000.0;
  if Delta * 10000000.0 <> 1.0 then halt(10);
  Elapsed := 16;
  Key := 2;
  CheckLocal(Key - 1, 0.125, 0.75);
  Delta := Limit(Elapsed / 1000.0, 0.0, 0.05);
  if Delta <> 0.016 then halt(1);
  CheckView(0.25, -0.5, Key - 1, Delta);
  if Limit(Key - 1, 0.0, 0.75) <> 0.75 then halt(5);
  { Expected output for division and comparisons is 1.500000, 1, 0. }
  writeln(3 / Key);
  writeln(Delta < 1.0);
  writeln(Delta >= 1.0);
  writeln('Real argument checks passed');
end.
