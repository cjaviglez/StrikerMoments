#include "game/Game.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace soccer {

namespace {
constexpr float kMomentIntroDuration = 4.20f;
}

Game::Game(bool enableAudio)
    : rng_(std::random_device{}()),
      gkAI_(difficulty_),
      scoreMgr_("striker_scores.csv") {
    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(PitchRenderer::kScreenW, PitchRenderer::kScreenH, "Striker Moments — 2D Soccer Arcade");
    SetExitKey(KEY_NULL);
    SetTargetFPS(60);

    renderer_.loadAssets();
    renderer_.initCrowd(rng_);
    audio_.init(enableAudio);
    scoreMgr_.load();
}

Game::~Game() {
    renderer_.unloadAssets();
    audio_.shutdown();
    if (IsWindowReady()) {
        CloseWindow();
    }
}

void Game::run() {
    while (!WindowShouldClose() && !shouldQuit_) {
        float dt = std::min(GetFrameTime(), 0.05f);
        update(dt);

        BeginDrawing();
        ClearBackground(Color{18, 28, 48, 255});
        draw();
        EndDrawing();
    }
}

bool Game::drawButton(Rectangle bounds, const char* label, Color baseColor, Color hoverColor, int fontSize) {
    Vector2 mouse = GetMousePosition();
    bool hovered = CheckCollisionPointRec(mouse, bounds);
    bool clicked = hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);

    Rectangle drawRect = bounds;
    if (hovered) {
        drawRect.y -= 3.0f;
    }

    // Soft drop shadow
    DrawRectangleRounded({drawRect.x, drawRect.y + 6.0f, drawRect.width, drawRect.height}, 0.35f, 8, Color{0, 0, 0, 125});
    // Button body
    DrawRectangleRounded(drawRect, 0.35f, 8, hovered ? hoverColor : baseColor);
    // Glossy top bevel highlight
    DrawRectangleRounded({drawRect.x + 4.0f, drawRect.y + 3.0f, drawRect.width - 8.0f, drawRect.height * 0.42f},
                         0.35f, 8, Color{255, 255, 255, hovered ? static_cast<unsigned char>(52) : static_cast<unsigned char>(34)});
    // Crisp border
    DrawRectangleRoundedLinesEx(drawRect, 0.35f, 8, hovered ? 3.0f : 2.0f,
                                hovered ? Color{255, 246, 168, 255} : Color{255, 255, 255, 195});

    float fSize = static_cast<float>(fontSize);
    float ty = drawRect.y + (drawRect.height - fSize) * 0.5f;
    renderer_.drawTextCentered(label, drawRect.x + drawRect.width * 0.5f, ty, fSize, WHITE, true);

    if (clicked) {
        audio_.playClick();
    }
    return clicked;
}

void Game::startMatch() {
    practiceMode_ = false;
    scoreSavedThisMatch_ = false;
    gkAI_.setDifficulty(difficulty_);
    gkAI_.clearHistory();
    matchMgr_.startNewMatch(difficulty_, rng_);
    launchCurrentMatchMoment();
}

void Game::startPractice(ScenarioType type) {
    practiceMode_ = true;
    practiceType_ = type;
    gkAI_.setDifficulty(difficulty_);
    gkAI_.clearHistory();
    activeScenario_ = MatchManager::createScenario(type);
    activeScenario_->reset(rng_, difficulty_, gkAI_);
    renderer_.resetForScenario();
    particles_.clear();
    screen_ = GameScreen::Playing;
    audio_.playWhistle();
}

void Game::launchCurrentMatchMoment() {
    if (matchMgr_.isMatchOver()) {
        screen_ = GameScreen::MatchSummary;
        if (!scoreSavedThisMatch_) {
            const auto& st = matchMgr_.getStats();
            HighScoreEntry entry;
            entry.playerName = playerName_;
            entry.score = st.totalPoints;
            entry.playerGoals = st.playerGoals;
            entry.opponentGoals = st.opponentGoals;
            entry.accuracyPct = st.accuracyPercent();
            entry.difficulty = st.difficulty;
            scoreMgr_.recordMatch(entry, st.shotsTaken);
            scoreSavedThisMatch_ = true;
        }
        return;
    }

    const auto& moment = matchMgr_.currentMoment();
    activeScenario_ = MatchManager::createScenario(moment.type);
    activeScenario_->reset(rng_, difficulty_, gkAI_);
    renderer_.resetForScenario();
    particles_.clear();
    introTimer_ = kMomentIntroDuration;
    screen_ = GameScreen::MomentIntro;
}

