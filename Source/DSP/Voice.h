#pragma once
#include "ToneEngine.h"
#include "Envelope.h"
#include "ModulationMatrix.h"

namespace strega
{
enum class NoteOrigin : uint8_t { Live, Sequencer };

struct GlobalContext                                         // read-only data shared by all voices during one tick
{
    const Values* values; const Values* norm; const ModulationMatrix* matrix; const SourceArray* sources;
    float seconds; int samples; float srOs; float bendSemis; float tune;
};

class Voice
{
public:
    void prepare (int index, double srOs) { idx = index; tone.seed ((uint32_t) index * 101 + 7); tone.setRate (srOs); rng.seed ((uint32_t) index + 900); kill(); }
    void kill() { for (auto& e : env) e.reset(); held = pedal = false; note = -1; ampL.snap (0); ampR.snap (0); }

    void start (int n, float vel, int64_t noteId, NoteOrigin o, float glideFrom, float unisonPos, int unisonCount, uint64_t now)
    {
        const bool silent = ! active();
        note = n; velocity = vel; id = noteId; origin = o; age = now; held = true; pedal = false; uniPos = unisonPos; uniCount = unisonCount; pressure = 0;
        noteRandom = rng.bi();
        pitch = glideFrom >= 0 ? glideFrom : (float) n;
        if (silent) { tone.start(); ampL.snap (0); ampR.snap (0); }
        for (auto& e : env) e.gateOn();
    }
    void change (int n, float vel, int64_t noteId, uint64_t now, bool retrigger)          // mono legato and sequencer slide
    {
        note = n; velocity = vel; id = noteId; age = now; held = true; pedal = false;
        if (retrigger) for (auto& e : env) e.gateOn();
    }
    void release() { held = pedal = false; for (auto& e : env) e.gateOff(); }

    bool active() const { return env[0].active(); }

    void update (const GlobalContext& c, float glideSeconds)
    {
        std::memcpy (v.data() + P::Osc1, c.values->data() + P::Osc1, sizeof (float) * (size_t) (P::DroneLevel - P::Osc1));

        for (int e = 0; e < kNumEnvs; ++e)
        {
            const float* q = v.data() + P::Env1 + e * P::EnvStride;
            env[(size_t) e].advance (c.seconds, q[P::EnvA], q[P::EnvD], q[P::EnvS], q[P::EnvR]);
        }
        if (glideSeconds < 0.001f) pitch = (float) note;
        else pitch += ((float) note - pitch) * (1.0f - std::exp (-c.seconds * 4.0f / glideSeconds));

        src = *c.sources;
        for (int e = 0; e < kNumEnvs; ++e) src[(size_t) (SrcEnv1 + e)] = env[(size_t) e].value();
        src[SrcVelocity] = velocity; src[SrcKey] = std::clamp ((pitch - 60.0f) / 48.0f, -1.0f, 1.0f);
        src[SrcAftertouch] = std::max (src[SrcAftertouch], pressure); src[SrcNoteRandom] = noteRandom; src[SrcOsc3] = tone.osc3();
        c.matrix->runVoice (src, [&] (int p, float sum) { v[(size_t) p] = params()[(size_t) p].fromNorm ((*c.norm)[(size_t) p] + sum); });

        const float uni = uniPos * (*c.values)[P::UniDetune] * 0.01f;
        const float hz = c.tune * std::exp2 ((pitch + uni + c.bendSemis - 69.0f) / 12.0f);
        tone.update (v.data(), std::min (hz, 16000.0f), env[1].value(), (pitch - 60.0f) / 12.0f, velocity, c.seconds, c.samples, c.srOs);

        const float sens = (*c.values)[P::VelSens], vg = 1.0f - sens + sens * velocity * velocity;
        const float g = 0.42f * env[0].value() * vg * v[P::ToneLevel] * v[P::ToneLevel] / std::sqrt ((float) std::max (1, uniCount));
        static constexpr float place[] { -0.2f, 0.35f, -0.6f, 0.75f, 0.1f, -0.85f, 0.55f, -0.4f, 0.9f, -0.05f, 0.25f, -0.7f, 0.65f, -0.3f, 0.45f, -0.95f };
        const float pan = std::clamp (v[P::VoicePan] + (uniCount > 1 ? uniPos * (*c.values)[P::UniSpread] : place[idx & 15] * (*c.values)[P::StereoSpread]), -1.0f, 1.0f);
        const float invN = 1.0f / (float) c.samples;
        ampL.to (g * cos2pi ((pan + 1.0f) * 0.125f) * 1.414f, invN);
        ampR.to (g * sin2pi ((pan + 1.0f) * 0.125f) * 1.414f, invN);
    }
    void render (float* l, float* r, const float* ext, int n)
    {
        for (int i = 0; i < n; ++i) { const float y = tone.tick (ext[i]); l[i] += y * ampL.next(); r[i] += y * ampR.next(); }
    }

    int note = -1; float velocity = 0, pressure = 0, pitch = 60, uniPos = 0, noteRandom = 0; int uniCount = 1;
    int64_t id = 0; uint64_t age = 0; NoteOrigin origin = NoteOrigin::Live; bool held = false, pedal = false;
    SourceArray src {};
    std::array<Envelope, kNumEnvs> env;
private:
    int idx = 0; ToneEngine tone; Rng rng; Ramp ampL, ampR;
    std::array<float, P::DroneLevel> v {};
};
}
