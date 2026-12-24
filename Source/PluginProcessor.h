#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/Engine.h"
#include "Presets/PresetManager.h"
#include "Presets/Randomizer.h"

class StregaProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    StregaProcessor();
    ~StregaProcessor() override;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- everything below runs on the message thread
    strega::Values currentValues() const;
    strega::Patch currentPatch() const;
    void applyValues (const strega::Values&, bool keepPerformance);
    void applyPatch (const strega::Patch&);
    bool loadPreset (int index);
    void stepPreset (int delta);
    juce::Result savePreset (const juce::String& name, const juce::String& category, bool overwrite);
    bool isModified() const;

    void randomizeNow (juce::uint32 seed);
    bool undoRandomize();
    bool canUndoRandomize() const { return ! undo.empty(); }
    juce::uint32 lastSeed = 0;
    strega::RandomLocks locks;

    void startMidiLearn (int param) { learnTarget = param; }
    int midiLearnTarget() const { return learnTarget.load(); }
    int ccFor (int param) const;
    void clearMidiLearn (int param);
    void sendNote (int note, float velocity);                                   // on-screen keyboard; velocity 0 = off
    void setScope (float* dest, int n) const;

    juce::AudioProcessorValueTreeState apvts;
    strega::Engine engine;
    strega::PresetManager presets;
    juce::String presetName { "Init" }, presetCategory { "Init" }, presetKey;
    std::atomic<int> uiRevision { 0 };                                          // bumped when preset name, locks or undo state change
    float editorScale = 1.0f;

    juce::RangedAudioParameter& param (int i) const { return *paramPtr[(size_t) i]; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    void timerCallback() override;

    std::array<std::atomic<float>*, strega::P::Count> raw {};
    std::array<juce::RangedAudioParameter*, strega::P::Count> paramPtr {};
    strega::Values blockValues; std::array<strega::MidiEvent, 2048> events;
    juce::AudioBuffer<float> scratch;
    juce::AbstractFifo uiFifo { 256 }; std::array<strega::MidiEvent, 256> uiEvents;
    std::array<std::atomic<int>, 128> ccMap, ccValue; std::atomic<int> learnTarget { -1 };
    static constexpr int kScope = 2048; std::array<std::atomic<float>, kScope> scope; std::atomic<int> scopePos { 0 };
    struct Undo { strega::Values values; juce::String name, category, key; juce::uint32 seed; }; std::deque<Undo> undo;
    strega::Patch reference;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StregaProcessor)
};