ScenarioInput Game::pollScenarioInput() {
    ScenarioInput input;
    Vector2 mouse = GetMousePosition();
    bool mouseMoved = (std::hypot(mouse.x - lastMousePos_.x, mouse.y - lastMousePos_.y) > 0.5f) ||
                      IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    lastMousePos_ = mouse;

    if (mouseMoved) {
        input.aimMouseActive = true;
        input.aimGoalCoords = PitchRenderer::screenToGoal(mouse);
    }

    if (IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A))  input.aimMoveAxis.x -= 1.0f;
    if (IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D)) input.aimMoveAxis.x += 1.0f;
    if (IsKeyDown(KEY_UP) || IsKeyDown(KEY_W))    input.aimMoveAxis.y += 1.0f;
    if (IsKeyDown(KEY_DOWN) || IsKeyDown(KEY_S))  input.aimMoveAxis.y -= 1.0f;

    float dt = std::min(GetFrameTime(), 0.05f);
    if (IsKeyDown(KEY_Q)) input.curveDelta -= 1.6f * dt;
    if (IsKeyDown(KEY_E)) input.curveDelta += 1.6f * dt;
    float wheel = GetMouseWheelMove();
    if (std::abs(wheel) > 0.01f) {
        input.curveDelta += wheel * 0.18f;
    }

    input.actionPressed = IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsKeyPressed(KEY_SPACE);
    input.actionHeld = IsMouseButtonDown(MOUSE_BUTTON_LEFT) || IsKeyDown(KEY_SPACE);
    input.actionReleased = IsMouseButtonReleased(MOUSE_BUTTON_LEFT) || IsKeyReleased(KEY_SPACE);
    return input;
}

void Game::handleScenarioEvents(const ScenarioEvents& events) {
    if (events.crossed) {
        audio_.playKick();
    }
    if (events.kicked) {
        audio_.playKick();
        if (activeScenario_) {
            Vector2 startPt = PitchRenderer::project3D(activeScenario_->getShotParams().startX, 0.02f, 0.0f);
            particles_.spawnTurfPuff(startPt, rng_);
        }
    }
    if (events.impacted) {
        Vector2 impactScreen = PitchRenderer::project3D(events.impactPoint.x, events.impactPoint.y, 1.0f);
        if (isGoalOutcome(events.outcome)) {
            audio_.playGoalCheer();
            renderer_.triggerNetRipple(events.impactPoint);
            renderer_.triggerCrowdCheer(2.6f);
            renderer_.triggerScreenShake(events.outcome == ShotOutcome::TopBinsGoal ? 8.0f : 4.5f);
            particles_.spawnGoalConfetti(impactScreen, 85, rng_);
            particles_.spawnGoalConfetti({PitchRenderer::kGoalCenterX, 170.0f}, 50, rng_);
        } else if (events.outcome == ShotOutcome::HitPost) {
            audio_.playPostClang();
            renderer_.triggerScreenShake(9.0f);
            particles_.spawnPostSparks(impactScreen, rng_);
        } else if (events.outcome == ShotOutcome::Saved || events.outcome == ShotOutcome::ParriedWide) {
            audio_.playSaveThud();
            renderer_.triggerScreenShake(4.0f);
            particles_.spawnSaveBurst(impactScreen, rng_);
        } else if (events.outcome == ShotOutcome::BlockedByWall) {
            audio_.playSaveThud();
            renderer_.triggerScreenShake(5.5f);
            Vector2 wallPt = PitchRenderer::project3D(events.impactPoint.x, 0.45f, 0.42f);
            particles_.spawnSaveBurst(wallPt, rng_);
        }
    }
}

