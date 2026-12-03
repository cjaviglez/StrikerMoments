#include "game/Game.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace soccer {

namespace {
constexpr float kMomentIntroDuration = 4.20f;
constexpr const char* kSettingsFile = "striker_settings.cfg";
}

Game::Game(bool enableAudio)
    : rng_(std::random_device{}()),
      gkAI_(difficulty_),
      scoreMgr_("striker_scores.csv") {
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE);
    InitWindow(PitchRenderer::kScreenW, PitchRenderer::kScreenH, "Striker Moments — 2D Soccer Arcade");
    SetWindowMinSize(640, 360);
    SetExitKey(KEY_NULL);
    SetTargetFPS(60);

    canvas_ = LoadRenderTexture(PitchRenderer::kScreenW, PitchRenderer::kScreenH);
    SetTextureFilter(canvas_.texture, TEXTURE_FILTER_BILINEAR);
    updateViewportTransform();

    renderer_.loadAssets();
    renderer_.initCrowd(rng_);
    audio_.init(enableAudio);
    scoreMgr_.load();
    loadSettings();

    // Apply saved fullscreen preference only in interactive desktop sessions
    if (enableAudio && fullscreen_) {
        setFullscreen(true);
    }
}

Game::~Game() {
    saveSettings();
    renderer_.unloadAssets();
    audio_.shutdown();
    if (canvas_.id != 0) {
        UnloadRenderTexture(canvas_);
    }
    if (IsWindowReady()) {
        CloseWindow();
    }
}

void Game::updateViewportTransform() {
    float winW = static_cast<float>(std::max(1, GetScreenWidth()));
    float winH = static_cast<float>(std::max(1, GetScreenHeight()));
    float virtW = static_cast<float>(PitchRenderer::kScreenW);
    float virtH = static_cast<float>(PitchRenderer::kScreenH);

    viewportScale_ = std::min(winW / virtW, winH / virtH);
    float drawW = virtW * viewportScale_;
    float drawH = virtH * viewportScale_;
    viewportDest_ = {
        (winW - drawW) * 0.5f,
        (winH - drawH) * 0.5f,
        drawW,
        drawH
    };
}

Vector2 Game::getVirtualMousePosition() const {
    Vector2 raw = GetMousePosition();
    float vx = (raw.x - viewportDest_.x) / std::max(0.001f, viewportScale_);
    float vy = (raw.y - viewportDest_.y) / std::max(0.001f, viewportScale_);
    return {
        clampf(vx, 0.0f, static_cast<float>(PitchRenderer::kScreenW)),
        clampf(vy, 0.0f, static_cast<float>(PitchRenderer::kScreenH))
    };
}

bool Game::isFullscreenActive() const {
    return IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE) || IsWindowFullscreen();
}

void Game::setFullscreen(bool enable) {
    bool currentlyFull = isFullscreenActive();
    if (enable && !currentlyFull) {
        ToggleBorderlessWindowed();
    } else if (!enable && currentlyFull) {
        if (IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE)) {
            ToggleBorderlessWindowed();
        } else if (IsWindowFullscreen()) {
            ToggleFullscreen();
        }
        SetWindowSize(PitchRenderer::kScreenW, PitchRenderer::kScreenH);
        int mon = GetCurrentMonitor();
        int monW = GetMonitorWidth(mon);
        int monH = GetMonitorHeight(mon);
        if (monW > PitchRenderer::kScreenW && monH > PitchRenderer::kScreenH) {
            SetWindowPosition((monW - PitchRenderer::kScreenW) / 2, (monH - PitchRenderer::kScreenH) / 2);
        }
    }
    fullscreen_ = isFullscreenActive();
    updateViewportTransform();
    saveSettings();
}

