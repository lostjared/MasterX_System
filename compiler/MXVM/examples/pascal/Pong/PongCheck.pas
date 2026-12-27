program PongCheck;

uses PongBoard;

var
  State: MatchState;
  Frame, LeftHits, RightHits: integer;
  IncomingX: real;

begin
  srand(177);
  ResetMatch;
  ReadMatch(State);
  if (State.LeftX <> -1.5) or (State.RightX <> 1.5) then halt(1);
  { Follow the ball through many rallies, including 100 ms frames. }
  for Frame := 1 to 3000 do
  begin
    PositionPlayer(State.BallY);
    IncomingX := State.VelocityX;
    if Frame mod 5 = 0 then StepMatch(0.1) else StepMatch(0.016);
    ReadMatch(State);
    if State.RightScore <> 0 then halt(2);
    if State.HitSide = 1 then
    begin
      if (IncomingX >= 0.0) or (State.VelocityX <= 0.0) then halt(3);
      if (State.BallX < -1.401) or (State.BallX > -1.299) then halt(4);
      LeftHits := LeftHits + 1;
    end;
    if State.HitSide = 2 then
    begin
      if (IncomingX <= 0.0) or (State.VelocityX >= 0.0) then halt(5);
      if (State.BallX > 1.401) or (State.BallX < 1.299) then halt(6);
      RightHits := RightHits + 1;
    end;
  end;
  if (LeftHits < 3) or (RightHits < 3) then halt(7);
  { A real miss must still score. }
  for Frame := 1 to 1000 do
  begin
    if State.BallY < 0.0 then PositionPlayer(0.8) else PositionPlayer(-0.8);
    StepMatch(0.02);
    ReadMatch(State);
    if State.RightScore > 0 then break;
  end;
  if State.RightScore <> 1 then halt(8);
  ResetMatch;
  ReadMatch(State);
  if (State.LeftScore <> 0) or (State.RightScore <> 0) then halt(9);
  writeln('Pong rebound, miss and reset checks passed.');
end.