void Game::update(float dt) {
    timeSec_ += dt;
    renderer_.update(dt);
    particles_.update(dt);

    if (screen_ == GameScreen::MomentIntro) {
        introTimer_ -= dt;
        // Give 0.35s anti-accidental-click buffer, then allow click/Space skip anytime
        bool canSkip = (introTimer_ <= kMomentIntroDuration - 0.35f);
        if (introTimer_ <= 0.0f || (canSkip && (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsKeyPressed(KEY_SPACE)))) {
            screen_ = GameScreen::Playing;
            audio_.playWhistle();
        }
        return;
    }

    if (screen_ == GameScreen::Playing && activeScenario_) {
        if (IsKeyPressed(KEY_ESCAPE)) {
            screen_ = GameScreen::MainMenu;
            return;
        }
        if (practiceMode_ && IsKeyPressed(KEY_R)) {
            activeScenario_->reset(rng_, difficulty_, gkAI_);
            renderer_.resetForScenario();
            particles_.clear();
            return;
        }

        ScenarioInput input = pollScenarioInput();
        activeScenario_->update(dt, input, gkAI_, rng_);
        handleScenarioEvents(activeScenario_->consumeEvents());

        if (activeScenario_->isFinished()) {
            if (practiceMode_) {
                activeScenario_->reset(rng_, difficulty_, gkAI_);
                renderer_.resetForScenario();
            } else {
                matchMgr_.recordMomentResult(activeScenario_->getResult(), rng_);
                launchCurrentMatchMoment();
            }
        }
    } else if (screen_ != GameScreen::MainMenu && IsKeyPressed(KEY_ESCAPE)) {
        screen_ = GameScreen::MainMenu;
    }
}

void Game::draw() {
    switch (screen_) {
        case GameScreen::MainMenu:       drawMainMenu(); break;
        case GameScreen::PracticeSelect: drawPracticeSelect(); break;
        case GameScreen::Settings:       drawSettings(); break;
        case GameScreen::Leaderboard:    drawLeaderboard(); break;
        case GameScreen::MomentIntro:    drawMomentIntro(); break;
        case GameScreen::Playing:
            if (activeScenario_) {
                renderer_.drawGameplayScene(
                    *activeScenario_, currentTeam(), particles_,
                    practiceMode_ ? nullptr : &matchMgr_, practiceMode_, timeSec_);
            }
            break;
        case GameScreen::MatchSummary:   drawMatchSummary(); break;
    }
}

void Game::drawMainMenu() {
    renderer_.drawStadiumBackdrop(currentTeam(), timeSec_, true);
    DrawRectangle(0, 0, PitchRenderer::kScreenW, PitchRenderer::kScreenH, Color{10, 16, 36, 126});

    // Animated floating spinning soccer balls framing the title
    float bob = std::sin(timeSec_ * 2.8f) * 12.0f;
    PitchRenderer::drawSoccerBall({152.0f, 102.0f + bob}, 42.0f, timeSec_ * 65.0f);
    PitchRenderer::drawSoccerBall({1128.0f, 102.0f - bob}, 42.0f, -timeSec_ * 65.0f);

    // Bold TrueType Title Banner
    renderer_.drawTextCentered("STRIKER MOMENTS", PitchRenderer::kScreenW * 0.5f, 64.0f, 66.0f, Color{255, 224, 52, 255}, true);

    const char* sub = "COLORFUL 2D SOCCER MATCH ACTIONS  |  PENALTIES, FREE KICKS, CORNERS, 1v1s & VOLLEYS";
    float sw = renderer_.measureText(sub, 16.5f);
    DrawRectangleRounded({(PitchRenderer::kScreenW - sw) * 0.5f - 24, 148, sw + 48, 34},
                         0.45f, 8, Color{14, 22, 46, 225});
    DrawRectangleRoundedLinesEx({(PitchRenderer::kScreenW - sw) * 0.5f - 24, 148, sw + 48, 34},
                                0.45f, 8, 1.5f, Color{92, 242, 255, 110});
    renderer_.drawTextCentered(sub, PitchRenderer::kScreenW * 0.5f, 156.0f, 16.5f, Color{92, 242, 255, 255});

    // Center glossy menu panel
    float cardW = 420.0f;
    float cardX = (PitchRenderer::kScreenW - cardW) * 0.5f;
    DrawRectangleRounded({cardX - 24, 212, cardW + 48, 440}, 0.12f, 10, Color{12, 20, 44, 232});
    DrawRectangleRoundedLinesEx({cardX - 24, 212, cardW + 48, 440}, 0.12f, 10, 3.0f, toRayColor(currentTeam().primary));

    if (drawButton({cardX, 238, cardW, 68}, "START MATCH", Color{0, 186, 106, 255}, Color{0, 222, 130, 255}, 27)) {
        startMatch();
    }
    if (drawButton({cardX, 322, cardW, 62}, "PRACTICE ACTIONS", Color{24, 142, 234, 255}, Color{54, 176, 255, 255}, 23)) {
        screen_ = GameScreen::PracticeSelect;
    }
    if (drawButton({cardX, 400, cardW, 62}, "TEAM & DIFFICULTY", Color{132, 60, 234, 255}, Color{162, 94, 255, 255}, 23)) {
        screen_ = GameScreen::Settings;
    }
    if (drawButton({cardX, 478, cardW, 62}, "HIGH SCORES", Color{234, 144, 22, 255}, Color{255, 176, 50, 255}, 23)) {
        screen_ = GameScreen::Leaderboard;
    }
    if (drawButton({cardX, 556, cardW, 56}, "QUIT", Color{206, 46, 74, 255}, Color{238, 70, 100, 255}, 21)) {
        shouldQuit_ = true;
    }

    std::string footer = "Kit: " + currentTeam().name + "   |   Keeper AI: " + difficultyName(difficulty_) +
                         "   |   Career Goals: " + std::to_string(scoreMgr_.getCareerStats().totalGoals);
    float fw = renderer_.measureText(footer.c_str(), 15.5f);
    DrawRectangleRounded({(PitchRenderer::kScreenW - fw) * 0.5f - 22, 672, fw + 44, 32},
                         0.4f, 6, Color{12, 18, 38, 224});
    renderer_.drawTextCentered(footer.c_str(), PitchRenderer::kScreenW * 0.5f, 679.0f, 15.5f, Color{232, 240, 255, 242});
}

