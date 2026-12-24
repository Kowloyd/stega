#pragma once
#include "DelayNetwork.h"
#include "FilterEngine.h"
#include "../Parameters/Parameters.h"

namespace strega
{
class MasterEffects
{
public:
    void prepare (double rate)
    {
        sr = (float) rate;
        for (auto& c : cho) c.prepare ((int) (0.05 * rate));
        for (auto& d : del) d.prepare ((int) (rate * 4.2));
        static constexpr int len[] { 1427, 1637, 1901, 2143, 2473, 2801, 3203, 3671 };
        for (size_t i = 0; i < 8; ++i) { fdn[i].prepare ((int) (len[i] * 2.2 * rate / 48000.0)); base[i] = (float) (len[i] * rate / 48000.0); damp[i].reset(); }
        static constexpr int al[] { 113, 337, 127, 353 }; for (size_t i = 0; i < 4; ++i) pre[i].prepare ((int) (al[i] * rate / 48000.0));
        env = 0; delayNow = -1; for (auto& t : tone) t.reset(); for (auto& t : dlp) t.reset(); for (auto& t : hp) t.setRate (rate);
        sizeNow = -1; for (auto* r : { &sat, &dist, &chM, &dlM, &rvM, &wid }) r->snap (0);
        ax.fill (0);
    }
    void update (const Values& p, float bpm, float seconds, int n)
    {
        const float invN = 1.0f / (float) n;
        auto on = [&] (int sw, int v) { return p[(size_t) sw] > 0.5f ? p[(size_t) v] : 0.0f; };
        const float slow = invN * std::min (1.0f, seconds * 50.0f);
        sat.to (on (P::FxSatOn, P::FxSat), slow); dist.to (on (P::FxDistOn, P::FxDist), slow); chM.to (on (P::FxChorusOn, P::FxChorusMix), slow);
        dlM.to (on (P::FxDelayOn, P::FxDelayMix), slow); rvM.to (on (P::FxReverbOn, P::FxReverbMix), slow); wid.to ((p[P::FxWidthOn] > 0.5f ? p[P::FxWidth] : 1.0f) - 1.0f, slow);
        for (auto& t : tone) t.setCutoff (700.0f * std::pow (22.0f, p[P::FxDistTone]), sr);
        choInc = p[P::FxChorusRate] / sr; choD = p[P::FxChorusDepth] * 0.006f * sr;
        float t = divisionBeats ((int) p[P::FxDelayDiv]) * 60.0f / bpm; while (t > 4.0f) t *= 0.5f;
        if (delayNow < 0) delayNow = t * sr;
        delayNow += (t * sr - delayNow) * (1.0f - std::exp (-seconds / 0.1f)); dTime.to (delayNow, invN); if (dTime.v < 1) dTime.snap (delayNow);
        dFb = p[P::FxDelayFb]; for (auto& d : dlp) d.setCutoff (4500, sr);
        const float target = 0.6f + 1.4f * p[P::FxReverbSize];
        if (sizeNow < 0) sizeNow = target;
        sizeNow += (target - sizeNow) * (1.0f - std::exp (-seconds / 0.3f)); size.to (sizeNow, invN); if (size.v <= 0) size.snap (sizeNow);
        const float rt = 0.4f * std::pow (40.0f, p[P::FxReverbSize]);                               // 0.4 s .. 16 s
        for (size_t i = 0; i < 8; ++i) { gain[i] = std::pow (10.0f, -3.0f * base[i] * sizeNow / (rt * sr)); damp[i].setCutoff (16000.0f * std::pow (0.08f, p[P::FxReverbDamp]), sr); }
        limOn = p[P::FxLimitOn] > 0.5f; ceil = dbToGain (p[P::FxCeiling]); rel = 1.0f - std::exp (-1.0f / (0.12f * sr));
    }
    void tick (float& l, float& r)
    {
        const float s = sat.next(), d = dist.next(), cm = chM.next(), dm = dlM.next(), rm = rvM.next(), w = wid.next() + 1.0f;
        if (s > 1.0e-4f) { l = shape (l, s, 0, 1.0f + 4.0f * s, 0.12f); r = shape (r, s, 1, 1.0f + 4.0f * s, 0.12f); }
        if (d > 1.0e-4f) { l = lerp (l, tone[0].lp (shape (l, 1, 2, 2.0f + 40.0f * d * d, 0.0f)) * 0.7f, std::min (1.0f, d * 3)); r = lerp (r, tone[1].lp (shape (r, 1, 3, 2.0f + 40.0f * d * d, 0.0f)) * 0.7f, std::min (1.0f, d * 3)); }
        cho[0].write (l); cho[1].write (r); choPh = frac (choPh + choInc);
        if (cm > 1.0e-4f)
        {
            const float b = 0.009f * sr;
            const float a1 = cho[0].read (b + choD * sin2pi (choPh)), a2 = cho[1].read (b + choD * sin2pi (choPh + 0.33f)), a3 = 0.5f * (cho[0].read (b * 1.4f + choD * sin2pi (choPh + 0.66f)) + cho[1].read (b * 1.4f + choD * sin2pi (choPh + 0.66f)));
            l = l * (1 - 0.4f * cm) + cm * (0.7f * a1 + 0.35f * a3); r = r * (1 - 0.4f * cm) + cm * (0.7f * a2 - 0.35f * a3);
        }
        const float dt = dTime.next(), dl = del[0].read (dt), dr = del[1].read (dt);
        del[0].write (softClip (dlp[0].lp (0.5f * (l + r) + dr * dFb) * 0.5f) * 2.0f); del[1].write (softClip (dlp[1].lp (dl * std::max (dFb, 0.6f)) * 0.5f) * 2.0f);   // ping-pong
        l += dl * dm; r += dr * dm;
        if (rm > 1.0e-4f || rvOut > 1.0e-5f)
        {
            float a = pre[1].tick (pre[0].tick (l, 0.7f), 0.6f), b = pre[3].tick (pre[2].tick (r, 0.7f), 0.6f);
            std::array<float, 8> x; float sum = 0; const float sz = size.next(); mod = frac (mod + 0.6f / sr);
            for (size_t i = 0; i < 8; ++i) { x[i] = damp[i].lp (fdn[i].read (base[i] * sz + 6.0f * sin2pi (mod + 0.125f * (float) i))) * gain[i]; sum += x[i]; }
            sum *= 0.25f;
            for (size_t i = 0; i < 8; ++i) fdn[i].write (x[i] - sum + ((i & 1) ? b : a) * 0.35f);     // Householder feedback matrix: lossless mixing
            const float wl = hp[0] (x[0] - x[2] + x[4] - x[6] + 0.5f * (x[1] - x[5])), wr = hp[1] (x[1] - x[3] + x[5] - x[7] + 0.5f * (x[2] - x[6]));
            rvOut = std::abs (wl) + std::abs (wr);
            l = l * (1 - 0.5f * rm) + wl * rm; r = r * (1 - 0.5f * rm) + wr * rm;
        }
        const float mid = 0.5f * (l + r), side = 0.5f * (l - r) * w; l = mid + side; r = mid - side;
    }
    void limit (float& l, float& r)
    {
        if (! std::isfinite (l + r)) { l = r = 0; env = 0; }
        if (! limOn) { l = std::clamp (l, -8.0f, 8.0f); r = std::clamp (r, -8.0f, 8.0f); return; }
        const float pk = std::max (std::abs (l), std::abs (r)) / ceil;
        env = pk > env ? env + (pk - env) * 0.35f : env + (pk - env) * rel;
        const float g = env > 1.0f ? 1.0f / env : 1.0f;
        gr = g; l = knee (l * g / ceil) * ceil; r = knee (r * g / ceil) * ceil;
    }
    float gr = 1;
private:
    // transparent below 0.8, never above 1
    static float knee (float x) { const float a = std::abs (x); if (a <= 0.8f) return x; return std::copysign (0.8f + 0.2f * softClip ((a - 0.8f) * 5.0f), x); }
    static float lncosh (float x) { const float a = std::abs (x); return a + std::log1p (std::exp (-2.0f * a)) - 0.693147f; }
    float shape (float x, float mix, size_t c, float g, float bias)                                 // tanh with antiderivative anti-aliasing
    {
        const float u = x * g + bias, u0 = ax[c], dx = u - u0; ax[c] = u;
        const float y = std::abs (dx) > 2.0e-3f ? (lncosh (u) - lncosh (u0)) / dx : std::tanh (0.5f * (u + u0));
        const float comp = 1.0f / std::pow (g, bias > 0 ? 0.75f : 0.35f);
        return lerp (x, (y - std::tanh (bias)) * comp, mix);
    }
    float sr = 48000, choPh = 0, choInc = 0, choD = 0, delayNow = -1, dFb = 0, sizeNow = -1, mod = 0, ceil = 1, rel = 0, env = 0, rvOut = 0; bool limOn = true;
    std::array<DelayLine, 2> cho, del; std::array<DelayLine, 8> fdn; std::array<OnePole, 8> damp; std::array<float, 8> base {}, gain {};
    std::array<Allpass, 4> pre; std::array<OnePole, 2> tone, dlp; std::array<DcBlock, 2> hp; std::array<float, 4> ax {};
    Ramp sat, dist, chM, dlM, rvM, wid, dTime, size;
};
}
