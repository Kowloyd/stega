#pragma once
#include "PluginProcessor.h"
#include "GUI/HeaderBar.h"
#include "GUI/ToneEnginePanel.h"
#include "GUI/TimeExperimentPanel.h"
#include "GUI/AgitationPanel.h"
#include "GUI/ModulationPanel.h"
#include "GUI/ArpeggiatorPanel.h"
#include "GUI/SequencerPanel.h"
#include "GUI/RandomizePanel.h"
#include "GUI/KeyboardPanel.h"
#include "GUI/PresetBrowser.h"

// The whole interface is laid out once at 1400 x 950 and scaled as a unit, so it looks the same at every size.
class StregaEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit StregaEditor (StregaProcessor&);
    ~StregaEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void showPage (int);                                      // 0 instrument, 1 matrix, 2 effects, 3 preset browser
    static constexpr int kWidth = 1400, kHeight = 950, kFrame = 28;
private:
    void timerCallback() override;
    struct Content : juce::Component { Content(); void paint (juce::Graphics&) override; juce::Image horizontal[2], vertical[2]; } content;
    StregaProcessor& proc; strega::ui::Look look;
    strega::ui::HeaderBar header; strega::ui::ToneEnginePanel tone; strega::ui::TimeExperimentPanel time; strega::ui::AgitationPanel agitation; strega::ui::ModulationPanel matrix; strega::ui::EffectsPanel effects;
    strega::ui::ArpeggiatorPanel arp; strega::ui::SequencerPanel sequencer; strega::ui::RandomizePanel randomizer; strega::ui::KeyboardPanel keyboard; strega::ui::PresetBrowser browser;
    juce::TooltipWindow tooltips { this, 700 }; int revision = -1; bool ready = false;
};
