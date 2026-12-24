#pragma once
// Single source of truth for every parameter of the instrument.
// Pure C++ (no JUCE): the DSP engine, presets, randomizer, tests and plugin all read this table.
#include <cmath>
#include <string>
#include <vector>
#include <algorithm>

namespace strega
{
constexpr int kNumOsc = 3, kNumDrones = 4, kNumEnvs = 4, kNumLfos = 4, kNumLanes = 4, kNumSlots = 16;
constexpr int kNumVoices = 16;

enum class Module { Global, Tone, Time, Agitation, Drone, Routing, Arp, Seq, Fx, Random };
enum class Kind { Float, Choice, Toggle };
enum class Scope { None, Voice, Global };   // which modulation path can reach the parameter

struct ParamDef
{
    std::string id, name, unit;
    Module module = Module::Global;
    Kind kind = Kind::Float;
    float min = 0, max = 1, def = 0;
    bool log = false;                        // exponential mapping (frequencies, times)
    float curve = 1.0f;                      // power mapping when not log
    std::vector<std::string> choices;
    Scope scope = Scope::None;

    float fromNorm (float n) const
    {
        n = std::clamp (n, 0.0f, 1.0f);
        if (kind == Kind::Choice)  return std::round (n * max);
        if (kind == Kind::Toggle)  return n >= 0.5f ? 1.0f : 0.0f;
        if (log)                   return min * std::pow (max / min, n);
        return min + (max - min) * (curve == 1.0f ? n : std::pow (n, curve));
    }
    float toNorm (float v) const
    {
        v = std::clamp (v, min, max);
        if (kind == Kind::Choice)  return max > 0 ? std::round (v) / max : 0.0f;
        if (kind == Kind::Toggle)  return v >= 0.5f ? 1.0f : 0.0f;
        if (log)                   return std::log (v / min) / std::log (max / min);
        const float n = (v - min) / (max - min);
        return curve == 1.0f ? n : std::pow (n, 1.0f / curve);
    }
};

namespace P
{
enum : int
{
    // ---- Global / keyboard performance
    MasterVol = 0, MasterTune, PresetGain, VoiceMode, UniVoices, UniDetune, UniSpread, Glide, GlideMode,
    BendRange, VelSens, StereoSpread, Priority, ClockSource, InternalBpm,
    // ---- Tone Engine
    Osc1,                                        // OscStride params per oscillator
    Osc2 = Osc1 + 7, Osc3 = Osc2 + 7,
    SubLevel = Osc3 + 7, SubWave, SubOct, NoiseLevel, NoiseColor,
    Pitch, Fm21, Fm32, CrossMod, RingMod, PhaseDist, Fold, WaveShape, Drive, Interact, ToneFb,
    Instability, Drift, Harmonicity, Inharmonicity, ModDepth,
    FiltType, Cutoff, Reso, FiltEnv, FiltKey, FiltFm, FiltDrive, VoicePan, ToneLevel,
    Env1,                                        // A D S R per envelope
    Env2 = Env1 + 4, Env3 = Env2 + 4, Env4 = Env3 + 4,
    // ---- Drone Engine
    DroneLevel = Env4 + 4, DroneCut,
    Drone1,                                      // DroneStride params per drone
    Drone2 = Drone1 + 14, Drone3 = Drone2 + 14, Drone4 = Drone3 + 14,
    // ---- Time Experiment
    TimeMode = Drone4 + 14, DelayTime, DelaySync, DelayOffset, Taps, TapSpread, Feedback, CrossFb,
    LoopSat, Color, Wobble, Accum, LoopPitch, PitchMix, FreqShift, Freeze, Infinite,
    TFiltType, TCutoff, TReso, CombAmt, CombFreq, Exciter, TimeMix,
    // ---- Agitation Engine
    Lfo1,                                        // LfoStride params per LFO
    Lfo2 = Lfo1 + 9, Lfo3 = Lfo2 + 9, Lfo4 = Lfo3 + 9,
    RandRate = Lfo4 + 9, SmoothRate, ShRate, ShSource, ChaosType, ChaosRate, ChaosShape,
    FollowAtk, FollowRel, FollowGain, Agitate,
    AgTremor, AgFilter, AgRing, AgRingFreq, AgPan,
    Slot1,                                       // SlotStride params per matrix slot
    // ---- Routing
    RouteMode = Slot1 + 7 * kNumSlots, ParallelMix, RouteFb, RouteFbTone, ToneOn, TimeOn, AgitOn,
    TimeSend, DroneSend, TimeReturn, AgLevel, RouteWidth,
    // ---- Arpeggiator
    ArpOn, ArpMode, ArpRate, ArpDir, ArpGate, ArpSwing, ArpOct, ArpHold, ArpLatch, ArpLen, ArpVel,
    ArpProb, ArpRatchet, ArpRepeat, ArpRandom, ArpPattern,
    // ---- Step sequencer
    SeqOn, SeqPattern, SeqLength, SeqRate, SeqDir, SeqSwing, SeqGate, SeqTranspose, SeqTrig, SeqRec,
    Lane1,                                       // LaneStride params per modulation lane
    Lane2 = Lane1 + 7, Lane3 = Lane2 + 7, Lane4 = Lane3 + 7,
    // ---- Master effects
    FxSatOn = Lane4 + 7, FxSat, FxDistOn, FxDist, FxDistTone, FxChorusOn, FxChorusRate, FxChorusDepth, FxChorusMix,
    FxDelayOn, FxDelayDiv, FxDelayFb, FxDelayMix, FxReverbOn, FxReverbSize, FxReverbDamp, FxReverbMix,
    FxWidthOn, FxWidth, FxLimitOn, FxCeiling,
    // ---- Randomizer (never changed by presets or by the randomizer itself)
    RndMode, RndIntensity,
    Count
};

// offsets inside repeated groups
enum { OscWave, OscOct, OscSemi, OscFine, OscShape, OscLevel, OscRoute, OscStride };
enum { EnvA, EnvD, EnvS, EnvR, EnvStride };
enum { DrOn, DrWave, DrPitchMode, DrFreq, DrNote, DrOct, DrFine, DrShape, DrFm, DrModSrc, DrModAmt, DrLevel, DrPan, DrRoute, DroneStride };
enum { LfoRate, LfoSync, LfoDepth, LfoPhase, LfoWave, LfoShape, LfoOffset, LfoUni, LfoRetrig, LfoStride };
enum { SlSrc, SlDst, SlAmt, SlPol, SlOffset, SlVia, SlOn, SlotStride };
enum { LaOn, LaRate, LaDepth, LaDir, LaSmooth, LaDest, LaRec, LaneStride };
}

enum Wave { WSine, WTri, WSaw, WSquare, WPulse, WMorph, WPhase, kNumWaves };
enum ModSource
{
    SrcNone, SrcLfo1, SrcLfo2, SrcLfo3, SrcLfo4, SrcEnv1, SrcEnv2, SrcEnv3, SrcEnv4, SrcVelocity, SrcAftertouch,
    SrcModWheel, SrcKey, SrcRandom, SrcSmooth, SrcSH, SrcChaosX, SrcChaosY, SrcLane1, SrcLane2, SrcLane3, SrcLane4,
    SrcStepMod, SrcFollower, SrcExpression, SrcBend, SrcNoteRandom, SrcOsc3, kNumSources
};

const std::vector<ParamDef>& params();
int paramIndex (const std::string& id);                 // -1 when unknown
const std::vector<std::string>& sourceNames();
const std::vector<int>& modDests();                     // [0] = -1 (none), then parameter indices
int destFor (int paramIdx);                             // position in modDests(), 0 when not modulatable
const std::vector<std::string>& divisionNames();        // note divisions
float divisionBeats (int i);                            // length in quarter notes
const std::vector<std::string>& moduleNames();

using Values = std::vector<float>;
Values defaultValues();
}
