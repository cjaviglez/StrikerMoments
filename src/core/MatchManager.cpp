#include "core/MatchManager.h"
#include "scenarios/BreakawayScenario.h"
#include "scenarios/CornerScenario.h"
#include "scenarios/FreeKickScenario.h"
#include "scenarios/PenaltyScenario.h"
#include "scenarios/VolleyScenario.h"
#include <algorithm>
#include <array>

namespace soccer {

std::unique_ptr<Scenario> MatchManager::createScenario(ScenarioType type) {
    switch (type) {
        case ScenarioType::Penalty:   return std::make_unique<PenaltyScenario>();
        case ScenarioType::FreeKick:  return std::make_unique<FreeKickScenario>();
        case ScenarioType::Corner:    return std::make_unique<CornerScenario>();
        case ScenarioType::Breakaway: return std::make_unique<BreakawayScenario>();
        case ScenarioType::Volley:    return std::make_unique<VolleyScenario>();
    }
    return std::make_unique<PenaltyScenario>();
}

void MatchManager::startNewMatch(Difficulty difficulty, std::mt19937& rng) {
    static const std::array<std::string, 6> opponents = {
        "FC Nova", "Atletico Pulse", "Real Aurora",
        "Inter Cobalt", "Sporting Solar", "Dynamo Crest"
    };
    static const std::array<int, 8> minutes = {11, 22, 34, 45, 56, 68, 80, 90};
    static const std::array<std::string, 8> labels = {"11'", "22'", "34'", "45+1'", "56'", "68'", "80'", "90+2'"};

    stats_ = MatchStats{};
    stats_.difficulty = difficulty;
    stats_.opponentName = opponents[rng() % opponents.size()];
    currentStreak_ = 0;
    currentIndex_ = 0;
    lastOpponentEvent_.clear();

    // Guarantee all 5 distinct match actions plus 3 exciting bonus highlights
    std::vector<ScenarioType> pool = {
        ScenarioType::Penalty,
        ScenarioType::FreeKick,
        ScenarioType::Corner,
        ScenarioType::Breakaway,
        ScenarioType::Volley,
        ScenarioType::FreeKick,
        ScenarioType::Breakaway,
        ScenarioType::Penalty
    };
    std::shuffle(pool.begin(), pool.end(), rng);

    moments_.clear();
    moments_.reserve(pool.size());
    for (size_t i = 0; i < pool.size(); ++i) {
        MatchMoment m;
        m.minute = minutes[i];
        m.minuteLabel = labels[i];
        m.type = pool[i];
        switch (m.type) {
            case ScenarioType::Penalty:
                m.introTicker = "Foul in the box! Referee points to the penalty spot!";
                break;
            case ScenarioType::FreeKick:
                m.introTicker = "Dangerous free kick right on the edge of the box!";
                break;
            case ScenarioType::Corner:
                m.introTicker = "Deflected behind — your team wins a corner kick!";
                break;
            case ScenarioType::Breakaway:
                m.introTicker = "Brilliant through-ball! You're clean through 1v1!";
                break;
            case ScenarioType::Volley:
                m.introTicker = "Winger races down the touchline and whips in a cross!";
                break;
        }
        moments_.push_back(m);
    }
}

void MatchManager::recordMomentResult(const ShotResult& result, std::mt19937& rng) {
    stats_.shotsTaken++;
    bool onTarget = isGoalOutcome(result.outcome) ||
                    result.outcome == ShotOutcome::Saved ||
                    result.outcome == ShotOutcome::ParriedWide;
    if (onTarget) {
        stats_.shotsOnTarget++;
    }

    if (isGoalOutcome(result.outcome)) {
        stats_.playerGoals++;
        currentStreak_++;
        stats_.bestStreak = std::max(stats_.bestStreak, currentStreak_);
        if (result.outcome == ShotOutcome::TopBinsGoal) {
            stats_.topBinsGoals++;
        }
        float diffMult = (stats_.difficulty == Difficulty::WorldClass) ? 1.5f :
                         (stats_.difficulty == Difficulty::Pro)        ? 1.2f : 1.0f;
        int streakBonus = (currentStreak_ >= 2) ? (currentStreak_ - 1) * 40 : 0;
        stats_.totalPoints += static_cast<int>(std::round((result.stylePoints + streakBonus) * diffMult));
    } else {
        currentStreak_ = 0;
        if (result.outcome == ShotOutcome::HitPost) {
            stats_.totalPoints += 25; // Consolation for rattling the woodwork
        }
    }

    // Simulate AI opponent attacking between highlights (realistic soccer scorelines)
    lastOpponentEvent_.clear();
    if (currentIndex_ + 1 < moments_.size()) {
        float oppChance = (stats_.difficulty == Difficulty::WorldClass) ? 0.34f :
                          (stats_.difficulty == Difficulty::Pro)        ? 0.25f : 0.16f;
        // Slightly throttle if opponent already has 4 goals to keep matches dramatic
        if (stats_.opponentGoals >= 4) {
            oppChance *= 0.35f;
        }
        std::uniform_real_distribution<float> u01(0.0f, 1.0f);
        if (u01(rng) < oppChance) {
            stats_.opponentGoals++;
            int oppMin = moments_[currentIndex_].minute + 4;
            lastOpponentEvent_ = stats_.opponentName + " struck back in the " + std::to_string(oppMin) + "'!";
        }
    }

    currentIndex_++;

    // Full-time win bonus
    if (isMatchOver() && stats_.playerGoals > stats_.opponentGoals) {
        stats_.totalPoints += 250;
    }
}

} // namespace soccer