void Game::loadSettings() {
    std::ifstream in(kSettingsFile);
    if (!in.is_open()) return;

    std::string line;
    while (std::getline(in, line)) {
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq);
        std::string val = line.substr(eq + 1);
        try {
            if (key == "volume") {
                audio_.setVolume(std::stof(val));
            } else if (key == "muted") {
                audio_.setMuted(std::stoi(val) != 0);
            } else if (key == "fullscreen") {
                fullscreen_ = (std::stoi(val) != 0);
            } else if (key == "difficulty") {
                int d = std::clamp(std::stoi(val), 0, 2);
                difficulty_ = static_cast<Difficulty>(d);
                gkAI_.setDifficulty(difficulty_);
            } else if (key == "team") {
                int t = std::stoi(val);
                if (t >= 0 && static_cast<size_t>(t) < getTeamPalettes().size()) {
                    teamPaletteIndex_ = static_cast<size_t>(t);
                }
            } else if (key == "playerName") {
                std::string cleaned;
                for (char c : val) {
                    if (c >= 32 && c <= 125 && c != ',' && cleaned.size() < 14) {
                        cleaned.push_back(c);
                    }
                }
                if (!cleaned.empty()) {
                    playerName_ = cleaned;
                }
            }
        } catch (...) {
            // Ignore malformed lines safely
        }
    }
}

void Game::saveSettings() const {
    std::ofstream out(kSettingsFile);
    if (!out.is_open()) return;
    out << "volume=" << audio_.getVolume() << "\n";
    out << "muted=" << (audio_.isMuted() ? 1 : 0) << "\n";
    out << "fullscreen=" << (fullscreen_ ? 1 : 0) << "\n";
    out << "difficulty=" << static_cast<int>(difficulty_) << "\n";
    out << "team=" << teamPaletteIndex_ << "\n";
    out << "playerName=" << sanitizedPlayerName() << "\n";
}

std::string Game::sanitizedPlayerName() const {
    std::string trimmed;
    for (char c : playerName_) {
        if (c >= 32 && c <= 125 && c != ',') {
            trimmed.push_back(c);
        }
    }
    while (!trimmed.empty() && trimmed.front() == ' ') trimmed.erase(trimmed.begin());
    while (!trimmed.empty() && trimmed.back() == ' ') trimmed.pop_back();
    if (trimmed.empty()) return "STRIKER";
    if (trimmed.size() > 14) trimmed.resize(14);
    return trimmed;
}

void Game::updateNameTextInput() {
    if (!editingName_) return;

    int ch = GetCharPressed();
    while (ch > 0) {
        if (ch >= 32 && ch <= 125 && ch != ',' && playerName_.size() < 14) {
            playerName_.push_back(static_cast<char>(ch));
        }
        ch = GetCharPressed();
    }

    if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) {
        if (!playerName_.empty()) {
            playerName_.pop_back();
        }
    }

    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) {
        editingName_ = false;
        playerName_ = sanitizedPlayerName();
        saveSettings();
        audio_.playClick();
    }
}

void Game::drawNameInputBox(Rectangle bounds, const char* label) {
    Vector2 mouse = getVirtualMousePosition();
    bool hovered = CheckCollisionPointRec(mouse, bounds);

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        if (hovered) {
            editingName_ = true;
            audio_.playClick();
        } else if (editingName_) {
            editingName_ = false;
            playerName_ = sanitizedPlayerName();
            saveSettings();
        }
    }

    // Label above or left of input
    if (label && label[0] != '\0') {
        renderer_.drawText(label, bounds.x + 2.0f, bounds.y - 21.0f, 13.5f, Color{176, 206, 248, 240});
    }

    Color borderCol = editingName_ ? Color{255, 224, 66, 255}
                                   : (hovered ? Color{110, 210, 255, 240} : Color{110, 136, 186, 175});
    DrawRectangleRounded(bounds, 0.30f, 8, editingName_ ? Color{24, 38, 76, 255} : Color{18, 28, 56, 245});
    DrawRectangleRoundedLinesEx(bounds, 0.30f, 8, editingName_ ? 3.0f : 2.0f, borderCol);

    bool showPlaceholder = playerName_.empty() && !editingName_;
    std::string display = showPlaceholder ? "Click to enter name..." : playerName_;
    if (editingName_ && (static_cast<int>(timeSec_ * 2.4f) % 2 == 0)) {
        display += "|";
    }

    Color textCol = showPlaceholder ? Color{140, 162, 202, 200} : WHITE;
    renderer_.drawText(display.c_str(), bounds.x + 16.0f, bounds.y + (bounds.height - 20.0f) * 0.5f, 20.0f, textCol);

    const char* hint = editingName_ ? "TYPE + ENTER" : "CLICK TO EDIT";
    float hw = renderer_.measureText(hint, 11.5f);
    renderer_.drawText(hint, bounds.x + bounds.width - hw - 12.0f, bounds.y + (bounds.height - 12.0f) * 0.5f,
                       11.5f, editingName_ ? Color{255, 224, 66, 230} : Color{150, 176, 218, 190});
}

