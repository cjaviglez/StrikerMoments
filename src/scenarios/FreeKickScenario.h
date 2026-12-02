#pragma once

#include "scenarios/Scenario.h"

namespace soccer {

class FreeKickScenario : public Scenario {
public:
    ScenarioType getType() const override { return ScenarioType::FreeKick; }
    std::string getName() const override { return "FREE KICK"; }
    std::string getSubtitle() const override;
    std::string getHUDPrompt() const override;
    ColorRGBA getAccentColor() const override { return {52, 211, 255, 255}; }
    bool supportsCurve() const override { return true; }

    void reset(std::mt19937& rng, Difficulty difficulty, const GoalkeeperAI& gkAI) override;
    void update(float dt, const ScenarioInput& input, GoalkeeperAI& gkAI, std::mt19937& rng) override;

private:
    float distanceMeters_ = 22.0f;
    float startX_ = 0.0f;
    float wallCenterX_ = 0.35f;
    float wallHalfWidth_ = 0.36f;
    float wallHeight_ = 0.60f;
    float wallZ_ = 0.42f;
    float idleTimer_ = 0.0f;
};

} // namespace soccer