void Game::drawPracticeSelect() {
    renderer_.drawStadiumBackdrop(currentTeam(), timeSec_, true);
    DrawRectangle(0, 0, PitchRenderer::kScreenW, PitchRenderer::kScreenH, Color{10, 16, 36, 160});

    renderer_.drawTextCentered("PRACTICE ANY MATCH ACTION", PitchRenderer::kScreenW * 0.5f, 56.0f, 42.0f, Color{255, 224, 66, 255}, true);

    struct Card {
        ScenarioType type;
        const char* title;
        const char* desc;
        Color col;
        Color hover;
    };
    const Card cards[5] = {
        {ScenarioType::Penalty,   "PENALTY KICK",  "11m spot vs adaptive keeper",      {228, 168, 18, 255}, {255, 198, 42, 255}},
        {ScenarioType::FreeKick,  "FREE KICK",     "Curve around a jumping wall",      {24, 152, 232, 255}, {58, 186, 255, 255}},
        {ScenarioType::Corner,    "CORNER KICK",   "Whip cross + timed header",        {142, 64, 236, 255}, {172, 96, 255, 255}},
        {ScenarioType::Breakaway, "1v1 BREAKAWAY", "Beat or chip the rushing keeper",  {224, 58, 78, 255},  {250, 88, 108, 255}},
        {ScenarioType::Volley,    "CROSS VOLLEY",  "Smash a moving cross first-time",  {0, 184, 128, 255},  {24, 218, 158, 255}}
    };

    for (int i = 0; i < 5; ++i) {
        int colIdx = i % 3;
        int rowIdx = i / 3;
        float w = 330.0f;
        float h = 152.0f;
        float gap = 30.0f;
        float rowCount = (rowIdx == 0) ? 3.0f : 2.0f;
        float startX = (PitchRenderer::kScreenW - (rowCount * w + (rowCount - 1) * gap)) * 0.5f;
        float x = startX + colIdx * (w + gap);
        float y = 160.0f + rowIdx * (h + 36.0f);

        if (drawButton({x, y, w, h}, cards[i].title, cards[i].col, cards[i].hover, 25)) {
            startPractice(cards[i].type);
        }
        renderer_.drawTextCentered(cards[i].desc, x + w * 0.5f, y + h - 38.0f, 15.0f, Color{255, 252, 235, 245});
    }

    if (drawButton({PitchRenderer::kScreenW * 0.5f - 130, 588, 260, 58}, "BACK TO MENU",
                   Color{52, 68, 108, 255}, Color{78, 98, 148, 255}, 21)) {
        screen_ = GameScreen::MainMenu;
    }
}