void Game::commitMatchScore() {
    if (scoreSavedThisMatch_) return;
    playerName_ = sanitizedPlayerName();
    saveSettings();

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

void Game::renderFrameToWindow() {
    updateViewportTransform();

    // Render crisp 1280x720 virtual canvas
    BeginTextureMode(canvas_);
    ClearBackground(Color{18, 28, 48, 255});
    draw();
    EndTextureMode();

    // Blit scaled to window/fullscreen preserving exact 16:9 aspect ratio
    BeginDrawing();
    ClearBackground(Color{8, 12, 22, 255});
    Rectangle src{0.0f, 0.0f, static_cast<float>(canvas_.texture.width), -static_cast<float>(canvas_.texture.height)};
    DrawTexturePro(canvas_.texture, src, viewportDest_, {0.0f, 0.0f}, 0.0f, WHITE);
    EndDrawing();
}

void Game::run() {
    while (!WindowShouldClose() && !shouldQuit_) {
        float dt = std::min(GetFrameTime(), 0.05f);

        // Global F11 fullscreen toggle
        if (IsKeyPressed(KEY_F11)) {
            setFullscreen(!isFullscreenActive());
        }

        update(dt);
        renderFrameToWindow();
    }
}

bool Game::drawButton(Rectangle bounds, const char* label, Color baseColor, Color hoverColor, int fontSize) {
    Vector2 mouse = getVirtualMousePosition();
    bool hovered = CheckCollisionPointRec(mouse, bounds);
    bool clicked = hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);

    Rectangle drawRect = bounds;
    if (hovered) {
        drawRect.y -= 3.0f;
    }

    DrawRectangleRounded({drawRect.x, drawRect.y + 6.0f, drawRect.width, drawRect.height}, 0.35f, 8, Color{0, 0, 0, 125});
    DrawRectangleRounded(drawRect, 0.35f, 8, hovered ? hoverColor : baseColor);
    DrawRectangleRounded({drawRect.x + 4.0f, drawRect.y + 3.0f, drawRect.width - 8.0f, drawRect.height * 0.42f},
                         0.35f, 8, Color{255, 255, 255, hovered ? static_cast<unsigned char>(52) : static_cast<unsigned char>(34)});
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
    editingName_ = false;
    playerName_ = sanitizedPlayerName();
    saveSettings();
    practiceMode_ = false;
    scoreSavedThisMatch_ = false;
    gkAI_.setDifficulty(difficulty_);
    gkAI_.clearHistory();
    matchMgr_.startNewMatch(difficulty_, rng_);
    launchCurrentMatchMoment();
}

