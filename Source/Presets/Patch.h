#pragma once
#include "../Parameters/Parameters.h"
#include "../Sequencer/PatternManager.h"

namespace strega
{
// Everything that makes up one sound
struct Patch
{
    std::string name = "Init", category = "User";
    Values values = defaultValues();
    PatternBank patterns {};
};

// Parameters a preset must never touch: they belong to the listener or to the randomizer panel.
inline bool isPerformanceOnly (int p) { return p == P::MasterVol || p == P::MasterTune || p == P::RndMode || p == P::RndIntensity || p == P::SeqRec || p == P::ClockSource; }

// Musical pattern generator, shared by the factory library and the sequencer's Random button
Pattern makePattern (uint32_t seed, int scale, float density, int length, int root = 48, int span = 14);
const std::vector<std::string>& scaleNames();
}