void Game::drawSettings() {
    renderer_.drawStadiumBackdrop(currentTeam(), timeSec_, true);
    DrawRectangle(0, 0, PitchRenderer::kScreenW, PitchRenderer::kScreenH, Color{10, 16, 36, 168});

    renderer_.drawTextCentered("TEAM COLORS & GOALKEEPER AI", PitchRenderer::kScreenW * 0.5f, 52.0f, 40.0f, Color{255, 224, 66, 255}, true);

    DrawRectangleRounded({190, 126, 900, 174}, 0.16f, 8, Color{14, 22, 46, 236});
    renderer_.drawText("GOALKEEPER INTELLIGENCE & REACTION SPEED", 228.0f, 144.0f, 18.0f, Color{102, 232, 255, 255});

    const Difficulty diffs[3] = {Difficulty::Amateur, Difficulty::Pro, Difficulty::WorldClass};
    const char* diffDescs[3] = {
        "Slower reaction, forgiving angles",
        "Balanced physics & habit reading",
        "Lightning reflexes & sharp reads"
    };
    for (int i = 0; i < 3; ++i) {
        float x = 228.0f + i * 282.0f;
        bool active = (difficulty_ == diffs[i]);
        Color base = active ? Color{0, 190, 114, 255} : Color{42, 54, 88, 255};
        Color hov = active ? Color{0, 220, 136, 255} : Color{68, 84, 128, 255};
        if (drawButton({x, 184, 256, 66}, difficultyName(diffs[i]).c_str(), base, hov, 22)) {
            difficulty_ = diffs[i];
            gkAI_.setDifficulty(difficulty_);
        }
        renderer_.drawTextCentered(diffDescs[i], x + 128.0f, 264.0f, 13.0f, Color{212, 226, 248, 235});
    }

    DrawRectangleRounded({190, 322, 900, 218}, 0.16f, 8, Color{14, 22, 46, 236});
    renderer_.drawText("SELECT YOUR STRIKER KIT COLORS", 228.0f, 340.0f, 18.0f, Color{255, 196, 72, 255});

    const auto& palettes = getTeamPalettes();
    for (size_t i = 0; i < palettes.size(); ++i) {
        float x = 216.0f + static_cast<float>(i) * 172.0f;
        float y = 382.0f;
        bool selected = (i == teamPaletteIndex_);
        Rectangle box{x, y, 156, 128};
        bool hovered = CheckCollisionPointRec(GetMousePosition(), box);

        DrawRectangleRounded(box, 0.22f, 8, selected ? Color{44, 62, 108, 255} : Color{24, 34, 64, 245});
        DrawRectangleRoundedLinesEx(box, 0.22f, 8, selected ? 3.5f : 1.5f,
                                    selected ? Color{255, 224, 66, 255} : (hovered ? WHITE : Color{120, 140, 185, 150}));

        DrawRectangleRounded({x + 48, y + 18, 60, 56}, 0.3f, 6, toRayColor(palettes[i].primary));
        DrawRectangle(static_cast<int>(x + 48), static_cast<int>(y + 30), 60, 10, toRayColor(palettes[i].secondary));
        renderer_.drawTextCentered("10", x + 78.0f, y + 44.0f, 22.0f, toRayColor(palettes[i].secondary));
        renderer_.drawTextCentered(palettes[i].name.c_str(), x + 78.0f, y + 92.0f, 14.0f, WHITE);

        if (hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            teamPaletteIndex_ = i;
            audio_.playClick();
        }
    }

    if (drawButton({PitchRenderer::kScreenW * 0.5f - 140, 584, 280, 58}, "SAVE & BACK",
                   Color{0, 184, 112, 255}, Color{0, 218, 136, 255}, 22)) {
        screen_ = GameScreen::MainMenu;
    }
}

