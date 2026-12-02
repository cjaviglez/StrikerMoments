#pragma once

#include "core/BallPhysics.h"
#include "core/GoalkeeperAI.h"
#include "core/Types.h"
#include <random>
#include <string>
#include <vector>

namespace soccer {

enum class ScenarioPhase {
    Setup,        // Pre-shot phase (e.g., choosing corner cross zone or ball flying across box)
    Aiming,       // Player aims reticle (and optional curve)
    Charging,     // Holding action button to build shot potency
    BallInFlight, // Shot traveling to goal / wall / keeper
    PostImpact,   // Rebound / net ripple / celebration display
    Finished      // Ready to advance to next scenario
};

struct ScenarioEvents {
    bool kicked = false;
    bool impacted = false;
    bool crossed = false;
    Vec2 impactPoint{0.0f, 0.0f};
    ShotOutcome outcome = ShotOutcome::None;
};

// Abstract base class for all soccer match-action scenarios.
// Demonstrates C++ OOP polymorphism: Game & MatchManager interact with any
// scenario uniformly via this interface.
class Scenario {
public:
    virtual ~Scenario() = default;

    virtual ScenarioType getType() const = 0;
    virtual std::string getName() const = 0;
    virtual std::string getSubtitle() const = 0;
    virtual std::string getHUDPrompt() const = 0;
    virtual ColorRGBA getAccentColor() const = 0;

    virtual void reset(std::mt19937& rng, Difficulty difficulty, const GoalkeeperAI& gkAI) = 0;
    virtual void update(float dt, const ScenarioInput& input, GoalkeeperAI& gkAI, std::mt19937& rng) = 0;

    // Shared state accessors for rendering & match scoring
    ScenarioPhase getPhase() const { return phase_; }
    bool isFinished() const { return phase_ == ScenarioPhase::Finished; }
    const Vec2& getAimTarget() const { return aimTarget_; }
    float getPower() const { return power_; }
    float getCurve() const { return curve_; }
    virtual bool supportsCurve() const { return false; }
    virtual float getErrorRadius() const {
        return BallPhysics::computeErrorRadius(baseError_, power_, curve_, timingError_);
    }

    const BallState& getBallState() const { return ball_; }
    const GoalkeeperState& getGoalkeeperState() const { return gkState_; }
    const std::vector<WallDefender>& getWallDefenders() const { return wall_; }
    const ShotParams& getShotParams() const { return shotParams_; }
    const ShotResult& getResult() const { return result_; }
    float getKickerSwing() const { return kickerSwing_; }
    float getPostImpactTimer() const { return postImpactTimer_; }

    // Optional scenario-specific UI elements
    virtual bool shouldShowAimReticle() const {
        return phase_ == ScenarioPhase::Aiming || phase_ == ScenarioPhase::Charging;
    }
    virtual bool shouldShowPowerBar() const {
        return phase_ == ScenarioPhase::Aiming || phase_ == ScenarioPhase::Charging;
    }
    virtual bool hasTimingBar() const { return false; }
    virtual float getTimingCursor() const { return 0.5f; }
    virtual float getTimingSweetCenter() const { return 0.5f; }
    virtual float getTimingSweetHalfWidth() const { return 0.14f; }
    virtual bool hasCornerZones() const { return false; }
    virtual int getSelectedCornerZone() const { return 1; }
    virtual bool hasPressureBar() const { return false; }
    virtual float getPressureProgress() const { return 0.0f; }
    virtual bool hasIncomingCross() const { return false; }
    virtual Vec2 getIncomingCrossPos() const { return {0.0f, 0.0f}; }
    virtual Vec2 getStrikeZonePos() const { return {0.0f, 0.0f}; }
    virtual float getStrikeZoneRadius() const { return 0.16f; }

    // One-shot events consumed by Game for SFX, particles & camera shake
    ScenarioEvents consumeEvents() {
        ScenarioEvents e = events_;
        events_ = ScenarioEvents{};
        return e;
    }

protected:
    void updateAimFromInput(float dt, const ScenarioInput& input) {
        if (input.aimMouseActive) {
            aimTarget_.x = clampf(input.aimGoalCoords.x, -1.35f, 1.35f);
            aimTarget_.y = clampf(input.aimGoalCoords.y, 0.04f, 1.28f);
        }
        if (std::abs(input.aimMoveAxis.x) > 0.01f || std::abs(input.aimMoveAxis.y) > 0.01f) {
            aimTarget_.x = clampf(aimTarget_.x + input.aimMoveAxis.x * 1.45f * dt, -1.35f, 1.35f);
            aimTarget_.y = clampf(aimTarget_.y + input.aimMoveAxis.y * 1.25f * dt, 0.04f, 1.28f);
        }
        if (supportsCurve() && std::abs(input.curveDelta) > 0.001f) {
            curve_ = clampf(curve_ + input.curveDelta, -1.0f, 1.0f);
        }
    }

