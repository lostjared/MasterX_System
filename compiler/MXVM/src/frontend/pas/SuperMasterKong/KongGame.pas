unit KongGame;

interface

uses KongFiles, KongVideo;

const
  Playing = 0;
  EnteringLevel = 1;
  GameLost = 2;
  GameWon = 3;
  GameError = 4;

var
  GamePhase, GameScore: integer;
  UsedCheat: boolean;

procedure StartGame;
procedure GameKey(key: integer);
procedure StepGame;
procedure DrawGame;
function RunEnded: boolean;
function RunWon: boolean;
function RunFailed: boolean;

implementation

const
  MaxParticles = 255;
  NoParticle = 0;
  Bullet = 1;
  Orb = 2;
  HeroWidth = 32;
  ActorHeight = 64;
  ShotSpeed = 20;

var
  LevelNumber, Lives, Caught, Missed: integer;
  HeroX, HeroY, HeroDirection, RunTicks, JumpLeft, ShotFrame, Cooldown: integer;
  GrandmaX, GrandmaY, GrandmaDirection, GrandmaRunFrame, DeathFrame: integer;
  SpawnTimer, FrameNumber, CheatStep: integer;
  Airborne: boolean;
  ParticleType, ParticleX, ParticleY, VelocityX, VelocityY: array of integer;

function RunEnded: boolean;
begin
  RunEnded := (GamePhase = GameLost) or (GamePhase = GameWon);
end;

function RunWon: boolean;
begin
  RunWon := GamePhase = GameWon;
end;

function RunFailed: boolean;
begin
  RunFailed := GamePhase = GameError;
end;

procedure ResetRound;
var i: integer;
begin
  HeroX := KongFiles.HeroStartX;
  HeroY := KongFiles.HeroStartY;
  HeroDirection := FacingRight;
  RunTicks := 0;
  JumpLeft := 0;
  Airborne := false;
  ShotFrame := 0;
  Cooldown := 0;
  GrandmaX := KongFiles.GrandmaStartX;
  GrandmaY := KongFiles.GrandmaStartY;
  GrandmaDirection := FacingRight;
  GrandmaRunFrame := 0;
  DeathFrame := 0;
  SpawnTimer := 0;
  for i := 0 to MaxParticles - 1 do ParticleType[i] := NoParticle;
end;

procedure OpenLevel;
begin
  if KongFiles.LoadLevel(LevelNumber) then
  begin
    ResetRound;
    Caught := 0;
    Missed := 0;
    GamePhase := EnteringLevel;
  end
  else GamePhase := GameError;
end;

procedure StartGame;
begin
  if length(ParticleType) = 0 then
  begin
    SetLength(ParticleType, MaxParticles);
    SetLength(ParticleX, MaxParticles);
    SetLength(ParticleY, MaxParticles);
    SetLength(VelocityX, MaxParticles);
    SetLength(VelocityY, MaxParticles);
  end;
  LevelNumber := 1;
  Lives := 10;
  GameScore := 0;
  UsedCheat := false;
  CheatStep := 0;
  FrameNumber := 0;
  OpenLevel;
end;

procedure LoseLife;
begin
  Lives := Lives - 1;
  if Lives < 0 then GamePhase := GameLost
  else ResetRound;
end;

procedure CatchOrb(points: integer);
begin
  GameScore := GameScore + points;
  Caught := Caught + 1;
  if Caught >= KongFiles.OrbGoal then
  begin
    LevelNumber := LevelNumber + 1;
    if LevelNumber > LevelCount then GamePhase := GameWon
    else OpenLevel;
  end;
end;

procedure SpawnParticle(kind, x, y, dx, dy: integer);
var i: integer;
begin
  for i := 0 to MaxParticles - 1 do
  begin
    if ParticleType[i] = NoParticle then
    begin
      ParticleType[i] := kind;
      ParticleX[i] := x;
      ParticleY[i] := y;
      VelocityX[i] := dx;
      VelocityY[i] := dy;
      exit;
    end;
  end;
