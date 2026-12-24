#pragma once
#include "PatchIO.h"
#include "FactoryPresets.h"

namespace strega
{
// Factory presets live inside the binary and can not be written to. User presets are files, one folder per category.
class PresetManager
{
public:
    struct Entry { juce::String name, category; int factoryIndex = -1; juce::File file; bool favourite = false; bool isFactory() const { return factoryIndex >= 0; } juce::String key() const { return isFactory() ? "factory:" + name : "user:" + category + "/" + name; } };

    explicit PresetManager (juce::File root = defaultFolder());
    static juce::File defaultFolder();
    static constexpr const char* extension = ".stpreset";

    void refresh();
    const std::vector<Entry>& entries() const { return list; }
    std::optional<Patch> load (int index) const;
    int find (const juce::String& key) const;
    juce::StringArray userCategories() const;

    juce::Result save (Patch patch, const juce::String& name, const juce::String& category, bool overwrite);
    juce::Result rename (int index, const juce::String& newName);
    juce::Result move (int index, const juce::String& newCategory);
    juce::Result remove (int index);                                        // goes to the system trash
    juce::Result importFile (const juce::File&);                            // one preset, or a .zip library backup
    juce::Result exportTo (int index, const juce::File&) const;
    juce::Result backup (const juce::File& zip) const;
    void setFavourite (int index, bool);
    juce::File folder() const { return root; }
private:
    juce::File fileFor (const juce::String& name, const juce::String& category) const;
    juce::File root; std::vector<Entry> list; juce::StringArray favourites;
};
}
