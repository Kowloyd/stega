#pragma once
#include "DelayNetwork.h"
#include "FilterEngine.h"
#include "RandomGenerator.h"
#include "../Parameters/Parameters.h"

namespace strega
{
// Stereo recirculating network. Every pass goes: rotate -> pitch -> shift -> filter -> comb -> diffuse -> saturate -> DC block -> colour.
// The saturator sits last before the write head and is strictly bounded, so the loop can never run away numerically.
class TimeExperiment
{
public:
    void prepare (double rate)
    {
        sr = (float) rate;
        for (int c = 0; c < 2; ++c)
        {
            auto& h = ch[(size_t) c];
            h.main.prepare ((int) (rate * 4.0)); h.comb.prepare ((int) (rate * 0.05));
            h.shift.prepare (rate);
            static constexpr int len[2][4] { { 142, 379, 1007, 1730 }, { 151, 421, 1103, 1861 } };
            for (int i = 0; i < 4; ++i) h.ap[(size_t) i].prepare ((int) (len[c][i] * rate / 48000.0));
            h.dc.setRate (rate); h.seed = 0;
        }
        wob.seed (11); wob2.seed (12); rng.seed (99); clear(); timeNow = -1;
    }
    void clear()
    {
        for (auto& h : ch) { h.main.clear(); h.comb.clear(); h.shift.clear(); h.fs.reset(); for (auto& a : h.ap) a.clear(); h.f.reset(); h.dc.reset(); h.col.reset(); h.z = 0; }
        burst = 0;
    }

    void update (const Values& p, float bpm, float seconds, int n)
    {
        const float invN = 1.0f / (float) n;
        const int sync = (int) p[P::DelaySync];
        float t = sync > 0 ? divisionBeats (sync - 1) * 60.0f / bpm : p[P::DelayTime];
        while (t > 3.2f) t *= 0.5f;                                                             // keep synced times inside the buffer, still on the grid
        if (timeNow < 0) timeNow = t;
        timeNow += (t - timeNow) * (1.0f - std::exp (-seconds / 0.12f));                         // tape-style slew: time changes bend, never click
        const float w = p[P::Wobble] * p[P::Wobble], w1 = wob.advance (seconds, 0.7f) * w, w2 = wob2.advance (seconds, 5.3f) * w;
        frozen = p[P::Freeze] > 0.5f; infinite = p[P::Infinite] > 0.5f; mode = (int) p[P::TimeMode];
        const float off = p[P::DelayOffset] * 0.45f;
        for (int c = 0; c < 2; ++c)
        {
            float s = timeNow * (1.0f + (c == 0 ? -off : off)) * sr;
            if (! frozen) s += (w1 * 0.012f + (c == 0 ? w2 : -w2) * 0.0012f) * sr;
            s = std::clamp (s, 24.0f, (float) ch[0].main.maxDelay());
            if (frozen) s = std::round (s);
            auto& h = ch[(size_t) c];
            if (h.time.v <= 0) h.time.snap (s); else h.time.to (s, invN);
        }
        taps = (int) p[P::Taps] + 1; spread = p[P::TapSpread];
        float fbk = infinite ? 1.0f : p[P::Feedback];
        if (mode == 2) fbk = std::min (1.1f, fbk * 1.08f);
        fb.to (fbk, invN);
        const float cr = (mode == 2 ? std::max (0.35f, p[P::CrossFb]) : p[P::CrossFb]) * 0.25f;
        cs.to (cos2pi (cr), invN); sn.to (sin2pi (cr), invN);
        satv.to (1.0f + p[P::LoopSat] * p[P::LoopSat] * 6.0f, invN);
        ratio = std::exp2 (p[P::LoopPitch] / 12.0f); pmix.to (p[P::PitchMix], invN);
        shiftOn = std::abs (p[P::FreqShift]) > 0.05f; shInc = p[P::FreqShift] / sr;
        type = (int) p[P::TFiltType];
        g.to (Svf::gain (p[P::TCutoff], sr), invN); k.to (Svf::damping (p[P::TReso]), invN);
        combA.to (p[P::CombAmt], invN); combD.to (std::clamp (sr / p[P::CombFreq], 2.0f, 0.045f * sr), invN); if (combD.v < 1) combD.snap (sr / p[P::CombFreq]);
        acc.to (p[P::Accum], invN);
        for (auto& h : ch) h.col.setCutoff (18000.0f * std::pow (0.07f, p[P::Color]), sr);
        exc = mode == 3 ? std::max (0.35f, p[P::Exciter]) : p[P::Exciter];
        if (exc > 0 && rng.uni() < seconds * (0.6f + exc * 7.0f)) { burst = 0.4f + 0.6f * rng.uni(); burstDecay = std::exp (-1.0f / (sr * (0.004f + 0.12f * rng.uni()))); burstTone = 0.08f + 0.9f * rng.uni(); burstPan = rng.bi() * 0.7f; }
        inGain.to (frozen || mode == 3 ? 0.0f : (mode == 2 ? 0.7f : 1.0f), invN);
        frz.to (frozen ? 1.0f : 0.0f, std::min (1.0f, invN * seconds * 60.0f));
    }

