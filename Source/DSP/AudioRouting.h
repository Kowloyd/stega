#pragma once
#include "TimeExperiment.h"
#include "AgitationEngine.h"

namespace strega
{
// Serial, parallel and feedback wiring of the three modules. Every path is always computed from the same wet signal and
// the modes are cross-faded, so switching never clicks. The feedback path is one sample long, bounded and DC-free.
class AudioRouting
{
public:
    void prepare (double rate) { for (auto& d : dc) d.setRate (rate); fbL = fbR = 0; smooth = (float) rate; }
    void update (const Values& p, float seconds, int n)
    {
        const float invN = 1.0f / (float) n, sl = invN * std::min (1.0f, seconds * 60.0f);
        const int mode = (int) p[P::RouteMode];
        const bool time = p[P::TimeOn] > 0.5f;
        tone.to (p[P::ToneOn] > 0.5f ? 1.0f : 0.0f, sl); serial.to (mode == 1 ? 0.0f : 1.0f, sl);
        send.to (p[P::TimeSend], invN); dsend.to (p[P::DroneSend], invN);
        const bool additive = (int) p[P::TimeMode] == 1 || (int) p[P::TimeMode] == 3;
        wet.to (time ? p[P::TimeMix] : 0.0f, sl); dry.to (time && ! additive ? 1.0f - p[P::TimeMix] * p[P::TimeMix] : 1.0f, sl);
        ret.to (time ? p[P::TimeReturn] * 1.25f : 0.0f, sl);
        ag.to (p[P::AgitOn] > 0.5f ? p[P::AgLevel] * 1.25f : 1.0f, sl); blend.to (p[P::ParallelMix], invN); width.to (p[P::RouteWidth], invN);
        fb.to (mode == 2 ? p[P::RouteFb] * 0.95f : 0.0f, sl); fbTone.to (mode == 2 ? p[P::RouteFbTone] * p[P::RouteFb] : 0.0f, sl);
    }
    // t: tone bus, a: drones feeding Time, d: drones going straight out. Returns the value fed back into the voices.
    float tick (float tl, float tr, float al, float ar, float dl, float dr, TimeExperiment& time, AgitationEngine& agit, float& outL, float& outR)
    {
        const float on = tone.next(), sd = send.next(), ds = dsend.next(), f = fb.next(), s = serial.next(), w = wet.next(), dy = dry.next(), rt = ret.next(), pb = blend.next(), wd = width.next(), al2 = ag.next();
        tl *= on; tr *= on;
        float wl = tl * sd + al * ds + fbL * f, wr = tr * sd + ar * ds + fbR * f;
        time.tick (wl, wr);
        const float srcL = tl + al, srcR = tr + ar;
        float xl = lerp (wl * rt, srcL * dy + wl * w * rt, s), xr = lerp (wr * rt, srcR * dy + wr * w * rt, s);
        agit.tick (xl, xr); xl *= al2; xr *= al2;
        fbL = dc[0] (softClip (xl)); fbR = dc[1] (softClip (xr));
        xl += srcL * (1.0f - s) + tl * pb + dl; xr += srcR * (1.0f - s) + tr * pb + dr;
        const float m = 0.5f * (xl + xr), sidev = 0.5f * (xl - xr) * wd; outL = m + sidev; outR = m - sidev;
        return 0.5f * (fbL + fbR) * fbTone.next();
    }
private:
    Ramp tone, serial, send, dsend, wet, dry, ret, ag, blend, width, fb, fbTone;
    std::array<DcBlock, 2> dc; float fbL = 0, fbR = 0, smooth = 0;
};
}
