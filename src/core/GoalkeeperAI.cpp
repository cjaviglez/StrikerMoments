#include "core/GoalkeeperAI.h"
#include "core/BallPhysics.h"
#include <algorithm>
#include <cmath>

namespace soccer {

GoalkeeperAI::GoalkeeperAI(Difficulty difficulty)
    : difficulty_(difficulty), profile_(makeProfile(difficulty)) {}

void GoalkeeperAI::setDifficulty(Difficulty difficulty) {
    difficulty_ = difficulty;
    profile_ = makeProfile(difficulty);
}

GoalkeeperProfile GoalkeeperAI::makeProfile(Difficulty difficulty) {
    switch (difficulty) {
        case Difficulty::Amateur:
            return {0.34f, 1.38f, 0.16f, 0.06f, 0.10f, 0.048f};
        case Difficulty::Pro:
            return {0.26f, 1.75f, 0.19f, 0.07f, 0.18f, 0.036f};
        case Difficulty::WorldClass:
            return {0.20f, 2.18f, 0.22f, 0.08f, 0.26f, 0.028f};
    }
    return {0.26f, 1.75f, 0.19f, 0.07f, 0.18f, 0.036f};
}

void GoalkeeperAI::clearHistory() {
    recentShots_.clear();
}

void GoalkeeperAI::recordPlayerShot(const Vec2& impactPoint) {
    recentShots_.push_back(impactPoint);
    while (recentShots_.size() > kMaxHistory) {
        recentShots_.pop_front();
    }
}

float GoalkeeperAI::getAnticipationBias() const {
    if (recentShots_.empty()) {
        return 0.0f;
    }

    // Exponential recency weighting: recent shots weigh more heavily than older ones
    float weightedSum = 0.0f;
    float weightTotal = 0.0f;
    float w = 1.0f;
    for (const auto& shot : recentShots_) {
        weightedSum += shot.x * w;
        weightTotal += w;
        w *= 1.35f;
    }

    float avgX = weightedSum / weightTotal;
    // Scale by profile readStrength and cap so keeper never leaves the whole other half empty
    return clampf(avgX * profile_.readStrength * 1.15f, -0.30f, 0.30f);
}

Vec2 GoalkeeperAI::getInitialPosition(ScenarioType type, float wallCenterX) const {
    float bias = getAnticipationBias();
    switch (type) {
        case ScenarioType::FreeKick: {
            // Stand on the opposite side of the wall to cover the open half of the goal
            float wallSide = (wallCenterX >= 0.0f) ? 1.0f : -1.0f;
            return {clampf(-wallSide * 0.36f + bias * 0.25f, -0.52f, 0.52f), 0.36f};
        }
        case ScenarioType::Penalty:
            return {clampf(bias * 0.35f, -0.18f, 0.18f), 0.36f};
        case ScenarioType::Corner:
            return {clampf(bias * 0.25f, -0.22f, 0.22f), 0.38f};
        case ScenarioType::Breakaway:
            return {0.0f, 0.36f};
        case ScenarioType::Volley:
            return {clampf(bias * 0.30f, -0.25f, 0.25f), 0.36f};
    }
    return {0.0f, 0.36f};
}

DiveDecision GoalkeeperAI::evaluateShot(
    const ShotParams& params,
    const Vec2& impactPoint,
    const GoalkeeperState& currentState,
    ScenarioType scenarioType,
    std::mt19937& rng
) const {
    DiveDecision decision;

    // Controlled human variance in reaction time and dive height judgment
    std::normal_distribution<float> reactNoise(0.0f, profile_.noiseStdSec);
    std::normal_distribution<float> heightNoise(0.0f, 0.055f);
    std::uniform_real_distribution<float> uniform01(0.0f, 1.0f);

    float flightTime = BallPhysics::computeFlightTime(params.distanceMeters, params.power);

    // On 1v1 breakaways, the keeper has rushed forward so the ball reaches them sooner
    // and their body covers a wider angular projection (unless chipped high over them!).
    float depthFactor = clampf(currentState.z, 0.48f, 1.0f);
    float effectiveFlightTime = flightTime * depthFactor;
    float angleProjectionBoost = (scenarioType == ScenarioType::Breakaway)
                                     ? clampf(1.0f / std::max(0.75f, depthFactor), 1.0f, 1.26f)
                                     : 1.0f;

    // Curve/swerve makes the keeper take slightly longer to read the final landing spot
    float curveConfusion = 0.075f * std::abs(params.curve);

    // Pattern memory anticipation: shifts where the keeper mentally expects the shot
    float anticipationBias = getAnticipationBias();
    float reactionTime = std::max(0.08f, profile_.baseReactionSec + reactNoise(rng) + curveConfusion);

    // Penalty mind-game: at close range (~11m), keepers partially commit/guess a direction.
    // Anticipating correctly shaves reaction time; getting wrong-footed costs precious milliseconds!
    if (scenarioType == ScenarioType::Penalty && std::abs(impactPoint.x) > 0.22f) {
        // Probability of guessing the correct side increases if player repeated that side
        float sameSideBias = (impactPoint.x * anticipationBias > 0.0f) ? std::abs(anticipationBias) : -std::abs(anticipationBias);
        float readChance = clampf(0.54f + sameSideBias * 1.15f + (static_cast<int>(difficulty_) - 1) * 0.06f, 0.25f, 0.85f);

        if (uniform01(rng) > readChance) {
            decision.wrongFooted = true;
            reactionTime += 0.11f;
        } else {
            // Good anticipation slightly improves jump
            reactionTime = std::max(0.08f, reactionTime - 0.03f);
        }
    }

    // On close headers/volleys, sudden redirection adds slight reaction delay
    if (scenarioType == ScenarioType::Corner || scenarioType == ScenarioType::Volley) {
        reactionTime += 0.03f;
    }

    float availableDiveTime = std::max(0.0f, effectiveFlightTime - reactionTime);

    // Effective start position incorporates subtle anticipation lean
    float effectiveStartX = clampf(currentState.x + anticipationBias * 0.22f, -0.75f, 0.75f);
    Vec2 gkOrigin{effectiveStartX, currentState.y};

    // High shots require vertical leap (slightly slower than pure horizontal push-off)
    float dx = impactPoint.x - gkOrigin.x;
    float dy = (impactPoint.y - gkOrigin.y) * 1.18f;
    float effectiveDist = std::sqrt(dx * dx + dy * dy);

    // Chip over a rushing keeper in a 1v1 breakaway!
    bool chippedOverKeeper = (scenarioType == ScenarioType::Breakaway &&
                              depthFactor < 0.78f &&
                              impactPoint.y > 0.68f &&
                              params.loftBonus > 0.12f);

    float coreReach = (profile_.diveSpeed * availableDiveTime + profile_.armSpan) * angleProjectionBoost;
    float fingertipReach = coreReach + profile_.fingertipMargin * angleProjectionBoost;

    decision.reactionDelay = reactionTime;
    decision.maxReach = coreReach;
    decision.distanceToBall = effectiveDist;

    // Where the keeper visibly dives toward (capped by physical travel distance)
    float maxTravel = profile_.diveSpeed * availableDiveTime + 0.12f;
    float rawDist = std::max(1e-4f, std::sqrt(dx * dx + (impactPoint.y - gkOrigin.y) * (impactPoint.y - gkOrigin.y)));
    float travelFrac = std::min(1.0f, maxTravel / rawDist);

    if (decision.wrongFooted) {
        // Visually commits slightly the opposite way before recovering late
        float wrongDir = (impactPoint.x >= 0.0f) ? -1.0f : 1.0f;
        decision.diveTarget = {
            clampf(currentState.x + wrongDir * 0.36f, -0.92f, 0.92f),
            clampf(0.32f + heightNoise(rng), 0.14f, 0.78f)
        };
    } else {
        decision.diveTarget = {
            clampf(currentState.x + dx * travelFrac, -0.96f, 0.96f),
            clampf(currentState.y + (impactPoint.y - currentState.y) * travelFrac + heightNoise(rng), 0.14f, 0.90f)
        };
    }

    // Only attempt to save shots headed on target (inside goal or kissing post)
    bool onTarget = BallPhysics::isInsideGoal(impactPoint);
    if (!onTarget) {
        decision.willSave = false;
        decision.fingertipTouch = false;
        return decision;
    }

    if (chippedOverKeeper) {
        // Keeper drops low/reaches up desperately, very low chance of getting fingertips
        decision.willSave = false;
        decision.fingertipTouch = (uniform01(rng) < 0.12f);
        decision.diveTarget = {clampf(impactPoint.x * 0.5f, -0.6f, 0.6f), 0.62f};
        return decision;
    }

    if (effectiveDist <= coreReach) {
        decision.willSave = true;
        decision.fingertipTouch = false;
    } else if (effectiveDist <= fingertipReach) {
        decision.willSave = false;
        decision.fingertipTouch = true;
    } else {
        decision.willSave = false;
        decision.fingertipTouch = false;
    }

    return decision;
}

} // namespace soccer
