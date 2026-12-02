#include "scenarios/BreakawayScenario.h"
#include <cmath>

namespace soccer {

std::string BreakawayScenario::getHUDPrompt() const {
    if (phase_ == ScenarioPhase::Charging) {
        return "RELEASE NOW! Light power + high aim = CHIP over the keeper!";
    }
    if (phase_ == ScenarioPhase::Aiming) {
        return "KEEPER RUSHING! AIM + HOLD Click/SPACE before they close you down!";
    }
    return "";
}

void BreakawayScenario::reset(std::mt19937& rng, Difficulty difficulty, const GoalkeeperAI& /*gkAI*/) {
    difficulty_ = difficulty;
    phase_ = ScenarioPhase::Aiming;
    pressure_ = 0.0f;
    rushDuration_ = (difficulty == Difficulty::WorldClass) ? 2.75f :
                    (difficulty == Difficulty::Pro)        ? 3.40f : 4.10f;

    std::uniform_real_distribution<float> xDist(-0.32f, 0.32f);
    startX_ = xDist(rng);

    aimTarget_ = {-startX_ * 0.6f, 0.35f};
    power_ = 0.42f;
    chargeDirection_ = 1.0f;
    curve_ = 0.0f;
    baseError_ = 0.06f;
    timingError_ = 0.0f;
    kickerSwing_ = 0.0f;
    wall_.clear();
    result_ = ShotResult{};
    events_ = ScenarioEvents{};

    ball_ = BallState{};
    ball_.x = startX_;
    ball_.y = 0.04f;
    ball_.z = 0.0f;

    gkState_ = GoalkeeperState{};
    gkState_.x = clampf(startX_ * 0.45f, -0.35f, 0.35f);
    gkState_.y = 0.36f;
    gkState_.z = 0.96f;
}

void BreakawayScenario::update(float dt, const ScenarioInput& input, GoalkeeperAI& gkAI, std::mt19937& rng) {
    if (phase_ == ScenarioPhase::Aiming || phase_ == ScenarioPhase::Charging) {
        pressure_ = clampf(pressure_ + dt / rushDuration_, 0.0f, 1.0f);

        // Keeper charges forward from goal line (z=0.96) toward striker (z=0.50), cutting the angle!
        gkState_.z = lerpf(0.96f, 0.50f, pressure_);
        gkState_.x = lerpf(gkState_.x, clampf(startX_ * 0.72f, -0.45f, 0.45f), dt * 2.0f);
        gkState_.y = 0.36f + 0.025f * std::abs(std::sin(pressure_ * 22.0f));

        // Slight composure pressure if keeper gets very close
        timingError_ = (pressure_ > 0.75f) ? (pressure_ - 0.75f) * 0.65f : 0.0f;

        updateAimFromInput(dt, input);

        if (phase_ == ScenarioPhase::Aiming) {
            if (input.actionPressed) {
                phase_ = ScenarioPhase::Charging;
                power_ = 0.20f;
                chargeDirection_ = 1.0f;
            }
        } else {
            updatePowerCharge(dt);
            if (input.actionReleased || !input.actionHeld) {
                bool isChip = (aimTarget_.y >= 0.66f && power_ <= 0.58f);
                ShotParams params;
                params.aimTarget = aimTarget_;
                params.power = power_;
                params.curve = 0.0f;
                params.baseError = baseError_;
                params.timingError = timingError_;
                params.distanceMeters = lerpf(15.5f, 9.5f, pressure_);
                params.startX = startX_;
                params.loftBonus = isChip ? 0.28f : 0.0f;
                params.hasWall = false;

                launchShot(params, gkAI, rng, isChip ? 60 : 25);
                if (isChip && isGoalOutcome(result_.outcome)) {
                    result_.bannerText = "CHEEKY CHIP!!";
                    result_.commentary = "Dinked it coolly right over the rushing goalkeeper!";
                }
                return;
            }
        }

        // If time runs out, keeper smothers the ball at the striker's feet!
        if (pressure_ >= 1.0f) {
            result_ = ShotResult{};
            result_.outcome = ShotOutcome::Saved;
            result_.gkTouched = true;
            result_.bannerText = "SMOTHERED!";
            result_.commentary = "Waited too long — the keeper closed the angle and grabbed it!";
            gkState_.savedBall = true;
            gkState_.diving = true;
            gkState_.diveAngle = (startX_ >= 0.0f) ? 60.0f : -60.0f;
            phase_ = ScenarioPhase::PostImpact;
            postImpactTimer_ = 0.0f;
            events_.impacted = true;
            events_.outcome = ShotOutcome::Saved;
        }
    } else if (phase_ == ScenarioPhase::BallInFlight) {
        updateBallInFlight(dt);
    } else if (phase_ == ScenarioPhase::PostImpact) {
        updatePostImpact(dt, input.actionPressed);
    }
}

} // namespace soccer
