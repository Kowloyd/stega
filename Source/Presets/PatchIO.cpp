#include "PatchIO.h"

namespace strega
{
namespace
{
bool isDestination (int p)
{
    if (p >= P::Slot1 && p < P::Slot1 + (int) P::SlotStride * kNumSlots) return (p - P::Slot1) % P::SlotStride == P::SlDst;
    if (p >= P::Lane1 && p < P::Lane1 + (int) P::LaneStride * kNumLanes) return (p - P::Lane1) % P::LaneStride == P::LaDest;
    return false;
}
}

juce::var patchToVar (const Patch& patch, bool perf)
{
    auto* root = new juce::DynamicObject(); auto* ps = new juce::DynamicObject(); const auto& defs = params();
    for (int i = 0; i < P::Count; ++i)
    {
        if (! perf && isPerformanceOnly (i)) continue;
        const auto& d = defs[(size_t) i]; const float v = patch.values[(size_t) i]; juce::var out;
        if (isDestination (i)) out = v > 0 ? juce::String (defs[(size_t) modDests()[(size_t) v]].id) : juce::String ("none");
        else if (d.kind == Kind::Choice) out = juce::String (d.choices[(size_t) std::clamp ((int) v, 0, (int) d.choices.size() - 1)]);
        else if (d.kind == Kind::Toggle) out = v > 0.5f;
        else out = (double) v;
        ps->setProperty (juce::Identifier (juce::String (d.id)), out);
    }
    juce::Array<juce::var> pats;
    for (const auto& p : patch.patterns)
    {
        juce::Array<juce::var> steps, lanes;
        for (const auto& s : p.steps) steps.add (juce::Array<juce::var> { s.note, s.vel, s.gate, s.prob, s.ratchet, (s.on ? 1 : 0) | (s.tie ? 2 : 0) | (s.slide ? 4 : 0) | (s.skip ? 8 : 0), juce::roundToInt (s.mod * 100) });
        for (const auto& l : p.lanes) { juce::Array<juce::var> a; for (float x : l) a.add ((double) x); lanes.add (a); }
        auto* o = new juce::DynamicObject(); o->setProperty ("steps", steps); o->setProperty ("lanes", lanes); pats.add (juce::var (o));
    }
    root->setProperty ("format", 1); root->setProperty ("name", juce::String (patch.name)); root->setProperty ("category", juce::String (patch.category));
    root->setProperty ("params", juce::var (ps)); root->setProperty ("patterns", pats);
    return juce::var (root);
}

bool patchFromVar (const juce::var& v, Patch& out, bool perf)
{
    const auto* ps = v.getProperty ("params", {}).getDynamicObject();
    if (ps == nullptr) return false;
    Patch r; r.name = v.getProperty ("name", "Untitled").toString().toStdString(); r.category = v.getProperty ("category", "User").toString().toStdString();
    for (const auto& prop : ps->getProperties())
    {
        const int i = paramIndex (prop.name.toString().toStdString());
        if (i < 0 || (! perf && isPerformanceOnly (i))) continue;                                // unknown ids come from another version: ignore them
        const auto& d = params()[(size_t) i]; float x = d.def;
        if (isDestination (i)) { const int t = paramIndex (prop.value.toString().toStdString()); x = t < 0 ? 0.0f : (float) destFor (t); }
        else if (d.kind == Kind::Choice) { const auto it = std::find (d.choices.begin(), d.choices.end(), prop.value.toString().toStdString()); if (it != d.choices.end()) x = (float) (it - d.choices.begin()); }
        else if (d.kind == Kind::Toggle) x = (bool) prop.value ? 1.0f : 0.0f;
        else { const double y = (double) prop.value; if (std::isfinite (y)) x = std::clamp ((float) y, d.min, d.max); }
        r.values[(size_t) i] = x;
    }
    if (const auto* pats = v.getProperty ("patterns", {}).getArray())
        for (int p = 0; p < std::min (kNumPatterns, pats->size()); ++p)
        {
            auto& pat = r.patterns[(size_t) p];
            if (const auto* steps = (*pats)[p].getProperty ("steps", {}).getArray())
                for (int i = 0; i < std::min (kMaxSteps, steps->size()); ++i)
                    if (const auto* a = (*steps)[i].getArray(); a != nullptr && a->size() >= 7)
                    { auto& s = pat.steps[(size_t) i]; s.note = (*a)[0]; s.vel = (*a)[1]; s.gate = (*a)[2]; s.prob = (*a)[3]; s.ratchet = (*a)[4]; const int f = (*a)[5]; s.on = f & 1; s.tie = f & 2; s.slide = f & 4; s.skip = f & 8; s.mod = (float) (int) (*a)[6] * 0.01f; }
            if (const auto* lanes = (*pats)[p].getProperty ("lanes", {}).getArray())
                for (int l = 0; l < std::min (4, lanes->size()); ++l)
                    if (const auto* a = (*lanes)[l].getArray()) for (int i = 0; i < std::min (kMaxSteps, a->size()); ++i) pat.lanes[(size_t) l][(size_t) i] = (float) (double) (*a)[i];
        }
    out = r; return true;
}
bool savePatch (const Patch& p, const juce::File& f)
{
    if (! f.getParentDirectory().createDirectory()) return false;
    juce::TemporaryFile tmp (f);                                                                 // written aside first: a crash can never leave half a preset
    return tmp.getFile().replaceWithText (juce::JSON::toString (patchToVar (p, false))) && tmp.overwriteTargetFileWithTemporary();
}
bool loadPatch (const juce::File& f, Patch& p) { return patchFromVar (juce::JSON::parse (f), p, false); }

juce::String formatValue (int i, float v)
{
    const auto& d = params()[(size_t) i];
    if (d.kind == Kind::Choice) return d.choices[(size_t) std::clamp (juce::roundToInt (v), 0, (int) d.choices.size() - 1)];
    if (d.kind == Kind::Toggle) return v > 0.5f ? "On" : "Off";
    if (d.unit == "%")  return juce::String (juce::roundToInt (v * 100.0f)) + " %";
    if (d.unit == "Hz") return v >= 1000 ? juce::String (v / 1000.0f, 2) + " kHz" : juce::String (v, std::abs (v) < 10 ? 2 : (std::abs (v) < 100 ? 1 : 0)) + " Hz";
    if (d.unit == "s")  return v < 1 ? juce::String (v * 1000.0f, v < 0.01f ? 1 : 0) + " ms" : juce::String (v, 2) + " s";
    if (d.unit == "BPM") return juce::String (v, 1);
    return juce::String (v, 1) + (d.unit.empty() ? "" : " " + d.unit);
}
float parseValue (int i, const juce::String& text)
{
    const auto& d = params()[(size_t) i]; const auto t = text.trim().toLowerCase();
    if (d.kind == Kind::Choice) { for (size_t k = 0; k < d.choices.size(); ++k) if (juce::String (d.choices[k]).equalsIgnoreCase (text.trim())) return (float) k; return std::clamp (t.getFloatValue(), 0.0f, d.max); }
    if (d.kind == Kind::Toggle) return t == "on" || t.getFloatValue() > 0.5f ? 1.0f : 0.0f;
    float v = t.replaceCharacter (',', '.').getFloatValue();
    if (d.unit == "%") v *= 0.01f; else if (d.unit == "Hz" && t.contains ("k")) v *= 1000; else if (d.unit == "s" && t.contains ("ms")) v *= 0.001f;
    return std::clamp (v, d.min, d.max);
}
}
