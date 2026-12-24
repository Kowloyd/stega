#pragma once
#include "Widgets.h"

namespace strega::ui
{
class Scope : public juce::Component                          // the actual output of the instrument
{
public:
    explicit Scope (StregaProcessor& pr) : p (pr) {}
    void refresh() { if (isShowing()) { p.setScope (y.data(), (int) y.size()); repaint(); } }
    void paint (juce::Graphics&) override;
private:
    StregaProcessor& p; std::array<float, 440> y {};
};
class ToneEnginePanel : public Panel
{
public:
    explicit ToneEnginePanel (StregaProcessor&);
    void resized() override; void refresh() { if (scope) scope->refresh(); }
    class DronePage;
private:
    Toggle& power; Tabs tabs; std::array<std::unique_ptr<Panel>, 4> pages; Scope* scope = nullptr; std::array<Knob*, 7> keys;
};
}
