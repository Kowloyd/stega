#pragma once
#include "Patch.h"
#include <string>

namespace strega
{
constexpr int kNumFactoryPresets = 200;
struct FactoryInfo { const char* name; int category; const char* recipe; };
const std::vector<std::string>& factoryCategories();
const std::vector<FactoryInfo>& factoryPresets();
Patch buildFactoryPreset (int index, std::string* errors = nullptr);       // errors: unknown tokens in the recipe (checked by the tests)
Patch buildFromRecipe (const std::string& recipe, std::string* errors = nullptr);
}
