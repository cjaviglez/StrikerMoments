#pragma once

#include "core/Types.h"
#include <deque>
#include <random>

namespace soccer {

struct GoalkeeperProfile {
    float baseReactionSec = 0.20f;
    float diveSpeed = 2.55f;       // Normalized goal-width units per second
    float armSpan = 0.25f;         // Core catch radius in normalized goal units
    float fingertipMargin = 0.09f; // Extra reach for fingertips deflection
    float readStrength = 0.25f;    // How strongly keeper adapts to repeated player tendencies
    float noiseStdSec = 0.032f;    // Controlled human reaction variance
};

struct DiveDecision {
    Vec2 diveTarget{0.0f, 0.36f};
    float reactionDelay = 0.20f;
    float maxReach = 0.50f;
    float distanceToBall = 0.0f;
    bool willSave = false;
    bool fingertipTouch = false;
    bool wrongFooted = false;
};

class GoalkeeperAI {
public:
    explicit GoalkeeperAI(Difficulty difficulty = Difficulty::Pro);

    void setDifficulty(Difficulty difficulty);
    Difficulty getDifficulty() const { return difficulty_; }
    const GoalkeeperProfile& getProfile() const { return profile_; }

    // Resets keeper history (e.g., when starting a new match)
    void clearHistory();

    // Records a completed shot so the keeper learns player directional habits
    void recordPlayerShot(const Vec2& impactPoint);

    // Returns horizontal anticipation bias in [-0.30, +0.30] based on recent shots
    float getAnticipationBias() const;

    // Computes ideal starting position for a scenario before the shot is struck
    Vec2 getInitialPosition(ScenarioType type, float wallCenterX = 0.0f) const;

    // Evaluates whether the keeper can realistically reach & save the shot using
    // reaction delay, dive speed, curve confusion, pattern reading, and controlled variance.
    DiveDecision evaluateShot(
        const ShotParams& params,
        const Vec2& impactPoint,
        const GoalkeeperState& currentState,
        ScenarioType scenarioType,
        std::mt19937& rng
    ) const;

private:
    Difficulty difficulty_;
    GoalkeeperProfile profile_;
    std::deque<Vec2> recentShots_;
    static constexpr size_t kMaxHistory = 5;

    static GoalkeeperProfile makeProfile(Difficulty difficulty);
};

} // namespace soccer
