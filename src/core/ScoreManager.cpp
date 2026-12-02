#include "core/ScoreManager.h"
#include <algorithm>
#include <fstream>
#include <sstream>

namespace soccer {

ScoreManager::ScoreManager(std::string filePath)
    : filePath_(std::move(filePath)) {}

bool ScoreManager::load() {
    entries_.clear();
    career_ = CareerStats{};

    std::ifstream in(filePath_);
    if (!in.is_open()) {
        return false;
    }

    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') {
            continue;
        }
        std::stringstream ss(line);
        std::string kind;
        std::getline(ss, kind, ',');

        if (kind == "CAREER") {
            std::string tok;
            if (std::getline(ss, tok, ',')) career_.matchesPlayed = std::stoi(tok);
            if (std::getline(ss, tok, ',')) career_.matchesWon = std::stoi(tok);
            if (std::getline(ss, tok, ',')) career_.totalGoals = std::stoi(tok);
            if (std::getline(ss, tok, ',')) career_.totalShots = std::stoi(tok);
            if (std::getline(ss, tok, ',')) career_.bestScore = std::stoi(tok);
        } else if (kind == "SCORE") {
            HighScoreEntry e;
            std::string tok;
            if (std::getline(ss, e.playerName, ',')) {
                if (std::getline(ss, tok, ',')) e.score = std::stoi(tok);
                if (std::getline(ss, tok, ',')) e.playerGoals = std::stoi(tok);
                if (std::getline(ss, tok, ',')) e.opponentGoals = std::stoi(tok);
                if (std::getline(ss, tok, ',')) e.accuracyPct = std::stoi(tok);
                if (std::getline(ss, tok, ',')) {
                    int diffInt = clampf(static_cast<float>(std::stoi(tok)), 0.0f, 2.0f) > 1.5f
                                      ? 2
                                      : (std::stoi(tok) == 0 ? 0 : 1);
                    e.difficulty = static_cast<Difficulty>(diffInt);
                }
                entries_.push_back(e);
            }
        }
    }

    std::sort(entries_.begin(), entries_.end(), [](const HighScoreEntry& a, const HighScoreEntry& b) {
        return a.score > b.score;
    });
    if (entries_.size() > kMaxEntries) {
        entries_.resize(kMaxEntries);
    }
    return true;
}

bool ScoreManager::save() const {
    std::ofstream out(filePath_);
    if (!out.is_open()) {
        return false;
    }

    out << "# Striker Moments Saved Leaderboard & Career Stats\n";
    out << "CAREER,"
        << career_.matchesPlayed << ','
        << career_.matchesWon << ','
        << career_.totalGoals << ','
        << career_.totalShots << ','
        << career_.bestScore << '\n';

    for (const auto& e : entries_) {
        std::string safeName = e.playerName;
        std::replace(safeName.begin(), safeName.end(), ',', ' ');
        out << "SCORE,"
            << safeName << ','
            << e.score << ','
            << e.playerGoals << ','
            << e.opponentGoals << ','
            << e.accuracyPct << ','
            << static_cast<int>(e.difficulty) << '\n';
    }
    return out.good();
}

void ScoreManager::recordMatch(const HighScoreEntry& entry, int shotsTaken) {
    career_.matchesPlayed++;
    if (entry.playerGoals > entry.opponentGoals) {
        career_.matchesWon++;
    }
    career_.totalGoals += entry.playerGoals;
    career_.totalShots += shotsTaken;
    career_.bestScore = std::max(career_.bestScore, entry.score);

    entries_.push_back(entry);
    std::sort(entries_.begin(), entries_.end(), [](const HighScoreEntry& a, const HighScoreEntry& b) {
        return a.score > b.score;
    });
    if (entries_.size() > kMaxEntries) {
        entries_.resize(kMaxEntries);
    }
    save();
}

} // namespace soccer