void Game::drawLeaderboard() {
    renderer_.drawStadiumBackdrop(currentTeam(), timeSec_, true);
    DrawRectangle(0, 0, PitchRenderer::kScreenW, PitchRenderer::kScreenH, Color{10, 16, 36, 178});

    renderer_.drawTextCentered("HALL OF FAME  &  CAREER STATS", PitchRenderer::kScreenW * 0.5f, 44.0f, 40.0f, Color{255, 224, 66, 255}, true);

    const auto& career = scoreMgr_.getCareerStats();
    int acc = (career.totalShots > 0) ? (100 * career.totalGoals / career.totalShots) : 0;
    char careerBuf[128];
    std::snprintf(careerBuf, sizeof(careerBuf),
                  "Matches: %d   |   Wins: %d   |   Career Goals: %d   |   Conversion: %d%%   |   Best: %d pts",
                  career.matchesPlayed, career.matchesWon, career.totalGoals, acc, career.bestScore);
    float cw = renderer_.measureText(careerBuf, 16.5f);
    DrawRectangleRounded({(PitchRenderer::kScreenW - cw) * 0.5f - 24, 102, cw + 48, 40},
                         0.4f, 8, Color{20, 32, 64, 238});
    renderer_.drawTextCentered(careerBuf, PitchRenderer::kScreenW * 0.5f, 113.0f, 16.5f, Color{96, 242, 255, 255});

    DrawRectangleRounded({220, 162, 840, 410}, 0.08f, 8, Color{14, 22, 46, 238});
    DrawRectangleRoundedLinesEx({220, 162, 840, 410}, 0.08f, 8, 2.5f, Color{255, 214, 48, 210});

    renderer_.drawText("#", 252.0f, 180.0f, 16.5f, Color{255, 214, 64, 255});
    renderer_.drawText("PLAYER", 300.0f, 180.0f, 16.5f, Color{255, 214, 64, 255});
    renderer_.drawText("SCORE", 506.0f, 180.0f, 16.5f, Color{255, 214, 64, 255});
    renderer_.drawText("RESULT", 640.0f, 180.0f, 16.5f, Color{255, 214, 64, 255});
    renderer_.drawText("ACCURACY", 776.0f, 180.0f, 16.5f, Color{255, 214, 64, 255});
    renderer_.drawText("DIFFICULTY", 914.0f, 180.0f, 16.5f, Color{255, 214, 64, 255});
    DrawLine(240, 210, 1040, 210, Color{255, 255, 255, 80});

    const auto& list = scoreMgr_.getLeaderboard();
    if (list.empty()) {
        renderer_.drawTextCentered("No completed matches saved yet — click START MATCH to set a record!",
                                   PitchRenderer::kScreenW * 0.5f, 352.0f, 19.0f, Color{205, 218, 244, 230});
    } else {
        for (size_t i = 0; i < list.size() && i < 10; ++i) {
            float y = 224.0f + static_cast<float>(i) * 33.0f;
            if (i % 2 == 0) {
                DrawRectangle(236, static_cast<int>(y - 5), 808, 29, Color{255, 255, 255, 12});
            }
            const auto& e = list[i];
            Color rowCol = (i == 0) ? Color{255, 224, 66, 255} : WHITE;
            renderer_.drawText(std::to_string(i + 1).c_str(), 252.0f, y, 16.5f, rowCol);
            renderer_.drawText(e.playerName.c_str(), 300.0f, y, 16.5f, rowCol);
            renderer_.drawText(std::to_string(e.score).c_str(), 506.0f, y, 16.5f, Color{96, 245, 178, 255});

            char resBuf[32];
            std::snprintf(resBuf, sizeof(resBuf), "%d - %d", e.playerGoals, e.opponentGoals);
            renderer_.drawText(resBuf, 648.0f, y, 16.5f, WHITE);

            char accBuf[16];
            std::snprintf(accBuf, sizeof(accBuf), "%d%%", e.accuracyPct);
            renderer_.drawText(accBuf, 802.0f, y, 16.5f, Color{120, 220, 255, 255});
            renderer_.drawText(difficultyName(e.difficulty).c_str(), 914.0f, y, 16.5f, Color{220, 210, 255, 235});
        }
    }

    if (drawButton({PitchRenderer::kScreenW * 0.5f - 130, 600, 260, 56}, "BACK TO MENU",
                   Color{52, 68, 108, 255}, Color{78, 98, 148, 255}, 21)) {
        screen_ = GameScreen::MainMenu;
    }
}

