#pragma once
#include "Widgets.h"
namespace strega::ui
{
class Keys : public juce::Component                           // five octaves, shows every sounding note
{
public:
    explicit Keys (StregaProcessor& pr) : p (pr) {}
    ~Keys() override { play (-1, 0); }
    void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent& e) override { hit (e); } void mouseDrag (const juce::MouseEvent& e) override { hit (e); } void mouseUp (const juce::MouseEvent&) override { play (-1, 0); } void refresh();
private:
    static constexpr int kLow = 36, kWhites = 36; juce::Rectangle<float> area (int note) const; int noteAt (juce::Point<float>) const; void hit (const juce::MouseEvent&); void play (int note, float v);
    StregaProcessor& p; uint64_t lo = 0, hi = 0; int down = -1;
};
class Status : public juce::Component
{
public:
    explicit Status (StregaProcessor& pr) : p (pr) {} void refresh(); void paint (juce::Graphics&) override;
private:
    StregaProcessor& p; int voices = -1, bpm = 0; juce::uint32 midi = 0; int glow = 0;
};
class KeyboardPanel : public Panel
{
public:
    explicit KeyboardPanel (StregaProcessor&); void resized() override; void refresh() { keys.refresh(); status.refresh(); }
private:
    Status& status; std::array<Knob*, 8> k; Choice &glideMode, &priority, &clock; ValueBar& bpm; Keys& keys;
};
}
