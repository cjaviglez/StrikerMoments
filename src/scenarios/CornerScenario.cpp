#include "scenarios/CornerScenario.h"
#include <cmath>

namespace soccer {

std::string CornerScenario::getSubtitle() const {
    return fromRightFlag_ ? "Right Flag  |  Whip the Cross & Time the Header"
                          : "Left Flag  |  Whip the Cross & Time the Header";
}

std::string CornerScenario::getHUDPrompt() const {
    if (phase_ == ScenarioPhase::Setup) {
        return "PICK CROSS ZONE (Mouse / Left-Right)  |  CLICK or SPACE to whip the corner!";
    }
    if (phase_ == ScenarioPhase::Aiming) {
        return "AIM HEADER + CLICK or SPACE inside the GREEN timing zone!";
    }
    return "";
}

float CornerScenario::getErrorRadius() const {
    float distFromSweet = std::max(0.0f, std::abs(crossProgress_ - sweetCenter_) - sweetHalfWidth_ * 0.35f);
    float liveTimingErr = clampf(distFromSweet * 2.8f, 0.0f, 1.0f);
    return BallPhysics::computeErrorRadius(baseError_, 0.68f, 0.0f, liveTimingErr);
}

void CornerScenario::reset(std::mt19937& rng, Difficulty difficulty, const GoalkeeperAI& gkAI) {
    difficulty_ = difficulty;
    phase_ = ScenarioPhase::Setup;
    fromRightFlag_ = (rng() % 2 == 0);
    selectedZone_ = 1;
    crossProgress_ = 0.0f;
    crossSpeed_ = (difficulty == Difficulty::WorldClass) ? 0.66f :
                  (difficulty == Difficulty::Pro)        ? 0.56f : 0.48f;
    sweetCenter_ = 0.74f;
    sweetHalfWidth_ = (difficulty == Difficulty::WorldClass) ? 0.12f :
                      (difficulty == Difficulty::Pro)        ? 0.145f : 0.175f;

    aimTarget_ = {0.0f, 0.50f};
    power_ = 0.70f;
    curve_ = 0.0f;
    baseError_ = 0.055f;
    timingError_ = 0.0f;
    kickerSwing_ = 0.0f;
    wall_.clear();
    result_ = ShotResult{};
    events_ = ScenarioEvents{};

    ball_ = BallState{};
    ball_.x = fromRightFlag_ ? 1.55f : -1.55f;
    ball_.y = 0.05f;
    ball_.z = 0.75f;

    Vec2 gkInit = gkAI.getInitialPosition(ScenarioType::Corner);
    gkState_ = GoalkeeperState{};
    gkState_.x = gkInit.x;
    gkState_.y = gkInit.y;
    gkState_.z = 0.96f;
}

void CornerScenario::update(float dt, const ScenarioInput& input, GoalkeeperAI& gkAI, std::mt19937& rng) {
    if (phase_ == ScenarioPhase::Setup) {
        // Choose delivery zone based on mouse X or arrow keys
        if (input.aimMouseActive) {
            if (input.aimGoalCoords.x < -0.35f) {
                selectedZone_ = 0;
            } else if (input.aimGoalCoords.x > 0.35f) {
                selectedZone_ = 2;
            } else {
                selectedZone_ = 1;
            }
        } else if (input.aimMoveAxis.x < -0.2f) {
            selectedZone_ = 0;
        } else if (input.aimMoveAxis.x > 0.2f) {
            selectedZone_ = 2;
        }

        if (input.actionPressed) {
            phase_ = ScenarioPhase::Aiming;
            crossProgress_ = 0.0f;
            // Map selected zone to box strike coordinates
            if (selectedZone_ == 0) {
                headerStartX_ = -0.52f;
                headerDistance_ = 8.5f;
            } else if (selectedZone_ == 2) {
                headerStartX_ = 0.52f;
                headerDistance_ = 12.5f;
            } else {
                headerStartX_ = 0.0f;
                headerDistance_ = 10.5f;
            }
            events_.crossed = true;
        }
    } else if (phase_ == ScenarioPhase::Aiming) {
        updateAimFromInput(dt, input);
        crossProgress_ += crossSpeed_ * dt;

        // Animate the lofted corner cross arcing from the corner flag to the striker's head
        float t = clampf(crossProgress_ / sweetCenter_, 0.0f, 1.35f);
        float flagX = fromRightFlag_ ? 1.65f : -1.65f;
        ball_.x = lerpf(flagX, headerStartX_, std::min(t, 1.15f));
        float arc = 0.95f * std::sin(clampf(t, 0.0f, 1.0f) * 3.14159f);
        ball_.y = std::max(0.05f, 0.06f + arc + 0.42f * clampf(t, 0.0f, 1.0f));
        ball_.z = lerpf(0.75f, 0.14f, std::min(t, 1.0f));
        ball_.spinAngle += (fromRightFlag_ ? -640.0f : 640.0f) * dt;

        // Keeper tracks the flight of the cross subtly across the 6-yard box
        gkState_.x = lerpf(gkState_.x, clampf(headerStartX_ * 0.45f, -0.40f, 0.40f), dt * 2.5f);

        if (input.actionPressed || crossProgress_ >= 1.0f) {
            triggerHeader(gkAI, rng);
        }
    } else if (phase_ == ScenarioPhase::BallInFlight) {
        updateBallInFlight(dt);
    } else if (phase_ == ScenarioPhase::PostImpact) {
        updatePostImpact(dt, input.actionPressed);
    }
}

void CornerScenario::triggerHeader(GoalkeeperAI& gkAI, std::mt19937& rng) {
    float delta = std::abs(crossProgress_ - sweetCenter_);
    bool perfectTiming = (delta <= sweetHalfWidth_ * 0.55f);

    if (delta <= sweetHalfWidth_) {
        timingError_ = (delta / sweetHalfWidth_) * 0.22f;
        power_ = perfectTiming ? 0.84f : 0.72f;
    } else {
        timingError_ = clampf(0.25f + (delta - sweetHalfWidth_) * 3.2f, 0.25f, 1.0f);
        power_ = clampf(0.58f - (delta - sweetHalfWidth_) * 1.4f, 0.25f, 0.58f);
    }

    ShotParams params;
    params.aimTarget = aimTarget_;
    params.power = power_;
    params.curve = 0.0f;
    params.baseError = baseError_;
    params.timingError = timingError_;
    params.distanceMeters = headerDistance_;
    params.startX = headerStartX_;
    params.loftBonus = 0.04f;
    params.hasWall = false;

    launchShot(params, gkAI, rng, perfectTiming ? 55 : 20);
    if (perfectTiming && isGoalOutcome(result_.outcome)) {
        result_.bannerText = "THUNDEROUS HEADER!";
        result_.commentary = "Timed the leap to perfection and bulleted it home!";
    }
}

} // namespace soccer
