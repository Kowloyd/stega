#include "PluginEditor.h"
using namespace strega::ui;

StregaEditor::Content::Content() { setInterceptsMouseClicks (false, true); for (int i = 0; i < 2; ++i) { horizontal[i] = makeWood (kWidth * 2, kFrame * 2, (juce::uint32) (31 + i * 9)); vertical[i] = makeWood (kHeight * 2, kFrame * 2, (juce::uint32) (57 + i * 9)); } }
void StregaEditor::Content::paint (juce::Graphics& g)
{
    const float W = kWidth, H = kHeight, f = kFrame; g.fillAll (col::ground); g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    auto board = [&] (std::initializer_list<juce::Point<float>> pts, const juce::Image& img, juce::AffineTransform t, float shade)                  // four mitred boards, the grain follows each one
    {
        juce::Path q; bool first = true; for (auto a : pts) { if (first) q.startNewSubPath (a); else q.lineTo (a); first = false; } q.closeSubPath(); juce::Graphics::ScopedSaveState s (g); g.reduceClipRegion (q); g.drawImageTransformed (img, t); if (shade > 0) { g.setColour (juce::Colours::black.withAlpha (shade)); g.fillPath (q); }
    };
    const auto half = juce::AffineTransform::scale (0.5f); const auto turn = half.rotated (juce::MathConstants<float>::halfPi);
    board ({ { 0, 0 }, { W, 0 }, { W - f, f }, { f, f } }, horizontal[0], half, 0.0f); board ({ { 0, H }, { W, H }, { W - f, H - f }, { f, H - f } }, horizontal[1], half.translated (0, H - f), 0.20f);
    board ({ { 0, 0 }, { f, f }, { f, H - f }, { 0, H } }, vertical[0], turn.translated (f, 0), 0.06f); board ({ { W, 0 }, { W - f, f }, { W - f, H - f }, { W, H } }, vertical[1], turn.translated (W, 0), 0.12f);
    g.setColour (juce::Colours::black.withAlpha (0.55f)); for (auto l : { juce::Line<float> (0, 0, f, f), { W, 0, W - f, f }, { 0, H, f, H - f }, { W, H, W - f, H - f } }) g.drawLine (l, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.13f)); g.fillRect (0.0f, 0.0f, W, 1.0f); g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillRect (0.0f, H - 1.5f, W, 1.5f);                                       // rounded outer edge
    const juce::Rectangle<float> in (f, f, W - 2 * f, H - 2 * f); for (int i = 0; i < 5; ++i) { g.setColour (juce::Colours::black.withAlpha (0.42f - 0.08f * (float) i)); g.drawRect (in.reduced ((float) i), 1.0f); } g.setColour (juce::Colour (0x24ffd9a8)); g.drawRect (in.expanded (1.5f), 1.0f);     // the panel sits a little below the wood
}

StregaEditor::StregaEditor (StregaProcessor& p) : AudioProcessorEditor (p), proc (p), header (p), tone (p), time (p), agitation (p), matrix (p), effects (p), arp (p), sequencer (p), randomizer (p), keyboard (p), browser (p)
{
    setLookAndFeel (&look); juce::LookAndFeel::setDefaultLookAndFeel (&look); addAndMakeVisible (content); content.setBounds (0, 0, kWidth, kHeight);
    for (juce::Component* c : { (juce::Component*) &header, (juce::Component*) &tone, (juce::Component*) &time, (juce::Component*) &agitation, (juce::Component*) &arp, (juce::Component*) &sequencer, (juce::Component*) &randomizer, (juce::Component*) &keyboard }) content.addAndMakeVisible (c);
    content.addChildComponent (matrix); content.addChildComponent (effects); content.addChildComponent (browser);
    juce::Rectangle<int> r (kFrame + 8, kFrame + 8, kWidth - 2 * kFrame - 16, kHeight - 2 * kFrame - 16); header.setBounds (r.removeFromTop (50)); r.removeFromTop (8); keyboard.setBounds (r.removeFromBottom (72)); r.removeFromBottom (8);
    auto low = r.removeFromBottom (286); r.removeFromBottom (8); arp.setBounds (low.removeFromLeft (318)); low.removeFromLeft (8); randomizer.setBounds (low.removeFromRight (292)); low.removeFromRight (8); sequencer.setBounds (low);
    for (juce::Component* c : { (juce::Component*) &matrix, (juce::Component*) &effects, (juce::Component*) &browser }) c->setBounds (r); tone.setBounds (r.removeFromLeft (500)); r.removeFromLeft (8); time.setBounds (r.removeFromLeft (398)); r.removeFromLeft (8); agitation.setBounds (r);
    header.pages.onChange = [this] (int i) { showPage (i); }; header.onBrowse = [this] { showPage (browser.isVisible() ? header.pages.current : 3); }; browser.onClose = [this] { showPage (header.pages.current); };
    header.onSaveAs = [this] { showPage (3); browser.beginSave (true); }; header.onSave = [this] { if (proc.presetKey.startsWith ("user:")) { const auto s = proc.savePreset (proc.presetName, proc.presetCategory, true); if (s.failed()) { showPage (3); browser.beginSave (false); } } else { showPage (3); browser.beginSave (false); } };
    setResizable (true, true); getConstrainer()->setFixedAspectRatio ((double) kWidth / kHeight); getConstrainer()->setSizeLimits (980, 665, 2800, 1900);
    float s = proc.editorScale; if (const auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) s = std::min (s, std::min ((float) d->userArea.getWidth() / kWidth, (float) (d->userArea.getHeight() - 60) / kHeight)); s = std::max (s, 0.7f);
    setSize (juce::roundToInt (kWidth * s), juce::roundToInt (kHeight * s)); ready = true; startTimerHz (30);
}
StregaEditor::~StregaEditor() { stopTimer(); setLookAndFeel (nullptr); juce::LookAndFeel::setDefaultLookAndFeel (nullptr); }
void StregaEditor::paint (juce::Graphics& g) { g.fillAll (col::ground); }
void StregaEditor::resized() { const float s = (float) getWidth() / kWidth; content.setTransform (juce::AffineTransform::scale (s, (float) getHeight() / kHeight)); if (ready) proc.editorScale = s; }
void StregaEditor::showPage (int i)
{
    const bool main = i == 0; tone.setVisible (main); time.setVisible (main); agitation.setVisible (main); matrix.setVisible (i == 1); effects.setVisible (i == 2); browser.setVisible (i == 3); if (i < 3 && header.pages.current != i) header.pages.select (i, false); if (i == 3) browser.grabKeyboardFocus(); else unfocusAllComponents();                       // never keep the DAW's space bar
}
void StregaEditor::timerCallback()
{
    header.refresh(); tone.refresh(); agitation.refresh(); sequencer.refresh(); keyboard.refresh(); const int r = proc.uiRevision.load(); if (r != revision) { revision = r; randomizer.refresh(); content.repaint(); }
}
