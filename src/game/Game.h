#pragma once

#include "core/GoalkeeperAI.h"
#include "core/MatchManager.h"
#include "core/ScoreManager.h"
#include "core/Types.h"
#include "raylib.h"
#include "render/ParticleSystem.h"
#include "render/PitchRenderer.h"
#include "render/ProceduralAudio.h"
#include "scenarios/Scenario.h"
#include <memory>
#include <random>
#include <string>

namespace soccer {

enum class GameScreen {
    MainMenu,
    PracticeSelect,
    Settings,
    Leaderboard,
    MomentIntro,
    Playing,
    MatchSummary
};

class Game {
public:
    explicit Game(bool enableAudio = true);
    ~Game();

    void run();

    // Captures visual screenshots of the menu and key scenarios (used for headless verification)
    void captureShowcaseScreenshots(const std::string& outputDir);

private:
    GameScreen screen_ = GameScreen::MainMenu;
    Difficulty difficulty_ = Difficulty::Pro;
    size_t teamPaletteIndex_ = 0;
    bool practiceMode_ = false;
    ScenarioType practiceType_ = ScenarioType::Penalty;
    bool shouldQuit_ = false;
    bool scoreSavedThisMatch_ = false;
    std::string playerName_ = "STRIKER";

    std::mt19937 rng_;
    GoalkeeperAI gkAI_;
    MatchManager matchMgr_;
    ScoreManager scoreMgr_;
    PitchRenderer renderer_;
    ParticleSystem particles_;
    ProceduralAudio audio_;

    std::unique_ptr<Scenario> activeScenario_;
    float timeSec_ = 0.0f;
    float introTimer_ = 0.0f;
    Vector2 lastMousePos_{0.0f, 0.0f};

    void update(float dt);
    void draw();

    // Screen update/draw helpers
    bool drawButton(Rectangle bounds, const char* label, Color baseColor, Color hoverColor, int fontSize = 24);
    void drawMainMenu();
    void drawPracticeSelect();
    void drawSettings();
    void drawLeaderboard();
    void drawMomentIntro();
    void drawMatchSummary();

    void startMatch();
    void startPractice(ScenarioType type);
    void launchCurrentMatchMoment();
    void handleScenarioEvents(const ScenarioEvents& events);
    ScenarioInput pollScenarioInput();

    const TeamPalette& currentTeam() const {
        return getTeamPalettes()[teamPaletteIndex_ % getTeamPalettes().size()];
    }
};

} // namespace soccer