    void updatePowerCharge(float dt) {
        const float chargeRate = 1.18f;
        power_ += chargeDirection_ * chargeRate * dt;
        if (power_ >= 1.0f) {
            power_ = 1.0f;
            chargeDirection_ = -1.0f;
        } else if (power_ <= 0.15f) {
            power_ = 0.15f;
            chargeDirection_ = 1.0f;
        }
    }

    void launchShot(const ShotParams& params, GoalkeeperAI& gkAI, std::mt19937& rng, int extraStylePoints = 0) {
        shotParams_ = params;
        float errRadius = BallPhysics::computeErrorRadius(
            params.baseError, params.power, params.curve, params.timingError);

        Vec2 actualImpact = BallPhysics::sampleImpactPoint(params.aimTarget, errRadius, params.power, rng);
        float speed = BallPhysics::computeBallSpeedMps(params.power);
        float flightTime = BallPhysics::computeFlightTime(params.distanceMeters, params.power);

        bool wallBlocked = BallPhysics::checkWallCollision(params, actualImpact);

        DiveDecision gkDecision = gkAI.evaluateShot(params, actualImpact, gkState_, getType(), rng);

        // Determine final outcome
        result_ = ShotResult{};
        result_.actualImpact = actualImpact;
        result_.errorRadius = errRadius;
        result_.ballSpeedMps = speed;
        result_.flightTime = flightTime;
        result_.wallBlocked = wallBlocked;

        std::uniform_real_distribution<float> u01(0.0f, 1.0f);

        if (wallBlocked) {
            result_.outcome = ShotOutcome::BlockedByWall;
            result_.bannerText = "BLOCKED BY WALL!";
            result_.commentary = "Try adding more curve or lifting the shot over the defenders.";
        } else if (BallPhysics::isHitPost(actualImpact)) {
            result_.hitWoodwork = true;
            // Dramatic woodwork check: 25% of inner-post grazes bounce in!
            if (u01(rng) < 0.25f) {
                result_.outcome = ShotOutcome::Goal;
                result_.stylePoints = 140 + extraStylePoints;
                result_.bannerText = "IN OFF THE WOODWORK!";
                result_.commentary = "Kissed the frame and dropped right over the line!";
            } else {
                result_.outcome = ShotOutcome::HitPost;
                result_.bannerText = (actualImpact.y > 0.95f) ? "OFF THE CROSSBAR!" : "CLANG! OFF THE POST!";
                result_.commentary = "Inches away from perfection!";
            }
        } else if (!BallPhysics::isInsideGoal(actualImpact)) {
            if (actualImpact.y > 1.05f) {
                result_.outcome = ShotOutcome::MissedHigh;
                result_.bannerText = "OVER THE BAR!";
                result_.commentary = "Too much potency lifted it above the crossbar.";
            } else {
                result_.outcome = ShotOutcome::MissedWide;
                result_.bannerText = "JUST WIDE!";
                result_.commentary = "Shaved the wrong side of the post.";
            }
        } else {
            // Shot is on target — resolve against GoalkeeperAI
            if (gkDecision.willSave) {
                result_.gkTouched = true;
                result_.outcome = ShotOutcome::Saved;
                result_.bannerText = "GREAT SAVE!";
                result_.commentary = "The keeper read your shot and got strong hands to it.";
            } else if (gkDecision.fingertipTouch) {
                result_.gkTouched = true;
                float roll = u01(rng);
                if (roll < 0.45f) {
                    result_.outcome = ShotOutcome::ParriedWide;
                    result_.bannerText = "FINGERTIP PARRY!";
                    result_.commentary = "Acrobatic full-stretch stop at the last split second!";
                } else if (roll < 0.72f) {
                    result_.outcome = ShotOutcome::HitPost;
                    result_.hitWoodwork = true;
                    result_.bannerText = "TIPPED ONTO THE POST!";
                    result_.commentary = "Just enough glove to push it onto the woodwork!";
                } else {
                    result_.outcome = ShotOutcome::DeflectedGoal;
                    result_.stylePoints = 115 + extraStylePoints;
                    result_.bannerText = "TOO HOT TO HANDLE!";
                    result_.commentary = "Got fingertips to it, but the power carried it in!";
                }
            } else {
                bool topBins = BallPhysics::isTopBins(actualImpact);
                result_.outcome = topBins ? ShotOutcome::TopBinsGoal : ShotOutcome::Goal;
                result_.stylePoints = (topBins ? 160 : 100) + extraStylePoints;
                if (std::abs(params.curve) > 0.45f) {
                    result_.stylePoints += 40;
                    result_.bannerText = topBins ? "CURLED TOP BINS!" : "BENT IT IN!";
                    result_.commentary = "Glorious swerve left the goalkeeper stranded!";
                } else if (topBins) {
                    result_.bannerText = "UNSTOPPABLE TOP BINS!";
                    result_.commentary = "Postage-stamp finish right into the upper corner!";
                } else {
                    result_.bannerText = "GOAL!!";
                    result_.commentary = "Clinical finish tucked cleanly into the net!";
                }
            }
        }

        // Record player's shot tendency so the keeper learns across the match
        gkAI.recordPlayerShot(actualImpact);

        // Configure flight & dive animation
        diveDecision_ = gkDecision;
        gkStartX_ = gkState_.x;
        gkStartY_ = gkState_.y;
        gkState_.targetX = gkDecision.diveTarget.x;
        gkState_.targetY = gkDecision.diveTarget.y;
        gkState_.diving = false;
        gkState_.diveProgress = 0.0f;

        flightElapsed_ = 0.0f;
        flightDuration_ = std::max(0.32f, flightTime * 1.15f); // Slightly stylized for visual clarity
        ball_.inFlight = true;
        ball_.visible = true;
        ball_.x = params.startX;
        ball_.y = 0.04f;
        ball_.z = 0.0f;
        ball_.screenTrail.clear();

        kickerSwing_ = 0.01f;
        phase_ = ScenarioPhase::BallInFlight;
        events_.kicked = true;
    }

