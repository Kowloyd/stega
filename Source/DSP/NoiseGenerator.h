#pragma once
#include "DspUtils.h"

namespace strega
{
// White noise with a tilt: 0 = dark rumble, 0.5 = pink-ish, 1 = bright.
class NoiseGenerator
{
public:
    void seed (uint32_t s) { rng.seed (s); }
    void setColor (float c, float sr) { col = c; low.setCutoff (60.0f * std::pow (200.0f, c), sr); }
    float tick()
    {
        const float w = rng.bi(), l = low.lp (w);
        return col < 0.5f ? l * (5.0f - 6.0f * col) : lerp (l * 2.0f, w - 0.5f * l, col * 2.0f - 1.0f);
    }
private:
    Rng rng; OnePole low; float col = 0.5f;
};
}
