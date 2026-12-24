#pragma once
#include "DspUtils.h"

namespace strega
{
// Exponential ADSR, evaluated once per control tick with the exact elapsed time.
class Envelope
{
public:
    enum Stage { Idle, Attack, Decay, Release };
    void reset() { stage = Idle; level = 0; }
    void gateOn()  { stage = Attack; }                       // restarts from the current level: no click on a stolen voice
    void gateOff() { if (stage != Idle) stage = Release; }
    bool active() const { return stage != Idle; }
    Stage getStage() const { return stage; }
    float value() const { return level; }

    float advance (float seconds, float a, float d, float s, float r)
    {
        switch (stage)
        {
            case Idle: break;
            case Attack:
            {
                // aims at 1.3 so that the time constant reaches 1.0 after exactly `a` seconds from zero
                const float k = 1.0f - std::exp (-seconds * 1.4663f / a);
                level += (1.3f - level) * k;
                if (level >= 1.0f) { level = 1.0f; stage = Decay; }
                break;
            }
            case Decay:   level += (s - level) * (1.0f - std::exp (-seconds * 4.6f / d)); break;
            case Release:
                level += (0.0f - level) * (1.0f - std::exp (-seconds * 4.6f / r));
                if (level < 1.0e-4f) { level = 0; stage = Idle; }
                break;
        }
        return level;
    }
private:
    Stage stage = Idle;
    float level = 0;
};
}
