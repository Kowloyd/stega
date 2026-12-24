#include "Randomizer.h"
#include "../DSP/DspUtils.h"

namespace strega
{
namespace
{
constexpr float kScales[][7] { { 0, 2, 3, 5, 7, 8, 10 }, { 0, 2, 4, 6, 7, 9, 11 }, { 0, 3, 5, 7, 10, 12, 15 }, { 0, 1, 3, 5, 7, 8, 10 }, { 0, 2, 5, 7, 9, 12, 14 } };

struct Gen
{
    Values c; Rng r; float wild; bool musical;
    float u (float lo, float hi) { return lo + (hi - lo) * r.uni(); }
    bool chance (float p) { return r.uni() < p; }
    void n (int p, float lo, float hi) { c[(size_t) p] = params()[(size_t) p].fromNorm (u (lo, hi)); }   // normalised range
    void v (int p, float x) { c[(size_t) p] = std::clamp (x, params()[(size_t) p].min, params()[(size_t) p].max); }
    // mostly off, sometimes strong: keeps a random patch readable instead of switching everything on at once
    void sparse (int p, float prob, float hi) { v (p, chance (prob) ? params()[(size_t) p].fromNorm (u (0.1f, hi)) : 0.0f); }

    void tone()
    {
        static constexpr float consonant[] { 0, 0, 0, 7, 7, 12, -12, 5, 4, 3 };
        for (int o = 0; o < 3; ++o)
        {
            const int b = P::Osc1 + o * P::OscStride;
            v (b + P::OscWave, (float) r.range (kNumWaves));
            const float iv = o == 0 ? 0.0f : (chance (1.0f - wild * 0.7f) ? consonant[r.range (10)] : u (-12, 12));
            v (b + P::OscOct, 3.0f + (o == 0 ? 0.0f : (float) (r.range (3) - 1)));
            v (b + P::OscSemi, 12.0f + std::round (iv));
            v (b + P::OscFine, u (-1, 1) * lerp (9, 60, wild * wild));
            n (b + P::OscShape, 0.1f, 0.9f);
            v (b + P::OscLevel, o == 0 ? u (0.5f, 0.9f) : (chance (0.75f) ? u (0.25f, 0.8f) : 0.0f));
            v (b + P::OscRoute, (float) (chance (0.6f) ? 0 : r.range (3)));
        }
        v (P::SubLevel, chance (0.5f) ? u (0.2f, 0.7f) : 0.0f); v (P::SubWave, (float) r.range (3)); v (P::SubOct, (float) r.range (2));
        sparse (P::NoiseLevel, 0.25f + 0.3f * wild, 0.3f + 0.4f * wild); n (P::NoiseColor, 0, 1);
        const float x = 0.25f + 0.75f * wild;
        sparse (P::Fm21, 0.4f + 0.2f * wild, x); sparse (P::Fm32, 0.25f + 0.3f * wild, x); sparse (P::CrossMod, 0.15f + 0.35f * wild, x * 0.8f);
        sparse (P::RingMod, 0.25f, 0.8f); sparse (P::PhaseDist, 0.3f, 0.8f); sparse (P::Fold, 0.4f, 0.3f + 0.6f * wild); sparse (P::WaveShape, 0.3f, 0.8f);
        n (P::Drive, 0, 0.3f + 0.4f * wild); sparse (P::Interact, 0.3f, 0.8f); sparse (P::ToneFb, 0.25f, 0.2f + 0.6f * wild);
        v (P::Instability, musical ? u (0, 0.18f) : u (0, 0.25f + 0.6f * wild * wild)); n (P::Drift, 0.05f, 0.5f);
        v (P::Harmonicity, musical ? u (0.6f, 1) : (chance (0.4f) ? u (0.3f, 1) : 0.0f)); v (P::Inharmonicity, musical ? 0.0f : (chance (0.2f + 0.4f * wild) ? u (0.1f, 1) : 0.0f));
        v (P::ModDepth, u (0.7f, 1.3f)); v (P::FiltType, chance (0.7f) ? 0.0f : (float) r.range (4)); n (P::Cutoff, 0.35f, 0.9f);
        n (P::Reso, 0, 0.45f + 0.45f * wild); v (P::FiltEnv, u (-0.1f, 0.6f)); n (P::FiltKey, 0.2f, 0.8f); sparse (P::FiltFm, 0.2f, x); n (P::FiltDrive, 0, 0.5f);
    }
    void envelopes()
    {
        for (int e = 0; e < kNumEnvs; ++e)
        {
            const int b = P::Env1 + e * P::EnvStride; const int shape = r.range (4);                       // pluck, key, pad, swell
            static constexpr float a[] { 0.002f, 0.008f, 0.35f, 1.4f }, d[] { 0.35f, 0.8f, 2.0f, 3.0f }, s[] { 0.05f, 0.55f, 0.8f, 0.9f }, rel[] { 0.5f, 0.4f, 1.6f, 3.0f };
            v (b + P::EnvA, a[shape] * u (0.5f, 1.6f)); v (b + P::EnvD, d[shape] * u (0.5f, 1.8f)); v (b + P::EnvS, s[shape] * u (0.6f, 1.1f)); v (b + P::EnvR, rel[shape] * u (0.5f, 1.8f));
        }
    }
    void time()
    {
        v (P::TimeMode, chance (0.75f) ? 0.0f : (float) (chance (0.6f) ? 1 : 2)); n (P::DelayTime, 0.1f + 0.35f * (1 - wild), 0.92f);
        static constexpr float div[] { 5, 8, 10, 11, 13, 14 };                                              // 1/2 .. 1/16
        v (P::DelaySync, chance (musical ? 0.7f : 0.3f) ? div[r.range (6)] : 0.0f); v (P::DelayOffset, u (-0.6f, 0.6f));
        v (P::Taps, (float) r.range (chance (0.5f) ? 2 : 6)); n (P::TapSpread, 0, 1); v (P::Feedback, u (0.15f, 0.72f + 0.25f * wild)); n (P::CrossFb, 0, 1);
        n (P::LoopSat, 0, 0.5f + 0.4f * wild); n (P::Color, 0.15f, 0.8f); n (P::Wobble, 0, 0.3f + 0.6f * wild); sparse (P::Accum, 0.45f, 1);
        static constexpr float iv[] { 12, 7, -12, 5, 19, -5, 24 };
        v (P::LoopPitch, chance (1 - wild * 0.6f) ? iv[r.range (7)] : u (-24, 24)); sparse (P::PitchMix, 0.3f, musical ? 0.4f : 0.9f);
        v (P::FreqShift, chance (musical ? 0.12f : 0.25f + 0.3f * wild) ? u (-1, 1) * (musical ? 3.0f : lerp (15, 400, wild)) : 0.0f);
        v (P::Freeze, 0); v (P::Infinite, chance (0.06f * wild) ? 1.0f : 0.0f);
        v (P::TFiltType, chance (0.65f) ? 0.0f : (float) r.range (3)); n (P::TCutoff, 0.45f, 0.95f); n (P::TReso, 0, 0.5f + 0.35f * wild);
        sparse (P::CombAmt, 0.2f + 0.2f * wild, 0.8f); n (P::CombFreq, 0.2f, 0.8f); sparse (P::Exciter, 0.1f + 0.15f * wild, 0.5f); v (P::TimeMix, u (0.15f, 0.5f + 0.15f * wild));
    }
    void agitation()
    {
        for (int l = 0; l < kNumLfos; ++l)
        {
            const int b = P::Lfo1 + l * P::LfoStride;
            v (b + P::LfoRate, l < 2 ? 0.03f * std::pow (25.0f, r.uni()) : 0.5f * std::pow (lerp (14, 120, wild), r.uni()));
            v (b + P::LfoSync, chance (musical ? 0.5f : 0.2f) ? (float) (3 + r.range (11)) : 0.0f);
            v (b + P::LfoWave, chance (0.5f) ? (float) r.range (2) : (float) r.range (10)); n (b + P::LfoShape, 0.1f, 0.9f);
            v (b + P::LfoDepth, u (0.5f, 1)); n (b + P::LfoPhase, 0, 1); v (b + P::LfoOffset, 0); v (b + P::LfoUni, chance (0.2f) ? 1.0f : 0.0f); v (b + P::LfoRetrig, chance (0.25f) ? 1.0f : 0.0f);
        }
        n (P::RandRate, 0.3f, 0.8f); n (P::SmoothRate, 0.15f, 0.7f); n (P::ShRate, 0.3f, 0.8f); v (P::ShSource, (float) r.range (4)); v (P::ChaosType, (float) r.range (3)); n (P::ChaosRate, 0.15f, 0.55f + 0.35f * wild); n (P::ChaosShape, 0.4f, 1);
        v (P::Agitate, u (0.7f, 1.2f)); sparse (P::AgTremor, 0.25f, 0.4f + 0.5f * wild); sparse (P::AgFilter, 0.25f, 0.4f + 0.5f * wild); sparse (P::AgRing, 0.05f + 0.25f * wild, 0.6f); n (P::AgRingFreq, 0.2f, 0.8f); sparse (P::AgPan, 0.4f, 0.7f);

        // The matrix picks from destinations that respond well, each with its own safe depth. Pitch only ever gets a small amount.
        struct D { int p; float amt; };
        static const D dst[] { { P::Cutoff, 0.3f }, { P::Cutoff, 0.25f }, { P::Fold, 0.35f }, { P::Fm21, 0.3f }, { P::Fm32, 0.25f }, { P::Osc1 + (int) P::OscShape, 0.4f }, { P::Osc2 + (int) P::OscShape, 0.4f },
            { P::Osc2 + (int) P::OscLevel, 0.4f }, { P::Osc3 + (int) P::OscLevel, 0.4f }, { P::VoicePan, 0.3f }, { P::Reso, 0.3f }, { P::WaveShape, 0.4f }, { P::Interact, 0.4f }, { P::NoiseLevel, 0.3f },
            { P::DelayTime, 0.05f }, { P::Feedback, 0.15f }, { P::TCutoff, 0.3f }, { P::TimeMix, 0.25f }, { P::PitchMix, 0.3f }, { P::CombFreq, 0.2f }, { P::DroneCut, 0.25f }, { P::RingMod, 0.35f }, { P::Pitch, 0.004f }, { P::ToneLevel, 0.2f } };
        static constexpr int src[] { SrcLfo1, SrcLfo2, SrcLfo3, SrcLfo4, SrcEnv3, SrcEnv4, SrcVelocity, SrcSmooth, SrcRandom, SrcSH, SrcChaosX, SrcChaosY, SrcFollower, SrcNoteRandom };
        const int count = (int) u (3, 6 + 5 * wild);
        for (int s = 0; s < kNumSlots; ++s)
        {
            const int b = P::Slot1 + s * P::SlotStride; const D d = dst[r.range (24)]; const bool use = s < count;
            v (b + P::SlSrc, use ? (float) src[r.range (14)] : 0.0f); v (b + P::SlDst, use ? (float) destFor (d.p) : 0.0f);
            v (b + P::SlAmt, use ? (chance (0.7f) ? 1.0f : -1.0f) * d.amt * u (0.3f, 1.0f) * (1 + wild * (d.p == P::Pitch ? 6.0f : 0.8f)) : 0.0f);
            v (b + P::SlPol, 0); v (b + P::SlOffset, 0); v (b + P::SlVia, use && chance (0.15f) ? (float) SrcModWheel : 0.0f); v (b + P::SlOn, 1);
        }
        // one slot is always modulation of modulation
        const int b = P::Slot1 + (count - 1) * P::SlotStride; v (b + P::SlSrc, (float) (chance (0.5f) ? SrcLfo1 : SrcChaosX)); v (b + P::SlDst, (float) destFor (P::Lfo3 + (int) (chance (0.5f) ? P::LfoRate : P::LfoDepth))); v (b + P::SlAmt, u (0.1f, 0.35f)); v (b + P::SlVia, 0);
    }
    void drone()
    {
        const auto& scale = kScales[r.range (5)]; const int root = r.range (12); static constexpr float freeRatio[] { 1, 1.5f, 2, 2.5f, 3, 1.25f, 4 };
        const float f0 = 32.7f * std::exp2 ((float) root / 12.0f);
        for (int d = 0; d < kNumDrones; ++d)
        {
            const int b = P::Drone1 + d * P::DroneStride;
            const bool free = ! musical && chance (0.2f + 0.4f * wild);
            v (b + P::DrPitchMode, free ? 1.0f : 0.0f); v (b + P::DrFreq, f0 * (wild > 0.8f ? u (0.5f, 9) : freeRatio[r.range (7)]));
            v (b + P::DrNote, (float) root + (d == 0 ? 0.0f : (d == 1 ? 7.0f : scale[r.range (7)] + 12.0f * (float) (1 + r.range (2))))); v (b + P::DrOct, 3); v (b + P::DrFine, u (-1, 1) * lerp (5, 40, wild));
            v (b + P::DrWave, (float) r.range (kNumWaves)); n (b + P::DrShape, 0, 0.3f + 0.5f * wild); sparse (b + P::DrFm, 0.35f, 0.2f + 0.6f * wild);
            static constexpr int ms[] { SrcSmooth, SrcLfo1, SrcLfo2, SrcChaosX, SrcRandom }; v (b + P::DrModSrc, (float) ms[r.range (5)]); v (b + P::DrModAmt, chance (0.5f) ? u (0.005f, lerp (0.02f, 0.5f, wild * wild)) : 0.0f);
            v (b + P::DrLevel, u (0.3f, 0.7f)); v (b + P::DrPan, u (-0.9f, 0.9f)); v (b + P::DrRoute, (float) r.range (3)); v (b + P::DrOn, d == 0 || chance (0.6f) ? 1.0f : 0.0f);
        }
        n (P::DroneCut, 0.4f, 0.8f); v (P::DroneLevel, u (0.45f, 0.75f));
    }
    void routing()
    {
        v (P::RouteMode, chance (0.6f) ? 0.0f : (float) (1 + r.range (2))); n (P::ParallelMix, 0, 0.4f); v (P::RouteFb, u (0.1f, 0.5f + 0.35f * wild)); v (P::RouteFbTone, wild > 0.4f && chance (0.4f) ? u (0.1f, 0.6f) : 0.0f);
        v (P::TimeSend, u (0.6f, 1)); v (P::DroneSend, u (0.3f, 1)); v (P::RouteWidth, u (0.8f, 1.4f));
    }
};

void makeSafe (Values& v, bool extreme)
{
    // never silent
    float loud = 0; for (int o = 0; o < 3; ++o) loud = std::max (loud, v[(size_t) (P::Osc1 + o * P::OscStride + P::OscLevel)]);
    if (loud < 0.4f) v[P::Osc1 + (int) P::OscLevel] = 0.7f;
    v[P::ToneLevel] = std::max (v[P::ToneLevel], 0.65f); v[P::TimeReturn] = std::max (v[P::TimeReturn], 0.5f); v[P::AgLevel] = std::max (v[P::AgLevel], 0.65f);
    v[P::Env1 + (int) P::EnvA] = std::min (v[P::Env1 + (int) P::EnvA], 3.0f);
    if (v[P::FiltType] == 0) v[P::Cutoff] = std::max (v[P::Cutoff], v[P::FiltEnv] > 0.25f ? 180.0f : 350.0f);
    if (v[P::FiltType] == 2) v[P::Cutoff] = std::min (v[P::Cutoff], 900.0f);
    if (v[P::FiltType] == 1) v[P::Cutoff] = std::clamp (v[P::Cutoff], 250.0f, 3500.0f);
    // stable loops: several gain stages in one ring must not all be high
    const float limit = extreme ? 1.02f : 0.93f; float fb = std::min (v[P::Feedback], limit);
    if (v[P::TReso] > 0.7f || v[P::CombAmt] > 0.6f) fb = std::min (fb, extreme ? 0.9f : 0.75f);
    if (v[P::RouteMode] == 2) fb = std::min (fb, 1.25f - v[P::RouteFb]);
    v[P::Feedback] = fb; v[P::Freeze] = 0;
    if (v[P::TimeMode] == 3) v[P::Exciter] = std::max (v[P::Exciter], 0.35f);
}
}

Values randomize (const Values& cur, RandomMode mode, int intensity, uint32_t seed, const RandomLocks& locks)
{
    static constexpr float amounts[] { 0.2f, 0.5f, 0.8f, 1.0f };
    const float amt = amounts[std::clamp (intensity, 0, 3)];
    Gen g; g.c = cur; g.r.seed (seed); g.musical = mode == RandomMode::Musical;
    g.wild = mode == RandomMode::Extreme ? 1.0f : (g.musical ? 0.08f : 0.2f + 0.5f * amt);
    const auto& defs = params(); Values out = cur;

    if (mode == RandomMode::Subtle)
    {
        for (int i = 0; i < P::Count; ++i)
        {
            const auto& d = defs[(size_t) i];
            const float a = g.r.bi(); const bool hit = g.r.uni() < 0.6f;                                    // drawn for every parameter so that locks do not shift the sequence
            const bool soundModule = d.module == Module::Tone || d.module == Module::Time || d.module == Module::Agitation || d.module == Module::Drone;
            if (d.kind != Kind::Float || ! soundModule || ! hit || locks.locked (i)) continue;
            const float n0 = d.toNorm (cur[(size_t) i]);
            if (n0 <= 0.0f || (d.min < 0 && cur[(size_t) i] == 0.0f)) continue;                             // what is off stays off
            const bool pitchy = i == P::Pitch || d.id.find ("fine") != std::string::npos || d.id.find (".freq") != std::string::npos || i == P::FreqShift;
            out[(size_t) i] = d.fromNorm (n0 + a * amt * (pitchy ? 0.02f : 0.12f));
        }
    }
    else
    {
        const bool all = mode == RandomMode::Full || mode == RandomMode::Musical || mode == RandomMode::Extreme;
        auto apply = [&] (auto&& include, float strength)
        {
            for (int i = 0; i < P::Count; ++i)
            {
                const float dice = g.r.uni();
                if (! include (i) || locks.locked (i) || g.c[(size_t) i] == cur[(size_t) i]) continue;
                const auto& d = defs[(size_t) i];
                if (d.kind == Kind::Float) out[(size_t) i] = d.fromNorm (lerp (d.toNorm (cur[(size_t) i]), d.toNorm (g.c[(size_t) i]), strength));
                else if (dice < strength) out[(size_t) i] = g.c[(size_t) i];
            }
        };
        auto in = [&] (Module m) { return [&defs, m] (int i) { return defs[(size_t) i].module == m; }; };
        const float s = all ? 0.4f + 0.6f * amt : amt;
        // a connection only makes sense as a whole: matrix slots are replaced slot by slot, never half-way
        auto slotwise = [&] { for (int k = 0; k < kNumSlots; ++k) { const int b = P::Slot1 + k * P::SlotStride; bool locked = g.r.uni() > s; for (int q = 0; q < P::SlotStride; ++q) locked = locked || locks.locked (b + q); if (! locked) for (int q = 0; q < P::SlotStride; ++q) out[(size_t) (b + q)] = g.c[(size_t) (b + q)]; } };
        auto notSlot = [&] (int i) { return defs[(size_t) i].module == Module::Agitation && (i < P::Slot1 || i >= P::Slot1 + (int) P::SlotStride * kNumSlots); };
        if (all || mode == RandomMode::Tone)      { g.tone(); if (all) g.envelopes(); apply (in (Module::Tone), s); }
        if (all || mode == RandomMode::Time)      { g.time(); apply (in (Module::Time), s); }
        if (all || mode == RandomMode::Agitation) { g.agitation(); if (! all) { g.envelopes(); apply ([&] (int i) { return i >= P::Env2 && i < P::DroneLevel; }, s); } apply (notSlot, s); slotwise(); }
        if (all || mode == RandomMode::Drone)
        {
            g.drone();
            if (all && ! g.chance (mode == RandomMode::Extreme ? 0.6f : 0.35f)) for (int d = 0; d < kNumDrones; ++d) g.c[(size_t) (P::Drone1 + d * P::DroneStride + P::DrOn)] = 0;
            apply (in (Module::Drone), s);
        }
        if (all) { g.routing(); apply (in (Module::Routing), s); }
    }
    makeSafe (out, mode == RandomMode::Extreme);
    const auto only = [&] (Module m, int from = 0, int to = 0) { for (int i = 0; i < P::Count; ++i) if (defs[(size_t) i].module != m && ! (i >= from && i < to)) out[(size_t) i] = cur[(size_t) i]; };
    if (mode == RandomMode::Tone) only (Module::Tone);
    if (mode == RandomMode::Time) only (Module::Time);
    if (mode == RandomMode::Drone) only (Module::Drone);
    if (mode == RandomMode::Agitation) only (Module::Agitation, P::Env2, P::DroneLevel);
    for (int i = 0; i < P::Count; ++i) if (locks.locked (i)) out[(size_t) i] = cur[(size_t) i];            // locks win over everything, including the safety pass
    return out;
}
}
