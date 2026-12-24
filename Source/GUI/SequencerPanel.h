#pragma once
#include "Widgets.h"
namespace strega::ui
{
class StepGrid : public juce::Component, public juce::SettableTooltipClient    // draw values with the mouse, one column per step
{
public:
    enum Layer { Note, Velocity, Gate, Probability, Ratchet, Mod, LaneA, LaneB, LaneC, LaneD };
    explicit StepGrid (StregaProcessor& pr) : p (pr) {}
    void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override { flag = -1; } void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void refresh(); void setLayer (int l) { layer = l; repaint(); }
private:
    int pattern() const; int length() const; juce::Rectangle<int> bars() const { return getLocalBounds().withTrimmedLeft (38).withTrimmedBottom (4 * 15 + 4); } int shown() const { return length() > 16 ? 32 : 16; }
    void edit (const juce::MouseEvent&, bool first);
    StregaProcessor& p; int layer = 0, flag = -1, lastStep = -1, base = 41; bool flagValue = false; int playing = -1, seenPattern = -1, seenLength = -1; juce::uint32 seenRev = 0;
};
class SequencerPanel : public Panel
{
public:
    explicit SequencerPanel (StregaProcessor&); void resized() override; void refresh() { grid.refresh(); }
private:
    void showLayer (int);
    Toggle &on, &rec; Segments& pattern; TextButton &random, &clear; Tabs& layers; StepGrid& grid; std::vector<juce::Component*> main, lane; juce::uint32 seed = 1; int laneIndex = 0;
};
}
