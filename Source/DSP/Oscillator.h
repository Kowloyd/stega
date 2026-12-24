#pragma once
#include "DspUtils.h"
#include "../Parameters/Parameters.h"

namespace strega
{
// Band-limited (four-point B-spline BLEP / polyBLAMP) oscillator with through-zero phase modulation.
class Oscillator
{
public:
    void reset (float ph = 0) { phase = ph; pmLast = 0; }

    // inc: cycles per sample, pm: phase modulation in cycles, pd: 0..1 phase distortion
    float tick (int wave, float shape, float inc, float pm, float pd)
    {
        phase += inc;
        phase -= fastFloor (phase);
        const float dt = std::clamp (std::abs (inc + pm - pmLast), 1.0e-6f, 0.49f);
        pmLast = pm;
        const float t = frac (phase + pm);
        switch (wave)
        {
            case WSine:   return sin2pi (bend (t, knee (shape, pd)));
            case WTri:    return tri (bend (t, knee (shape, pd)), dt);
            case WSaw:    return saw (bend (t, knee (shape, pd)), dt);
            case WSquare: return pulse (t, 0.5f, dt);
            case WPulse:  return pulse (t, 0.03f + 0.47f * shape, dt);
            case WMorph:
            {
                const float s = shape * 3.0f, tb = bend (t, knee (0.5f, pd));
                if (s < 1.0f) return lerp (sin2pi (tb), tri (tb, dt), s);
                if (s < 2.0f) return lerp (tri (tb, dt), saw (tb, dt), s - 1.0f);
                return lerp (saw (tb, dt), pulse (t, 0.5f, dt), s - 2.0f);
            }
            default:                                                      // resonant phase distortion
            {
                const float ratio = 1.0f + shape * 7.0f + pd * 8.0f;
                const float window = 1.0f - t;
                const float w = window * std::min (1.0f, t / std::max (0.02f, 2.0f * dt));   // smooth the reset
                return (1.0f - cos2pi (frac (t * ratio))) * w - 0.5f;
            }
        }
    }

private:
    static float knee (float shape, float pd) { return std::clamp (0.5f + (shape - 0.5f) * 0.92f - pd * 0.46f, 0.03f, 0.97f); }
    static float bend (float t, float k) { return t < k ? 0.5f * t / k : 0.5f + 0.5f * (t - k) / (1.0f - k); }
    // residual of a step smoothed by a cubic B-spline: four points wide, about 20 dB cleaner than the usual two-point polyBLEP
    static float half (float x) { return x < -1.0f ? (x + 2.0f) * (x + 2.0f) * (x + 2.0f) * (x + 2.0f) / 12.0f : 1.0f + x * (4.0f / 3.0f - x * x * (2.0f / 3.0f + 0.25f * x)); }
    static float blep (float t, float dt)
    {
        const float w = 2.0f * dt; float r = 0;
        if (t < w)        r -= half (-t / dt);
        if (t > 1.0f - w) r += half ((t - 1.0f) / dt);
        return r;
    }
    static float blamp (float t, float dt)
    {
        if (t < dt)        { t = t / dt - 1.0f; return -t * t * t / 3.0f; }
        if (t > 1.0f - dt) { t = (t - 1.0f) / dt + 1.0f; return t * t * t / 3.0f; }
        return 0.0f;
    }
    static float saw (float t, float dt) { return 2.0f * t - 1.0f - blep (t, dt); }
    static float tri (float t, float dt)
    {
        const float s = frac (t + 0.25f);                                 // starts at zero like the sine
        return 1.0f - 4.0f * std::abs (s - 0.5f) + 4.0f * dt * (blamp (s, dt) - blamp (frac (s + 0.5f), dt));
    }
    static float pulse (float t, float w, float dt)
    {
        return (t < w ? 1.0f : -1.0f) + blep (t, dt) - blep (frac (t - w), dt) - (2.0f * w - 1.0f);
    }
    float phase = 0, pmLast = 0;
};
}
