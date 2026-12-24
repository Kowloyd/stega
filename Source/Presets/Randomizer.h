#pragma once
#include "Patch.h"
#include <bitset>
#include <deque>

namespace strega
{
enum class RandomMode { Full, Tone, Time, Agitation, Drone, Subtle, Musical, Extreme };

struct RandomLocks
{
    std::bitset<P::Count> params;
    std::array<bool, 10> modules {};                          // indexed by Module
    bool locked (int p) const { return params[(size_t) p] || modules[(size_t) strega::params()[(size_t) p].module]; }
};

// Same input values + seed + mode + intensity always give the same result.
Values randomize (const Values& current, RandomMode mode, int intensity, uint32_t seed, const RandomLocks& locks);
}
