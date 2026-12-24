#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace strega;

juce::AudioProcessorValueTreeState::ParameterLayout StregaProcessor::layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    std::map<Module, std::unique_ptr<juce::AudioProcessorParameterGroup>> groups;
    for (int i = 0; i < P::Count; ++i)
    {
        const auto& d = params()[(size_t) i]; const juce::ParameterID id { juce::String (d.id), 1 };
        std::unique_ptr<juce::RangedAudioParameter> p;
        if (d.kind == Kind::Choice) { juce::StringArray c; for (auto& s : d.choices) c.add (s); p = std::make_unique<juce::AudioParameterChoice> (id, d.name, c, (int) d.def); }
        else if (d.kind == Kind::Toggle) p = std::make_unique<juce::AudioParameterBool> (id, d.name, d.def > 0.5f);
        else
        {
            const auto* def = &d;                                                              // the table is static, the pointer stays valid
            juce::NormalisableRange<float> r (d.min, d.max, [def] (float, float, float n) { return def->fromNorm (n); }, [def] (float, float, float v) { return def->toNorm (v); }, [def] (float, float, float v) { return std::clamp (v, def->min, def->max); });
            p = std::make_unique<juce::AudioParameterFloat> (id, d.name, r, d.def, juce::AudioParameterFloatAttributes().withStringFromValueFunction ([i] (float v, int) { return formatValue (i, v); }).withValueFromStringFunction ([i] (const juce::String& t) { return parseValue (i, t); }));
        }
        auto& g = groups[d.module];
        if (g == nullptr) { const juce::String n = moduleNames()[(size_t) d.module]; g = std::make_unique<juce::AudioProcessorParameterGroup> (n, n, "|"); }
        g->addChild (std::move (p));
    }
    for (auto& [m, g] : groups) l.add (std::move (g));
    return l;
}

StregaProcessor::StregaProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)), apvts (*this, nullptr, "STATE", layout()), blockValues (defaultValues())
{
    for (int i = 0; i < P::Count; ++i) { const juce::String id (params()[(size_t) i].id); raw[(size_t) i] = apvts.getRawParameterValue (id); paramPtr[(size_t) i] = apvts.getParameter (id); }
    for (auto& c : ccMap) c = -1; for (auto& c : ccValue) c = -1; for (auto& s : scope) s = 0;
    loadPreset (0);
    startTimerHz (40);
}
StregaProcessor::~StregaProcessor() { stopTimer(); }

void StregaProcessor::prepareToPlay (double rate, int block) { engine.prepare (rate, block); scratch.setSize (2, std::max (16, block)); setLatencySamples (engine.latencySamples()); }
bool StregaProcessor::isBusesLayoutSupported (const BusesLayout& l) const { const auto o = l.getMainOutputChannelSet(); return o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono(); }

