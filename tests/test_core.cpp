#include "core/BallPhysics.h"
#include "core/GoalkeeperAI.h"
#include "core/MatchManager.h"
#include "core/ScoreManager.h"
#include <cmath>
#include <cstdio>
#include <iostream>
#include <random>
#include <set>

using namespace soccer;

static int gFailures = 0;

#define EXPECT_TRUE(cond, msg)                                                      \
    do {                                                                            \
        if (!(cond)) {                                                              \
            std::cerr << "[FAIL] " << msg << " (" << __FILE__ << ":" << __LINE__ << ")\n"; \
            ++gFailures;                                                            \
        }                                                                           \
    } while (0)

void testErrorRadiusAndGaussianSampling() {
    float lowPowerErr = BallPhysics::computeErrorRadius(0.05f, 0.25f, 0.0f, 0.0f);
    float highPowerErr = BallPhysics::computeErrorRadius(0.05f, 0.95f, 0.0f, 0.0f);
    float curvedErr = BallPhysics::computeErrorRadius(0.05f, 0.60f, 0.80f, 0.0f);
    float straightErr = BallPhysics::computeErrorRadius(0.05f, 0.60f, 0.0f, 0.0f);
    float badTimingErr = BallPhysics::computeErrorRadius(0.05f, 0.60f, 0.0f, 0.70f);

    EXPECT_TRUE(highPowerErr > lowPowerErr * 2.0f, "High potency should significantly expand margin of error");
    EXPECT_TRUE(curvedErr > straightErr, "Curve should increase margin of error slightly");
    EXPECT_TRUE(badTimingErr > straightErr, "Mistimed header/volley should expand margin of error");

    std::mt19937 rng(2026);
    Vec2 target{0.30f, 0.50f};
    float radius = 0.22f;
    int nearCenter = 0;
    for (int i = 0; i < 1000; ++i) {
        Vec2 sample = BallPhysics::sampleImpactPoint(target, radius, 0.60f, rng);
        float d = sample.distanceTo(target);
        EXPECT_TRUE(d <= radius + 1e-4f, "Sampled impact point must remain within visual error ring");
        if (d <= radius * 0.55f) {
            ++nearCenter;
        }
    }
    EXPECT_TRUE(nearCenter > 550, "Gaussian dispersion should cluster near aim center (>55% inside 55% radius)");
    std::cout << "[PASS] Error radius & Gaussian sampling (nearCenter=" << nearCenter << "/1000)\n";
}

void testGoalkeeperRealismAndAdaptation() {
    std::mt19937 rng(12345);
    GoalkeeperAI gk(Difficulty::Pro);

    // 1. Weak center penalty -> should almost always be saved
    int weakSaves = 0;
    for (int i = 0; i < 200; ++i) {
        gk.clearHistory();
        ShotParams p;
        p.aimTarget = {0.0f, 0.34f};
        p.power = 0.25f;
        p.distanceMeters = 11.0f;
        GoalkeeperState st;
        st.x = 0.0f;
        st.y = 0.36f;
        st.z = 0.98f;
        DiveDecision d = gk.evaluateShot(p, p.aimTarget, st, ScenarioType::Penalty, rng);
        if (d.willSave) ++weakSaves;
    }
    EXPECT_TRUE(weakSaves >= 170, "Weak central penalties should be saved >= 85% of the time");

    // 2. High-power top-corner rocket -> should beat the keeper most of the time!
    int rocketSaves = 0;
    for (int i = 0; i < 200; ++i) {
        gk.clearHistory();
        ShotParams p;
        p.aimTarget = {0.84f, 0.84f};
        p.power = 0.92f;
        p.distanceMeters = 11.0f;
        GoalkeeperState st;
        st.x = 0.0f;
        st.y = 0.36f;
        st.z = 0.98f;
        DiveDecision d = gk.evaluateShot(p, p.aimTarget, st, ScenarioType::Penalty, rng);
        if (d.willSave) ++rocketSaves;
    }
    EXPECT_TRUE(rocketSaves <= 60, "High-power top-bins penalties should beat keeper regularly (<= 30% saved)");

    // 2b. Medium-power mid-range shot -> realistic contest (neither 0% nor 100% saved)
    int mediumSaves = 0;
    for (int i = 0; i < 200; ++i) {
        gk.clearHistory();
        ShotParams p;
        p.aimTarget = {0.42f, 0.38f};
        p.power = 0.52f;
        p.distanceMeters = 11.0f;
        GoalkeeperState st;
        st.x = 0.0f;
        st.y = 0.36f;
        st.z = 0.98f;
        DiveDecision d = gk.evaluateShot(p, p.aimTarget, st, ScenarioType::Penalty, rng);
        if (d.willSave || d.fingertipTouch) ++mediumSaves;
    }
    EXPECT_TRUE(mediumSaves >= 40 && mediumSaves <= 175,
                "Medium-power mid-range penalties should produce a realistic mix of goals and saves");

    // 3. Pattern reading: repeated right-side shots shift anticipation bias right
    gk.clearHistory();
    for (int i = 0; i < 4; ++i) {
        gk.recordPlayerShot({0.78f, 0.50f});
    }
    float rightBias = gk.getAnticipationBias();
    EXPECT_TRUE(rightBias > 0.08f, "Keeper should anticipate right after repeated right-side shots");

    gk.clearHistory();
    for (int i = 0; i < 4; ++i) {
        gk.recordPlayerShot({-0.78f, 0.50f});
    }
    float leftBias = gk.getAnticipationBias();
    EXPECT_TRUE(leftBias < -0.08f, "Keeper should anticipate left after repeated left-side shots");

    std::cout << "[PASS] Goalkeeper realism (weakSaves=" << weakSaves << "/200, rocketSaves="
              << rocketSaves << "/200, rightBias=" << rightBias << ")\n";
}

