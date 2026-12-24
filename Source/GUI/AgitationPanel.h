#pragma once
#include "Widgets.h"
namespace strega::ui
{
class Portrait : public juce::Component                       // live trace of the chaos generator, X against Y
{
public:
    explicit Portrait (StregaProcessor& pr) : p (pr) {}
    void refresh(); void paint (juce::Graphics&) override;
private:
    StregaProcessor& p; std::array<juce::Point<float>, 160> pts {}; int w = 0;
};
class LfoView : public juce::Component
{
public:
    explicit LfoView (StregaProcessor& pr) : p (pr) {}
    void refresh(); void paint (juce::Graphics&) override; int lfo = 0;
private:
    StregaProcessor& p; std::array<std::array<float, 150>, 4> hist {}; int w = 0;
};
class AgitationPanel : public Panel
{
public:
    explicit AgitationPanel (StregaProcessor&); void resized() override; void refresh() { portrait->refresh(); view->refresh(); }
private:
    Toggle& power; std::array<Knob*, 6> keys; Tabs tabs; std::array<std::unique_ptr<Panel>, 3> pages; Portrait* portrait = nullptr; LfoView* view = nullptr;
};
}
