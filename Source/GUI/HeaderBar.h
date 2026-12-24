#pragma once
#include "Widgets.h"

namespace strega::ui
{
class Meter : public juce::Component, public juce::SettableTooltipClient
{
public:
    void update (float l, float r, float reduction);
    void paint (juce::Graphics&) override;
private:
    float lv = 0, rv = 0, gr = 1;
};
class PresetField : public juce::Component
{
public:
    explicit PresetField (StregaProcessor& pr) : p (pr) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paint (juce::Graphics&) override; void mouseUp (const juce::MouseEvent&) override { if (onOpen) onOpen(); }
    void refresh(); std::function<void()> onOpen;
private:
    StregaProcessor& p; bool modified = false; juce::String name, category;
};
class HeaderBar : public Panel
{
public:
    explicit HeaderBar (StregaProcessor&);
    void paint (juce::Graphics&) override; void resized() override; void refresh();
    std::function<void()> onBrowse, onSave, onSaveAs; Tabs& pages;
private:
    PresetField& field; TextButton &prev, &next, &fav, &save, &saveAs; Segments& mode; Knob &tune, &volume; Meter& meter; int tick = 0;
};
}
