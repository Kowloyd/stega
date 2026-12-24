#pragma once
#include "Widgets.h"
namespace strega::ui
{
class ModulationPanel : public Panel
{
public:
    explicit ModulationPanel (StregaProcessor&); void paint (juce::Graphics&) override; void resized() override;
private:
    static constexpr int kW[7] { 26, 124, 148, 104, 84, 62, 98 };
    std::array<std::array<juce::Component*, 7>, kNumSlots> rows {}; TextButton& clear;
};
class EffectsPanel : public Panel
{
public:
    explicit EffectsPanel (StregaProcessor&); void paint (juce::Graphics&) override; void resized() override;
private:
    struct Card { Toggle* on = nullptr; std::vector<juce::Component*> items; }; std::array<Card, 7> cards;
};
}
