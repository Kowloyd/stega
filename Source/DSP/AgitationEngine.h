#pragma once
#include "LFO.h"
#include "RandomGenerator.h"
#include "ChaosGenerator.h"
#include "FilterEngine.h"
#include "ModulationMatrix.h"

namespace strega
{
// Produces every global modulation source, and processes audio with its own chaos (tremor, turbulence, ring, pan).
class AgitationEngine
{
public:
    void prepare (double rate)
    {
        sr = (float) rate; for (size_t i = 0; i < 4; ++i) lfo[i].seed ((uint32_t) i + 40);
        step.seed (3); smooth.seed (4); shRng.seed (5); trem.seed (6); turb.seed (7); pan.seed (8); chaos.reset(); follow = 0; for (auto& f : filt) f.reset();
    }
    void noteOn (const Values& p) { for (int i = 0; i < kNumLfos; ++i) if (p[(size_t) (P::Lfo1 + i * P::LfoStride + P::LfoRetrig)] > 0.5f) lfo[(size_t) i].retrigger(); }

    void updateSources (const Values& p, float bpm, float seconds, float audioLevel, float audioSample, SourceArray& s)
    {
        for (int i = 0; i < kNumLfos; ++i)
        {
            const float* q = p.data() + P::Lfo1 + i * P::LfoStride;
            const int sync = (int) q[P::LfoSync];
            const float hz = sync > 0 ? bpm / 60.0f / divisionBeats (sync - 1) : q[P::LfoRate];
            float v = lfo[(size_t) i].advance (seconds, hz, q[P::LfoPhase], (int) q[P::LfoWave], q[P::LfoShape]);
            if (q[P::LfoUni] > 0.5f) v = v * 0.5f + 0.5f;
            s[(size_t) (SrcLfo1 + i)] = std::clamp (v * q[P::LfoDepth] + q[P::LfoOffset], -1.0f, 1.0f);
        }
        step.advance (seconds, p[P::RandRate]); s[SrcRandom] = step.value();
        s[SrcSmooth] = smooth.advance (seconds, p[P::SmoothRate]);
        chaos.advance (seconds, (int) p[P::ChaosType], p[P::ChaosRate]);
        s[SrcChaosX] = chaos.outX * p[P::ChaosShape]; s[SrcChaosY] = chaos.outY * p[P::ChaosShape];
        shPhase += seconds * p[P::ShRate];
        if (shPhase >= 1.0f)
        {
            shPhase -= std::floor (shPhase);
            switch ((int) p[P::ShSource]) { case 1: held = s[SrcLfo1]; break; case 2: held = s[SrcLfo2]; break; case 3: held = chaos.outX; break; case 4: held = std::clamp (audioSample * 3.0f, -1.0f, 1.0f); break; default: held = shRng.bi(); }
        }
        s[SrcSH] = held;
        const float k = 1.0f - std::exp (-seconds / (audioLevel > follow ? p[P::FollowAtk] : p[P::FollowRel]));
        follow += (audioLevel - follow) * k;
        s[SrcFollower] = std::clamp (follow * p[P::FollowGain] * 2.0f, 0.0f, 1.0f);
    }

    void updateProcessor (const Values& p, float seconds, int n)
    {
        const float invN = 1.0f / (float) n, on = p[P::AgitOn] > 0.5f ? 1.0f : 0.0f, rate = 0.5f + p[P::ChaosRate];
        const float t = trem.advance (seconds, rate * 3.0f) * 0.5f + 0.5f, u = turb.advance (seconds, rate * 1.3f), v = pan.advance (seconds, rate * 0.6f);
        const float at = p[P::AgTremor] * on, af = p[P::AgFilter] * on;
        amp.to (1.0f - at + at * t * t * 1.6f, invN);
        g.to (Svf::gain (std::exp2 (lerp (14.0f, 9.6f + 2.6f * u, af)), sr), invN); wetF.to (std::min (1.0f, af * 4.0f), invN); kf = 1.4f - af;
        ring.to (p[P::AgRing] * on, invN); inc = p[P::AgRingFreq] / sr; panv.to (p[P::AgPan] * on * v, invN);
    }
    void tick (float& l, float& r)
    {
        const float a = amp.next(), rg = ring.next(), gg = g.next(), w = wetF.next(), pn = panv.next();
        phase = frac (phase + inc);
        const float m = lerp (1.0f, sin2pi (phase) * 1.3f, rg), m2 = lerp (1.0f, sin2pi (phase + 0.25f * rg) * 1.3f, rg);
        l *= a * m; r *= a * m2;
        filt[0].tick (l, gg, kf); filt[1].tick (r, gg, kf);
        l = lerp (l, filt[0].low, w) * (1.0f - std::max (0.0f, pn)); r = lerp (r, filt[1].low, w) * (1.0f + std::min (0.0f, pn));
    }
private:
    float sr = 48000, shPhase = 0, held = 0, follow = 0, phase = 0, inc = 0, kf = 1.4f;
    std::array<LFO, 4> lfo; SteppedRandom step; SmoothRandom smooth, trem, turb, pan; Rng shRng; ChaosGenerator chaos;
    std::array<Svf, 2> filt; Ramp amp, g, wetF, ring, panv;
};
}
