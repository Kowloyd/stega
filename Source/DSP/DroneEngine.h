#pragma once
#include "Oscillator.h"
#include "RandomGenerator.h"
#include "FilterEngine.h"
#include "ModulationMatrix.h"

namespace strega
{
// Four free-standing generators with their own oscillators, filters and level fades. No link to the keyboard voices.
class DroneEngine
{
public:
    void prepare()
    {
        for (int i = 0; i < kNumDrones; ++i) { d[(size_t) i] = {}; d[(size_t) i].wander.seed ((uint32_t) (i * 57 + 3)); d[(size_t) i].car.reset (0.13f * (float) i); }
    }
    bool isActive (int i) const { return d[(size_t) i].amp.v > 1.0e-5f; }

    void render (const Values& p, const SourceArray& src, float tune, float seconds, int n, float srOs, float* tl, float* tr, float* dl, float* dr)
    {
        const float invN = 1.0f / (float) n, master = p[P::DroneLevel] * p[P::DroneLevel];
        const float g = Svf::gain (p[P::DroneCut], srOs);
        for (int i = 0; i < kNumDrones; ++i)
        {
            auto& x = d[(size_t) i];
            const float* q = p.data() + P::Drone1 + i * P::DroneStride;
            const bool on = q[P::DrOn] > 0.5f;
            if (! on && x.amp.v < 1.0e-5f) { x.fade = 0; x.amp.snap (0); continue; }
            x.fade += ((on ? 1.0f : 0.0f) - x.fade) * (1.0f - std::exp (-seconds / 0.25f));       // slow fades, no clicks
            if (! on && x.fade < 1.0e-4f) x.fade = 0;

            float hz = q[P::DrPitchMode] > 0.5f ? q[P::DrFreq] : tune * std::exp2 ((q[P::DrNote] + 24.0f - 69.0f) / 12.0f);
            const float mod = src[(size_t) q[P::DrModSrc]] * q[P::DrModAmt];
            const float semis = (q[P::DrOct] - 3.0f) * 12.0f + q[P::DrFine] * 0.01f + mod * 12.0f + x.wander.advance (seconds, 0.17f) * 0.05f;
            hz = std::clamp (hz * std::exp2 (semis / 12.0f), 1.0f, 12000.0f);
            x.inc.to (hz / srOs, invN); if (x.inc.v <= 0) x.inc.snap (hz / srOs);
            x.fm.to (q[P::DrFm] * 1.2f, invN); x.shape.to (q[P::DrShape], invN); x.g.to (g, invN);
            const float a = x.fade * q[P::DrLevel] * q[P::DrLevel] * master * 0.5f;
            x.amp.to (a, invN); x.pan.to (q[P::DrPan], invN);
            const int wave = (int) q[P::DrWave], route = (int) q[P::DrRoute];
            const float toTime = route == 1 ? 0.0f : 1.0f, toDirect = route == 0 ? 0.0f : (route == 2 ? 0.7f : 1.0f);
            x.st.to (toTime, invN); x.sd.to (toDirect, invN);
            for (int k = 0; k < n; ++k)
            {
                const float inc = x.inc.next(), sh = x.shape.next();
                const float m = x.modu.tick (WSine, 0.5f, inc * 1.5f, 0, 0);                      // a fifth above: stays consonant at low index
                float y = x.car.tick (wave, 0.5f + 0.45f * (wave == WMorph || wave == WPulse || wave == WPhase ? sh * 2.0f - 1.0f : 0.0f), inc, x.fm.next() * m, 0);
                if (sh > 0) y = lerp (y, sin2pi (0.25f * (1.0f + 6.0f * sh) * y), std::min (1.0f, sh * 3.0f));
                x.f.tick (y, x.g.next(), 1.2f);
                y = x.f.low * x.amp.next();
                const float pn = x.pan.next(), l = y * (1.0f - std::max (0.0f, pn)), r = y * (1.0f + std::min (0.0f, pn));
                const float st = x.st.next(), sd = x.sd.next();
                tl[k] += l * st; tr[k] += r * st; dl[k] += l * sd; dr[k] += r * sd;
            }
        }
    }
private:
    struct Gen { Oscillator car, modu; Svf f; SmoothRandom wander; Ramp inc, fm, shape, g, amp, pan, st, sd; float fade = 0; };
    std::array<Gen, kNumDrones> d;
};
}