    void updateBallInFlight(float dt) {
        flightElapsed_ += dt;
        kickerSwing_ = std::min(1.0f, kickerSwing_ + dt * 4.5f);

        // Animate wall defenders jumping as soon as the ball leaves the foot
        for (auto& defender : wall_) {
            float jumpT = clampf(flightElapsed_ / 0.36f, 0.0f, 1.0f);
            defender.jumpHeight = 0.24f * std::sin(jumpT * 3.14159f);
        }

        // Trigger goalkeeper dive after realistic reaction delay
        float visualReaction = std::min(flightDuration_ * 0.45f, diveDecision_.reactionDelay * 0.85f);
        if (flightElapsed_ >= visualReaction) {
            gkState_.diving = true;
            float diveDur = std::max(0.18f, flightDuration_ - visualReaction);
            gkState_.diveProgress = clampf((flightElapsed_ - visualReaction) / diveDur, 0.0f, 1.0f);
            float ease = 1.0f - std::pow(1.0f - gkState_.diveProgress, 2.2f);
            gkState_.x = lerpf(gkStartX_, gkState_.targetX, ease);
            gkState_.y = lerpf(gkStartY_, gkState_.targetY, ease);
            float dx = gkState_.targetX - gkStartX_;
            gkState_.diveAngle = clampf(dx * 95.0f, -82.0f, 82.0f) * ease;
        }

        float stopU = result_.wallBlocked ? shotParams_.wallZ : 1.0f;
        float u = clampf(flightElapsed_ / flightDuration_, 0.0f, 1.0f);

        Vec3 pos = BallPhysics::evaluateTrajectory(shotParams_, result_.actualImpact, u * stopU);
        ball_.x = pos.x;
        ball_.y = pos.y;
        ball_.z = pos.z;
        ball_.spinAngle += (540.0f + 700.0f * std::abs(shotParams_.curve)) * dt;

        if (u >= 1.0f) {
            // Reached impact plane (wall or goal)
            phase_ = ScenarioPhase::PostImpact;
            postImpactTimer_ = 0.0f;
            events_.impacted = true;
            events_.impactPoint = result_.actualImpact;
            events_.outcome = result_.outcome;

            if (result_.outcome == ShotOutcome::Saved) {
                gkState_.savedBall = true;
            }

            // Initialize lively rebound velocity for post-impact animation
            setupReboundVelocity();
        }
    }

