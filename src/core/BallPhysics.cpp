#include "core/BallPhysics.h"
#include <cmath>

namespace soccer {

float BallPhysics::computeErrorRadius(float baseError, float power, float curve, float timingError) {
    float p = clampf(power, 0.0f, 1.0f);
    float c = clampf(std::abs(curve), 0.0f, 1.0f);
    float t = clampf(timingError, 0.0f, 1.0f);

    // Non-linear power penalty: gentle shots are surgical; 90-100% rockets risk spraying wide/high.
    float powerSpread = 0.020f + 0.205f * std::pow(p, 1.95f);
    float curveSpread = 0.060f * c;
    float timingSpread = 0.28f * t;

    return baseError + powerSpread + curveSpread + timingSpread;
}

Vec2 BallPhysics::sampleImpactPoint(const Vec2& aimTarget, float errorRadius, float power, std::mt19937& rng) {
    if (errorRadius <= 1e-5f) {
        return aimTarget;
    }

    // Standard deviation chosen so ~98% of 2D Gaussian draws cluster naturally near aim center
    std::normal_distribution<float> dist(0.0f, errorRadius * 0.38f);
    float dx = dist(rng);
    float dy = dist(rng);

    // Clamp radial offset so shots never violate the visual margin-of-error ring.
    float mag = std::sqrt(dx * dx + dy * dy);
    if (mag > errorRadius) {
        float scale = errorRadius / mag;
        dx *= scale;
        dy *= scale;
    }

    // Subtle realistic upward bias when striking at extreme red-zone potency (> 88%).
    float overPowerLift = 0.0f;
    if (power > 0.88f) {
        overPowerLift = 0.07f * ((power - 0.88f) / 0.12f);
    }

    Vec2 result{aimTarget.x + dx, aimTarget.y + dy + overPowerLift};
    if (result.y < 0.02f) {
        result.y = 0.02f; // Cannot travel underground
    }
    return result;
}

float BallPhysics::computeBallSpeedMps(float power) {
    float p = clampf(power, 0.0f, 1.0f);
    return 14.5f + 19.5f * p;
}

float BallPhysics::computeFlightTime(float distanceMeters, float power) {
    float speed = computeBallSpeedMps(power);
    return std::max(0.18f, distanceMeters / speed);
}

Vec3 BallPhysics::evaluateTrajectory(const ShotParams& params, const Vec2& impactPoint, float u) {
    float baseX = lerpf(params.startX, impactPoint.x, u);
    // Magnus curl: positive curve bends rightward (starts left of straight line, bends back right)
    float curveArc = -params.curve * 0.72f * 4.0f * u * (1.0f - u);

    float p = clampf(params.power, 0.0f, 1.0f);
    // Softer shots and chips have a higher parabolic arc; rockets travel flatter
    float arcHeight = (0.12f + 0.24f * (1.0f - p) + params.loftBonus) * 4.0f * u * (1.0f - u);
    float y = lerpf(0.04f, impactPoint.y, u) + arcHeight;
    if (y < 0.02f) {
        y = 0.02f;
    }

    return {baseX + curveArc, y, u};
}

bool BallPhysics::checkWallCollision(const ShotParams& params, const Vec2& impactPoint) {
    if (!params.hasWall || params.wallHalfWidth <= 0.0f) {
        return false;
    }
    Vec3 atWall = evaluateTrajectory(params, impactPoint, params.wallZ);
    bool withinWidth = std::abs(atWall.x - params.wallCenterX) <= params.wallHalfWidth;
    bool belowHeads = atWall.y <= params.wallHeight;
    return withinWidth && belowHeads;
}

bool BallPhysics::isInsideGoal(const Vec2& impact) {
    return std::abs(impact.x) <= 0.95f && impact.y >= 0.0f && impact.y <= 0.95f;
}

bool BallPhysics::isHitPost(const Vec2& impact) {
    bool inOuterFrame = std::abs(impact.x) <= 1.06f && impact.y >= 0.0f && impact.y <= 1.06f;
    return inOuterFrame && !isInsideGoal(impact);
}

bool BallPhysics::isTopBins(const Vec2& impact) {
    return isInsideGoal(impact) && std::abs(impact.x) >= 0.62f && impact.y >= 0.65f;
}

} // namespace soccer
