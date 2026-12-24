#pragma once
// One complete Tone Engine: three oscillators, sub, noise, FM, ring, fold, shaper, filter.
// Every voice owns one of these; nothing is shared between voices.
#include "Oscillator.h"
#include "NoiseGenerator.h"
#include "RandomGenerator.h"
#include "FilterEngine.h"

namespace strega
{
class ToneEngine
{
public:
    void seed (uint32_t s)
    {
        noise.seed (s); rng.seed (s + 77);
        for (int i = 0; i < 3; ++i) { drift[(size_t) i].seed (s * 13 + (uint32_t) i); jitter[(size_t) i].seed (s * 29 + (uint32_t) i); }
        ampJit.seed (s * 31 + 5); cutJit.seed (s * 37 + 9);
    }
    void start()                                             // fresh note on a silent voice
    {
        for (auto& o : osc) o.reset (rng.uni());
        sub.reset(); f1.reset(); f2.reset(); dc.reset(); last = foldX = 0; first = true;
    }

    // v: this voice's own (modulated) parameter values. hz: note frequency. env: filter envelope 0..1. key: octaves from C3
    void update (const float* v, float hz, float env, float key, float velocity, float seconds, int n, float srOs)
    {
        const float invN = 1.0f / (float) n;
        const float inst = v[P::Instability], inst2 = inst * inst, dr = v[P::Drift];
        const float jr = 0.4f + inst * 14.0f;
        std::array<float, 3> dev;
        for (size_t i = 0; i < 3; ++i)
            dev[i] = drift[i].advance (seconds, 0.35f + 0.1f * (float) i) * dr * 0.22f + jitter[i].advance (seconds, jr * (1.0f + 0.31f * (float) i)) * (inst * 0.12f + inst2 * inst * 9.0f);
        const float aj = ampJit.advance (seconds, jr * 0.8f), cj = cutJit.advance (seconds, jr * 0.6f);

        auto semis = [&] (int o) { const float* q = v + P::Osc1 + o * P::OscStride; return (q[P::OscOct] - 3) * 12 + q[P::OscSemi] - 12 + q[P::OscFine] * 0.01f; };
        const float s1 = semis (0), h = v[P::Harmonicity], ih = v[P::Inharmonicity] * v[P::Inharmonicity];
        auto ratioSemis = [&] (int o, float stretch)
        {
            float rel = semis (o) - s1;
            if (h > 0)                                       // pull towards the nearest whole-number ratio of osc 1
            {
                const float r = std::exp2 (rel / 12.0f), near = r >= 1.0f ? std::round (r) : 1.0f / std::round (1.0f / r);
                rel = lerp (rel, 12.0f * std::log2 (near), h);
            }
            return s1 + rel + ih * stretch;
        };
        const float base = hz * std::exp2 (v[P::Pitch] / 12.0f);
        const float ratio[] { s1 + dev[0], ratioSemis (1, 6.43f) + dev[1], ratioSemis (2, 10.71f) + dev[2] };
        const float srInv = 1.0f / srOs;
        for (int i = 0; i < 3; ++i)
        {
            const float* q = v + P::Osc1 + i * P::OscStride;
            const auto u = (size_t) i;
            set (inc[u], std::min (base * std::exp2 (ratio[i] / 12.0f) * srInv, 0.45f), invN);
            wave[u] = (int) q[P::OscWave]; route[u] = (int) q[P::OscRoute];
            set (shape[u], q[P::OscShape], invN);
            set (lev[u], q[P::OscLevel] * q[P::OscLevel], invN);
        }
        set (subInc, base * std::exp2 (s1 / 12.0f) * srInv * (v[P::SubOct] < 0.5f ? 0.5f : 0.25f), invN);
        subWave = v[P::SubWave] < 0.5f ? WSine : (v[P::SubWave] < 1.5f ? WTri : WSquare);
        set (subLev, v[P::SubLevel] * v[P::SubLevel], invN);
        set (noiseLev, v[P::NoiseLevel] * v[P::NoiseLevel], invN);
        noise.setColor (v[P::NoiseColor], srOs);

        const float md = v[P::ModDepth];
        set (fm21, v[P::Fm21] * md * 1.1f, invN);
        set (fm32, v[P::Fm32] * md * 1.1f, invN);
        set (xmod, v[P::CrossMod] * md * 0.9f, invN);
        set (ring, v[P::RingMod] * std::min (md, 1.5f), invN);
        set (filtFm, v[P::FiltFm] * md, invN);
        set (pd, v[P::PhaseDist], invN);
        set (fold, std::clamp (v[P::Fold] + inst2 * 0.35f * cj, 0.0f, 1.0f), invN);
        set (shaper, v[P::WaveShape], invN);
        set (drive, 1.0f + v[P::Drive] * v[P::Drive] * 9.0f, invN);
        set (inter, v[P::Interact], invN);
        set (fb, v[P::ToneFb] * 0.55f, invN);
        set (amp, 1.0f - inst2 * 0.85f * std::max (0.0f, aj), invN);

        const float fc = v[P::Cutoff] * std::exp2 (v[P::FiltEnv] * env * (0.4f + 0.6f * velocity) * 7.0f + v[P::FiltKey] * key + cj * inst2 * 2.0f);
        set (g, Svf::gain (std::clamp (fc, 16.0f, 20000.0f), srOs), invN);
        set (k, Svf::damping (v[P::Reso]), invN);
        set (fDrive, 1.0f + v[P::FiltDrive] * v[P::FiltDrive] * 7.0f, invN);
        type = (int) v[P::FiltType];
        first = false;
    }

