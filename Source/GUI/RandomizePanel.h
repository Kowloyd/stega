#pragma once
#include "Widgets.h"
namespace strega::ui
{
class BigButton : public TextButton { public: BigButton() : TextButton ("RANDOMIZE") {} void paint (juce::Graphics&) override; };
class ModuleLock : public juce::Component, public juce::SettableTooltipClient
{
public:
    ModuleLock (StregaProcessor& pr, juce::String t, std::vector<Module> m) : p (pr), text (std::move (t)), mods (std::move (m)) { setMouseCursor (juce::MouseCursor::PointingHandCursor); setTooltip ("Locked modules are left alone by RANDOMIZE. Right-click any control to lock just that one."); }
    void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override { const bool v = ! p.locks.modules[(size_t) mods[0]]; for (auto m : mods) p.locks.modules[(size_t) m] = v; repaint(); }
private:
    StregaProcessor& p; juce::String text; std::vector<Module> mods;
};
class RandomizePanel : public Panel
{
public:
    explicit RandomizePanel (StregaProcessor&); void paint (juce::Graphics&) override; void resized() override; void refresh();
private:
    BigButton& go; Choice& mode; Segments& amount; TextButton &undo, &again; juce::TextEditor& seed; std::array<ModuleLock*, 4> locks; juce::uint32 shown = 0xffffffff;
};
}
