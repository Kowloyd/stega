#pragma once
// The complete instrument without any plugin or GUI dependency.
#include "VoiceManager.h"
#include "DroneEngine.h"
#include "AudioRouting.h"
#include "MasterEffects.h"
#include "../Sequencer/Arpeggiator.h"
#include "../Sequencer/StepSequencer.h"
#include <atomic>

namespace strega
{
struct MidiEvent { int sample = 0; uint8_t status = 0, d1 = 0, d2 = 0; };
struct Transport { bool hasHost = false, playing = false; double bpm = 120, ppq = 0; };

struct Telemetry                                              // written by the audio thread, read by the GUI
{
    std::atomic<float> peakL { 0 }, peakR { 0 }, reduction { 1 };
    std::atomic<int> voices { 0 }, seqStep { -1 }, bpm { 120 };
    std::array<std::atomic<int>, kNumLanes> laneStep;
    std::array<std::atomic<float>, kNumSources> sources;
    std::array<std::atomic<uint64_t>, 2> notes;                // held notes as a 128-bit mask
    std::atomic<uint32_t> midiCount { 0 };
};

class Engine
{
public:
    Engine();
    void prepare (double sampleRate, int maxBlock);
    void reset();                                             // silence everything at once
    void process (const float* values, float* left, float* right, int numSamples, const MidiEvent* events, int numEvents, const Transport& transport);
    int latencySamples() const { return os == 2 ? HalfbandDecimator::kLatency : 0; }
    double sampleRate() const { return sr; }

    PatternStore patterns;
    Telemetry telemetry;
    const VoiceManager& voiceManager() const { return voices; }
    const DroneEngine& droneEngine() const { return drones; }
    const Values& currentValues() const { return values; }

private:
    void handleMidi (const MidiEvent&);
    void keyDown (int note, float vel);
    void keyUp (int note);
    void tick (float* l, float* r, int n);
    void playNote (const NoteEvent&);
    void allNotesOff();

    double sr = 48000; int os = 2, tickSize = 16;
    Values target, targetNorm, norm, smoothed, values;        // smoothed = base value, values = after global modulation
    std::vector<int> floats;
    VoiceManager voices; DroneEngine drones; TimeExperiment time; AgitationEngine agit; AudioRouting routing; MasterEffects fx;
    ModulationMatrix matrix; SourceArray sources {};
    Arpeggiator arp; StepSequencer seq { patterns }; EventQueue arpQ, seqQ;
    std::array<HalfbandDecimator, 6> dec;
    static constexpr int kMaxTick = 64, kFbDelay = 128;
    std::array<std::array<float, kMaxTick * 2>, 6> bus {};
    std::array<float, kMaxTick * 2> ext {};
    std::array<float, 256> fbRing {}; int fbW = 0; float fbLast = 0;
    std::array<DcBlock, 2> dc; Ramp master;
    double beat = 0; float bpm = 120; bool clockRunning = true, seqWasRunning = false, first = true, wasHostPlaying = false;
    std::array<int64_t, 128> liveId {}; std::array<bool, 128> keyIsDown {}; int keysDown = 0, lastKey = 60, holdKey = 60; int64_t idCounter = 0;
    float bend = 0, modWheel = 0, pressure = 0, expression = 1, level = 0, sample = 0, peakL = 0, peakR = 0; bool sustain = false, wheelMoved = false;
};
}
