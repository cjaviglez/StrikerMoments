#pragma once

#include "core/GoalkeeperAI.h"
#include "core/Types.h"
#include "scenarios/Scenario.h"
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace soccer {

struct MatchMoment {
    int minute = 10;
    std::string minuteLabel;
    ScenarioType type = ScenarioType::Penalty;
    std::string introTicker;
};

struct MatchStats {
    int playerGoals = 0;
    int opponentGoals = 0;
    int totalPoints = 0;
    int shotsTaken = 0;
    int shotsOnTarget = 0;
    int bestStreak = 0;
    int topBinsGoals = 0;
    std::string opponentName = "FC Nova";
    Difficulty difficulty = Difficulty::Pro;

    int accuracyPercent() const {
        return (shotsTaken > 0) ? static_cast<int>(std::round(100.0f * shotsOnTarget / shotsTaken)) : 0;
    }

    std::string resultLabel() const {
        if (playerGoals > opponentGoals) return "VICTORY!";
        if (playerGoals == opponentGoals) return "FULL-TIME DRAW";
        return "TOUGH DEFEAT";
    }
};

class MatchManager {
public:
    static std::unique_ptr<Scenario> createScenario(ScenarioType type);

    void startNewMatch(Difficulty difficulty, std::mt19937& rng);

    bool isMatchOver() const { return currentIndex_ >= moments_.size(); }
    size_t currentMomentIndex() const { return currentIndex_; }
    size_t totalMoments() const { return moments_.size(); }
    const MatchMoment& currentMoment() const { return moments_[std::min(currentIndex_, moments_.size() - 1)]; }
    const MatchStats& getStats() const { return stats_; }
    int getCurrentStreak() const { return currentStreak_; }
    const std::string& getLastOpponentEvent() const { return lastOpponentEvent_; }

    // Records the completed shot result and advances to the next highlight moment
    void recordMomentResult(const ShotResult& result, std::mt19937& rng);

private:
    std::vector<MatchMoment> moments_;
    size_t currentIndex_ = 0;
    MatchStats stats_;
    int currentStreak_ = 0;
    std::string lastOpponentEvent_;
};

} // namespace soccer
