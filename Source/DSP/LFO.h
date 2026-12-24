#pragma once
#include "DspUtils.h"

namespace strega
{
class LFO
{
public:
    void seed (uint32_t s) { rng.seed (s); a = rng.bi(); b = rng.bi(); }
    void retrigger() { phase = 0; a = b; b = rng.bi(); }

    float advance (float seconds, float hz, float phaseOffset, int wave, float shape)
    {
        phase += seconds * hz;
        if (phase >= 1.0f) { phase -= std::floor (phase); a = b; b = rng.bi(); }
        const float p = frac (phase + phaseOffset);
        switch (wave)
        {
            case 0: return sin2pi (p);
            case 1: return 1.0f - 4.0f * std::abs (frac (p + 0.25f) - 0.5f);
            case 2: return 2.0f * p - 1.0f;
            case 3: return 1.0f - 2.0f * p;
            case 4: return p < 0.5f ? 1.0f : -1.0f;
            case 5: return p < 0.05f + 0.9f * shape ? 1.0f : -1.0f;
            case 6: { const float s = phase * phase * (3.0f - 2.0f * phase); return lerp (a, b, s); }
            case 7: return a;
            case 8: return sin2pi (p + shape * 0.6f * sin2pi (2.0f * p));                        // Math A: self-warped sine
            default: return sin2pi (p) * (1.0f - shape) + shape * sin2pi (3.0f * p) * sin2pi (5.0f * p + 0.1f); // Math B
        }
    }
private:
    float phase = 0, a = 0, b = 0;
    Rng rng;
};
}
