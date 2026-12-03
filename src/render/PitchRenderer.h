#pragma once

#include "core/MatchManager.h"
#include "core/Types.h"
#include "raylib.h"
#include "render/ParticleSystem.h"
#include "scenarios/Scenario.h"
#include <deque>
#include <random>
#include <vector>

namespace soccer {

inline Color toRayColor(ColorRGBA c) {
    return Color{c.r, c.g, c.b, c.a};
}

struct CrowdFan {
    float x = 0.0f;
    float baseY = 0.0f;
    float phase = 0.0f;
    float radius = 5.0f;
    Color shirtColor{WHITE};
    bool hasFlag = false;
    Color flagColor{YELLOW};
};

class PitchRenderer {
public:
    static constexpr int kScreenW = 1280;
    static constexpr int kScreenH = 720;
    static constexpr float kGoalCenterX = 640.0f;
    static constexpr float kGoalHalfW = 270.0f;
    static constexpr float kGoalBottomY = 395.0f;
    static constexpr float kGoalHeight = 210.0f;

    PitchRenderer();

    void loadAssets();
    void unloadAssets();

    void initCrowd(std::mt19937& rng);
    void update(float dt);
    void resetForScenario();

    void triggerNetRipple(const Vec2& impactGoal);
    void triggerCrowdCheer(float duration = 2.4f);
    void triggerScreenShake(float intensity);

    // Crisp TrueType text helpers (with automatic fallback to default font)
    void drawText(const char* text, float x, float y, float fontSize, Color color) const;
    void drawTextShadow(const char* text, float x, float y, float fontSize, Color color, float offset = 2.0f) const;
    float measureText(const char* text, float fontSize) const;
    void drawTextCentered(const char* text, float centerX, float y, float fontSize, Color color, bool shadow = false) const;

    // Coordinate projections between logical 3D soccer space and 2D screen pixels
    static Vector2 project3D(float x, float y, float z);
    static float projectGroundY(float z);
    static float projectScale(float z);
    static Vec2 screenToGoal(Vector2 mousePos);

    // Draws the vibrant stadium, sky, crowd, LED boards, grass stripes & goal
    void drawStadiumBackdrop(const TeamPalette& team, float timeSec, bool showGoal = true) const;

    // Draws the full active gameplay scene + scenario HUD + particles
    void drawGameplayScene(
        const Scenario& scenario,
        const TeamPalette& team,
        const ParticleSystem& particles,
        const MatchManager* matchMgr,
        bool isPracticeMode,
        float timeSec,
        const std::string& playerName = "YOU"
    );

    // Draws a richly shaded spinning soccer ball anywhere on screen
    static void drawSoccerBall(Vector2 center, float radius, float spinDeg);

private:
    Font uiFont_{};
    bool hasCustomFont_ = false;
    std::vector<CrowdFan> crowd_;
    std::deque<Vector2> ballTrail_;
    float animTime_ = 0.0f;
    float netRippleTimer_ = 0.0f;
    Vec2 netRippleImpact_{0.0f, 0.5f};
    float crowdCheerTimer_ = 0.0f;
    float shakeTimer_ = 0.0f;
    float shakeIntensity_ = 0.0f;

    void drawSkyAndFloodlights(float timeSec) const;
    void drawCrowdAndBoards(const TeamPalette& team, float timeSec) const;
    void drawPitchGrass(float timeSec) const;
    void drawGoalAndNet(bool showTopBinsGlow, float timeSec) const;
    void drawGoalkeeper(const GoalkeeperState& gk) const;
    void drawDefensiveWall(const std::vector<WallDefender>& wall, float wallZ, const TeamPalette& team) const;
    void drawStriker(float startX, float kickSwing, const TeamPalette& team) const;
    void drawAimAndErrorRing(const Scenario& scenario, float timeSec) const;
    void drawCurvePreview(const Scenario& scenario) const;
    void drawCornerZones(const Scenario& scenario, float timeSec) const;
    void drawVolleyStrikeZone(const Scenario& scenario, float timeSec) const;
    void drawPowerBar(const Scenario& scenario) const;
    void drawCurveGauge(const Scenario& scenario) const;
    void drawTimingBar(const Scenario& scenario) const;
    void drawPressureBar(const Scenario& scenario) const;
    void drawTopHUD(const Scenario& scenario, const TeamPalette& team, const MatchManager* matchMgr, bool isPracticeMode, const std::string& playerName) const;
    void drawOutcomeBanner(const Scenario& scenario) const;
};

} // namespace soccer