end;

procedure GameKey(key: integer);
begin
  if GamePhase = EnteringLevel then
  begin
    if key = KeyEnter then GamePhase := Playing;
    exit;
  end;
  if GamePhase <> Playing then exit;
  case key of
    97: begin
          if (not Airborne) and (ShotFrame = 0) then
          begin
            Airborne := true;
            JumpLeft := 6;
            RunTicks := 0;
          end;
        end;
    108: CheatStep := 1;
    115: begin
           if (not Airborne) and (ShotFrame = 0) and (RunTicks = 0) and (Cooldown = 0) then
             ShotFrame := 5;
           if CheatStep = 1 then CheatStep := 2;
         end;
    100: begin
           if CheatStep = 2 then
           begin
             Lives := Lives + 99;
             UsedCheat := true;
           end;
         end;
  else
    CheatStep := 0;
  end;
end;

function ClearSide(column, row: integer): boolean;
begin
  ClearSide := (not KongFiles.SolidAt(column, row)) and
               (not KongFiles.SolidAt(column, row + 2)) and
               (not KongFiles.SolidAt(column, row + 3));
end;

procedure MoveHero(dx: integer);
var edge, head: integer;
begin
  HeroDirection := dx;
  edge := HeroX - 1;
  head := edge;
  if dx > 0 then
  begin
    edge := HeroX + 2;
    head := edge;
    if Airborne then head := HeroX + 1;
  end;
  if KongFiles.SolidAt(head, HeroY) or KongFiles.SolidAt(edge, HeroY + 2) or
     KongFiles.SolidAt(edge, HeroY + 3) then exit;
  HeroX := HeroX + dx;
  if (not Airborne) and (ShotFrame = 0) and (RunTicks = 0) then RunTicks := 4;
end;

function AdvanceHero: boolean;
var x: integer;
begin
  AdvanceHero := false;
  if JumpLeft > 0 then
  begin
    if KongFiles.SolidAt(HeroX, HeroY - 1) then JumpLeft := 0
    else
    begin
      HeroY := HeroY - 1;
      JumpLeft := JumpLeft - 1;
    end;
  end
  else if not KongFiles.SolidAt(HeroX, HeroY + 4) then
  begin
    HeroY := HeroY + 1;
    if HeroY >= MapHeight - 4 then
    begin
      LoseLife;
      exit;
    end;
    Airborne := true;
  end
  else Airborne := false;

  if RunTicks > 0 then RunTicks := RunTicks - 1;
  if sdl_is_key_pressed(ScanLeft) <> 0 then MoveHero(FacingLeft);
  if sdl_is_key_pressed(ScanRight) <> 0 then MoveHero(FacingRight);

  if Cooldown > 0 then Cooldown := Cooldown - 1;
  if ShotFrame <> 0 then
  begin
    ShotFrame := ShotFrame + 1;
    if ShotFrame > 9 then
    begin
      ShotFrame := 0;
      Cooldown := 26;
      x := HeroX * TileSize + 20;
      if HeroDirection = FacingLeft then x := HeroX * TileSize - 10;
      SpawnParticle(Bullet, x, HeroY * TileSize + 15, HeroDirection * ShotSpeed, 0);
    end;
  end;
  AdvanceHero := true;
end;