    // in-place: l/r come in as the send signal and leave as the wet signal
    void tick (float& l, float& r)
    {
        std::array<float, 2> in { l, r }, wet {}, loop {};
        const float ig = inGain.next();
        if (exc > 0)
        {
            burst *= burstDecay; exLp += burstTone * (rng.bi() - exLp);
            const float e = exLp * (burst + 0.03f) * exc;
            in[0] = in[0] * ig + e * (1.0f - std::max (0.0f, burstPan)); in[1] = in[1] * ig + e * (1.0f + std::min (0.0f, burstPan));
        }
        else { in[0] *= ig; in[1] *= ig; }

        for (size_t c = 0; c < 2; ++c)
        {
            auto& h = ch[c];
            const float t = h.time.next(), full = h.main.read (t);
            loop[c] = full; wet[c] += full;
            for (int i = 1; i < taps; ++i)                                                      // extra heads, alternating sides
            {
                const float pos = lerp ((float) i / (float) taps, std::pow ((float) i / (float) taps, 2.2f), spread);
                wet[(c + (size_t) i) & 1] += h.main.read (std::max (4.0f, t * pos)) * (0.85f - 0.1f * (float) i);
            }
            if (mode == 2 && taps > 1) loop[c] = 0.75f * full + 0.25f * h.main.read (std::max (4.0f, t * 0.618f));
        }
        const float c0 = cs.next(), s0 = sn.next(), f = fb.next(), sa = satv.next(), pm = pmix.next(), gg = g.next(), kk = k.next(), ca = combA.next(), cd = combD.next(), ac = acc.next(), fz = frz.next();
        const std::array<float, 2> rot { loop[0] * c0 + loop[1] * s0, loop[1] * c0 - loop[0] * s0 };   // orthogonal: energy is preserved
        if (shiftOn) shPhase = frac (shPhase + shInc);
        const float sc = cos2pi (shPhase), ss = sin2pi (shPhase);

        for (size_t c = 0; c < 2; ++c)
        {
            auto& h = ch[c];
            float x = rot[c];
            if (pm > 1.0e-4f) x = lerp (x, h.shift.tick (x, ratio), pm);
            if (shiftOn) x = h.fs.tick (x, sc, c == 0 ? ss : -ss);
            h.f.tick (x, gg, kk);
            x = type == 0 ? h.f.low : (type == 1 ? h.f.band * std::max (0.5f, kk) : h.f.high);
            if (ca > 1.0e-4f) { const float y = x + 0.94f * ca * h.comb.read (cd); h.comb.write (softClip (y * 0.5f) * 2.0f); x = y * (1.0f - 0.7f * ca); }
            if (ac > 1.0e-4f) { float y = x; for (auto& a : h.ap) y = a.tick (y, 0.62f); x = lerp (x, y, ac * 0.85f) * (1.0f + 0.04f * ac); }
            x = h.dc (x * f + in[c]);
            x = softClip (x * sa * 0.7f) / (sa * 0.7f);
            x = h.col.lp (x);
            if (! std::isfinite (x)) { clear(); x = 0; }
            h.main.write (lerp (x, loop[c], fz));                                               // frozen: the loop is copied bit for bit
        }
        const float norm = 1.0f / std::sqrt ((float) taps);
        l = wet[0] * norm; r = wet[1] * norm;
    }
private:
    struct Channel
    {
        DelayLine main, comb; PitchShifter shift; FrequencyShifter fs; Svf f; std::array<Allpass, 4> ap; DcBlock dc; OnePole col; Ramp time; float z = 0; int seed = 0;
    };
    std::array<Channel, 2> ch;
    SmoothRandom wob, wob2; Rng rng;
    Ramp fb, cs, sn, satv, pmix, g, k, combA, combD, acc, inGain, frz;
    float sr = 48000, timeNow = -1, spread = 0.5f, ratio = 1, shInc = 0, shPhase = 0, exc = 0, burst = 0, burstDecay = 0, burstTone = 0.5f, burstPan = 0, exLp = 0;
    int taps = 1, type = 0, mode = 0; bool frozen = false, infinite = false, shiftOn = false;
};
}
