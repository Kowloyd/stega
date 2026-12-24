#include "ModulationPanel.h"
namespace strega::ui
{
ModulationPanel::ModulationPanel (StregaProcessor& pr) : Panel (pr, "MODULATION MATRIX"), clear (add<TextButton> ("Clear all"))
{
    for (int s = 0; s < kNumSlots; ++s)
    {
        const int b = P::Slot1 + s * P::SlotStride;
        rows[(size_t) s] = { &add<Toggle> (p, b + P::SlOn, juce::String()), &choice (b + P::SlSrc), &choice (b + P::SlDst), &add<ValueBar> (p, b + P::SlAmt), &choice (b + P::SlPol), &add<ValueBar> (p, b + P::SlOffset), &choice (b + P::SlVia) };
    }
    clear.onClick = [this] { auto v = p.currentValues(); for (int i = P::Slot1; i < P::Slot1 + kNumSlots * P::SlotStride; ++i) v[(size_t) i] = params()[(size_t) i].def; p.applyValues (v, true); };
}
void ModulationPanel::paint (juce::Graphics& g)
{
    Panel::paint (g); static const char* h[] { "", "Source", "Destination", "Amount", "Polarity", "Offset", "Scaled by" }; g.setFont (font (12.5f)); g.setColour (col::dim); const int half = getWidth() / 2;
    for (int c = 0; c < 2; ++c) { int x = 14 + c * half; for (int i = 0; i < 7; ++i) { g.drawText (h[i], x, kTitle + 4, kW[i] - 6, 18, juce::Justification::centredLeft); x += kW[i]; } }
}
void ModulationPanel::resized()
{
    clear.setBounds (getWidth() - 92, 5, 80, 22); const int half = getWidth() / 2, top = kTitle + 26, h = (getHeight() - top - 8) / 8;
    for (int s = 0; s < kNumSlots; ++s) { int x = 14 + (s / 8) * half; const int y = top + (s % 8) * h; for (size_t i = 0; i < 7; ++i) { rows[(size_t) s][i]->setBounds (x, y + (h - 28) / 2, kW[i] - 6, 28); x += kW[i]; } }
}
}