void Game::drawMomentIntro() {
    if (activeScenario_) {
        renderer_.drawGameplayScene(*activeScenario_, currentTeam(), particles_, &matchMgr_, false, timeSec_);
    }
    DrawRectangle(0, 0, PitchRenderer::kScreenW, PitchRenderer::kScreenH, Color{10, 16, 36, 165});

    const auto& moment = matchMgr_.currentMoment();
    Color accent = activeScenario_ ? toRayColor(activeScenario_->getAccentColor()) : Color{255, 214, 10, 255};

    DrawRectangleRounded({240, 198, 800, 306}, 0.14f, 10, Color{12, 20, 44, 246});
    DrawRectangleRounded({244, 202, 792, 95}, 0.14f, 10, Color{255, 255, 255, 14});
    DrawRectangleRoundedLinesEx({240, 198, 800, 306}, 0.14f, 10, 4.0f, accent);

    std::string minText = "MINUTE " + moment.minuteLabel + "  —  HIGHLIGHT " +
                          std::to_string(matchMgr_.currentMomentIndex() + 1) + "/" +
                          std::to_string(matchMgr_.totalMoments());
    renderer_.drawTextCentered(minText.c_str(), PitchRenderer::kScreenW * 0.5f, 228.0f, 20.0f, Color{180, 212, 255, 255});

    std::string scName = activeScenario_ ? activeScenario_->getName() : scenarioTypeName(moment.type);
    renderer_.drawTextCentered(scName.c_str(), PitchRenderer::kScreenW * 0.5f, 268.0f, 52.0f, accent, true);

    renderer_.drawTextCentered(moment.introTicker.c_str(), PitchRenderer::kScreenW * 0.5f, 344.0f, 19.5f, WHITE);

    if (!matchMgr_.getLastOpponentEvent().empty()) {
        const std::string& oppEv = matchMgr_.getLastOpponentEvent();
        float ow = renderer_.measureText(oppEv.c_str(), 17.0f);
        DrawRectangleRounded({(PitchRenderer::kScreenW - ow) * 0.5f - 22, 384, ow + 44, 34},
                             0.4f, 6, Color{216, 48, 76, 232});
        renderer_.drawTextCentered(oppEv.c_str(), PitchRenderer::kScreenW * 0.5f, 392.0f, 17.0f, WHITE);
    }

    // Smooth readable countdown bar (4.20s total)
    float frac = clampf(introTimer_ / kMomentIntroDuration, 0.0f, 1.0f);
    DrawRectangleRounded({340, 440, 600, 12}, 0.5f, 6, Color{34, 46, 78, 255});
    DrawRectangleRounded({340, 440, 600.0f * frac, 12}, 0.5f, 6, accent);

    renderer_.drawTextCentered("Click or press SPACE to start immediately",
                               PitchRenderer::kScreenW * 0.5f, 464.0f, 15.0f, Color{205, 220, 246, 220});
}

