#include "Theme.h"
#include "../DSP/DspUtils.h"
#include <BinaryData.h>

namespace strega::ui
{
namespace
{
juce::Typeface::Ptr face (Weight w)
{
    static const juce::Typeface::Ptr f[] { juce::Typeface::createSystemTypefaceFor (BinaryData::FiraSansRegular_ttf, BinaryData::FiraSansRegular_ttfSize),
        juce::Typeface::createSystemTypefaceFor (BinaryData::FiraSansMedium_ttf, BinaryData::FiraSansMedium_ttfSize), juce::Typeface::createSystemTypefaceFor (BinaryData::FiraSansSemiBold_ttf, BinaryData::FiraSansSemiBold_ttfSize) };
    return f[(int) w];
}
float hash (int x, int y, juce::uint32 s) { auto h = (juce::uint32) x * 374761393u + (juce::uint32) y * 668265263u + s * 2246822519u; h = (h ^ (h >> 13)) * 1274126177u; return (float) ((h ^ (h >> 16)) & 0xffff) / 65535.0f; }
float noise (float x, float y, juce::uint32 s)
{
    const int xi = (int) std::floor (x), yi = (int) std::floor (y); float fx = x - (float) xi, fy = y - (float) yi; fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    return lerp (lerp (hash (xi, yi, s), hash (xi + 1, yi, s), fx), lerp (hash (xi, yi + 1, s), hash (xi + 1, yi + 1, s), fx), fy);
}
}
juce::Font font (float h, Weight w) { return juce::Font (juce::FontOptions (face (w)).withHeight (h)); }
juce::Font caps (float h, float t) { return font (h, Weight::Medium).withExtraKerningFactor (t); }

void drawPanel (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (col::panel); g.fillRoundedRectangle (r, 5.0f);
    g.setColour (juce::Colour (0xff2b2f31)); g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
}
void drawWell (juce::Graphics& g, juce::Rectangle<float> r, float rad)
{
    g.setColour (col::well); g.fillRoundedRectangle (r, rad); g.setColour (col::lineSoft); g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
}

juce::Image makeWood (int length, int thick, juce::uint32 seed)                                  // oiled walnut, computed once
{
    juce::Image img (juce::Image::RGB, length, thick, false); juce::Image::BitmapData d (img, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < thick; ++y)
        for (int x = 0; x < length; ++x)
        {
            const float u = (float) x / 56.0f, v = (float) y / 56.0f;                              // one unit = one inch-ish
            const float warp = noise (u * 0.22f, v * 0.9f, seed) * 1.5f + noise (u * 0.7f, v * 2.0f, seed + 1) * 0.35f;
            const float rings = 0.5f + 0.5f * std::sin ((v * 1.6f + warp) * 13.0f);
            const float fibre = noise (u * 1.6f, v * 46.0f, seed + 2), fine = noise (u * 5.0f, v * 90.0f, seed + 3);
            const float pore = juce::jmax (0.0f, noise (u * 3.2f, v * 62.0f, seed + 4) - 0.74f) * 3.2f, broad = noise (u * 0.13f, v * 0.5f, seed + 5);
            float t = 0.22f + 0.30f * std::pow (rings, 1.7f) + 0.24f * (fibre - 0.4f) + 0.10f * (fine - 0.5f) + 0.26f * (broad - 0.45f); t = juce::jlimit (0.0f, 1.0f, t); const float k = 1.0f - 0.55f * pore;
            d.setPixelColour (x, y, juce::Colour::fromFloatRGBA (lerp (0.145f, 0.53f, t) * k, lerp (0.078f, 0.315f, t) * k, lerp (0.045f, 0.175f, t) * k, 1.0f));
        }
    return img;
}

Look::Look()
{
    setColour (juce::PopupMenu::backgroundColourId, col::raised); setColour (juce::TextEditor::backgroundColourId, col::well); setColour (juce::TextEditor::textColourId, col::text);
    setColour (juce::TextEditor::outlineColourId, col::line); setColour (juce::TextEditor::focusedOutlineColourId, col::gold); setColour (juce::TextEditor::highlightColourId, col::goldDim); setColour (juce::TextEditor::highlightedTextColourId, col::text);
    setColour (juce::CaretComponent::caretColourId, col::gold); setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack); setColour (juce::ScrollBar::thumbColourId, col::line);
}
juce::Typeface::Ptr Look::getTypefaceForFont (const juce::Font& f) { return f.getTypefaceName() == juce::Font::getDefaultSansSerifFontName() ? face (f.isBold() ? Weight::SemiBold : Weight::Regular) : LookAndFeel_V4::getTypefaceForFont (f); }
void Look::drawPopupMenuBackground (juce::Graphics& g, int w, int h) { g.fillAll (col::raised); g.setColour (col::line); g.drawRect (0, 0, w, h); }
void Look::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& r, bool sep, bool active, bool hi, bool ticked, bool sub, const juce::String& t, const juce::String& key, const juce::Drawable*, const juce::Colour*)
{
    if (sep) { g.setColour (col::line); g.fillRect (r.reduced (10, 0).withSizeKeepingCentre (r.getWidth() - 20, 1)); return; }
    if (hi && active) { g.setColour (juce::Colour (0xff363a3d)); g.fillRect (r); }
    if (ticked) { g.setColour (col::gold); g.fillEllipse (juce::Rectangle<float> (5, 5).withCentre ({ (float) r.getX() + 12.0f, (float) r.getCentreY() })); }
    g.setColour (! active ? col::faint : (ticked ? col::gold : col::text)); g.setFont (font (14.0f)); auto a = r.withTrimmedLeft (24).withTrimmedRight (14); g.drawText (t, a, juce::Justification::centredLeft);
    if (key.isNotEmpty()) { g.setColour (col::dim); g.drawText (key, a, juce::Justification::centredRight); }
    if (sub) { juce::Path p; const float x = (float) r.getRight() - 12, y = (float) r.getCentreY(); p.startNewSubPath (x, y - 4); p.lineTo (x + 4, y); p.lineTo (x, y + 4); g.setColour (col::dim); g.strokePath (p, juce::PathStrokeType (1.4f)); }
}
juce::Rectangle<int> Look::getTooltipBounds (const juce::String& t, juce::Point<int> p, juce::Rectangle<int> area)
{
    juce::AttributedString s; s.append (t, font (13.5f), col::text); juce::TextLayout l; l.createLayout (s, 290.0f); const int w = (int) std::ceil (l.getWidth()) + 20, h = (int) std::ceil (l.getHeight()) + 14;
    return juce::Rectangle<int> (p.x + 14, p.y + 18, w, h).constrainedWithin (area);
}
void Look::drawTooltip (juce::Graphics& g, const juce::String& t, int w, int h)
{
    g.fillAll (col::raised); g.setColour (col::line); g.drawRect (0, 0, w, h); juce::AttributedString s; s.append (t, font (13.5f), col::text); juce::TextLayout l; l.createLayout (s, 290.0f); l.draw (g, juce::Rectangle<float> (10, 7, (float) w - 16, (float) h));
}
void Look::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vert, int pos, int size, bool over, bool down)
{
    g.setColour (over || down ? col::faint : col::line); auto r = vert ? juce::Rectangle<int> (x + 2, pos, w - 4, size) : juce::Rectangle<int> (pos, y + 2, size, h - 4); g.fillRoundedRectangle (r.toFloat(), 2.5f);
}
}