    void updatePostImpact(float dt, bool skipRequested = false) {
        postImpactTimer_ += dt;
        kickerSwing_ = std::min(1.0f, kickerSwing_ + dt * 3.0f);

        // Settle wall defenders back on the grass
        for (auto& defender : wall_) {
            defender.jumpHeight = std::max(0.0f, defender.jumpHeight - dt * 0.8f);
        }

        if (result_.outcome == ShotOutcome::Saved) {
            // Keeper holds the ball cleanly in gloves
            ball_.x = gkState_.x + (gkState_.diveAngle > 0 ? 0.10f : -0.10f);
            ball_.y = gkState_.y;
            ball_.z = gkState_.z - 0.02f;
        } else if (isGoalOutcome(result_.outcome)) {
            // Ball drops down softly inside the rippling net
            ball_.z = std::min(1.16f, ball_.z + dt * 0.45f);
            reboundVelY_ -= 2.2f * dt;
            ball_.y = std::max(0.04f, ball_.y + reboundVelY_ * dt);
            ball_.x += reboundVelX_ * dt * 0.3f;
            ball_.spinAngle += 180.0f * dt;
        } else {
            // Ricochet off wall, post, keeper parry, or fly past into the stands
            ball_.x += reboundVelX_ * dt;
            reboundVelY_ -= 2.4f * dt;
            ball_.y += reboundVelY_ * dt;
            ball_.z += reboundVelZ_ * dt;
            if (ball_.y < 0.04f) {
                ball_.y = 0.04f;
                reboundVelY_ = -reboundVelY_ * 0.45f;
            }
            ball_.spinAngle += 320.0f * dt;
        }

        if (postImpactTimer_ >= 2.80f || (postImpactTimer_ >= 0.90f && skipRequested)) {
            phase_ = ScenarioPhase::Finished;
        }
    }

    void setupReboundVelocity() {
        reboundVelX_ = 0.0f;
        reboundVelY_ = 0.0f;
        reboundVelZ_ = 0.0f;
        if (result_.outcome == ShotOutcome::BlockedByWall) {
            reboundVelX_ = (ball_.x >= 0.0f) ? 0.65f : -0.65f;
            reboundVelY_ = 0.75f;
            reboundVelZ_ = -0.55f;
        } else if (result_.outcome == ShotOutcome::HitPost) {
            reboundVelX_ = (ball_.x >= 0.0f) ? 0.85f : -0.85f;
            reboundVelY_ = 0.90f;
            reboundVelZ_ = -0.35f;
        } else if (result_.outcome == ShotOutcome::ParriedWide) {
            reboundVelX_ = (ball_.x >= 0.0f) ? 1.35f : -1.35f;
            reboundVelY_ = 0.65f;
            reboundVelZ_ = -0.15f;
        } else if (result_.outcome == ShotOutcome::MissedWide || result_.outcome == ShotOutcome::MissedHigh) {
            reboundVelX_ = (ball_.x - shotParams_.startX) * 0.4f;
            reboundVelY_ = 0.35f;
            reboundVelZ_ = 0.65f;
        } else if (isGoalOutcome(result_.outcome)) {
            reboundVelX_ = (result_.actualImpact.x >= 0.0f) ? -0.15f : 0.15f;
            reboundVelY_ = -0.20f;
            reboundVelZ_ = 0.25f;
        }
    }

    ScenarioPhase phase_ = ScenarioPhase::Aiming;
    Difficulty difficulty_ = Difficulty::Pro;
    Vec2 aimTarget_{0.0f, 0.45f};
    float power_ = 0.45f;
    float chargeDirection_ = 1.0f;
    float curve_ = 0.0f;
    float baseError_ = 0.06f;
    float timingError_ = 0.0f;

    BallState ball_;
    GoalkeeperState gkState_;
    std::vector<WallDefender> wall_;
    ShotParams shotParams_;
    ShotResult result_;
    DiveDecision diveDecision_;

    float gkStartX_ = 0.0f;
    float gkStartY_ = 0.36f;
    float flightElapsed_ = 0.0f;
    float flightDuration_ = 0.5f;
    float postImpactTimer_ = 0.0f;
    float kickerSwing_ = 0.0f;
    float reboundVelX_ = 0.0f;
    float reboundVelY_ = 0.0f;
    float reboundVelZ_ = 0.0f;

    ScenarioEvents events_;
};

} // namespace soccer
