unit KongMenus;

interface

uses KongFiles, KongVideo;

const
  MenuIdle = 0;
  MenuPlay = 1;
  MenuQuit = 2;

procedure OpenMenus;
procedure FinishRun(won: boolean; points: integer; cheat: boolean);
procedure MenuKey(key: integer);
function StepMenus: integer;
procedure DrawMenus;

implementation

const
  TitleScreen = 0;
  ScoresScreen = 1;
  CreditsScreen = 2;
  IntroScreen = 3;

var
  Screen, Selection, Confirmed, ShotFrame, Clock, Prize: integer;
  GrandmaX, GrandmaDirection, CreditBullet, DeathFrame: integer;
  Victory, EnteringName: boolean;
  PlayerName, ScoreStatus: string;

procedure ShowCredits(won: boolean);
begin
  Screen := CreditsScreen;
  Victory := won;
  Clock := 0;
  GrandmaX := 550;
  GrandmaDirection := FacingRight;
  CreditBullet := -1;
  ShotFrame := 0;
  DeathFrame := 0;
end;

procedure OpenMenus;
begin
  KongFiles.LoadScores;
  Screen := IntroScreen;
  Clock := 0;
  Selection := 0;
  ShotFrame := 0;
  ScoreStatus := '';
end;

procedure FinishRun(won: boolean; points: integer; cheat: boolean);
begin
  Prize := points;
  PlayerName := '';
  ScoreStatus := '';
  EnteringName := (not cheat) and (points > KongFiles.ScoreValue(ScoreCount - 1));
  ShotFrame := 0;
  Clock := 0;
  if won then ShowCredits(true)
  else Screen := ScoresScreen;
end;

procedure MenuKey(key: integer);
var trimFormat: string;
begin
  case Screen of
    IntroScreen:
      if key = KeyEnter then
      begin
        Screen := TitleScreen;
        Clock := 0;
      end;
    TitleScreen:
      if ShotFrame = 0 then
      begin
        if (key = KeyUp) and (Selection > 0) then Selection := Selection - 1;
        if (key = KeyDown) and (Selection < 3) then Selection := Selection + 1;
        if key = KeyEnter then
        begin
          Confirmed := Selection;
          ShotFrame := 5;
        end;
      end;
    ScoresScreen:
      if EnteringName then
      begin
        if key = KeyEnter then
        begin
          if length(PlayerName) > 0 then
          begin
            if not KongFiles.SaveScore(PlayerName, Prize) then
              ScoreStatus := 'Could not save scores.dat.';
            EnteringName := false;
          end;
        end
        else if key = KeyBackspace then
        begin
          if length(PlayerName) > 0 then
          begin
            trimFormat := format_text('%%.%llds', length(PlayerName) - 1);
            PlayerName := format_text(trimFormat, PlayerName);
          end;
        end
        else if (key >= 32) and (key <= 126) and (length(PlayerName) < 32) then
        begin
          PlayerName := format_text('%s%c', PlayerName, key);
        end;
      end
      else if key = KeyEnter then
      begin
        Screen := TitleScreen;
        Clock := 0;
      end;
    CreditsScreen:
      if (key = KeyEnter) and (ShotFrame = 0) and (DeathFrame = 0) and (CreditBullet < 0) then
        ShotFrame := 5;
  end;
end;

function StepMenus: integer;
begin
  StepMenus := MenuIdle;
  Clock := Clock + 1;
  case Screen of
    IntroScreen:
      if Clock > 60 then
      begin
        Screen := TitleScreen;
        Clock := 0;
      end;
    TitleScreen:
      if ShotFrame > 0 then
      begin
        ShotFrame := ShotFrame + 1;
        if ShotFrame > 9 then
        begin
          ShotFrame := 0;
          Clock := 0;
          case Confirmed of
            0: StepMenus := MenuPlay;
            1: begin
                 EnteringName := false;
                 Screen := ScoresScreen;
               end;
            2: ShowCredits(false);
            3: StepMenus := MenuQuit;
          end;
        end;
      end;
    CreditsScreen:
      begin
        if ShotFrame > 0 then
        begin
          ShotFrame := ShotFrame + 1;
          if ShotFrame > 9 then
          begin
            ShotFrame := 0;
            CreditBullet := 900;
          end;
        end;
        if DeathFrame > 0 then
        begin
          DeathFrame := DeathFrame + 1;
          if DeathFrame > 9 then
          begin
            if Victory then Screen := ScoresScreen
            else Screen := TitleScreen;
            Clock := 0;
          end;
        end
        else
        begin
          GrandmaX := GrandmaX + GrandmaDirection * 5;
          if GrandmaX >= 705 then GrandmaDirection := FacingLeft;
          if GrandmaX <= 545 then GrandmaDirection := FacingRight;
          if CreditBullet >= 0 then
          begin
            if (CreditBullet >= GrandmaX) and (CreditBullet <= GrandmaX + 32) then
            begin
              DeathFrame := 5;
              CreditBullet := -1;
            end
            else CreditBullet := CreditBullet - 20;
          end;
        end;
      end;
  end;
end;

procedure DrawMenus;
var markerY, frame, i, y: integer;
    line: string;
begin
  case Screen of
    IntroScreen: DrawIntro;
    TitleScreen:
      begin
        DrawTitle;
        markerY := 280;
        case Selection of
          1: markerY := 360;
          2: markerY := 420;
          3: markerY := 500;
        end;
        DrawHero(ShotFrame, FacingRight, 340, markerY);
      end;
    ScoresScreen:
      begin
        DrawPanel;
        frame := 0;
        if Clock mod 50 >= 25 then frame := 4;
        DrawHero(frame, FacingRight, 100, 100);
        if EnteringName then LabelAt('High Scores', 350, 180, 0, 255, 0)
        else LabelAt('High Scores [Enter to return]', 350, 180, 0, 255, 0);
        for i := 0 to ScoreCount - 1 do
        begin
          line := format_text('%lld) %s : %lld', i + 1, KongFiles.ScoreName(i), KongFiles.ScoreValue(i));
          LabelAt(line, 350, 220 + i * 30, 255, 0, 0);
        end;
        if EnteringName then
        begin
          LabelAt('Enter your name', 650, 200, 255, 255, 255);
          line := PlayerName;
          if Clock mod 30 < 20 then line := format_text('%s_', line);
          LabelAt(line, 650, 250, 255, 255, 255);
        end;
        if length(ScoreStatus) > 0 then LabelAt(ScoreStatus, 350, 550, 255, 160, 80);
        LabelAt('www.LostSideDead.com', 300, 600, 100, 160, 255);
      end;
    CreditsScreen:
      begin
        DrawPanel;
        DrawCreditsImages;
        DrawHero(ShotFrame, FacingLeft, 900, 100);
        frame := Clock mod 5;
        if DeathFrame > 0 then frame := DeathFrame;
        DrawGrandma(frame, GrandmaDirection, GrandmaX, 100);
        if CreditBullet >= 0 then DrawBullet(CreditBullet, 120);
        y := 730 - (Clock mod 360) * 2;
        if y >= 100 then
        begin
          if Victory then LabelAt('SuperMasterKong [You are victorious]', 100, y, 255, 220, 0)
          else LabelAt('SuperMasterKong', 100, y, 255, 0, 0);
        end;
        if (y + 32 >= 100) and (y + 32 <= 730) then
          LabelAt('Written by Jared Bruni', 100, y + 32, 255, 0, 0);
        LabelAt('[Press Enter to return]', 100, 700, 255, 255, 255);
      end;
  end;
end;

end.