void StregaProcessor::processBlock (juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
{
    const int n = audio.getNumSamples(); audio.clear(); if (n == 0) return;
    for (size_t i = 0; i < (size_t) P::Count; ++i) blockValues[i] = raw[i]->load (std::memory_order_relaxed);

    int count = 0; const int limit = (int) events.size();
    { const auto s = uiFifo.read (uiFifo.getNumReady()); auto take = [&] (int a, int b) { for (int i = a; i < a + b && count < limit; ++i) events[(size_t) count++] = uiEvents[(size_t) i]; }; take (s.startIndex1, s.blockSize1); take (s.startIndex2, s.blockSize2); }
    for (const auto m : midi)
    {
        if (m.numBytes > 3 || m.numBytes < 1 || count >= limit) continue;
        MidiEvent e { juce::jlimit (0, n - 1, m.samplePosition), m.data[0], (juce::uint8) (m.numBytes > 1 ? m.data[1] : 0), (juce::uint8) (m.numBytes > 2 ? m.data[2] : 0) };
        if ((e.status & 0xF0) == 0xB0 && e.d1 < 120)
        {
            const int t = learnTarget.load();
            if (t >= 0) { for (auto& c : ccMap) if (c.load() == t) c = -1; ccMap[e.d1] = t; learnTarget = -1; }
            if (ccMap[e.d1].load() >= 0) { ccValue[e.d1] = e.d2; continue; }
        }
        events[(size_t) count++] = e;
    }
    midi.clear();

    Transport t;
    if (auto* ph = getPlayHead()) if (const auto pos = ph->getPosition())
    {
        t.hasHost = wrapperType != wrapperType_Standalone; t.playing = pos->getIsPlaying(); t.bpm = pos->getBpm().orFallback (120.0); t.ppq = pos->getPpqPosition().orFallback (0.0);
        if (! pos->getPpqPosition().hasValue()) t.playing = false;
    }
    const bool stereo = audio.getNumChannels() > 1;
    if (stereo) engine.process (blockValues.data(), audio.getWritePointer (0), audio.getWritePointer (1), n, events.data(), count, t);
    else if (scratch.getNumSamples() >= n)
    {
        scratch.clear(); engine.process (blockValues.data(), scratch.getWritePointer (0), scratch.getWritePointer (1), n, events.data(), count, t);
        audio.addFrom (0, 0, scratch, 0, 0, n, 0.5f); audio.addFrom (0, 0, scratch, 1, 0, n, 0.5f);
    }
    int w = scopePos.load (std::memory_order_relaxed); const float* s = audio.getReadPointer (0);
    for (int i = 0; i < n; i += 2) { scope[(size_t) w].store (s[i], std::memory_order_relaxed); w = (w + 1) & (kScope - 1); }
    scopePos.store (w, std::memory_order_release);
}
void StregaProcessor::setScope (float* d, int n) const                                          // newest n points, aligned to a rising zero crossing
{
    const int end = scopePos.load (std::memory_order_acquire); auto at = [&] (int back) { return scope[(size_t) ((end - back) & (kScope - 1))].load (std::memory_order_relaxed); };
    int start = n; for (int b = n + 900; b > n; --b) if (at (b) <= 0 && at (b - 1) > 0) { start = b; break; }
    for (int i = 0; i < n; ++i) d[i] = at (start - i);
}
void StregaProcessor::sendNote (int note, float v)
{
    const auto s = uiFifo.write (1); if (s.blockSize1 == 0) return;
    uiEvents[(size_t) s.startIndex1] = { 0, (juce::uint8) (v > 0 ? 0x90 : 0x80), (juce::uint8) note, (juce::uint8) juce::jlimit (0, 127, juce::roundToInt (v * 127)) };
}
void StregaProcessor::timerCallback()                                                            // learned controllers reach the host as normal automation
{
    for (size_t c = 0; c < 128; ++c) { const int v = ccValue[c].exchange (-1), p = ccMap[c].load(); if (v >= 0 && p >= 0) param (p).setValueNotifyingHost ((float) v / 127.0f); }
}
int StregaProcessor::ccFor (int p) const { for (size_t c = 0; c < 128; ++c) if (ccMap[c].load() == p) return (int) c; return -1; }
void StregaProcessor::clearMidiLearn (int p) { for (auto& c : ccMap) if (c.load() == p) c = -1; if (learnTarget.load() == p) learnTarget = -1; }

Values StregaProcessor::currentValues() const { Values v ((size_t) P::Count); for (size_t i = 0; i < v.size(); ++i) v[i] = raw[i]->load(); return v; }
Patch StregaProcessor::currentPatch() const { Patch p; p.name = presetName.toStdString(); p.category = presetCategory.toStdString(); p.values = currentValues(); p.patterns = engine.patterns.snapshot(); return p; }
void StregaProcessor::applyValues (const Values& v, bool keepPerformance)
{
    for (int i = 0; i < P::Count; ++i)
    {
        if (keepPerformance && isPerformanceOnly (i)) continue;
        auto& p = param (i); const float n = p.convertTo0to1 (v[(size_t) i]);
        if (n != p.getValue()) { p.beginChangeGesture(); p.setValueNotifyingHost (n); p.endChangeGesture(); }
    }
}
void StregaProcessor::applyPatch (const Patch& p) { applyValues (p.values, true); engine.patterns.load (p.patterns); presetName = p.name; presetCategory = p.category; reference = currentPatch(); ++uiRevision; }
bool StregaProcessor::loadPreset (int i)
{
    const auto p = presets.load (i); if (! p) return false;
    undo.clear(); applyPatch (*p); presetKey = presets.entries()[(size_t) i].key(); return true;
}
void StregaProcessor::stepPreset (int d) { const int n = (int) presets.entries().size(); if (n > 0) { const int i = presets.find (presetKey); loadPreset (((i < 0 ? (d > 0 ? -1 : 0) : i) + d + n) % n); } }
juce::Result StregaProcessor::savePreset (const juce::String& name, const juce::String& cat, bool over)
{
    const auto r = presets.save (currentPatch(), name, cat, over);
    if (r.wasOk()) { presetName = juce::File::createLegalFileName (name.trim()); presetCategory = juce::File::createLegalFileName (cat.trim()); presetKey = "user:" + presetCategory + "/" + presetName; reference = currentPatch(); ++uiRevision; }
    return r;
}
bool StregaProcessor::isModified() const
{
    for (int i = 0; i < P::Count; ++i) if (! isPerformanceOnly (i) && std::abs (param (i).getValue() - param (i).convertTo0to1 (reference.values[(size_t) i])) > 1.0e-4f) return true;
    return ! (engine.patterns.snapshot() == reference.patterns);
}
void StregaProcessor::randomizeNow (juce::uint32 seed)
{
    const auto v = currentValues(); undo.push_back ({ v, presetName, presetCategory, presetKey, lastSeed }); if (undo.size() > 32) undo.pop_front();
    // Except for Subtle, the starting point is always the loaded preset (locked values stay as they are now).
    // So preset + mode + intensity + seed reproduces the sound, however many times the button was pressed in between.
    const auto mode = (RandomMode) (int) v[P::RndMode]; auto base = v; const bool all = mode == RandomMode::Full || mode == RandomMode::Musical || mode == RandomMode::Extreme;
    if (mode != RandomMode::Subtle)
        for (int i = 0; i < P::Count; ++i)
        {
            const auto m = params()[(size_t) i].module;
            const bool target = all ? (m == Module::Tone || m == Module::Time || m == Module::Agitation || m == Module::Drone || m == Module::Routing)
                                    : (mode == RandomMode::Tone ? m == Module::Tone : mode == RandomMode::Time ? m == Module::Time : mode == RandomMode::Drone ? m == Module::Drone : (m == Module::Agitation || (i >= P::Env2 && i < P::DroneLevel)));
            if (target && ! locks.locked (i)) base[(size_t) i] = reference.values[(size_t) i];
        }
    applyValues (randomize (base, mode, (int) v[P::RndIntensity], seed, locks), true); lastSeed = seed; ++uiRevision;
}
bool StregaProcessor::undoRandomize()
{
    if (undo.empty()) return false;
    const auto u = undo.back(); undo.pop_back(); applyValues (u.values, true); presetName = u.name; presetCategory = u.category; presetKey = u.key; lastSeed = u.seed; ++uiRevision; return true;
}

void StregaProcessor::getStateInformation (juce::MemoryBlock& m)
{
    auto v = patchToVar (currentPatch(), true); auto* o = v.getDynamicObject();
    o->setProperty ("presetKey", presetKey); o->setProperty ("seed", (juce::int64) lastSeed); o->setProperty ("editorScale", editorScale);
    juce::Array<juce::var> lp, lm, cc; for (int i = 0; i < P::Count; ++i) if (locks.params[(size_t) i]) lp.add (juce::String (params()[(size_t) i].id));
    for (size_t i = 0; i < locks.modules.size(); ++i) if (locks.modules[i]) lm.add (juce::String (moduleNames()[i]));
    for (int c = 0; c < 128; ++c) { const int p = ccMap[(size_t) c].load(); if (p >= 0) cc.add (juce::Array<juce::var> { c, juce::String (params()[(size_t) p].id) }); }
    o->setProperty ("lockedParams", lp); o->setProperty ("lockedModules", lm); o->setProperty ("midiLearn", cc);
    juce::MemoryOutputStream (m, false).writeText (juce::JSON::toString (v, true), false, false, nullptr);
}
void StregaProcessor::setStateInformation (const void* data, int size)
{
    const auto v = juce::JSON::parse (juce::String::fromUTF8 (static_cast<const char*> (data), size)); Patch p;
    if (! patchFromVar (v, p, true)) return;
    applyValues (p.values, false); engine.patterns.load (p.patterns); presetName = p.name; presetCategory = p.category; reference = currentPatch(); undo.clear();
    presetKey = v.getProperty ("presetKey", "").toString(); lastSeed = (juce::uint32) (juce::int64) v.getProperty ("seed", 0); editorScale = juce::jlimit (0.5f, 3.0f, (float) (double) v.getProperty ("editorScale", 1.0));
    locks = {}; for (auto& c : ccMap) c = -1;
    if (const auto* a = v.getProperty ("lockedParams", {}).getArray()) for (auto& x : *a) { const int i = paramIndex (x.toString().toStdString()); if (i >= 0) locks.params.set ((size_t) i); }
    if (const auto* a = v.getProperty ("lockedModules", {}).getArray()) for (auto& x : *a) for (size_t i = 0; i < moduleNames().size(); ++i) if (x.toString() == juce::String (moduleNames()[i])) locks.modules[i] = true;
    if (const auto* a = v.getProperty ("midiLearn", {}).getArray()) for (auto& x : *a) if (x.isArray() && x.size() == 2) { const int c = x[0], i = paramIndex (x[1].toString().toStdString()); if (juce::isPositiveAndBelow (c, 128) && i >= 0) ccMap[(size_t) c] = i; }
    ++uiRevision;
}
juce::AudioProcessorEditor* StregaProcessor::createEditor() { return new StregaEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new StregaProcessor(); }
