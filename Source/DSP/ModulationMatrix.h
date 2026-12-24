#pragma once
#include "DspUtils.h"
#include "../Parameters/Parameters.h"

namespace strega
{
using SourceArray = std::array<float, kNumSources>;

// Which sources swing around zero (the rest are 0..1). Needed for the polarity switch.
inline bool isBipolar (int s)
{
    switch (s) { case SrcEnv1: case SrcEnv2: case SrcEnv3: case SrcEnv4: case SrcVelocity: case SrcAftertouch: case SrcModWheel:
                 case SrcFollower: case SrcExpression: return false; default: return true; }
}

// The routing is compiled once per block into a short list of active connections, grouped by destination.
class ModulationMatrix
{
public:
    static constexpr int kMax = kNumSlots + kNumLanes;
    struct Connection { int src, dst, via, pol; float amt, offset; };

    void compile (const Values& p)
    {
        nVoice = nGlobal = 0;
        const float depth = p[P::AgitOn] > 0.5f ? p[P::Agitate] : 0.0f;
        auto add = [&] (int src, int dstChoice, int via, int pol, float amt, float offset)
        {
            const auto& dests = modDests();
            if (src <= 0 || dstChoice <= 0 || dstChoice >= (int) dests.size() || (amt == 0.0f && offset == 0.0f)) return;
            const int dst = dests[(size_t) dstChoice];
            const bool voice = params()[(size_t) dst].scope == Scope::Voice;
            auto& list = voice ? voiceC : globalC; auto& n = voice ? nVoice : nGlobal;
            list[(size_t) n++] = { src, dst, via, pol, amt * depth, offset * depth };
        };
        for (int s = 0; s < kNumSlots; ++s)
        {
            const float* q = p.data() + P::Slot1 + s * P::SlotStride;
            if (q[P::SlOn] > 0.5f) add ((int) q[P::SlSrc], (int) q[P::SlDst], (int) q[P::SlVia], (int) q[P::SlPol], q[P::SlAmt], q[P::SlOffset]);
        }
        for (int l = 0; l < kNumLanes; ++l)
        {
            const float* q = p.data() + P::Lane1 + l * P::LaneStride;
            if (q[P::LaOn] > 0.5f) add (SrcLane1 + l, (int) q[P::LaDest], 0, 0, 1.0f, 0.0f);   // lane depth is applied in the source
        }
        auto byDst = [] (const Connection& a, const Connection& b) { return a.dst < b.dst; };
        std::sort (voiceC.begin(), voiceC.begin() + nVoice, byDst);
        std::sort (globalC.begin(), globalC.begin() + nGlobal, byDst);
    }

    // Calls set (paramIndex, sum) once per modulated destination. Amounts live in the normalised 0..1 domain.
    template <typename Fn> void runVoice  (const SourceArray& s, Fn&& set) const { run (voiceC, nVoice, s, set); }
    template <typename Fn> void runGlobal (const SourceArray& s, Fn&& set) const { run (globalC, nGlobal, s, set); }
    int voiceCount() const { return nVoice; }
    int globalCount() const { return nGlobal; }

private:
    using List = std::array<Connection, kMax>;
    template <typename Fn> static void run (const List& c, int n, const SourceArray& s, Fn& set)
    {
        for (int i = 0; i < n;)
        {
            const int dst = c[(size_t) i].dst; float sum = 0;
            for (; i < n && c[(size_t) i].dst == dst; ++i)
            {
                const auto& k = c[(size_t) i];
                float v = s[(size_t) k.src];
                const bool bi = isBipolar (k.src);
                if (k.pol == 1 && bi) v = v * 0.5f + 0.5f;
                else if (k.pol == 2 && ! bi) v = v * 2.0f - 1.0f;
                else if (k.pol == 3) v = -v;
                float scale = 1.0f;
                if (k.via > 0) { const float q = s[(size_t) k.via]; scale = isBipolar (k.via) ? q * 0.5f + 0.5f : q; }
                sum += (v * k.amt + k.offset) * scale;
            }
            set (dst, sum);
        }
    }
    List voiceC {}, globalC {};
    int nVoice = 0, nGlobal = 0;
};
}
