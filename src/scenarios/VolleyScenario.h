#pragma once

#include "scenarios/Scenario.h"

namespace soccer {

// Cross Volley:
// A teammate whips a bright moving cross laterally into a glowing strike zone.
// Aim at the goal and click/press Space right as the ball passes through the strike circle!
class VolleyScenario : public Scenario {
public:
    ScenarioType getType() const override { return ScenarioType::Volley; }
    std::string getName() const override { return "CROSS VOLLEY"; }
    std::string getSubtitle() const override { return "Strike the Moving Cross in the Sweet Spot!"; }
    std::string getHUDPrompt() const override;
    ColorRGBA getAccentColor() const override { return {0, 232, 162, 255}; }

    bool shouldShowAimReticle() const override { return phase_ == ScenarioPhase::Aiming; }
    bool shouldShowPowerBar() const override { return false; }
    bool hasTimingBar() const override { return phase_ == ScenarioPhase::Aiming; }
    float getTimingCursor() const override { return crossProgress_; }
    float getTimingSweetCenter() const override { return sweetCenter_; }
    float getTimingSweetHalfWidth() const override { return sweetHalfWidth_; }
    bool hasIncomingCross() const override { return phase_ == ScenarioPhase::Aiming; }
    Vec2 getIncomingCrossPos() const override { return {ball_.x, ball_.y}; }
    Vec2 getStrikeZonePos() const override { return {strikeX_, strikeY_}; }
    float getStrikeZoneRadius() const override { return 0.17f; }
    float getErrorRadius() const override;

    void reset(std::mt19937& rng, Difficulty difficulty, const GoalkeeperAI& gkAI) override;
    void update(float dt, const ScenarioInput& input, GoalkeeperAI& gkAI, std::mt19937& rng) override;

private:
    bool fromLeft_ = true;
    float crossProgress_ = 0.0f;
    float crossSpeed_ = 0.65f;
    float sweetCenter_ = 0.66f;
    float sweetHalfWidth_ = 0.11f;
    float strikeX_ = 0.0f;
    float strikeY_ = 0.24f;

    void strikeVolley(GoalkeeperAI& gkAI, std::mt19937& rng);
};

} // namespace soccer