void Game::startPractice(ScenarioType type) {
    editingName_ = false;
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
        editingName_ = false;
        screen_ = GameScreen::MatchSummary;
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
    Vector2 mouse = getVirtualMousePosition();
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
    fullscreen_ = isFullscreenActive();

    if (screen_ == GameScreen::MainMenu || screen_ == GameScreen::MatchSummary) {
        updateNameTextInput();
    } else {
        editingName_ = false;
    }

    if (screen_ == GameScreen::MomentIntro) {
        introTimer_ -= dt;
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
    } else if (IsKeyPressed(KEY_ESCAPE)) {
        if (editingName_) {
            editingName_ = false;
            playerName_ = sanitizedPlayerName();
            saveSettings();
        } else if (screen_ != GameScreen::MainMenu) {
            if (screen_ == GameScreen::Settings) {
                saveSettings();
            } else if (screen_ == GameScreen::MatchSummary) {
                commitMatchScore();
            }
            screen_ = GameScreen::MainMenu;
        }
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
                    practiceMode_ ? nullptr : &matchMgr_, practiceMode_, timeSec_, sanitizedPlayerName());
            }
            break;
        case GameScreen::MatchSummary:   drawMatchSummary(); break;
    }
}

void Game::drawMainMenu() {
    renderer_.drawStadiumBackdrop(currentTeam(), timeSec_, true);
    DrawRectangle(0, 0, PitchRenderer::kScreenW, PitchRenderer::kScreenH, Color{10, 16, 36, 126});

    float bob = std::sin(timeSec_ * 2.8f) * 12.0f;
    PitchRenderer::drawSoccerBall({152.0f, 102.0f + bob}, 42.0f, timeSec_ * 65.0f);
    PitchRenderer::drawSoccerBall({1128.0f, 102.0f - bob}, 42.0f, -timeSec_ * 65.0f);

    renderer_.drawTextCentered("STRIKER MOMENTS", PitchRenderer::kScreenW * 0.5f, 64.0f, 66.0f, Color{255, 224, 52, 255}, true);

    const char* sub = "COLORFUL 2D SOCCER MATCH ACTIONS  |  PENALTIES, FREE KICKS, CORNERS, 1v1s & VOLLEYS";
    float sw = renderer_.measureText(sub, 16.5f);
    DrawRectangleRounded({(PitchRenderer::kScreenW - sw) * 0.5f - 24, 148, sw + 48, 34},
                         0.45f, 8, Color{14, 22, 46, 225});
    DrawRectangleRoundedLinesEx({(PitchRenderer::kScreenW - sw) * 0.5f - 24, 148, sw + 48, 34},
                                0.45f, 8, 1.5f, Color{92, 242, 255, 110});
    renderer_.drawTextCentered(sub, PitchRenderer::kScreenW * 0.5f, 156.0f, 16.5f, Color{92, 242, 255, 255});

    float cardW = 432.0f;
    float cardX = (PitchRenderer::kScreenW - cardW) * 0.5f;
    DrawRectangleRounded({cardX - 24, 194, cardW + 48, 466}, 0.11f, 10, Color{12, 20, 44, 234});
    DrawRectangleRoundedLinesEx({cardX - 24, 194, cardW + 48, 466}, 0.11f, 10, 3.0f, toRayColor(currentTeam().primary));

    // Player Name Input Box right on the Main Menu!
    drawNameInputBox({cardX, 224, cardW, 44}, "PLAYER NAME (SAVED WITH HIGH SCORES)");

    if (drawButton({cardX, 282, cardW, 64}, "START MATCH", Color{0, 186, 106, 255}, Color{0, 222, 130, 255}, 26)) {
        startMatch();
    }
    if (drawButton({cardX, 360, cardW, 56}, "PRACTICE ACTIONS", Color{24, 142, 234, 255}, Color{54, 176, 255, 255}, 22)) {
        editingName_ = false;
        screen_ = GameScreen::PracticeSelect;
    }
    if (drawButton({cardX, 430, cardW, 56}, "SETTINGS", Color{132, 60, 234, 255}, Color{162, 94, 255, 255}, 22)) {
        editingName_ = false;
        screen_ = GameScreen::Settings;
    }
    if (drawButton({cardX, 500, cardW, 56}, "HIGH SCORES", Color{234, 144, 22, 255}, Color{255, 176, 50, 255}, 22)) {
        editingName_ = false;
        screen_ = GameScreen::Leaderboard;
    }
    if (drawButton({cardX, 570, cardW, 52}, "QUIT", Color{206, 46, 74, 255}, Color{238, 70, 100, 255}, 20)) {
        shouldQuit_ = true;
    }

    int volPct = audio_.isMuted() ? 0 : static_cast<int>(std::round(audio_.getVolume() * 100.0f));
    std::string footer = "Kit: " + currentTeam().name + "   |   AI: " + difficultyName(difficulty_) +
                         "   |   Vol: " + std::to_string(volPct) + "%   |   " +
                         (fullscreen_ ? "Fullscreen" : "Windowed");
    float fw = renderer_.measureText(footer.c_str(), 15.0f);
    DrawRectangleRounded({(PitchRenderer::kScreenW - fw) * 0.5f - 22, 672, fw + 44, 32},
                         0.4f, 6, Color{12, 18, 38, 224});
    renderer_.drawTextCentered(footer.c_str(), PitchRenderer::kScreenW * 0.5f, 679.0f, 15.0f, Color{232, 240, 255, 242});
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
    DrawRectangle(0, 0, PitchRenderer::kScreenW, PitchRenderer::kScreenH, Color{10, 16, 36, 174});

    renderer_.drawTextCentered("SETTINGS", PitchRenderer::kScreenW * 0.5f, 34.0f, 42.0f, Color{255, 224, 66, 255}, true);

    Vector2 mouse = getVirtualMousePosition();

    // =========================================================================
    // TOP-LEFT CARD: AUDIO & MASTER VOLUME (Interactive Slider + Buttons)
    // =========================================================================
    DrawRectangleRounded({80, 96, 540, 198}, 0.14f, 8, Color{14, 22, 46, 238});
    DrawRectangleRoundedLinesEx({80, 96, 540, 198}, 0.14f, 8, 2.0f, Color{0, 226, 168, 140});
    renderer_.drawText("AUDIO & VOLUME", 108.0f, 112.0f, 19.0f, Color{0, 236, 176, 255});

    float effVol = audio_.getEffectiveVolume();
    int volPct = static_cast<int>(std::round(effVol * 100.0f));
    char volBuf[32];
    if (audio_.isMuted()) {
        std::snprintf(volBuf, sizeof(volBuf), "MUTED");
    } else {
        std::snprintf(volBuf, sizeof(volBuf), "%d%%", volPct);
    }
    renderer_.drawText(volBuf, 524.0f, 112.0f, 20.0f, audio_.isMuted() ? Color{255, 96, 116, 255} : Color{255, 224, 66, 255});

    // Interactive Volume Slider bar
    Rectangle sliderTrack{176, 164, 348, 18};
    Rectangle sliderHit{166, 148, 368, 50};

    if (CheckCollisionPointRec(mouse, sliderHit) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        draggingVolume_ = true;
    }
    if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        if (draggingVolume_) {
            draggingVolume_ = false;
            audio_.playClick();
            saveSettings();
        }
    }
    if (draggingVolume_) {
        float t = clampf((mouse.x - sliderTrack.x) / sliderTrack.width, 0.0f, 1.0f);
        audio_.setVolume(t);
    }

    // - / + Step buttons flanking the slider
    if (drawButton({108, 152, 52, 42}, "-", Color{42, 56, 94, 255}, Color{68, 88, 138, 255}, 24)) {
        audio_.setVolume(audio_.getVolume() - 0.10f);
        audio_.playClick();
        saveSettings();
    }
    if (drawButton({540, 152, 52, 42}, "+", Color{42, 56, 94, 255}, Color{68, 88, 138, 255}, 24)) {
        audio_.setVolume(audio_.getVolume() + 0.10f);
        audio_.playClick();
        saveSettings();
    }

    // Render slider track, filled progress & knob
    DrawRectangleRounded(sliderTrack, 0.5f, 6, Color{34, 46, 78, 255});
    if (effVol > 0.001f) {
        DrawRectangleRounded({sliderTrack.x, sliderTrack.y, sliderTrack.width * effVol, sliderTrack.height},
                             0.5f, 6, Color{0, 224, 152, 255});
    }
    float knobX = sliderTrack.x + sliderTrack.width * effVol;
    float knobY = sliderTrack.y + sliderTrack.height * 0.5f;
    DrawCircle(static_cast<int>(knobX), static_cast<int>(knobY), draggingVolume_ ? 15.0f : 13.0f, WHITE);
    DrawCircleLines(static_cast<int>(knobX), static_cast<int>(knobY), draggingVolume_ ? 15.0f : 13.0f, Color{0, 196, 136, 255});

    // Mute toggle & Test SFX buttons
    if (drawButton({108, 220, 232, 50}, audio_.isMuted() ? "UNMUTE AUDIO" : "MUTE AUDIO",
                   audio_.isMuted() ? Color{216, 52, 82, 255} : Color{52, 68, 108, 255},
                   audio_.isMuted() ? Color{244, 78, 108, 255} : Color{76, 96, 148, 255}, 18)) {
        audio_.setMuted(!audio_.isMuted());
        if (!audio_.isMuted()) audio_.playClick();
        saveSettings();
    }
    if (drawButton({360, 220, 232, 50}, "TEST SOUND",
                   Color{26, 144, 236, 255}, Color{56, 178, 255, 255}, 18)) {
        audio_.playWhistle();
    }

    // =========================================================================
    // TOP-RIGHT CARD: DISPLAY MODE (Real Windowed / Fullscreen Toggle)
    // =========================================================================
    DrawRectangleRounded({660, 96, 540, 198}, 0.14f, 8, Color{14, 22, 46, 238});
    DrawRectangleRoundedLinesEx({660, 96, 540, 198}, 0.14f, 8, 2.0f, Color{64, 196, 255, 140});
    renderer_.drawText("DISPLAY MODE", 688.0f, 112.0f, 19.0f, Color{82, 214, 255, 255});

    bool isFull = isFullscreenActive();
    char resBuf[64];
    std::snprintf(resBuf, sizeof(resBuf), "%s  (%dx%d)",
                  isFull ? "FULLSCREEN" : "WINDOWED", GetScreenWidth(), GetScreenHeight());
    renderer_.drawText(resBuf, 946.0f, 114.0f, 15.0f, Color{255, 224, 66, 255});

    if (drawButton({688, 156, 234, 64}, "WINDOWED",
                   !isFull ? Color{0, 186, 110, 255} : Color{42, 54, 88, 255},
                   !isFull ? Color{0, 218, 134, 255} : Color{68, 84, 128, 255}, 21)) {
        setFullscreen(false);
    }
    if (drawButton({938, 156, 234, 64}, "FULLSCREEN",
                   isFull ? Color{0, 186, 110, 255} : Color{42, 54, 88, 255},
                   isFull ? Color{0, 218, 134, 255} : Color{68, 84, 128, 255}, 21)) {
        setFullscreen(true);
    }

    renderer_.drawTextCentered("Scales cleanly to any screen  |  Press F11 anytime to toggle!",
                               930.0f, 244.0f, 14.5f, Color{204, 220, 248, 230});

    // =========================================================================
    // MIDDLE CARD: GOALKEEPER AI DIFFICULTY
    // =========================================================================
    DrawRectangleRounded({80, 312, 1120, 134}, 0.16f, 8, Color{14, 22, 46, 238});
    renderer_.drawText("GOALKEEPER AI DIFFICULTY", 108.0f, 326.0f, 18.0f, Color{168, 122, 255, 255});

    const Difficulty diffs[3] = {Difficulty::Amateur, Difficulty::Pro, Difficulty::WorldClass};
    const char* diffDescs[3] = {
        "Slower reaction, forgiving angles",
        "Balanced physics & habit reading",
        "Fast reflexes & sharp reads"
    };
    for (int i = 0; i < 3; ++i) {
        float x = 108.0f + i * 362.0f;
        bool active = (difficulty_ == diffs[i]);
        Color base = active ? Color{0, 186, 110, 255} : Color{42, 54, 88, 255};
        Color hov = active ? Color{0, 218, 134, 255} : Color{68, 84, 128, 255};
        if (drawButton({x, 358, 336, 52}, difficultyName(diffs[i]).c_str(), base, hov, 21)) {
            difficulty_ = diffs[i];
            gkAI_.setDifficulty(difficulty_);
            saveSettings();
        }
        renderer_.drawTextCentered(diffDescs[i], x + 168.0f, 418.0f, 13.0f, Color{210, 224, 248, 230});
    }

    // =========================================================================
    // BOTTOM CARD: STRIKER KIT COLORS
    // =========================================================================
    DrawRectangleRounded({80, 462, 1120, 152}, 0.16f, 8, Color{14, 22, 46, 238});
    renderer_.drawText("STRIKER KIT COLORS", 108.0f, 476.0f, 18.0f, Color{255, 196, 72, 255});

    const auto& palettes = getTeamPalettes();
    for (size_t i = 0; i < palettes.size(); ++i) {
        float x = 108.0f + static_cast<float>(i) * 218.0f;
        float y = 506.0f;
        bool selected = (i == teamPaletteIndex_);
        Rectangle box{x, y, 196, 94};
        bool hovered = CheckCollisionPointRec(mouse, box);

        DrawRectangleRounded(box, 0.22f, 8, selected ? Color{44, 62, 108, 255} : Color{24, 34, 64, 245});
        DrawRectangleRoundedLinesEx(box, 0.22f, 8, selected ? 3.5f : 1.5f,
                                    selected ? Color{255, 224, 66, 255} : (hovered ? WHITE : Color{120, 140, 185, 150}));

        DrawRectangleRounded({x + 18, y + 18, 52, 56}, 0.3f, 6, toRayColor(palettes[i].primary));
        DrawRectangle(static_cast<int>(x + 18), static_cast<int>(y + 30), 52, 9, toRayColor(palettes[i].secondary));
        renderer_.drawTextCentered("10", x + 44.0f, y + 43.0f, 20.0f, toRayColor(palettes[i].secondary));
        renderer_.drawText(palettes[i].name.c_str(), x + 80.0f, y + 39.0f, 13.5f, WHITE);

        if (hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            teamPaletteIndex_ = i;
            audio_.playClick();
            saveSettings();
        }
    }

    if (drawButton({PitchRenderer::kScreenW * 0.5f - 150, 634, 300, 58}, "SAVE & BACK",
                   Color{0, 184, 112, 255}, Color{0, 218, 136, 255}, 22)) {
        saveSettings();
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
        renderer_.drawGameplayScene(*activeScenario_, currentTeam(), particles_, &matchMgr_, false, timeSec_, sanitizedPlayerName());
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

    DrawRectangleRounded({220, 56, 840, 608}, 0.08f, 10, Color{12, 20, 44, 246});
    DrawRectangleRoundedLinesEx({220, 56, 840, 608}, 0.08f, 10, 4.0f, headlineCol);

    renderer_.drawTextCentered(st.resultLabel().c_str(), PitchRenderer::kScreenW * 0.5f, 78.0f, 48.0f, headlineCol, true);

    std::string displayName = sanitizedPlayerName();
    char scoreLine[128];
    std::snprintf(scoreLine, sizeof(scoreLine), "%s  %d  -  %d  %s",
                  displayName.c_str(), st.playerGoals, st.opponentGoals, st.opponentName.c_str());
    renderer_.drawTextCentered(scoreLine, PitchRenderer::kScreenW * 0.5f, 140.0f, 30.0f, WHITE, true);

    auto drawStatBox = [&](float x, float y, const char* label, const std::string& val, Color valCol) {
        DrawRectangleRounded({x, y, 228, 86}, 0.2f, 8, Color{22, 34, 66, 255});
        DrawRectangleRoundedLinesEx({x, y, 228, 86}, 0.2f, 8, 1.5f, Color{255, 255, 255, 45});
        renderer_.drawTextCentered(label, x + 114.0f, y + 14.0f, 13.5f, Color{184, 208, 244, 235});
        renderer_.drawTextCentered(val.c_str(), x + 114.0f, y + 40.0f, 28.0f, valCol, true);
    };

    drawStatBox(274, 198, "MATCH POINTS", std::to_string(st.totalPoints), Color{255, 224, 66, 255});
    drawStatBox(526, 198, "SHOT ACCURACY", std::to_string(st.accuracyPercent()) + "%", Color{64, 224, 255, 255});
    drawStatBox(778, 198, "BEST STREAK", std::to_string(st.bestStreak) + " IN A ROW", Color{0, 240, 168, 255});

    drawStatBox(400, 300, "TOP BINS GOALS", std::to_string(st.topBinsGoals), Color{255, 130, 214, 255});
    drawStatBox(652, 300, "DIFFICULTY", difficultyName(st.difficulty), Color{255, 178, 72, 255});

    // Save Score under Player Name bar
    if (!scoreSavedThisMatch_) {
        drawNameInputBox({274, 434, 486, 52}, "ENTER YOUR NAME TO SAVE HIGH SCORE:");
        if (drawButton({776, 434, 230, 52}, "SAVE SCORE", Color{234, 144, 22, 255}, Color{255, 178, 52, 255}, 21)) {
            editingName_ = false;
            commitMatchScore();
        }
    } else {
        DrawRectangleRounded({274, 430, 732, 54}, 0.3f, 8, Color{0, 140, 82, 220});
        DrawRectangleRoundedLinesEx({274, 430, 732, 54}, 0.3f, 8, 2.0f, Color{0, 242, 158, 255});
        std::string savedMsg = "HIGH SCORE SAVED AS \"" + sanitizedPlayerName() + "\"  (" + std::to_string(st.totalPoints) + " PTS)!";
        renderer_.drawTextCentered(savedMsg.c_str(), PitchRenderer::kScreenW * 0.5f, 446.0f, 19.0f, WHITE, true);
    }

    if (drawButton({274, 574, 228, 58}, "PLAY AGAIN", Color{0, 186, 106, 255}, Color{0, 222, 130, 255}, 21)) {
        commitMatchScore();
        startMatch();
    }
    if (drawButton({526, 574, 228, 58}, "HIGH SCORES", Color{234, 144, 22, 255}, Color{255, 176, 50, 255}, 21)) {
        commitMatchScore();
        screen_ = GameScreen::Leaderboard;
    }
    if (drawButton({778, 574, 228, 58}, "MAIN MENU", Color{46, 128, 232, 255}, Color{72, 162, 255, 255}, 21)) {
        commitMatchScore();
        screen_ = GameScreen::MainMenu;
    }
}

void Game::captureShowcaseScreenshots(const std::string& /*outputDir*/) {
    auto renderAndSave = [&](const std::string& filename) {
        for (int i = 0; i < 4; ++i) {
            renderer_.update(0.016f);
            particles_.update(0.016f);
            renderFrameToWindow();
        }
        TakeScreenshot(filename.c_str());
    };

    playerName_ = "STRIKER";
    screen_ = GameScreen::MainMenu;
    renderAndSave("01_main_menu.png");

    screen_ = GameScreen::Settings;
    renderAndSave("07_settings_page.png");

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
