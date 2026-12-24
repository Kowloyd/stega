#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace strega::ui
{
namespace col
{
const juce::Colour ground { 0xff121314 }, panel { 0xff1a1c1d }, well { 0xff101112 }, raised { 0xff25282a }, line { 0xff303437 }, lineSoft { 0xff25282a };
const juce::Colour text { 0xffe6dfd2 }, dim { 0xff989388 }, faint { 0xff66645e }, gold { 0xffcfa75a }, goldDim { 0xff6e5a34 }, terra { 0xffcf6540 }, terraDim { 0xff6b3725 };
}
enum class Weight { Regular, Medium, SemiBold };
juce::Font font (float height, Weight w = Weight::Regular);
juce::Font caps (float height, float tracking = 0.09f);

void drawPanel (juce::Graphics&, juce::Rectangle<float>);
void drawWell (juce::Graphics&, juce::Rectangle<float>, float radius = 3.0f);
juce::Image makeWood (int length, int thickness, juce::uint32 seed);            // grain runs along the length

class Look : public juce::LookAndFeel_V4
{
public:
    Look();
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;
    void drawPopupMenuBackground (juce::Graphics&, int, int) override;
    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>&, bool, bool, bool, bool, bool, const juce::String&, const juce::String&, const juce::Drawable*, const juce::Colour*) override;
    juce::Font getPopupMenuFont() override { return font (14.0f); }
    void drawTooltip (juce::Graphics&, const juce::String&, int, int) override;
    juce::Rectangle<int> getTooltipBounds (const juce::String&, juce::Point<int>, juce::Rectangle<int>) override;
    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int, int, int, int, bool, int, int, bool, bool) override;
    int getDefaultScrollbarWidth() override { return 9; }
};
}
