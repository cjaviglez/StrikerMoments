#pragma once

#include "core/Types.h"
#include <string>
#include <vector>

namespace soccer {

struct HighScoreEntry {
    std::string playerName = "STRIKER";
    int score = 0;
    int playerGoals = 0;
    int opponentGoals = 0;
    int accuracyPct = 0;
    Difficulty difficulty = Difficulty::Pro;
};

struct CareerStats {
    int matchesPlayed = 0;
    int matchesWon = 0;
    int totalGoals = 0;
    int totalShots = 0;
    int bestScore = 0;
};

class ScoreManager {
public:
    explicit ScoreManager(std::string filePath = "striker_scores.csv");

    bool load();
    bool save() const;

    void recordMatch(const HighScoreEntry& entry, int shotsTaken);

    const std::vector<HighScoreEntry>& getLeaderboard() const { return entries_; }
    const CareerStats& getCareerStats() const { return career_; }

private:
    std::string filePath_;
    std::vector<HighScoreEntry> entries_;
    CareerStats career_;
    static constexpr size_t kMaxEntries = 10;
};

} // namespace soccer
