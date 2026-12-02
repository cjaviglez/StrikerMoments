#pragma once

#include "scenarios/Scenario.h"

namespace soccer {

class PenaltyScenario : public Scenario {
public:
    ScenarioType getType() const override { return ScenarioType::Penalty; }
    std::string getName() const override { return "PENALTY KICK"; }
    std::string getSubtitle() const override { return "11m Spot  |  Outsmart the Keeper"; }
    std::string getHUDPrompt() const override;
    ColorRGBA getAccentColor() const override { return {255, 206, 54, 255}; }

    void reset(std::mt19937& rng, Difficulty difficulty, const GoalkeeperAI& gkAI) override;
    void update(float dt, const ScenarioInput& input, GoalkeeperAI& gkAI, std::mt19937& rng) override;

private:
    float idleBobTimer_ = 0.0f;
};

} // namespace soccer
