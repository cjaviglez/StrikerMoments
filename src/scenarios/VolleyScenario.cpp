#include "scenarios/VolleyScenario.h"
#include <cmath>

namespace soccer {

std::string VolleyScenario::getHUDPrompt() const {
    if (phase_ == ScenarioPhase::Aiming) {
        return "AIM AT GOAL  |  CLICK or SPACE right when the ball hits the GLOWING RING!";
    }
    return "";
}

float VolleyScenario::getErrorRadius() const {
    float distFromSweet = std::max(0.0f, std::abs(crossProgress_ - sweetCenter_) - sweetHalfWidth_ * 0.35f);
    float liveTimingErr = clampf(distFromSweet * 3.0f, 0.0f, 1.0f);
    return BallPhysics::computeErrorRadius(baseError_, 0.78f, 0.0f, liveTimingErr);
}

void VolleyScenario::reset(std::mt19937& rng, Difficulty difficulty, const GoalkeeperAI& gkAI) {
    difficulty_ = difficulty;
    phase_ = ScenarioPhase::Aiming;
    fromLeft_ = (rng() % 2 == 0);
    crossProgress_ = 0.0f;
    crossSpeed_ = (difficulty == Difficulty::WorldClass) ? 0.68f :
                  (difficulty == Difficulty::Pro)        ? 0.57f : 0.48f;
    sweetCenter_ = 0.66f;
    sweetHalfWidth_ = (difficulty == Difficulty::WorldClass) ? 0.115f :
                      (difficulty == Difficulty::Pro)        ? 0.145f : 0.175f;

    std::uniform_real_distribution<float> sxDist(-0.22f, 0.22f);
    strikeX_ = sxDist(rng);
    strikeY_ = 0.26f;

    aimTarget_ = {fromLeft_ ? 0.55f : -0.55f, 0.52f};
    power_ = 0.80f;
    curve_ = 0.0f;
    baseError_ = 0.055f;
    timingError_ = 0.0f;
    kickerSwing_ = 0.0f;
    wall_.clear();
    result_ = ShotResult{};
    events_ = ScenarioEvents{};
    events_.crossed = true;

    ball_ = BallState{};
    ball_.x = fromLeft_ ? -1.45f : 1.45f;
    ball_.y = 0.34f;
    ball_.z = 0.04f;

    Vec2 gkInit = gkAI.getInitialPosition(ScenarioType::Volley);
    gkState_ = GoalkeeperState{};
    gkState_.x = gkInit.x;
    gkState_.y = gkInit.y;
    gkState_.z = 0.98f;
}

void VolleyScenario::update(float dt, const ScenarioInput& input, GoalkeeperAI& gkAI, std::mt19937& rng) {
    if (phase_ == ScenarioPhase::Aiming) {
        updateAimFromInput(dt, input);
        crossProgress_ += crossSpeed_ * dt;

        // Ball flies laterally across the penalty area through the glowing strike zone
        float startX = fromLeft_ ? -1.45f : 1.45f;
        float endX = strikeX_ + (strikeX_ - startX) * ((1.0f - sweetCenter_) / sweetCenter_);
        float t = clampf(crossProgress_, 0.0f, 1.05f);
        ball_.x = lerpf(startX, endX, t);
        // Gentle bouncing cross arc arriving right at volley height at sweetCenter_
        float phaseToSweet = t / sweetCenter_;
        ball_.y = std::max(0.06f, strikeY_ + 0.32f * std::sin(clampf(phaseToSweet, 0.0f, 1.5f) * 3.14159f) * 0.55f);
        ball_.z = 0.03f;
        ball_.spinAngle += (fromLeft_ ? 720.0f : -720.0f) * dt;

        // Keeper shifts subtly with the moving cross
        gkState_.x = lerpf(gkState_.x, clampf(ball_.x * 0.25f, -0.35f, 0.35f), dt * 2.2f);

        if (input.actionPressed || crossProgress_ >= 1.0f) {
            strikeVolley(gkAI, rng);
        }
    } else if (phase_ == ScenarioPhase::BallInFlight) {
        updateBallInFlight(dt);
    } else if (phase_ == ScenarioPhase::PostImpact) {
        updatePostImpact(dt, input.actionPressed);
    }
}

void VolleyScenario::strikeVolley(GoalkeeperAI& gkAI, std::mt19937& rng) {
    float delta = std::abs(crossProgress_ - sweetCenter_);
    bool sweetSpot = (delta <= sweetHalfWidth_ * 0.55f);

    if (delta <= sweetHalfWidth_) {
        timingError_ = (delta / sweetHalfWidth_) * 0.18f;
        power_ = sweetSpot ? 0.90f : 0.78f;
    } else {
        timingError_ = clampf(0.28f + (delta - sweetHalfWidth_) * 3.4f, 0.28f, 1.0f);
        power_ = clampf(0.55f - (delta - sweetHalfWidth_) * 1.2f, 0.22f, 0.55f);
    }

    ShotParams params;
    params.aimTarget = aimTarget_;
    params.power = power_;
    params.curve = fromLeft_ ? 0.18f : -0.18f; // Natural outside-boot slice on volleys
    params.baseError = baseError_;
    params.timingError = timingError_;
    params.distanceMeters = 14.0f;
    params.startX = clampf(ball_.x, -0.95f, 0.95f);
    params.loftBonus = 0.02f;
    params.hasWall = false;

    launchShot(params, gkAI, rng, sweetSpot ? 65 : 25);
    if (sweetSpot && isGoalOutcome(result_.outcome)) {
        result_.bannerText = "SCREAMER VOLLEY!!";
        result_.commentary = "Caught it flush out of the air — absolute thunderbolt!";
    }
}

} // namespace soccer
