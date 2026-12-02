#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace soccer {

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;

    Vec2 operator+(const Vec2& o) const { return {x + o.x, y + o.y}; }
    Vec2 operator-(const Vec2& o) const { return {x - o.x, y - o.y}; }
    Vec2 operator*(float s) const { return {x * s, y * s}; }

    float length() const { return std::sqrt(x * x + y * y); }
    float distanceTo(const Vec2& o) const { return (*this - o).length(); }
};

struct ColorRGBA {
    uint8_t r = 255;
    uint8_t g = 255;
    uint8_t b = 255;
    uint8_t a = 255;
};

enum class Difficulty {
    Amateur = 0,
    Pro = 1,
    WorldClass = 2
};

inline std::string difficultyName(Difficulty d) {
    switch (d) {
        case Difficulty::Amateur:    return "Amateur";
        case Difficulty::Pro:        return "Pro";
        case Difficulty::WorldClass: return "World Class";
    }
    return "Pro";
}

enum class ScenarioType {
    Penalty = 0,
    FreeKick = 1,
    Corner = 2,
    Breakaway = 3,
    Volley = 4
};

inline std::string scenarioTypeName(ScenarioType t) {
    switch (t) {
        case ScenarioType::Penalty:   return "Penalty Kick";
        case ScenarioType::FreeKick:  return "Free Kick";
        case ScenarioType::Corner:    return "Corner Header";
        case ScenarioType::Breakaway: return "1v1 Breakaway";
        case ScenarioType::Volley:    return "Cross Volley";
    }
    return "Penalty Kick";
}

enum class ShotOutcome {
    None,
    Goal,
    TopBinsGoal,
    DeflectedGoal,
    Saved,
    ParriedWide,
    HitPost,
    MissedWide,
    MissedHigh,
    BlockedByWall
};

inline bool isGoalOutcome(ShotOutcome o) {
    return o == ShotOutcome::Goal ||
           o == ShotOutcome::TopBinsGoal ||
           o == ShotOutcome::DeflectedGoal;
}

struct TeamPalette {
    std::string name;
    ColorRGBA primary;
    ColorRGBA secondary;
    ColorRGBA shorts;
    ColorRGBA accent;
};

inline const std::vector<TeamPalette>& getTeamPalettes() {
    static const std::vector<TeamPalette> palettes = {
        {"Samba Gold",     {255, 214, 10, 255},  {0, 148, 68, 255},   {24, 90, 219, 255},  {255, 240, 102, 255}},
        {"Sky Albiceleste",{66, 184, 255, 255},  {245, 250, 255, 255},{22, 34, 62, 255},   {255, 206, 54, 255}},
        {"Fury Crimson",   {232, 42, 66, 255},   {255, 198, 41, 255}, {28, 36, 72, 255},   {255, 110, 130, 255}},
        {"Neon Striker",   {0, 230, 172, 255},   {140, 72, 255, 255}, {24, 24, 48, 255},   {255, 72, 196, 255}},
        {"Royal Sunset",   {255, 107, 53, 255},  {255, 220, 92, 255}, {38, 28, 74, 255},   {80, 227, 194, 255}}
    };
    return palettes;
}

// Logical player input decoupled from raylib so scenarios are testable headless
struct ScenarioInput {
    Vec2 aimGoalCoords{0.0f, 0.45f}; // Target in normalized goal space: x in [-1.5, 1.5], y in [-0.1, 1.4]
    bool aimMouseActive = false;
    Vec2 aimMoveAxis{0.0f, 0.0f};    // Keyboard arrow/WASD fallback
    float curveDelta = 0.0f;         // Q/E or mouse wheel adjustment for curve/spin
    bool actionPressed = false;      // Left click or Space pressed this frame
    bool actionHeld = false;         // Left click or Space currently held
    bool actionReleased = false;     // Left click or Space released this frame
};

struct ShotParams {
    Vec2 aimTarget{0.0f, 0.45f};     // Chosen goal-plane target (gx in [-1, 1], gy in [0, 1])
    float power = 0.65f;             // Potency in [0.0, 1.0]
    float curve = 0.0f;              // Lateral spin in [-1.0, 1.0]
    float baseError = 0.06f;         // Scenario inherent error radius
    float timingError = 0.0f;        // Extra error from mistimed header/volley in [0.0, 1.0]
    float distanceMeters = 11.0f;    // Distance from ball to goal line
    float startX = 0.0f;             // Horizontal starting position on pitch [-1.1, 1.1]
    float loftBonus = 0.0f;          // Extra vertical arc (e.g., chip or free kick over wall)
    bool hasWall = false;
    float wallCenterX = 0.0f;
    float wallHalfWidth = 0.0f;
    float wallHeight = 0.64f;
    float wallZ = 0.42f;
};

struct BallState {
    float x = 0.0f;                  // Logical lateral position (goal posts are at -1.0 and +1.0)
    float y = 0.0f;                  // Logical height above grass (crossbar is at 1.0)
    float z = 0.0f;                  // Depth from striker (0.0) to goal line (1.0+)
    float spinAngle = 0.0f;          // Visual rotation degrees
    bool inFlight = false;
    bool visible = true;
    std::vector<Vec2> screenTrail;   // Populated by renderer or scenario for motion trail
};

struct WallDefender {
    float x = 0.0f;                  // Normalized lateral coordinate at wallZ
    float jumpHeight = 0.0f;         // Animated vertical jump offset
};

struct GoalkeeperState {
    float x = 0.0f;                  // Lateral position at goal line [-1.05, 1.05]
    float y = 0.36f;                 // Center-of-mass height
    float z = 0.98f;                 // Depth (0.98 on goal line; decreases on 1v1 rush!)
    float diveAngle = 0.0f;          // Degrees tilt during dive (-82 left .. +82 right)
    float diveProgress = 0.0f;       // [0, 1]
    float targetX = 0.0f;
    float targetY = 0.36f;
    bool diving = false;
    bool savedBall = false;
    float reachRadius = 0.25f;       // Effective glove reach radius at impact
};

struct ShotResult {
    ShotOutcome outcome = ShotOutcome::None;
    Vec2 actualImpact{0.0f, 0.0f};   // Where ball actually arrives at goal plane (z = 1)
    float errorRadius = 0.0f;
    float ballSpeedMps = 0.0f;
    float flightTime = 0.0f;
    bool wallBlocked = false;
    bool hitWoodwork = false;
    bool gkTouched = false;
    int stylePoints = 0;
    std::string bannerText;
    std::string commentary;
};

inline float clampf(float v, float lo, float hi) {
    return std::max(lo, std::min(hi, v));
}

inline float lerpf(float a, float b, float t) {
    return a + (b - a) * t;
}

} // namespace soccer