    // ext: feedback returned from the other modules, already bounded
    float tick (float ext)
    {
        const float pdv = pd.next(), fbv = fb.next();
        const float o3 = osc[2].tick (wave[2], shape[2].next(), inc[2].next(), 0, pdv);
        const float o2 = osc[1].tick (wave[1], shape[1].next(), inc[1].next(), fm32.next() * o3 + xmod.next() * last1, pdv);
        const float o1 = osc[0].tick (wave[0], shape[0].next(), inc[0].next(), fm21.next() * o2 + fbv * last + 0.35f * ext, pdv);
        last1 = o1; lastOsc3 = o3;

        const float it = inter.next();
        float a = o1, b = o2;
        if (it > 0) { a = lerp (o1, sin2pi (0.25f * o1 + 0.4f * o2 * it), it); b = lerp (o2, o2 * std::abs (o1) * 1.5f, it); }

        bus[0] = bus[1] = bus[2] = 0;
        const float l1 = lev[0].next(), l2 = lev[1].next(), l3 = lev[2].next();
        bus[route[0]] += a * l1; bus[route[1]] += b * l2; bus[route[2]] += o3 * l3;
        bus[0] += ring.next() * o1 * o2 + sub.tick (subWave, 0.5f, subInc.next(), 0, 0) * subLev.next() + 0.25f * ext;

        float x = bus[0];
        const float w = shaper.next();
        if (w > 0) { const float c = std::clamp (x, -1.2f, 1.2f); x = lerp (x, 1.3f * c * c * (c > 0 ? 1.0f : -0.35f) - 0.55f * c * c * c + 0.25f * sin2pi (c * 1.5f), w); }

        const float fo = fold.next();
        if (fo > 0)                                          // sine folder with first-order antiderivative anti-aliasing
        {
            const float gain = 0.25f * (1.0f + fo * 8.0f), d = x - foldX;
            const float y = std::abs (d) > 1.0e-3f ? (cos2pi (gain * foldX) - cos2pi (gain * x)) / (kTwoPi * gain * d) : sin2pi (gain * 0.5f * (x + foldX));
            foldX = x;
            x = lerp (x, y * 0.8f, std::min (1.0f, fo * 4.0f));
        }
        else foldX = x;

        const float dg = drive.next();
        if (dg > 1.0005f) x = lerp (x, softClip (x * dg) * (1.0f / dg + 0.16f * (1.0f - 1.0f / dg) * std::sqrt (dg)), std::min (1.0f, (dg - 1.0f) * 10.0f));   // fades in: Harmonics at zero is perfectly clean
        x += bus[1] + noise.tick() * noiseLev.next();

        const float fd = fDrive.next();
        if (fd > 1.001f) x = softClip (x * fd) * (0.35f + 0.65f / fd);
        const float ffm = filtFm.next();
        float gg = g.next(); if (ffm > 0) gg = std::clamp (gg * (1.0f + ffm * 1.6f * o3 + ffm * ffm * 0.5f), 0.0005f, 6.0f);
        const float kk = k.next();
        f1.tick (x, gg, kk);
        float y;
        switch (type)
        {
            case 0:  f2.tick (f1.low, gg, 1.3f); y = f2.low; break;                       // 24 dB/oct
            case 1:  y = f1.band * std::sqrt (std::max (0.1f, kk)); break;
            case 2:  y = f1.high; break;
            default: y = f1.low + f1.high; break;
        }
        y = dc (y + bus[2]);
        last = softClip (y);
        return y * amp.next();
    }
    float osc3() const { return lastOsc3; }
    void setRate (double srOs) { dc.setRate (srOs); }

private:
    void set (Ramp& r, float t, float invN) { if (first) r.snap (t); else r.to (t, invN); }   // a new note never glides from old values

    std::array<Oscillator, 3> osc; Oscillator sub;
    NoiseGenerator noise; Rng rng;
    std::array<SmoothRandom, 3> drift, jitter; SmoothRandom ampJit, cutJit;
    Svf f1, f2; DcBlock dc;
    std::array<Ramp, 3> inc, shape, lev;
    Ramp subInc, subLev, noiseLev, fm21, fm32, xmod, ring, filtFm, pd, fold, shaper, drive, inter, fb, amp, g, k, fDrive;
    std::array<int, 3> wave {}, route {};
    int subWave = 0, type = 0;
    float bus[3] {}, last = 0, last1 = 0, lastOsc3 = 0, foldX = 0;
    bool first = true;
};
}
