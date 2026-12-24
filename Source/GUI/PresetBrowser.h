#pragma once
#include "Widgets.h"
namespace strega::ui
{
class PresetBrowser : public Panel
{
public:
    explicit PresetBrowser (StregaProcessor&); void paint (juce::Graphics&) override; void resized() override; void visibilityChanged() override; bool keyPressed (const juce::KeyPress&) override;
    void rebuild(); void beginSave (bool as); std::function<void()> onClose;
private:
    struct Groups : juce::ListBoxModel { PresetBrowser& b; explicit Groups (PresetBrowser& x) : b (x) {} int getNumRows() override { return (int) b.groupNames.size(); } void paintListBoxItem (int, juce::Graphics&, int, int, bool) override; void selectedRowsChanged (int) override { b.filter(); } };
    struct Presets : juce::ListBoxModel { PresetBrowser& b; explicit Presets (PresetBrowser& x) : b (x) {} int getNumRows() override { return (int) b.shown.size(); } void paintListBoxItem (int, juce::Graphics&, int, int, bool) override; void listBoxItemClicked (int, const juce::MouseEvent&) override; void returnKeyPressed (int r) override { b.pick (r); } };
    void filter(); void pick (int row); int selected() const; void report (const juce::Result&, const juce::String& ok); void updateButtons(); static juce::Rectangle<float> heart (int w, int h) { return { (float) w - 30, (float) h * 0.5f - 5, 10, 10 }; }
    struct Group { juce::String name; int kind; int count; };   // kind: 0 heading, 1 all, 2 favourites, 3 factory category, 4 user category
    std::vector<Group> groupNames; std::vector<int> shown; Groups groupModel { *this }; Presets presetModel { *this }; juce::ListBox groups, list; juce::TextEditor search, name, category; TextButton &close, &save, &rename, &move, &remove, &import, &exportOne, &backup, &openFolder; juce::String message; bool bad = false, confirmReplace = false, confirmDelete = false; std::unique_ptr<juce::FileChooser> chooser;
};
}
