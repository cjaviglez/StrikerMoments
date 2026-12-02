#pragma once

#include "scenarios/Scenario.h"

namespace soccer {

// Two-phase Corner Kick:
// Phase 1 (Setup): Pick delivery zone (Near Post / Penalty Spot / Far Post) and whip the cross.
// Phase 2 (Aiming): Ball arcs into the box; aim the header & click inside the timing sweet spot!
class CornerScenario : public Scenario {
public:
    ScenarioType getType() const override { return ScenarioType::Corner; }
    std::string getName() const override { return "CORNER KICK"; }
    std::string getSubtitle() const override;
    std::string getHUDPrompt() const override;
    ColorRGBA getAccentColor() const override { return {168, 85, 255, 255}; }

    bool shouldShowAimReticle() const override { return phase_ == ScenarioPhase::Aiming; }
    bool shouldShowPowerBar() const override { return false; }
    bool hasCornerZones() const override { return phase_ == ScenarioPhase::Setup; }
    int getSelectedCornerZone() const override { return selectedZone_; }
    bool hasTimingBar() const override { return phase_ == ScenarioPhase::Aiming; }
    float getTimingCursor() const override { return crossProgress_; }
    float getTimingSweetCenter() const override { return sweetCenter_; }
    float getTimingSweetHalfWidth() const override { return sweetHalfWidth_; }
    float getErrorRadius() const override;

    void reset(std::mt19937& rng, Difficulty difficulty, const GoalkeeperAI& gkAI) override;
    void update(float dt, const ScenarioInput& input, GoalkeeperAI& gkAI, std::mt19937& rng) override;

private:
    bool fromRightFlag_ = true;
    int selectedZone_ = 1; // 0 = Near Post, 1 = Penalty Spot, 2 = Far Post
    float crossProgress_ = 0.0f;
    float crossSpeed_ = 0.62f;
    float sweetCenter_ = 0.74f;
    float sweetHalfWidth_ = 0.12f;
    float headerStartX_ = 0.0f;
    float headerDistance_ = 10.5f;

    void triggerHeader(GoalkeeperAI& gkAI, std::mt19937& rng);
};

} // namespace soccer
