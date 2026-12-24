#include "Patch.h"
#include "../DSP/DspUtils.h"

namespace strega
{
const std::vector<std::string>& scaleNames()
{
    static const std::vector<std::string> s { "Minor", "Dorian", "Phrygian", "Lydian", "Pentatonic", "Hirajoshi", "Whole Tone", "Octatonic", "Chromatic", "Fifths" };
    return s;
}
Pattern makePattern (uint32_t seed, int scale, float density, int length, int root, int span)
{
    static const std::vector<std::vector<int>> scales { { 0,2,3,5,7,8,10 }, { 0,2,3,5,7,9,10 }, { 0,1,3,5,7,8,10 }, { 0,2,4,6,7,9,11 }, { 0,3,5,7,10 }, { 0,2,3,7,8 }, { 0,2,4,6,8,10 }, { 0,1,3,4,6,7,9,10 }, { 0,1,2,3,4,5,6,7,8,9,10,11 }, { 0,7 } };
    Rng r; r.seed (seed); Pattern p; const auto& sc = scales[(size_t) std::clamp (scale, 0, 9)]; const int m = (int) sc.size();
    const int degrees = std::max (2, span * m / 12); int deg = 0;
    // a short motif that repeats with variations sounds composed; pure random notes do not
    const int motif = length % 6 == 0 ? 6 : (r.uni() < 0.3f ? 3 : (r.uni() < 0.5f ? 8 : 4));
    for (int i = 0; i < kMaxSteps; ++i)
    {
        Step s;
        if (i >= motif && r.uni() < 0.62f) s = p.steps[(size_t) (i - motif)];
        else
        {
            deg += r.uni() < 0.7f ? r.range (5) - 2 : r.range (9) - 4; if (deg < 0) deg = -deg; if (deg > degrees) deg = 2 * degrees - deg; if (i % 16 == 0) deg = 0; deg = std::clamp (deg, 0, degrees);
            const bool strong = i % 4 == 0;
            s.note = root + sc[(size_t) (deg % m)] + 12 * (deg / m); s.on = strong ? r.uni() < density + 0.35f : r.uni() < density;
            s.vel = strong ? 100 + r.range (20) : 60 + r.range (45); s.gate = 25 + r.range (70); s.prob = r.uni() < 0.2f ? 60 + r.range (30) : 100;
            s.ratchet = r.uni() < 0.09f ? 2 + r.range (2) : 1; s.slide = r.uni() < 0.1f; s.tie = ! strong && s.on && r.uni() < 0.08f;
        }
        s.mod = std::round (r.bi() * 100.0f) * 0.01f; p.steps[(size_t) i] = s;
    }
    if (! p.steps[0].on) p.steps[0].on = true;
    p.steps[0].tie = p.steps[0].slide = false; p.steps[0].prob = 100;
    for (size_t l = 0; l < 4; ++l)
    {
        const int kind = r.range (4); float a = r.bi();
        for (int i = 0; i < kMaxSteps; ++i)
        {
            float v = 0;
            switch (kind) { case 0: v = r.bi(); break; case 1: v = sin2pi ((float) i / (float) length * (float) (1 + (int) (seed % 3))); break; case 2: v = 1.0f - 2.0f * (float) (i % 4) / 3.0f; break; default: a = std::clamp (a + r.bi() * 0.6f, -1.0f, 1.0f); v = a; }
            p.lanes[l][(size_t) i] = std::round (v * 100.0f) * 0.01f;
        }
    }
    return p;
}
}