void Game::drawMatchSummary() {
    renderer_.drawStadiumBackdrop(currentTeam(), timeSec_, true);
    DrawRectangle(0, 0, PitchRenderer::kScreenW, PitchRenderer::kScreenH, Color{10, 16, 36, 178});

    const auto& st = matchMgr_.getStats();
    bool won = st.playerGoals > st.opponentGoals;
    Color headlineCol = won ? Color{0, 242, 158, 255}
                            : (st.playerGoals == st.opponentGoals ? Color{255, 216, 64, 255} : Color{255, 96, 114, 255});

    DrawRectangleRounded({250, 94, 780, 532}, 0.10f, 10, Color{12, 20, 44, 246});
    DrawRectangleRoundedLinesEx({250, 94, 780, 532}, 0.10f, 10, 4.0f, headlineCol);

    renderer_.drawTextCentered(st.resultLabel().c_str(), PitchRenderer::kScreenW * 0.5f, 122.0f, 52.0f, headlineCol, true);

    char scoreLine[96];
    std::snprintf(scoreLine, sizeof(scoreLine), "YOU  %d  -  %d  %s", st.playerGoals, st.opponentGoals, st.opponentName.c_str());
    renderer_.drawTextCentered(scoreLine, PitchRenderer::kScreenW * 0.5f, 194.0f, 32.0f, WHITE, true);

    auto drawStatBox = [&](float x, float y, const char* label, const std::string& val, Color valCol) {
        DrawRectangleRounded({x, y, 216, 94}, 0.2f, 8, Color{22, 34, 66, 255});
        DrawRectangleRoundedLinesEx({x, y, 216, 94}, 0.2f, 8, 1.5f, Color{255, 255, 255, 45});
        renderer_.drawTextCentered(label, x + 108.0f, y + 18.0f, 14.0f, Color{184, 208, 244, 235});
        renderer_.drawTextCentered(val.c_str(), x + 108.0f, y + 46.0f, 30.0f, valCol, true);
    };

    drawStatBox(296, 268, "MATCH POINTS", std::to_string(st.totalPoints), Color{255, 224, 66, 255});
    drawStatBox(532, 268, "SHOT ACCURACY", std::to_string(st.accuracyPercent()) + "%", Color{64, 224, 255, 255});
    drawStatBox(768, 268, "BEST STREAK", std::to_string(st.bestStreak) + " IN A ROW", Color{0, 240, 168, 255});

    drawStatBox(414, 386, "TOP BINS GOALS", std::to_string(st.topBinsGoals), Color{255, 130, 214, 255});
    drawStatBox(650, 386, "DIFFICULTY", difficultyName(st.difficulty), Color{255, 178, 72, 255});

    if (drawButton({350, 524, 265, 62}, "PLAY AGAIN", Color{0, 186, 106, 255}, Color{0, 222, 130, 255}, 23)) {
        startMatch();
    }
    if (drawButton({665, 524, 265, 62}, "MAIN MENU", Color{46, 128, 232, 255}, Color{72, 162, 255, 255}, 23)) {
        screen_ = GameScreen::MainMenu;
    }
}

void Game::captureShowcaseScreenshots(const std::string& /*outputDir*/) {
    auto renderAndSave = [&](const std::string& filename) {
        for (int i = 0; i < 4; ++i) {
            renderer_.update(0.016f);
            particles_.update(0.016f);
            BeginDrawing();
            ClearBackground(Color{18, 28, 48, 255});
            draw();
            EndDrawing();
        }
        TakeScreenshot(filename.c_str());
    };

    screen_ = GameScreen::MainMenu;
    renderAndSave("01_main_menu.png");

    startPractice(ScenarioType::Penalty);
    ScenarioInput penInput;
    penInput.aimMouseActive = true;
    penInput.aimGoalCoords = {0.68f, 0.72f};
    penInput.actionPressed = true;
    penInput.actionHeld = true;
    activeScenario_->update(0.016f, penInput, gkAI_, rng_);
    penInput.actionPressed = false;
    for (int i = 0; i < 24; ++i) {
        activeScenario_->update(0.016f, penInput, gkAI_, rng_);
    }
    renderAndSave("02_penalty_aim_power.png");

    startPractice(ScenarioType::FreeKick);
    ScenarioInput fkInput;
    fkInput.aimMouseActive = true;
    fkInput.aimGoalCoords = {0.64f, 0.76f};
    fkInput.curveDelta = 0.40f;
    activeScenario_->update(0.016f, fkInput, gkAI_, rng_);
    renderAndSave("03_free_kick_wall_curve.png");

    startPractice(ScenarioType::Corner);
    renderAndSave("04_corner_zones.png");

    startPractice(ScenarioType::Breakaway);
    ScenarioInput brInput;
    brInput.aimMouseActive = true;
    brInput.aimGoalCoords = {-0.58f, 0.25f};
    for (int i = 0; i < 55; ++i) {
        activeScenario_->update(0.016f, brInput, gkAI_, rng_);
    }
    renderAndSave("05_breakaway_rushing_gk.png");

    startPractice(ScenarioType::Volley);
    ScenarioInput vInput;
    vInput.aimMouseActive = true;
    vInput.aimGoalCoords = {0.52f, 0.62f};
    for (int i = 0; i < 45; ++i) {
        activeScenario_->update(0.016f, vInput, gkAI_, rng_);
    }
    renderAndSave("06_cross_volley.png");
}

} // namespace soccer
