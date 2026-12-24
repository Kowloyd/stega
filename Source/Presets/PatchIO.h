#pragma once
#include <juce_core/juce_core.h>
#include "Patch.h"

namespace strega
{
// Text format for presets and for the DAW state. Parameters are stored by id and choices by name, so files survive
// future versions that add, remove or reorder parameters.
juce::var patchToVar (const Patch&, bool includePerformance);
bool patchFromVar (const juce::var&, Patch&, bool includePerformance);
bool savePatch (const Patch&, const juce::File&);
bool loadPatch (const juce::File&, Patch&);
juce::String formatValue (int param, float value);
float parseValue (int param, const juce::String& text);
}
