#include "scenarios/FreeKickScenario.h"
#include <cmath>
#include <sstream>

namespace soccer {

std::string FreeKickScenario::getSubtitle() const {
    std::ostringstream oss;
    oss << static_cast<int>(std::round(distanceMeters_)) << "m Out  |  Bend It Around or Over the Wall";
    return oss.str();
}

std::string FreeKickScenario::getHUDPrompt() const {
    if (phase_ == ScenarioPhase::Charging) {
        return "RELEASE TO WHIP IT!  |  Curve: Q/E or Scroll";
    }
    if (phase_ == ScenarioPhase::Aiming) {
        return "AIM + Q/E (or Scroll) for CURVE  |  HOLD Click/SPACE for potency";
    }
    return "";
}

void FreeKickScenario::reset(std::mt19937& rng, Difficulty difficulty, const GoalkeeperAI& gkAI) {
    difficulty_ = difficulty;
    phase_ = ScenarioPhase::Aiming;
    aimTarget_ = {0.0f, 0.62f};
    power_ = 0.50f;
    chargeDirection_ = 1.0f;
    baseError_ = 0.075f;
    timingError_ = 0.0f;
    kickerSwing_ = 0.0f;
    idleTimer_ = 0.0f;
    result_ = ShotResult{};
    events_ = ScenarioEvents{};

    std::uniform_real_distribution<float> distDist(19.5f, 25.5f);
    std::uniform_int_distribution<int> sideDist(0, 2); // 0=left, 1=center, 2=right
    distanceMeters_ = distDist(rng);

    int side = sideDist(rng);
    int wallCount = 4;
    if (side == 0) {
        startX_ = -0.45f;
        wallCenterX_ = -0.32f;
        curve_ = -0.35f; // Pre-suggest curve around wall
        aimTarget_ = {-0.62f, 0.72f};
    } else if (side == 2) {
        startX_ = 0.45f;
        wallCenterX_ = 0.32f;
        curve_ = 0.35f;
        aimTarget_ = {0.62f, 0.72f};
    } else {
        startX_ = 0.0f;
        wallCenterX_ = (rng() % 2 == 0) ? 0.28f : -0.28f;
        curve_ = (wallCenterX_ > 0.0f) ? 0.25f : -0.25f;
        aimTarget_ = {wallCenterX_ > 0.0f ? 0.58f : -0.58f, 0.74f};
    }

    wallZ_ = 0.42f;
    wallHeight_ = 0.62f;
    float spacing = 0.20f;
    wallHalfWidth_ = (wallCount - 1) * spacing * 0.5f + 0.09f;
    wall_.clear();
    for (int i = 0; i < wallCount; ++i) {
        float offset = (i - (wallCount - 1) * 0.5f) * spacing;
        wall_.push_back({wallCenterX_ + offset, 0.0f});
    }

    ball_ = BallState{};
    ball_.x = startX_;
    ball_.y = 0.04f;
    ball_.z = 0.0f;

    Vec2 gkInit = gkAI.getInitialPosition(ScenarioType::FreeKick, wallCenterX_);
    gkState_ = GoalkeeperState{};
    gkState_.x = gkInit.x;
    gkState_.y = gkInit.y;
    gkState_.z = 0.98f;
}

void FreeKickScenario::update(float dt, const ScenarioInput& input, GoalkeeperAI& gkAI, std::mt19937& rng) {
    if (phase_ == ScenarioPhase::Aiming) {
        idleTimer_ += dt;
        gkState_.y = 0.36f + 0.012f * std::sin(idleTimer_ * 5.0f);
        updateAimFromInput(dt, input);

        if (input.actionPressed) {
            phase_ = ScenarioPhase::Charging;
            power_ = 0.28f;
            chargeDirection_ = 1.0f;
        }
    } else if (phase_ == ScenarioPhase::Charging) {
        updateAimFromInput(dt, input);
        updatePowerCharge(dt);

        if (input.actionReleased || !input.actionHeld) {
            ShotParams params;
            params.aimTarget = aimTarget_;
            params.power = power_;
            params.curve = curve_;
            params.baseError = baseError_;
            params.timingError = 0.0f;
            params.distanceMeters = distanceMeters_;
            params.startX = startX_;
            params.loftBonus = 0.14f; // Free kicks naturally dip over the wall
            params.hasWall = true;
            params.wallCenterX = wallCenterX_;
            params.wallHalfWidth = wallHalfWidth_;
            params.wallHeight = wallHeight_;
            params.wallZ = wallZ_;
            launchShot(params, gkAI, rng, 35);
        }
    } else if (phase_ == ScenarioPhase::BallInFlight) {
        updateBallInFlight(dt);
    } else if (phase_ == ScenarioPhase::PostImpact) {
        updatePostImpact(dt, input.actionPressed);
    }
}

} // namespace soccer
