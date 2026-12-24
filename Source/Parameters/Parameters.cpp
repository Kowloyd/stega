#include "Parameters.h"
#include <cassert>
#include <unordered_map>

namespace strega
{
using S = std::vector<std::string>;

const S& divisionNames()
{
    static const S d { "4/1", "2/1", "1/1", "1/2.", "1/2", "1/2T", "1/4.", "1/4", "1/4T", "1/8.", "1/8", "1/8T", "1/16.", "1/16", "1/16T", "1/32", "1/32T", "1/64" };
    return d;
}
float divisionBeats (int i)
{
    static const float b[] { 16, 8, 4, 3, 2, 4.0f / 3, 1.5f, 1, 2.0f / 3, 0.75f, 0.5f, 1.0f / 3, 0.375f, 0.25f, 1.0f / 6, 0.125f, 1.0f / 12, 0.0625f };
    return b[std::clamp (i, 0, 17)];
}
const S& sourceNames()
{
    static const S s { "None", "LFO 1", "LFO 2", "LFO 3", "LFO 4", "Env 1 (Amp)", "Env 2 (Filter)", "Env 3", "Env 4", "Velocity", "Aftertouch",
        "Mod Wheel", "Key Track", "Random", "Smooth Random", "Sample & Hold", "Chaos X", "Chaos Y", "Lane A", "Lane B", "Lane C", "Lane D",
        "Step Mod", "Env Follower", "Expression", "Pitch Bend", "Note Random", "Osc 3" };
    return s;
}
const S& moduleNames()
{
    static const S s { "Global", "Tone", "Time", "Agitation", "Drone", "Routing", "Arp", "Seq", "FX", "Random" };
    return s;
}

static std::vector<ParamDef> build()
{
    std::vector<ParamDef> v ((size_t) P::Count);
    std::vector<bool> used ((size_t) P::Count, false);
    auto put = [&] (int i, ParamDef d) { assert (! used[(size_t) i]); used[(size_t) i] = true; v[(size_t) i] = std::move (d); };
    Module m = Module::Global;
    Scope sc = Scope::None;

    auto F = [&] (int i, std::string id, std::string n, float lo, float hi, float def, std::string unit = "", float curve = 1.0f)
    { ParamDef d; d.id = id; d.name = n; d.unit = unit; d.module = m; d.min = lo; d.max = hi; d.def = def; d.curve = curve; d.scope = sc; put (i, d); };
    auto L = [&] (int i, std::string id, std::string n, float lo, float hi, float def, std::string unit)
    { ParamDef d; d.id = id; d.name = n; d.unit = unit; d.module = m; d.min = lo; d.max = hi; d.def = def; d.log = true; d.scope = sc; put (i, d); };
    auto C = [&] (int i, std::string id, std::string n, S ch, int def)
    { ParamDef d; d.id = id; d.name = n; d.module = m; d.kind = Kind::Choice; d.max = (float) ch.size() - 1; d.def = (float) def; d.choices = std::move (ch); put (i, d); };
    auto T = [&] (int i, std::string id, std::string n, bool def)
    { ParamDef d; d.id = id; d.name = n; d.module = m; d.kind = Kind::Toggle; d.def = def ? 1.0f : 0.0f; put (i, d); };
    auto range = [] (int a, int b) { S s; for (int i = a; i <= b; ++i) s.push_back (std::to_string (i)); return s; };

    // ------------------------------------------------------------------ Global
    F (P::MasterVol, "master.vol", "Volume", -60, 6, -6, "dB", 0.4f);
    F (P::MasterTune, "master.tune", "Tune", 415, 466, 440, "Hz");
    F (P::PresetGain, "preset.gain", "Preset Trim", -24, 24, 0, "dB");
    C (P::VoiceMode, "voice.mode", "Voice Mode", { "Poly", "Mono", "Unison" }, 0);
    C (P::UniVoices, "uni.voices", "Unison Voices", range (2, 8), 2);
    F (P::UniDetune, "uni.detune", "Unison Detune", 0, 100, 18, "ct");
    F (P::UniSpread, "uni.spread", "Unison Width", 0, 1, 0.7f, "%");
    F (P::Glide, "glide", "Glide", 0, 5, 0, "s", 3);
    C (P::GlideMode, "glide.mode", "Glide Mode", { "Always", "Legato" }, 0);
    C (P::BendRange, "bend.range", "Bend Range", range (0, 24), 2);
    F (P::VelSens, "vel.sens", "Velocity", 0, 1, 0.6f, "%");
    F (P::StereoSpread, "stereo.spread", "Voice Spread", 0, 1, 0.35f, "%");
    C (P::Priority, "voice.priority", "Voice Priority", { "Shared", "Live first", "Sequencer first" }, 0);
    C (P::ClockSource, "clock.source", "Clock", { "Auto", "Host only", "Internal" }, 0);
    F (P::InternalBpm, "clock.bpm", "Internal BPM", 30, 240, 100, "BPM");

    // ------------------------------------------------------------------ Tone
    m = Module::Tone;
    const S waves { "Sine", "Triangle", "Saw", "Square", "Pulse", "Variable", "Phase Dist" };
    for (int o = 0; o < kNumOsc; ++o)
    {
        const int b = P::Osc1 + o * P::OscStride;
        const std::string id = "osc" + std::to_string (o + 1) + ".", n = "Osc " + std::to_string (o + 1) + " ";
        C (b + P::OscWave, id + "wave", n + "Wave", waves, o == 0 ? WSaw : (o == 1 ? WTri : WSine));
        C (b + P::OscOct, id + "oct", n + "Octave", range (-3, 3), 3);
        C (b + P::OscSemi, id + "semi", n + "Semitone", range (-12, 12), 12);
        sc = Scope::Voice;
        F (b + P::OscFine, id + "fine", n + "Fine", -100, 100, o == 1 ? 5.0f : 0.0f, "ct");
        F (b + P::OscShape, id + "shape", n + "Shape", 0, 1, 0.5f, "%");
        F (b + P::OscLevel, id + "level", n + "Level", 0, 1, o == 0 ? 0.7f : (o == 1 ? 0.4f : 0.0f), "%");
        sc = Scope::None;
        C (b + P::OscRoute, id + "route", n + "Route", { "Folder", "Filter", "Direct" }, 0);
    }
    sc = Scope::Voice;
    F (P::SubLevel, "sub.level", "Sub Level", 0, 1, 0.2f, "%");
    C (P::SubWave, "sub.wave", "Sub Wave", { "Sine", "Triangle", "Square" }, 0);
    C (P::SubOct, "sub.oct", "Sub Octave", { "-1", "-2" }, 0);
    F (P::NoiseLevel, "noise.level", "Noise Level", 0, 1, 0, "%");
    F (P::NoiseColor, "noise.color", "Noise Color", 0, 1, 0.5f, "%");
    F (P::Pitch, "tone.pitch", "Pitch", -24, 24, 0, "st");
    F (P::Fm21, "fm.21", "FM 2>1", 0, 1, 0, "%", 1.5f);
    F (P::Fm32, "fm.32", "FM 3>2", 0, 1, 0, "%", 1.5f);
    F (P::CrossMod, "xmod", "Cross Mod", 0, 1, 0, "%", 1.5f);
    F (P::RingMod, "ring", "Ring Mod", 0, 1, 0, "%");
    F (P::PhaseDist, "phase.dist", "Phase Dist", 0, 1, 0, "%");
    F (P::Fold, "fold", "Fold", 0, 1, 0, "%");
    F (P::WaveShape, "shaper", "Shaper", 0, 1, 0, "%");
    F (P::Drive, "drive", "Harmonics", 0, 1, 0.1f, "%");
    F (P::Interact, "interact", "Interaction", 0, 1, 0, "%");
    F (P::ToneFb, "tone.fb", "Osc Feedback", 0, 1, 0, "%");
    F (P::Instability, "instability", "Instability", 0, 1, 0.05f, "%");
    F (P::Drift, "drift", "Drift", 0, 1, 0.2f, "%");
    F (P::Harmonicity, "harmonicity", "Harmonicity", 0, 1, 0, "%");
    F (P::Inharmonicity, "inharmonicity", "Inharmonicity", 0, 1, 0, "%");
    F (P::ModDepth, "tone.moddepth", "Mod Depth", 0, 2, 1, "%");
    C (P::FiltType, "filter.type", "Filter Type", { "Low Pass", "Band Pass", "High Pass", "Notch" }, 0);
    L (P::Cutoff, "filter.cutoff", "Cutoff", 20, 20000, 4000, "Hz");
    F (P::Reso, "filter.reso", "Resonance", 0, 1, 0.15f, "%");
    F (P::FiltEnv, "filter.env", "Env Amount", -1, 1, 0.2f, "%");
    F (P::FiltKey, "filter.key", "Key Track", 0, 1, 0.4f, "%");
    F (P::FiltFm, "filter.fm", "Filter FM", 0, 1, 0, "%");
    F (P::FiltDrive, "filter.drive", "Filter Drive", 0, 1, 0.1f, "%");
    F (P::VoicePan, "tone.pan", "Pan", -1, 1, 0, "%");
    F (P::ToneLevel, "tone.level", "Tone Level", 0, 1, 0.8f, "%");
    sc = Scope::None;
    for (int e = 0; e < kNumEnvs; ++e)
    {
        const int b = P::Env1 + e * P::EnvStride;
        const std::string id = "env" + std::to_string (e + 1) + ".", n = "Env " + std::to_string (e + 1) + " ";
        L (b + P::EnvA, id + "a", n + "Attack", 0.001f, 20, e == 0 ? 0.01f : 0.02f, "s");
        L (b + P::EnvD, id + "d", n + "Decay", 0.002f, 20, 0.6f, "s");
        F (b + P::EnvS, id + "s", n + "Sustain", 0, 1, e == 0 ? 0.8f : 0.4f, "%");
        L (b + P::EnvR, id + "r", n + "Release", 0.002f, 20, 0.4f, "s");
    }

    // ------------------------------------------------------------------ Drones
    m = Module::Drone; sc = Scope::Global;
    F (P::DroneLevel, "drone.level", "Drone Level", 0, 1, 0.7f, "%");
    L (P::DroneCut, "drone.cutoff", "Drone Cutoff", 40, 20000, 3000, "Hz");
    for (int d = 0; d < kNumDrones; ++d)
    {
        const int b = P::Drone1 + d * P::DroneStride;
        const std::string id = "drone" + std::to_string (d + 1) + ".", n = "Drone " + std::to_string (d + 1) + " ";
        static const int notes[] { 12, 19, 24, 28 };
        static const float pans[] { -0.3f, 0.3f, -0.7f, 0.7f };
        S noteNames; static const char* nn[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        for (int k = 24; k <= 84; ++k) noteNames.push_back (std::string (nn[k % 12]) + std::to_string (k / 12 - 2));
        T (b + P::DrOn, id + "on", n + "On", false);
        C (b + P::DrWave, id + "wave", n + "Wave", waves, d < 2 ? WSaw : WSine);
        C (b + P::DrPitchMode, id + "pitchmode", n + "Tuning", { "Note", "Free" }, 0);
        sc = Scope::Global;
        L (b + P::DrFreq, id + "freq", n + "Frequency", 10, 4000, 55.0f * (float) (d + 1), "Hz");
        C (b + P::DrNote, id + "note", n + "Note", noteNames, notes[d]);
        C (b + P::DrOct, id + "oct", n + "Octave", range (-3, 3), 3);
        F (b + P::DrFine, id + "fine", n + "Fine", -100, 100, (float) (d * 3 - 4), "ct");
        F (b + P::DrShape, id + "shape", n + "Shape", 0, 1, 0.1f, "%");
        F (b + P::DrFm, id + "fm", n + "FM", 0, 1, 0, "%");
        C (b + P::DrModSrc, id + "modsrc", n + "Mod Source", sourceNames(), SrcSmooth);
        F (b + P::DrModAmt, id + "modamt", n + "Mod Amount", 0, 1, 0, "%", 2);
        F (b + P::DrLevel, id + "level", n + "Level", 0, 1, 0.5f, "%");
        F (b + P::DrPan, id + "pan", n + "Pan", -1, 1, pans[d], "%");
        C (b + P::DrRoute, id + "route", n + "Route", { "Time", "Direct", "Both" }, 2);
    }

    // ------------------------------------------------------------------ Time
    m = Module::Time; sc = Scope::Global;
    C (P::TimeMode, "time.mode", "Time Mode", { "Insert", "Parallel", "Network", "Texture" }, 0);
    L (P::DelayTime, "time.time", "Time", 0.001f, 3.0f, 0.38f, "s");
    { S s { "Free" }; for (auto& d : divisionNames()) s.push_back (d); C (P::DelaySync, "time.sync", "Time Sync", s, 0); }
    F (P::DelayOffset, "time.offset", "Stereo Offset", -1, 1, 0.12f, "%");
    C (P::Taps, "time.taps", "Taps", { "1", "2", "3", "4", "5", "6" }, 0);
    F (P::TapSpread, "time.tapspread", "Tap Spread", 0, 1, 0.5f, "%");
    F (P::Feedback, "time.feedback", "Feedback", 0, 1.1f, 0.4f, "%");
    F (P::CrossFb, "time.cross", "Cross Feed", 0, 1, 0.25f, "%");
    F (P::LoopSat, "time.sat", "Loop Drive", 0, 1, 0.2f, "%");
    F (P::Color, "time.color", "Color", 0, 1, 0.4f, "%");
    F (P::Wobble, "time.wobble", "Wobble", 0, 1, 0.1f, "%");
    F (P::Accum, "time.accum", "Accumulate", 0, 1, 0, "%");
    F (P::LoopPitch, "time.pitch", "Loop Pitch", -24, 24, 12, "st");
    F (P::PitchMix, "time.pitchmix", "Pitch Mix", 0, 1, 0, "%");
    F (P::FreqShift, "time.fshift", "Freq Shift", -500, 500, 0, "Hz");
    T (P::Freeze, "time.freeze", "Freeze", false);
    T (P::Infinite, "time.infinite", "Infinite", false);
    C (P::TFiltType, "time.ftype", "Loop Filter", { "Low Pass", "Band Pass", "High Pass" }, 0);
    L (P::TCutoff, "time.cutoff", "Loop Cutoff", 30, 18000, 5000, "Hz");
    F (P::TReso, "time.reso", "Loop Resonance", 0, 1, 0.1f, "%");
    F (P::CombAmt, "time.comb", "Comb", 0, 1, 0, "%");
    L (P::CombFreq, "time.combfreq", "Comb Tune", 30, 4000, 220, "Hz");
    F (P::Exciter, "time.exciter", "Exciter", 0, 1, 0, "%");
    F (P::TimeMix, "time.mix", "Time Mix", 0, 1, 0.3f, "%");

    // ------------------------------------------------------------------ Agitation
    m = Module::Agitation;
    for (int l = 0; l < kNumLfos; ++l)
    {
        const int b = P::Lfo1 + l * P::LfoStride;
        const std::string id = "lfo" + std::to_string (l + 1) + ".", n = "LFO " + std::to_string (l + 1) + " ";
        static const float rates[] { 0.2f, 0.7f, 3.0f, 6.0f };
        sc = Scope::Global;
        L (b + P::LfoRate, id + "rate", n + "Rate", 0.01f, 200, rates[l], "Hz");
        { S s { "Free" }; for (auto& d : divisionNames()) s.push_back (d); C (b + P::LfoSync, id + "sync", n + "Sync", s, 0); }
        F (b + P::LfoDepth, id + "depth", n + "Depth", 0, 1, 1, "%");
        F (b + P::LfoPhase, id + "phase", n + "Phase", 0, 1, 0, "%");
        C (b + P::LfoWave, id + "wave", n + "Wave", { "Sine", "Triangle", "Saw", "Reverse Saw", "Square", "Pulse", "Random", "Sample & Hold", "Math A", "Math B" }, 0);
        F (b + P::LfoShape, id + "shape", n + "Shape", 0, 1, 0.5f, "%");
        F (b + P::LfoOffset, id + "offset", n + "Offset", -1, 1, 0, "%");
        C (b + P::LfoUni, id + "polarity", n + "Polarity", { "Bipolar", "Unipolar" }, 0);
        C (b + P::LfoRetrig, id + "retrig", n + "Trigger", { "Free run", "Retrigger" }, 0);
    }
    L (P::RandRate, "rand.rate", "Random Rate", 0.02f, 60, 2, "Hz");
    L (P::SmoothRate, "smooth.rate", "Smooth Rate", 0.02f, 60, 0.5f, "Hz");
    L (P::ShRate, "sh.rate", "S&H Rate", 0.02f, 60, 4, "Hz");
    C (P::ShSource, "sh.source", "S&H Source", { "Noise", "LFO 1", "LFO 2", "Chaos", "Audio" }, 0);
    C (P::ChaosType, "chaos.type", "Chaos Model", { "Lorenz", "Rossler", "Logistic" }, 0);
    L (P::ChaosRate, "chaos.rate", "Chaos Rate", 0.01f, 100, 0.8f, "Hz");
    F (P::ChaosShape, "chaos.shape", "Chaos Depth", 0, 1, 0.6f, "%");
    L (P::FollowAtk, "follow.attack", "Follow Attack", 0.001f, 1, 0.01f, "s");
    L (P::FollowRel, "follow.release", "Follow Release", 0.005f, 4, 0.2f, "s");
    F (P::FollowGain, "follow.gain", "Follow Gain", 0, 4, 1, "%");
    F (P::Agitate, "agitate", "Agitate", 0, 2, 1, "%");
    F (P::AgTremor, "ag.tremor", "Tremor", 0, 1, 0, "%");
    F (P::AgFilter, "ag.filter", "Turbulence", 0, 1, 0, "%");
    F (P::AgRing, "ag.ring", "Ring", 0, 1, 0, "%");
    L (P::AgRingFreq, "ag.ringfreq", "Ring Freq", 1, 5000, 120, "Hz");
    F (P::AgPan, "ag.pan", "Pan Motion", 0, 1, 0, "%");

    // ------------------------------------------------------------------ Routing (before the matrix so destinations can list it)
    m = Module::Routing;
    C (P::RouteMode, "route.mode", "Routing", { "Serial", "Parallel", "Feedback" }, 0);
    F (P::ParallelMix, "route.parallel", "Parallel Blend", 0, 1, 0, "%");
    F (P::RouteFb, "route.fb", "Module Feedback", 0, 1, 0.35f, "%");
    F (P::RouteFbTone, "route.fbtone", "Return To Tone", 0, 1, 0, "%");
    T (P::ToneOn, "route.tone", "Tone Engine", true);
    T (P::TimeOn, "route.time", "Time Experiment", true);
    T (P::AgitOn, "route.agit", "Agitation Engine", true);
    F (P::TimeSend, "route.timesend", "Tone Send", 0, 1, 1, "%");
    F (P::DroneSend, "route.dronesend", "Drone Send", 0, 1, 0.8f, "%");
    F (P::TimeReturn, "route.timereturn", "Time Return", 0, 1, 0.8f, "%");
    F (P::AgLevel, "route.aglevel", "Agitation Level", 0, 1, 0.8f, "%");
    F (P::RouteWidth, "route.width", "Stereo Width", 0, 2, 1, "%");

    // ------------------------------------------------------------------ Master FX
    m = Module::Fx; sc = Scope::None;
    T (P::FxSatOn, "fx.sat.on", "Saturation", false);
    T (P::FxDistOn, "fx.dist.on", "Distortion", false);
    T (P::FxChorusOn, "fx.chorus.on", "Chorus", false);
    T (P::FxDelayOn, "fx.delay.on", "Delay", false);
    T (P::FxReverbOn, "fx.reverb.on", "Reverb", true);
    T (P::FxWidthOn, "fx.width.on", "Widener", false);
    T (P::FxLimitOn, "fx.limit.on", "Limiter", true);
    F (P::FxCeiling, "fx.limit.ceiling", "Ceiling", -12, 0, -0.5f, "dB");
    C (P::FxDelayDiv, "fx.delay.time", "FX Delay Time", divisionNames(), 9);
    sc = Scope::Global;
    F (P::FxSat, "fx.sat", "Warmth", 0, 1, 0.3f, "%");
    F (P::FxDist, "fx.dist", "Dist Drive", 0, 1, 0.3f, "%");
    F (P::FxDistTone, "fx.dist.tone", "Dist Tone", 0, 1, 0.5f, "%");
    L (P::FxChorusRate, "fx.chorus.rate", "Chorus Rate", 0.02f, 8, 0.4f, "Hz");
    F (P::FxChorusDepth, "fx.chorus.depth", "Chorus Depth", 0, 1, 0.5f, "%");
    F (P::FxChorusMix, "fx.chorus.mix", "Chorus Mix", 0, 1, 0.4f, "%");
    F (P::FxDelayFb, "fx.delay.fb", "FX Delay Feedback", 0, 0.95f, 0.35f, "%");
    F (P::FxDelayMix, "fx.delay.mix", "FX Delay Mix", 0, 1, 0.2f, "%");
    F (P::FxReverbSize, "fx.reverb.size", "Reverb Size", 0, 1, 0.6f, "%");
    F (P::FxReverbDamp, "fx.reverb.damp", "Reverb Damping", 0, 1, 0.5f, "%");
    F (P::FxReverbMix, "fx.reverb.mix", "Reverb Mix", 0, 1, 0.18f, "%");
    F (P::FxWidth, "fx.width", "Width", 0, 2, 1.3f, "%");

    // ------------------------------------------------------------------ Matrix. The destination list is every modulatable parameter.
    S dests { "None" };
    for (int i = 0; i < P::Count; ++i)
        if (used[(size_t) i] && v[(size_t) i].scope != Scope::None) dests.push_back (v[(size_t) i].name);

    m = Module::Agitation; sc = Scope::None;
    for (int s = 0; s < kNumSlots; ++s)
    {
        const int b = P::Slot1 + s * P::SlotStride;
        const std::string id = "mtx" + std::to_string (s + 1) + ".", n = "Slot " + std::to_string (s + 1) + " ";
        C (b + P::SlSrc, id + "src", n + "Source", sourceNames(), 0);
        C (b + P::SlDst, id + "dst", n + "Destination", dests, 0);
        F (b + P::SlAmt, id + "amt", n + "Amount", -1, 1, 0, "%");
        C (b + P::SlPol, id + "pol", n + "Polarity", { "As source", "Unipolar", "Bipolar", "Inverted" }, 0);
        F (b + P::SlOffset, id + "offset", n + "Offset", -1, 1, 0, "%");
        C (b + P::SlVia, id + "via", n + "Scale By", sourceNames(), 0);
        T (b + P::SlOn, id + "on", n + "On", true);
    }

    // ------------------------------------------------------------------ Arpeggiator
    m = Module::Arp;
    T (P::ArpOn, "arp.on", "Arpeggiator", false);
    C (P::ArpMode, "arp.mode", "Arp Mode", { "Up", "Down", "Up/Down", "As Played", "Random", "Chord", "Octave", "Pattern" }, 0);
    C (P::ArpRate, "arp.rate", "Arp Rate", divisionNames(), 13);
    C (P::ArpDir, "arp.dir", "Arp Direction", { "Forward", "Reverse" }, 0);
    F (P::ArpGate, "arp.gate", "Arp Gate", 0.05f, 1, 0.6f, "%");
    F (P::ArpSwing, "arp.swing", "Arp Swing", 0, 0.75f, 0, "%");
    C (P::ArpOct, "arp.oct", "Arp Octaves", range (1, 4), 0);
    T (P::ArpHold, "arp.hold", "Hold", false);
    T (P::ArpLatch, "arp.latch", "Latch", false);
    C (P::ArpLen, "arp.len", "Note Length", { "x0.5", "x1", "x2", "x3", "x4" }, 1);
    F (P::ArpVel, "arp.vel", "Arp Velocity", 0, 1, 1, "%");
    F (P::ArpProb, "arp.prob", "Arp Probability", 0, 1, 1, "%");
    C (P::ArpRatchet, "arp.ratchet", "Arp Ratchet", range (1, 4), 0);
    C (P::ArpRepeat, "arp.repeat", "Arp Repeat", range (1, 4), 0);
    F (P::ArpRandom, "arp.random", "Arp Random", 0, 1, 0, "%");
    C (P::ArpPattern, "arp.pattern", "Arp Pattern", { "1-3-2-4", "1-1-2-3", "Pedal", "Pendulum", "Gallop", "Tresillo", "Thirds", "Broken" }, 0);

    // ------------------------------------------------------------------ Sequencer
    m = Module::Seq;
    T (P::SeqOn, "seq.on", "Sequencer", false);
    C (P::SeqPattern, "seq.pattern", "Pattern", range (1, 8), 0);
    C (P::SeqLength, "seq.length", "Seq Length", range (1, 32), 15);
    C (P::SeqRate, "seq.rate", "Seq Rate", divisionNames(), 13);
    C (P::SeqDir, "seq.dir", "Seq Direction", { "Forward", "Reverse", "Ping-Pong", "Random", "Drunk" }, 0);
    F (P::SeqSwing, "seq.swing", "Seq Swing", 0, 0.75f, 0, "%");
    F (P::SeqGate, "seq.gate", "Seq Gate", 0.1f, 2, 1, "%");
    C (P::SeqTranspose, "seq.transpose", "Seq Transpose", range (-24, 24), 24);
    C (P::SeqTrig, "seq.trig", "Seq Trigger", { "Free run", "Key transpose", "Key + live" }, 0);
    T (P::SeqRec, "seq.rec", "Record Notes", false);
    for (int l = 0; l < kNumLanes; ++l)
    {
        const int b = P::Lane1 + l * P::LaneStride;
        const std::string id = std::string ("lane") + char ('a' + l) + ".", n = std::string ("Lane ") + char ('A' + l) + " ";
        T (b + P::LaOn, id + "on", n + "On", false);
        C (b + P::LaRate, id + "rate", n + "Rate", divisionNames(), 13);
        F (b + P::LaDepth, id + "depth", n + "Depth", -1, 1, 0.5f, "%");
        C (b + P::LaDir, id + "dir", n + "Direction", { "Forward", "Reverse", "Ping-Pong", "Random", "Drunk" }, 0);
        F (b + P::LaSmooth, id + "smooth", n + "Smoothing", 0, 1, 0.1f, "%");
        C (b + P::LaDest, id + "dest", n + "Destination", dests, 0);
        T (b + P::LaRec, id + "rec", n + "Record Mod Wheel", false);
    }

    m = Module::Random;
    C (P::RndMode, "rnd.mode", "Randomize Mode", { "Full", "Tone", "Time", "Agitation", "Drone", "Subtle", "Musical", "Extreme" }, 6);
    C (P::RndIntensity, "rnd.intensity", "Randomize Intensity", { "Subtle", "Moderate", "Strong", "Extreme" }, 1);

    for (int i = 0; i < P::Count; ++i) assert (used[(size_t) i]);
    return v;
}

const std::vector<ParamDef>& params() { static const auto v = build(); return v; }

int paramIndex (const std::string& id)
{
    static const auto map = [] { std::unordered_map<std::string, int> r; for (int i = 0; i < P::Count; ++i) r[params()[(size_t) i].id] = i; return r; }();
    const auto it = map.find (id);
    return it == map.end() ? -1 : it->second;
}
const std::vector<int>& modDests()
{
    static const auto d = [] { std::vector<int> r { -1 }; for (int i = 0; i < P::Count; ++i) if (params()[(size_t) i].scope != Scope::None) r.push_back (i); return r; }();
    return d;
}
int destFor (int p)
{
    const auto& d = modDests();
    for (size_t i = 1; i < d.size(); ++i) if (d[i] == p) return (int) i;
    return 0;
}
Values defaultValues() { Values v; for (auto& p : params()) v.push_back (p.def); return v; }
}
