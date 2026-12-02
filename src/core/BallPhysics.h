#pragma once

#include "core/Types.h"
#include <random>

namespace soccer {

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

class BallPhysics {
public:
    // Calculates dynamic dispersion radius in normalized goal units.
    // Higher power, extreme curve, and timing error widen the margin of error.
    static float computeErrorRadius(float baseError, float power, float curve, float timingError = 0.0f);

    // Samples the actual impact point at the goal plane using a clamped Gaussian distribution.
    static Vec2 sampleImpactPoint(const Vec2& aimTarget, float errorRadius, float power, std::mt19937& rng);

    // Maps normalized potency [0, 1] to realistic soccer shot velocity (m/s).
    static float computeBallSpeedMps(float power);

    // Flight duration in seconds from shooter to goal plane.
    static float computeFlightTime(float distanceMeters, float power);

    // Evaluates ball position in logical 3D coordinates for progress u in [0, 1+].
    static Vec3 evaluateTrajectory(const ShotParams& params, const Vec2& impactPoint, float u);

    // Returns true if the ball trajectory intercepts the jumping defensive wall at wallZ.
    static bool checkWallCollision(const ShotParams& params, const Vec2& impactPoint);

    // Goal frame geometry checks at the goal plane (z = 1.0).
    // Interior opening: |x| <= 0.95, 0 <= y <= 0.95.
    // Woodwork (posts/crossbar): 0.95 < |x| <= 1.05 or 0.95 < y <= 1.05 (within outer bounds).
    static bool isInsideGoal(const Vec2& impact);
    static bool isHitPost(const Vec2& impact);
    static bool isTopBins(const Vec2& impact);
};

} // namespace soccer
