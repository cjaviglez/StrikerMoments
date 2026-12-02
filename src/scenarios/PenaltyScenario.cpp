#include "scenarios/PenaltyScenario.h"
#include <cmath>

namespace soccer {

std::string PenaltyScenario::getHUDPrompt() const {
    if (phase_ == ScenarioPhase::Charging) {
        return "RELEASE TO STRIKE! Watch your margin-of-error ring!";
    }
    if (phase_ == ScenarioPhase::Aiming) {
        return "AIM with Mouse/Arrows  |  HOLD Left Click or SPACE to charge potency";
    }
    return "";
}

void PenaltyScenario::reset(std::mt19937& /*rng*/, Difficulty difficulty, const GoalkeeperAI& gkAI) {
    difficulty_ = difficulty;
    phase_ = ScenarioPhase::Aiming;
    aimTarget_ = {0.0f, 0.45f};
    power_ = 0.35f;
    chargeDirection_ = 1.0f;
    curve_ = 0.0f;
    baseError_ = 0.045f;
    timingError_ = 0.0f;
    kickerSwing_ = 0.0f;
    idleBobTimer_ = 0.0f;
    wall_.clear();
    result_ = ShotResult{};
    events_ = ScenarioEvents{};

    ball_ = BallState{};
    ball_.x = 0.0f;
    ball_.y = 0.04f;
    ball_.z = 0.0f;

    Vec2 gkInit = gkAI.getInitialPosition(ScenarioType::Penalty);
    gkState_ = GoalkeeperState{};
    gkState_.x = gkInit.x;
    gkState_.y = gkInit.y;
    gkState_.z = 0.98f;
}

void PenaltyScenario::update(float dt, const ScenarioInput& input, GoalkeeperAI& gkAI, std::mt19937& rng) {
    if (phase_ == ScenarioPhase::Aiming) {
        idleBobTimer_ += dt;
        // Subtle nervous goalkeeper bounce on the line
        gkState_.y = 0.36f + 0.018f * std::sin(idleBobTimer_ * 6.5f);
        updateAimFromInput(dt, input);

        if (input.actionPressed) {
            phase_ = ScenarioPhase::Charging;
            power_ = 0.22f;
            chargeDirection_ = 1.0f;
        }
    } else if (phase_ == ScenarioPhase::Charging) {
        idleBobTimer_ += dt;
        gkState_.y = 0.36f + 0.018f * std::sin(idleBobTimer_ * 8.0f);
        updateAimFromInput(dt, input);
        updatePowerCharge(dt);

        if (input.actionReleased || !input.actionHeld) {
            ShotParams params;
            params.aimTarget = aimTarget_;
            params.power = power_;
            params.curve = 0.0f;
            params.baseError = baseError_;
            params.timingError = 0.0f;
            params.distanceMeters = 11.0f;
            params.startX = 0.0f;
            params.hasWall = false;
            launchShot(params, gkAI, rng, 0);
        }
    } else if (phase_ == ScenarioPhase::BallInFlight) {
        updateBallInFlight(dt);
    } else if (phase_ == ScenarioPhase::PostImpact) {
        updatePostImpact(dt, input.actionPressed);
    }
}

} // namespace soccer
