program TetrisCheck;

uses TetrisBoard, TetrisView;

var TestPiece: Piece;
    TestScreen, TestCount, TestX, TestY: integer;

begin
  srand(177);
  ResetBoard;
  CurrentPiece(TestPiece);
  if (TestPiece.X <> 5) or (TestPiece.Y <> 18) then halt(1);
  StepBoard(719);
  CurrentPiece(TestPiece);
  if TestPiece.Y <> 18 then halt(2);
  StepBoard(1);
  CurrentPiece(TestPiece);
  if TestPiece.Y <> 17 then halt(3);
  MovePiece(-1);
  CurrentPiece(TestPiece);
  if TestPiece.X <> 4 then halt(4);
  RotatePiece;
  DropPiece(true);
  TestCount := 0;
  for TestY := 0 to Rows - 1 do
    for TestX := 0 to Columns - 1 do
      if CellColor(TestX, TestY) >= 0 then TestCount := TestCount + 1;
  if TestCount <> 4 then halt(5);

  if mxvk_open_headless(1280, 720) = 0 then halt(6);
  if not LoadView() then begin mxvk_close(); halt(7); end;
  for TestScreen := TitleScreen to IntroScreen do
    if not DrawView(TestScreen, 0, 'TEST', 0.016, 2.5) or (mxvk_present() < 0) then
    begin
      mxvk_close();
      halt(8 + TestScreen);
    end;
  mxvk_close();
  writeln('Tetris 3D board and render checks passed.');
end.