function AdvanceGrandma: boolean;
var edge, limit, i, count, speed: integer;
begin
  AdvanceGrandma := false;
  if DeathFrame > 0 then
  begin
    DeathFrame := DeathFrame + 1;
    if DeathFrame > 9 then
    begin
      GameScore := GameScore + 100;
      LoseLife;
      exit;
    end;
  end
  else
  begin
    if not KongFiles.SolidAt(GrandmaX, GrandmaY + 4) then
    begin
      GrandmaY := GrandmaY + 1;
      if GrandmaY >= MapHeight then
      begin
        GrandmaX := KongFiles.GrandmaStartX;
        GrandmaY := KongFiles.GrandmaStartY;
      end;
    end;
    edge := GrandmaX - 1;
    if GrandmaDirection = FacingRight then edge := GrandmaX + 2;
    if ClearSide(edge, GrandmaY) then
    begin
      GrandmaX := GrandmaX + GrandmaDirection;
      GrandmaRunFrame := (GrandmaRunFrame + 1) mod 5;
    end
    else GrandmaDirection := -GrandmaDirection;

    limit := 55 - LevelNumber * 5;
    SpawnTimer := SpawnTimer + 1;
    if SpawnTimer > limit - rand_number(limit) then
    begin
      SpawnTimer := 0;
      count := 0;
      for i := 0 to MaxParticles - 1 do
        if ParticleType[i] = Orb then count := count + 1;
      if count < LevelNumber then
      begin
        if LevelNumber <= 2 then speed := 5 + rand_number(3)
        else if LevelNumber < 6 then speed := LevelNumber + rand_number(5)
        else speed := 2 + rand_number(5);
        SpawnParticle(Orb, GrandmaX * TileSize, GrandmaY * TileSize, 0, speed);
      end;
    end;
  end;
  AdvanceGrandma := true;
end;

function Touches(x, y, left, top, w, h: integer): boolean;
begin
  Touches := (x >= left) and (x <= left + w) and (y >= top) and (y <= top + h);
end;