void testFreeKickWallCollision() {
    ShotParams lowStraight;
    lowStraight.startX = 0.0f;
    lowStraight.aimTarget = {0.25f, 0.25f};
    lowStraight.power = 0.85f;
    lowStraight.curve = 0.0f;
    lowStraight.loftBonus = 0.0f;
    lowStraight.hasWall = true;
    lowStraight.wallCenterX = 0.20f;
    lowStraight.wallHalfWidth = 0.35f;
    lowStraight.wallHeight = 0.62f;
    lowStraight.wallZ = 0.42f;

    EXPECT_TRUE(BallPhysics::checkWallCollision(lowStraight, lowStraight.aimTarget),
                "Low straight shot directly into the wall should be blocked");

    ShotParams curledAround = lowStraight;
    curledAround.aimTarget = {0.72f, 0.78f};
    curledAround.curve = -0.85f; // Bends around the outside of the wall
    curledAround.loftBonus = 0.16f;
    EXPECT_TRUE(!BallPhysics::checkWallCollision(curledAround, curledAround.aimTarget),
                "High curled free kick should clear the defensive wall");

    std::cout << "[PASS] Free kick wall collision & curl clearance\n";
}

void testMatchManagerAndPolymorphicScenarios() {
    std::mt19937 rng(777);
    MatchManager mgr;
    GoalkeeperAI gk(Difficulty::Pro);
    mgr.startNewMatch(Difficulty::Pro, rng);

    EXPECT_TRUE(mgr.totalMoments() == 8, "Full match should schedule 8 highlight moments");

    std::set<ScenarioType> seenTypes;
    while (!mgr.isMatchOver()) {
        const auto& m = mgr.currentMoment();
        seenTypes.insert(m.type);
        auto sc = MatchManager::createScenario(m.type);
        EXPECT_TRUE(sc != nullptr, "Factory must create valid Scenario instance");
        sc->reset(rng, Difficulty::Pro, gk);

        ShotResult fakeGoal;
        fakeGoal.outcome = ShotOutcome::Goal;
        fakeGoal.stylePoints = 100;
        mgr.recordMomentResult(fakeGoal, rng);
    }

    EXPECT_TRUE(seenTypes.size() == 5, "Full match must include all 5 distinct soccer actions");
    EXPECT_TRUE(mgr.getStats().playerGoals == 8, "All 8 simulated goals should be tallied");
    EXPECT_TRUE(mgr.getStats().totalPoints > 800, "Total points should include streak/difficulty/win bonuses");
    std::cout << "[PASS] MatchManager & all 5 polymorphic scenarios verified\n";
}

void testScoreManagerFileIO() {
    const std::string tmpFile = "/tmp/test_striker_scores.csv";
    std::remove(tmpFile.c_str());

    {
        ScoreManager writer(tmpFile);
        HighScoreEntry e1{"ALEX", 1450, 6, 2, 88, Difficulty::Pro};
        HighScoreEntry e2{"SAM", 1820, 7, 1, 92, Difficulty::WorldClass};
        writer.recordMatch(e1, 8);
        writer.recordMatch(e2, 8);
    }

    {
        ScoreManager reader(tmpFile);
        EXPECT_TRUE(reader.load(), "ScoreManager should load saved CSV file");
        EXPECT_TRUE(reader.getLeaderboard().size() == 2, "Leaderboard should contain 2 entries");
        EXPECT_TRUE(reader.getLeaderboard()[0].playerName == "SAM", "Leaderboard should be sorted descending by score");
        EXPECT_TRUE(reader.getCareerStats().totalGoals == 13, "Career goals should sum accurately across matches");
        EXPECT_TRUE(reader.getCareerStats().matchesWon == 2, "Career wins should be persisted");
    }

    std::remove(tmpFile.c_str());
    std::cout << "[PASS] ScoreManager CSV file I/O persistence verified\n";
}

int main() {
    testErrorRadiusAndGaussianSampling();
    testGoalkeeperRealismAndAdaptation();
    testFreeKickWallCollision();
    testMatchManagerAndPolymorphicScenarios();
    testScoreManagerFileIO();

    if (gFailures == 0) {
        std::cout << "\nALL CORE SIMULATION TESTS PASSED!\n";
        return 0;
    }
    std::cerr << "\n" << gFailures << " TEST(S) FAILED!\n";
    return 1;
}
