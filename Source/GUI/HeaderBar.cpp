#include "HeaderBar.h"

namespace strega::ui
{
void Meter::update (float l, float r, float g)
{
    auto f = [] (float now, float& v) { const float db = juce::Decibels::gainToDecibels (now, -60.0f), n = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f); const float o = v; v = std::max (n, v - 0.03f); return std::abs (o - v) > 0.002f; };
    const bool a = f (l, lv), b = f (r, rv); if (a || b || std::abs (g - gr) > 0.01f) { gr = g; repaint(); }
}
void Meter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0, 9); const float h = (r.getHeight() - 5) * 0.5f;
    for (int c = 0; c < 2; ++c)
    {
        const auto b = juce::Rectangle<float> (r.getX(), r.getY() + (float) c * (h + 5), r.getWidth(), h); drawWell (g, b, 2); const float v = c == 0 ? lv : rv; const auto in = b.reduced (2); if (v <= 0) continue;
        g.setColour (col::gold); g.fillRect (in.withWidth (in.getWidth() * std::min (v, 0.9f))); if (v > 0.9f) { g.setColour (col::terra); g.fillRect (in.withTrimmedLeft (in.getWidth() * 0.9f).withWidth (in.getWidth() * (v - 0.9f))); }
    }
    if (gr < 0.98f) { g.setColour (col::terra); g.fillEllipse (r.getRight() - 6, 1, 5, 5); }                              // limiter at work
}
void PresetField::refresh() { const bool m = p.isModified(); if (m != modified || name != p.presetName || category != p.presetCategory) { modified = m; name = p.presetName; category = p.presetCategory; repaint(); } }
void PresetField::paint (juce::Graphics& g)
{
    drawWell (g, getLocalBounds().toFloat(), 4); auto r = getLocalBounds().reduced (12, 3); g.setColour (col::dim); g.setFont (font (12)); g.drawText ((p.presetKey.startsWith ("user:") ? "User  /  " : "Factory  /  ") + category, r.removeFromTop (15), juce::Justification::centredLeft);
    g.setColour (col::text); g.setFont (font (17, Weight::Medium)); g.drawText (name + (modified ? " *" : ""), r, juce::Justification::centredLeft);
}

HeaderBar::HeaderBar (StregaProcessor& pr) : Panel (pr, {}), pages (add<Tabs> (juce::StringArray { "Instrument", "Matrix", "Effects" }, Tabs::Style::Box)), field (add<PresetField> (pr)),
    prev (add<TextButton> (juce::String::fromUTF8 ("\xe2\x80\xb9"))), next (add<TextButton> (juce::String::fromUTF8 ("\xe2\x80\xba"))), fav (add<TextButton> ("Fav")), save (add<TextButton> ("Save")), saveAs (add<TextButton> ("Save as")),
    mode (add<Segments> (pr, P::VoiceMode)), tune (knob (P::MasterTune, "Tune")), volume (knob (P::MasterVol, "Volume")), meter (add<Meter>())
{
    field.onOpen = [this] { if (onBrowse) onBrowse(); }; prev.onClick = [this] { p.stepPreset (-1); }; next.onClick = [this] { p.stepPreset (1); }; save.onClick = [this] { if (onSave) onSave(); }; saveAs.onClick = [this] { if (onSaveAs) onSaveAs(); };
    fav.onClick = [this] { const int i = p.presets.find (p.presetKey); if (i >= 0) { p.presets.setFavourite (i, ! p.presets.entries()[(size_t) i].favourite); refresh(); } };
    prev.setTooltip ("Previous preset"); next.setTooltip ("Next preset"); fav.setTooltip ("Add this preset to favourites, or remove it"); meter.setTooltip ("Output level. The red dot shows the limiter working.");
}
void HeaderBar::paint (juce::Graphics& g)
{
    Panel::paint (g); g.setColour (col::text); g.setFont (caps (19.0f, 0.14f)); g.drawText ("STREGA", 16, 0, 100, getHeight(), juce::Justification::centredLeft); g.setColour (col::gold); g.drawText ("TRIPLE", 100, 0, 90, getHeight(), juce::Justification::centredLeft);
}
void HeaderBar::resized()
{
    auto r = getLocalBounds().reduced (8, 7); r.removeFromLeft (188); auto take = [&] (juce::Component& c, int w, int gap = 6) { c.setBounds (r.removeFromLeft (w)); r.removeFromLeft (gap); };
    take (prev, 26, 4); take (field, 268, 4); take (next, 26); take (fav, 38); take (save, 46); take (saveAs, 60, 18); auto pg = r.removeFromLeft (232); pages.setBounds (pg.reduced (0, 3)); r.removeFromLeft (18);
    mode.setBounds (r.removeFromLeft (168).reduced (0, 3)); r.removeFromLeft (8); r.expand (0, 5); tune.setBounds (r.removeFromLeft (54)); volume.setBounds (r.removeFromLeft (54)); r.removeFromLeft (8); meter.setBounds (r);
}
void HeaderBar::refresh()
{
    auto& t = p.engine.telemetry; meter.update (t.peakL.load(), t.peakR.load(), t.reduction.load()); if (++tick % 6) return;
    field.refresh(); const int i = p.presets.find (p.presetKey); fav.setText (i >= 0 && p.presets.entries()[(size_t) i].favourite ? juce::String::fromUTF8 ("\xe2\x97\x8f Fav") : "Fav"); save.setEnabled (true);
}
}