function BulletHitsTile(x, y: integer): boolean;
var column, row: integer;
begin
  { The original tested tile origins in the bullet's 16 by 16 collision box. }
  column := (x + TileSize - 1) div TileSize;
  row := (y + TileSize - 1) div TileSize;
  BulletHitsTile := KongFiles.SolidAt(column, row);
  if x mod TileSize = 0 then
    BulletHitsTile := BulletHitsTile or KongFiles.SolidAt(column + 1, row);
  if y mod TileSize = 0 then
  begin
    BulletHitsTile := BulletHitsTile or KongFiles.SolidAt(column, row + 1);
    if x mod TileSize = 0 then
      BulletHitsTile := BulletHitsTile or KongFiles.SolidAt(column + 1, row + 1);
  end;
end;

function AdvanceParticles: boolean;
var i, j, x, y: integer;
begin
  AdvanceParticles := false;
  for i := 0 to MaxParticles - 1 do
  begin
    x := ParticleX[i];
    y := ParticleY[i];
    if ParticleType[i] = Bullet then
    begin
      if (x < 0) or (x >= ScreenWidth) or BulletHitsTile(x, y) then
        ParticleType[i] := NoParticle
      else if (DeathFrame = 0) and
              Touches(x, y, GrandmaX * TileSize, GrandmaY * TileSize, HeroWidth, ActorHeight) then
      begin
        ParticleType[i] := NoParticle;
        DeathFrame := 5;
      end;
    end
    else if ParticleType[i] = Orb then
    begin
      if Touches(x, y, HeroX * TileSize, HeroY * TileSize, HeroWidth, ActorHeight) then
      begin
        ParticleType[i] := NoParticle;
        CatchOrb(25);
        if GamePhase <> Playing then exit;
      end
      else if y > ScreenHeight then
      begin
        ParticleType[i] := NoParticle;
        Missed := Missed + 1;
        if Missed >= KongFiles.OrbGoal div 2 then
        begin
          Missed := 0;
          Caught := 0;
          LoseLife;
          exit;
        end;
      end;
    end;
  end;
  for i := 0 to MaxParticles - 1 do
  begin
    if ParticleType[i] = Orb then
    begin
      for j := 0 to MaxParticles - 1 do
      begin
        if (ParticleType[j] = Bullet) and
           Touches(ParticleX[i], ParticleY[i], ParticleX[j], ParticleY[j], 25, 25) then
        begin
          ParticleType[i] := NoParticle;
          ParticleType[j] := NoParticle;
          CatchOrb(50);
          if GamePhase <> Playing then exit;
          break;
        end;
      end;
    end;
  end;
  for i := 0 to MaxParticles - 1 do
    if ParticleType[i] <> NoParticle then
    begin
      ParticleX[i] := ParticleX[i] + VelocityX[i];
      ParticleY[i] := ParticleY[i] + VelocityY[i];
    end;
  AdvanceParticles := true;
end;

procedure StepGame;
begin
  if GamePhase <> Playing then exit;
  FrameNumber := (FrameNumber + 1) mod 255;
  if not AdvanceHero then exit;
  if not AdvanceParticles then exit;
  if not AdvanceGrandma then exit;
  if (DeathFrame = 0) and Touches(HeroX * TileSize, HeroY * TileSize,
                                  GrandmaX * TileSize, GrandmaY * TileSize, HeroWidth, ActorHeight) then
    LoseLife;
end;

procedure DrawLevelIntro;
var line: string;
begin
  DrawPanel;
  DrawHero(0, FacingRight, 100, 150);
  line := format_text('Entering Level %lld: %s', LevelNumber, KongFiles.CurrentLevelName());
  LabelAt(line, 100, 250, 255, 0, 0);
  line := format_text('Collect %lld orbs. You can miss %lld.',
                      KongFiles.OrbGoal, KongFiles.OrbGoal div 2 - 1);
  LabelAt(line, 100, 274, 100, 160, 255);
  line := format_text('Orbs at once: %lld', LevelNumber);
  LabelAt(line, 100, 298, 100, 160, 255);
  line := format_text('Lives: %lld    Score: %lld', Lives, GameScore);
  LabelAt(line, 100, 322, 0, 255, 0);
  LabelAt('Arrow keys to move, A to jump, S to shoot.', 100, 346, 255, 255, 255);
  LabelAt('Shoot orbs for more points. Watch out for pits.', 100, 370, 255, 255, 255);
  LabelAt('Shooting Zombie Grandma earns 100 points and costs one life.', 100, 394, 255, 255, 255);
  LabelAt('[Press Enter to continue]', 100, 430, 255, 255, 0);
  LabelAt('www.LostSideDead.com', 200, 600, 100, 160, 255);
end;

procedure DrawGame;
var x, y, i, tile, frame: integer;
    line: string;
begin
  if GamePhase = EnteringLevel then
  begin
    DrawLevelIntro;
    exit;
  end;
  if GamePhase <> Playing then exit;
  for x := 0 to MapWidth - 1 do
    for y := 0 to MapHeight - 1 do
    begin
      tile := KongFiles.TileAt(x, y);
      if tile <> 0 then DrawTile(tile, x * TileSize, y * TileSize);
    end;
  line := format_text('Score: %lld   Orbs: %lld/%lld   Missed: %lld/%lld   Level %lld: %s   Lives: %lld',
                      GameScore, Caught, KongFiles.OrbGoal, Missed, KongFiles.OrbGoal div 2,
                      LevelNumber, KongFiles.CurrentLevelName(), Lives);
  if UsedCheat then line := format_text('%s [Cheat Enabled]', line);
  LabelAt(line, 20, 25, 255, 0, 0);
  frame := 0;
  if RunTicks > 0 then frame := 4 - RunTicks;
  if Airborne then frame := 4;
  if ShotFrame > 0 then frame := ShotFrame;
  DrawHero(frame, HeroDirection, HeroX * TileSize, HeroY * TileSize);
  frame := GrandmaRunFrame;
  if DeathFrame > 0 then frame := DeathFrame;
  DrawGrandma(frame, GrandmaDirection, GrandmaX * TileSize, GrandmaY * TileSize);
  for i := 0 to MaxParticles - 1 do
  begin
    if ParticleType[i] = Bullet then DrawBullet(ParticleX[i], ParticleY[i]);
    if ParticleType[i] = Orb then DrawOrb(ParticleX[i], ParticleY[i], FrameNumber + i);
  end;
end;

end.
