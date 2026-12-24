#include "FactoryPresets.h"
#include <cstdlib>
#include <map>
#include <sstream>

// Recipe language, applied to the Init patch from left to right:
//   id=value                       any parameter id, value in real units or a choice name (use _ for spaces)
//   oscN:wave,oct,semi,fine,shape,level[,route]
//   envN:a,d,s,r                   drN:note,wave,level,pan,shape[,fm]        lfoN:wave,rateHz|division,depth
//   mod:source>dest=amount[*via]   seq:seed,scale,density,length,root        laneX:dest,depth,rate,smooth
//   @name                          a reusable building block from the table below
namespace strega
{
namespace
{
const std::map<std::string, std::string> kBlocks {
    // ---- oscillator architectures
    { "saw3",   "osc1:Saw,0,0,-7,.5,.7 osc2:Saw,0,0,8,.5,.65 osc3:Saw,-1,0,2,.5,.45 sub.level=.25" },
    { "glass",  "osc1:Sine,0,0,0,.5,.8 osc2:Sine,1,7,0,.5,.3 osc3:Sine,2,0,3,.5,.25 fm.21=.32 fm.32=.12 sub.level=0 drive=0" },
    { "bell",   "osc1:Sine,0,0,0,.5,.8 osc2:Sine,1,5,20,.5,.0 osc3:Sine,2,3,-13,.5,.25 fm.21=.5 inharmonicity=.35 sub.level=0 drive=.05" },
    { "reed",   "osc1:Pulse,0,0,0,.35,.6 osc2:Triangle,0,0,4,.35,.5 osc3:Sine,1,0,0,.5,.2 phase.dist=.25 sub.level=.1" },
    { "folded", "osc1:Triangle,0,0,0,.5,.8 osc2:Sine,0,7,2,.5,.35 osc3:Sine,-1,0,0,.5,.4 fold=.38" },
    { "vox",    "osc1:Phase_Dist,0,0,0,.35,.65 osc2:Phase_Dist,0,0,9,.55,.45 osc3:Triangle,-1,0,0,.5,.3 sub.level=0" },
    { "wood",   "osc1:Sine,0,0,0,.75,.8 osc2:Triangle,1,7,0,.5,.25 osc3:Sine,0,0,0,.5,0 shaper=.35 noise.level=.12 noise.color=.3 sub.level=.2" },
    { "metal",  "osc1:Square,0,0,0,.5,.45 osc2:Square,0,6,31,.5,.5 osc3:Sine,1,8,-22,.5,.3 ring=.7 inharmonicity=.7 sub.level=0" },
    { "organ",  "osc1:Sine,0,0,0,.5,.7 osc2:Sine,1,0,0,.5,.5 osc3:Sine,1,7,0,.5,.4 sub.level=.4 harmonicity=1 drive=.35" },
    { "hollow", "osc1:Square,0,0,0,.5,.6 osc2:Square,-1,0,5,.5,.35 osc3:Triangle,1,0,-4,.5,.3 sub.level=.15" },
    { "feral",  "osc1:Saw,0,0,0,.3,.7 osc2:Pulse,0,0,11,.2,.5 osc3:Sine,0,7,0,.5,0 xmod=.35 tone.fb=.3 interact=.5 sub.level=.35" },
    { "air",    "osc1:Triangle,0,0,0,.5,.4 osc2:Sine,1,0,6,.5,.3 osc3:Sine,0,0,0,.5,0 noise.level=.5 noise.color=.7 sub.level=0" },
    { "string", "osc1:Variable,0,0,-5,.66,.7 osc2:Variable,0,0,6,.6,.65 osc3:Saw,1,0,-3,.5,.25 sub.level=.1 drift=.45" },
    { "dust",   "osc1:Sine,0,0,0,.5,.5 osc2:Triangle,0,0,0,.5,0 osc3:Sine,0,0,0,.5,0 noise.level=.6 noise.color=.35 instability=.3 sub.level=.3" },
    { "ringer", "osc1:Triangle,0,0,0,.5,.3 osc2:Sine,1,7,12,.5,.2 osc3:Sine,2,4,0,.5,.15 ring=.85 sub.level=.1" },
    { "tri3",   "osc1:Triangle,0,0,0,.5,.75 osc2:Triangle,0,7,3,.5,.4 osc3:Triangle,1,0,-3,.5,.3 sub.level=.3" },
    { "crush",  "osc1:Pulse,0,0,0,.15,.6 osc2:Saw,0,1,0,.8,.5 osc3:Square,-1,0,0,.5,.4 fold=.55 shaper=.5 drive=.5 sub.level=.2" },
    // ---- amplitude and filter shapes: env1 amp, env2 filter
    { "pad",    "env1:.7,2,.85,2.2 env2:1.2,3,.5,2.5 vel.sens=.35" },
    { "swell",  "env1:2.4,3,.95,4 env2:3.5,5,.7,4 vel.sens=.25" },
    { "pluck",  "env1:.002,.9,.0,.7 env2:.001,.28,.0,.3 filter.env=.45" },
    { "perc",   "env1:.001,.22,.0,.18 env2:.001,.12,.0,.12 filter.env=.5" },
    { "keys",   "env1:.004,1.6,.35,.5 env2:.003,.7,.2,.5 filter.env=.3" },
    { "lead",   "env1:.008,.5,.85,.18 env2:.01,.4,.5,.25 filter.env=.25 voice.mode=Mono glide=.09" },
    { "long",   "env1:.02,8,.3,5 env2:.05,6,.2,5" },
    { "hold",   "env1:.25,2,1,1.2 env2:.4,3,.7,1.5" },
    // ---- motion
    { "drift1", "lfo1:Sine,.07,1 lfo2:Triangle,.11,1 mod:lfo1>filter.cutoff=.09 mod:lfo2>osc2.fine=.05 mod:smooth>tone.pan=.2" },
    { "breath", "lfo1:Sine,.13,1 mod:lfo1>filter.cutoff=.13 mod:lfo1>noise.level=.12 mod:smooth>osc1.shape=.2" },
    { "chaos1", "chaos.type=Lorenz chaos.rate=.5 chaos.shape=.8 mod:chaosx>filter.cutoff=.14 mod:chaosy>fold=.22 mod:chaosx>time.time=.012" },
    { "chaos2", "chaos.type=Rossler chaos.rate=1.6 chaos.shape=.9 mod:chaosx>fm.21=.25 mod:chaosy>tone.pan=.35 mod:chaosy>time.cutoff=.15" },
    { "chaos3", "chaos.type=Logistic chaos.rate=3 chaos.shape=1 mod:chaosy>filter.cutoff=.22 mod:chaosx>osc2.level=.35 mod:chaosy>time.pitchmix=.3" },
    { "sampled","sh.rate=5 mod:sh>filter.cutoff=.2 mod:sh>osc1.shape=.25 mod:random>tone.pan=.4" },
    { "vibrato","lfo4:Sine,5.2,1 mod:lfo4>tone.pitch=.006*wheel lfo1:Sine,.1,1 mod:lfo1>filter.cutoff=.05 mod:aftertouch>filter.cutoff=.15" },
    { "nested", "lfo1:Sine,.05,1 lfo2:Triangle,.6,.8 mod:lfo1>lfo2.rate=.25 mod:lfo2>filter.cutoff=.12 mod:lfo2>fold=.15 mod:smooth>lfo2.depth=.3" },
    { "touch",  "mod:velocity>fold=.3 mod:velocity>fm.21=.12 mod:noterand>tone.pan=.3 mod:aftertouch>instability=.3 mod:wheel>filter.cutoff=.2" },
    { "erupt",  "follow.gain=2 mod:follower>time.feedback=.15 mod:follower>filter.cutoff=.2 mod:chaosx>instability=.3 chaos.rate=4" },
    // ---- space: Time Experiment + reverb
    { "room",   "time.time=.12 time.feedback=.2 time.mix=.15 fx.reverb.size=.35 fx.reverb.mix=.15" },
    { "echo",   "time.sync=1/8. time.feedback=.45 time.cross=.7 time.mix=.3 time.color=.5 fx.reverb.mix=.15" },
    { "tape",   "time.time=.41 time.feedback=.58 time.sat=.55 time.color=.65 time.wobble=.5 time.mix=.38 fx.reverb.size=.5 fx.reverb.mix=.18" },
    { "cloud",  "time.time=.62 time.feedback=.72 time.accum=.85 time.taps=4 time.cross=.6 time.color=.55 time.mix=.45 fx.reverb.size=.75 fx.reverb.mix=.3" },
    { "rise",   "time.time=.33 time.feedback=.7 time.pitch=12 time.pitchmix=.45 time.accum=.7 time.color=.5 time.mix=.42 fx.reverb.size=.8 fx.reverb.mix=.32" },
    { "sink",   "time.time=.5 time.feedback=.75 time.pitch=-12 time.pitchmix=.5 time.color=.6 time.accum=.4 time.mix=.4 fx.reverb.size=.7 fx.reverb.mix=.25" },
    { "spiral", "time.time=.21 time.feedback=.8 time.fshift=-7 time.color=.45 time.cross=.4 time.mix=.45 fx.reverb.size=.6 fx.reverb.mix=.22" },
    { "combs",  "time.time=.09 time.feedback=.6 time.comb=.75 time.combfreq=220 time.mix=.45 fx.reverb.size=.45 fx.reverb.mix=.2" },
    { "taps",   "time.sync=1/2 time.taps=6 time.tapspread=.2 time.feedback=.4 time.cross=.5 time.mix=.38 fx.reverb.mix=.15" },
    { "loop",   "time.mode=Network time.time=.74 time.feedback=.88 time.sat=.45 time.color=.5 time.cross=.5 time.mix=.5 fx.reverb.size=.6 fx.reverb.mix=.2" },
    { "hall",   "time.mix=.08 fx.reverb.size=.9 fx.reverb.mix=.42 fx.reverb.damp=.55" },
    { "ghost",  "time.mode=Texture time.exciter=.5 time.time=.047 time.feedback=.93 time.reso=.4 time.accum=.6 time.mix=.5 fx.reverb.size=.8 fx.reverb.mix=.35" },
    { "fbnet",  "route.mode=Feedback route.fb=.5 route.fbtone=.25 time.time=.28 time.feedback=.5 time.mix=.45 time.sat=.4 fx.reverb.mix=.15" },
    { "para",   "route.mode=Parallel route.parallel=.1 time.time=.35 time.feedback=.6 route.timereturn=.7 fx.reverb.mix=.2" },
    // ---- drone beds
    { "bed",    "dr1:C1,Saw,.6,-.3,.05 dr2:G1,Triangle,.45,.3,.1 drone.cutoff=700" },
    { "abyss",  "dr1:C0,Saw,.75,0,.15 dr2:C1,Pulse,.45,-.5,.3 dr3:G0,Sine,.6,.5,.2 drone.cutoff=380" },
    { "choir",  "dr1:C1,Phase_Dist,.45,-.6,.2 dr2:G1,Phase_Dist,.4,.6,.3 dr3:C2,Sine,.45,-.2,.1 dr4:E2,Sine,.35,.3,.1 drone.cutoff=1800" },
    { "minor",  "dr1:C1,Triangle,.6,-.2,.15 dr2:G1,Triangle,.5,.3,.15 dr3:D#2,Sine,.4,-.6,.1 dr4:A#2,Sine,.3,.6,.1 drone.cutoff=1200" },
    { "swarm",  "dr1:C2,Saw,.45,-.8,.1 dr2:C2,Saw,.45,.8,.1 dr3:C2,Saw,.4,-.3,.1 dr4:C2,Saw,.4,.3,.1 drone1.fine=-23 drone2.fine=19 drone3.fine=-8 drone4.fine=11 drone.cutoff=1500" },
};

#define ROW(n, c, r) FactoryInfo { n, c, r }
const std::vector<FactoryInfo> kPresets {
#include "FactoryLibrary.inc"
};
#undef ROW

const std::map<std::string, int> kSources { { "lfo1", SrcLfo1 }, { "lfo2", SrcLfo2 }, { "lfo3", SrcLfo3 }, { "lfo4", SrcLfo4 }, { "env1", SrcEnv1 }, { "env2", SrcEnv2 }, { "env3", SrcEnv3 }, { "env4", SrcEnv4 }, { "velocity", SrcVelocity }, { "aftertouch", SrcAftertouch }, { "wheel", SrcModWheel }, { "key", SrcKey }, { "random", SrcRandom }, { "smooth", SrcSmooth }, { "sh", SrcSH }, { "chaosx", SrcChaosX }, { "chaosy", SrcChaosY }, { "step", SrcStepMod }, { "follower", SrcFollower }, { "noterand", SrcNoteRandom }, { "osc3", SrcOsc3 } };

const float kTrims[kNumFactoryPresets] {
#include "FactoryTrims.inc"
};

std::vector<std::string> split (const std::string& s, char d) { std::vector<std::string> r; std::stringstream ss (s); std::string t; while (std::getline (ss, t, d)) r.push_back (t); return r; }

struct Builder
{
    Patch patch; std::string err; int slot = 0;
    void fail (const std::string& t) { err += t + "; "; }
    void set (const std::string& id, std::string val)
    {
        const int i = paramIndex (id); if (i < 0) { fail ("unknown id " + id); return; }
        const auto& d = params()[(size_t) i]; float v = 0;
        for (auto& ch : val) if (ch == '_') ch = ' ';
        if (d.kind == Kind::Choice)
        {
            const auto it = std::find (d.choices.begin(), d.choices.end(), val);
            if (it == d.choices.end()) { fail (id + " has no choice " + val); return; }
            v = (float) (it - d.choices.begin());
        }
        else { char* end = nullptr; v = std::strtof (val.c_str(), &end); if (end == val.c_str() || v < d.min - 1.0e-4f || v > d.max + 1.0e-4f) { fail (id + " bad value " + val); return; } }
        patch.values[(size_t) i] = v;
    }
    void list (const std::string& prefix, const std::vector<std::string>& ids, const std::string& args) { const auto a = split (args, ','); if (a.size() > ids.size()) fail ("too many values for " + prefix); for (size_t i = 0; i < a.size() && i < ids.size(); ++i) set (prefix + ids[i], a[i]); }
    void run (const std::string& recipe)
    {
        for (const auto& t : split (recipe, ' '))
        {
            if (t.empty()) continue;
            const auto colon = t.find (':'), eq = t.find ('=');
            if (t[0] == '@') { const auto it = kBlocks.find (t.substr (1)); if (it == kBlocks.end()) fail ("unknown block " + t); else run (it->second); }
            else if (colon == std::string::npos) { if (eq == std::string::npos) fail (t); else set (t.substr (0, eq), t.substr (eq + 1)); }
            else
            {
                const std::string k = t.substr (0, colon), a = t.substr (colon + 1);
                if (k.rfind ("osc", 0) == 0) list (k + ".", { "wave", "oct", "semi", "fine", "shape", "level", "route" }, a);
                else if (k.rfind ("env", 0) == 0) list (k + ".", { "a", "d", "s", "r" }, a);
                else if (k.rfind ("dr", 0) == 0) { const std::string d = "drone" + k.substr (2) + "."; set (d + "on", "1"); list (d, { "note", "wave", "level", "pan", "shape", "fm" }, a); }
                else if (k.rfind ("lfo", 0) == 0) { auto p = split (a, ','); if (p.size() != 3) { fail (t); continue; } set (k + ".wave", p[0]); if (p[1].find ('/') != std::string::npos) set (k + ".sync", p[1]); else { set (k + ".sync", "Free"); set (k + ".rate", p[1]); } set (k + ".depth", p[2]); }
                else if (k == "mod")
                {
                    const auto gt = a.find ('>'), e2 = a.find ('='), star = a.find ('*');
                    const auto src = kSources.find (a.substr (0, gt)); const int dst = gt == std::string::npos ? 0 : destFor (paramIndex (a.substr (gt + 1, e2 - gt - 1)));
                    if (src == kSources.end() || dst == 0 || slot >= kNumSlots) { fail ("bad mod " + a); continue; }
                    float* q = patch.values.data() + P::Slot1 + slot++ * P::SlotStride; q[P::SlSrc] = (float) src->second; q[P::SlDst] = (float) dst; q[P::SlAmt] = std::strtof (a.c_str() + e2 + 1, nullptr);
                    if (star != std::string::npos) { const auto via = kSources.find (a.substr (star + 1)); if (via == kSources.end()) fail ("bad via " + a); else q[P::SlVia] = (float) via->second; }
                }
                else if (k == "seq")
                {
                    const auto p = split (a, ','); if (p.size() != 5) { fail (t); continue; }
                    int scale = 0; for (size_t i = 0; i < scaleNames().size(); ++i) if (scaleNames()[i].rfind (p[1], 0) == 0) scale = (int) i;
                    const int len = std::atoi (p[3].c_str());
                    for (int b = 0; b < kNumPatterns; ++b) patch.patterns[(size_t) b] = makePattern ((uint32_t) (std::atoi (p[0].c_str()) + b * 1000), scale, std::strtof (p[2].c_str(), nullptr), len, std::atoi (p[4].c_str()));
                    set ("seq.on", "1"); set ("seq.trig", "Key_transpose"); set ("seq.length", p[3]);
                }
                else if (k.rfind ("lane", 0) == 0)
                {
                    const auto p = split (a, ','); const int dst = p.size() == 4 ? destFor (paramIndex (p[0])) : 0; if (dst == 0) { fail (t); continue; }
                    set (k + ".on", "1"); patch.values[(size_t) paramIndex (k + ".dest")] = (float) dst; set (k + ".depth", p[1]); set (k + ".rate", p[2]); set (k + ".smooth", p[3]);
                }
                else fail (t);
            }
        }
    }
};
}

const std::vector<std::string>& factoryCategories()
{
    static const std::vector<std::string> c { "Experimental Pads", "Dark Drones", "Organic Textures", "Cinematic Atmospheres", "Unstable Leads", "Rhythmic Sequences", "Noise Landscapes", "Generative Soundscapes", "Metallic Textures", "Polyphonic Experimental", "Extreme Sound Design" };
    return c;
}
const std::vector<FactoryInfo>& factoryPresets() { return kPresets; }
Patch buildFromRecipe (const std::string& r, std::string* e) { Builder b; b.run (r); if (e) *e = b.err; return b.patch; }
Patch buildFactoryPreset (int i, std::string* e)
{
    const auto& f = kPresets[(size_t) i]; Patch p = buildFromRecipe (f.recipe, e);
    p.name = f.name; p.category = factoryCategories()[(size_t) f.category]; p.values[P::PresetGain] = kTrims[i];
    return p;
}
}
