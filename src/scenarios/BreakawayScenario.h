#pragma once

#include "scenarios/Scenario.h"

namespace soccer {

// 1v1 Breakaway against a rushing goalkeeper!
// The keeper charges out in real time, shrinking your open angle.
// Shoot early, place it low, or use a delicate high aim to chip over the rushing keeper!
class BreakawayScenario : public Scenario {
public:
    ScenarioType getType() const override { return ScenarioType::Breakaway; }
    std::string getName() const override { return "1v1 BREAKAWAY"; }
    std::string getSubtitle() const override { return "Keeper Rushing Out!  |  Place It Low or Chip High"; }
    std::string getHUDPrompt() const override;
    ColorRGBA getAccentColor() const override { return {255, 92, 92, 255}; }

    bool hasPressureBar() const override {
        return phase_ == ScenarioPhase::Aiming || phase_ == ScenarioPhase::Charging;
    }
    float getPressureProgress() const override { return pressure_; }

    void reset(std::mt19937& rng, Difficulty difficulty, const GoalkeeperAI& gkAI) override;
    void update(float dt, const ScenarioInput& input, GoalkeeperAI& gkAI, std::mt19937& rng) override;

private:
    float pressure_ = 0.0f;
    float rushDuration_ = 2.6f;
    float startX_ = 0.0f;
};

} // namespace soccer
