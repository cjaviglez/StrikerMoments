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

    // Captures visual screenshots of the menu, scenarios & settings (for headless verification)
    void captureShowcaseScreenshots(const std::string& outputDir);

private:
    GameScreen screen_ = GameScreen::MainMenu;
    Difficulty difficulty_ = Difficulty::Pro;
    size_t teamPaletteIndex_ = 0;
    bool practiceMode_ = false;
    ScenarioType practiceType_ = ScenarioType::Penalty;
    bool shouldQuit_ = false;
    bool scoreSavedThisMatch_ = false;
    bool editingName_ = false;
    std::string playerName_ = "STRIKER";

    // Display & audio settings
    bool fullscreen_ = false;
    bool draggingVolume_ = false;
    RenderTexture2D canvas_{};
    Rectangle viewportDest_{0, 0, static_cast<float>(PitchRenderer::kScreenW), static_cast<float>(PitchRenderer::kScreenH)};
    float viewportScale_ = 1.0f;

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
    void renderFrameToWindow();
    void updateViewportTransform();
    Vector2 getVirtualMousePosition() const;

    // Real display mode & settings persistence
    bool isFullscreenActive() const;
    void setFullscreen(bool enable);
    void loadSettings();
    void saveSettings() const;

    // Interactive player name input & score commit
    void updateNameTextInput();
    void drawNameInputBox(Rectangle bounds, const char* label);
    void commitMatchScore();
    std::string sanitizedPlayerName() const;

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
