#include "Dsp/Board.h"
#include "Dsp/Common.h"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace gb
{
namespace
{

KnobInfo none()
{
    return { nullptr, "", 0.f, 1.f, 0, 0.5f, "" };
}

KnobInfo K (const char* name, const char* unit, float a, float b, int curve, float def, const char* tip)
{
    return { name, unit, a, b, curve, def, tip };
}

const KnobInfo* tableFor (int type)
{
    static const KnobInfo emptyK[kKnobs] = { none(), none(), none(), none(), none(), none(), none(), none() };
    static const KnobInfo squeeze[kKnobs] = {
        K ("Sustain", "%", 0, 100, 0, 0.32f, "How hard Squeeze holds the note. Higher is more compressed."),
        K ("Level", "dB", -12, 12, 0, 0.58f, "Output level after the compressor."),
        K ("Blend", "%", 0, 100, 0, 0.55f, "Dry blend. Fully left is the compressed signal."),
        K ("Attack", "ms", 0.5f, 40, 1, 0.28f, "How fast the compressor grabs."),
        K ("Release", "ms", 20, 400, 1, 0.35f, "How fast the compressor lets go."),
        K ("Tone", "%", 0, 100, 0, 0.55f, "A gentle tilt. Right of centre is brighter."),
        none(), none()
    };
    static const KnobInfo lift[kKnobs] = {
        K ("Gain", "dB", 0, 24, 0, 0.22f, "Clean boost. Unity is fully left."),
        K ("Tone", "%", 0, 100, 0, 0.52f, "Warm to bright tilt."),
        none(), none(), none(), none(), none(), none()
    };
    static const KnobInfo muffin[kKnobs] = {
        K ("Sustain", "%", 0, 100, 0, 0.62f, "Input gain into the clipped stages."),
        K ("Tone", "%", 0, 100, 0, 0.46f, "Left is dark, right is bright, centre scoops the mids."),
        K ("Level", "dB", -18, 6, 0, 0.62f, "Output level."),
        none(), none(), none(), none(), none()
    };
    static const KnobInfo bender[kKnobs] = {
        K ("Fuzz", "%", 0, 100, 0, 0.7f, "Asymmetric clip. High settings sputter when the gate is up."),
        K ("Tone", "%", 0, 100, 0, 0.48f, "Low-pass after the clip."),
        K ("Level", "dB", -18, 6, 0, 0.6f, "Output level."),
        K ("Gate", "%", 0, 100, 0, 0.42f, "Closes the note as it decays. Higher is a harder gate."),
        K ("Octave", "%", 0, 100, 0, 0.22f, "Blends in a rectified octave."),
        none(), none(), none()
    };
    static const KnobInfo rodent[kKnobs] = {
        K ("Gain", "%", 0, 100, 0, 0.58f, "Hard clip gain."),
        K ("Filter", "%", 0, 100, 0, 0.48f, "Low-pass after the clip. Right is brighter."),
        K ("Level", "dB", -18, 6, 0, 0.62f, "Output level."),
        none(), none(), none(), none(), none()
    };
    static const KnobInfo screamer[kKnobs] = {
        K ("Drive", "%", 0, 100, 0, 0.26f, "Mid-humped soft clip."),
        K ("Tone", "%", 0, 100, 0, 0.54f, "Low-pass on the clipped tone."),
        K ("Level", "dB", -12, 12, 0, 0.56f, "Output level."),
        none(), none(), none(), none(), none()
    };
    static const KnobInfo companion[kKnobs] = {
        K ("Fuzz", "%", 0, 100, 0, 0.78f, "Harsh, trebly fuzz."),
        K ("Tone", "%", 0, 100, 0, 0.72f, "How much top end is left in."),
        K ("Level", "dB", -18, 6, 0, 0.55f, "Output level."),
        K ("Gate", "%", 0, 100, 0, 0.38f, "Sputter gate. Higher chops the decay."),
        none(), none(), none(), none()
    };
    static const KnobInfo dive[kKnobs] = {
        K ("Interval", "st", -24, 24, 0, 0.5f, "Pitch interval. Centre is unison. Negative dives down."),
        K ("Mix", "%", 0, 100, 0, 0.75f, "Wet pitch versus the dry note."),
        K ("Moment", "%", 0, 100, 0, 1.f, "Treadle. Fully right is the latched interval. Automate it for a dive."),
        K ("Down Only", "%", 0, 100, 0, 0.f, "Above halfway, positive intervals are forced downward."),
        none(), none(), none(), none()
    };
    static const KnobInfo detune[kKnobs] = {
        K ("Cents", "cents", 0, 30, 0, 0.333f, "Stereo detune. 10 cents is a third of the way up."),
        K ("Mix", "%", 0, 100, 0, 0.42f, "Detuned sides versus the dry centre."),
        none(), none(), none(), none(), none(), none()
    };
    static const KnobInfo glide[kKnobs] = {
        K ("Depth", "st", 0, 5, 0, 0.35f, "How far the slow downward bend falls."),
        K ("Time", "ms", 80, 2200, 1, 0.42f, "Length of one downward bend."),
        K ("Mix", "%", 0, 100, 0, 0.55f, "Bent signal versus dry."),
        none(), none(), none(), none(), none()
    };
    static const KnobInfo ensemble[kKnobs] = {
        K ("Rate", "Hz", 0.1f, 8, 1, 0.32f, "Chorus rate."),
        K ("Depth", "%", 0, 100, 0, 0.38f, "Modulated delay depth."),
        K ("Mix", "%", 0, 100, 0, 0.4f, "Chorus versus dry."),
        none(), none(), none(), none(), none()
    };
    static const KnobInfo dimension[kKnobs] = {
        K ("Mode", "", 1, 4, 0, 0.4f, "Four chorus spacings. Higher modes are wider."),
        K ("Mix", "%", 0, 100, 0, 0.48f, "Effect versus dry."),
        none(), none(), none(), none(), none(), none()
    };
    static const KnobInfo jet[kKnobs] = {
        K ("Rate", "Hz", 0.05f, 10, 1, 0.28f, "Flanger rate."),
        K ("Depth", "%", 0, 100, 0, 0.45f, "Sweep width."),
        K ("Feedback", "%", 0, 100, 0, 0.42f, "Resonance. The top of the knob will sing."),
        K ("Mix", "%", 0, 100, 0, 0.4f, "Flanger versus dry."),
        none(), none(), none(), none()
    };
    static const KnobInfo phase[kKnobs] = {
        K ("Rate", "Hz", 0.05f, 8, 1, 0.22f, "Phaser rate."),
        K ("Depth", "%", 0, 100, 0, 0.6f, "Sweep width."),
        K ("Feedback", "%", 0, 100, 0, 0.28f, "Resonance of the notches."),
        K ("Mix", "%", 0, 100, 0, 0.45f, "Phaser versus dry."),
        none(), none(), none(), none()
    };
    static const KnobInfo wobble[kKnobs] = {
        K ("Rate", "Hz", 0.1f, 12, 1, 0.3f, "Tremolo or vibrato rate."),
        K ("Depth", "%", 0, 100, 0, 0.48f, "How deep the movement goes."),
        K ("Shape", "%", 0, 100, 0, 0.15f, "Sine toward square."),
        K ("Mode", "", 0, 1, 0, 0.f, "Below halfway is tremolo. Above is vibrato."),
        none(), none(), none(), none()
    };
    static const KnobInfo pan[kKnobs] = {
        K ("Rate", "Hz", 0.1f, 12, 1, 0.3f, "Pan or tremolo rate."),
        K ("Depth", "%", 0, 100, 0, 0.55f, "Stereo swing."),
        K ("Mode", "", 0, 1, 0, 0.f, "Below halfway the sides move apart. Above is mono tremolo."),
        none(), none(), none(), none(), none()
    };
    static const KnobInfo digital[kKnobs] = {
        K ("Time", "ms", 20, 2000, 1, 0.28f, "Delay time, or a note division when Sync is up."),
        K ("Feedback", "%", 0, 100, 0, 0.32f, "Repeats. The top of the knob will self-oscillate."),
        K ("Mix", "%", 0, 100, 0, 0.28f, "Delay versus dry."),
        K ("Mod", "%", 0, 100, 0, 0.12f, "A little movement on the delay time."),
        K ("Sync", "%", 0, 100, 0, 0.f, "Above halfway, Time picks a tempo division."),
        K ("Hold", "%", 0, 100, 0, 0.f, "Above halfway, the current loop is held."),
        none(), none()
    };
    static const KnobInfo tape[kKnobs] = {
        K ("Time", "ms", 40, 1200, 1, 0.36f, "Tape delay time, or a division when Sync is up."),
        K ("Feedback", "%", 0, 100, 0, 0.4f, "Repeats, each one darker. The top will sing."),
        K ("Mix", "%", 0, 100, 0, 0.32f, "Echo versus dry."),
        K ("Wobble", "%", 0, 100, 0, 0.38f, "Wow and flutter."),
        K ("Sync", "%", 0, 100, 0, 0.f, "Above halfway, Time picks a tempo division."),
        K ("Hold", "%", 0, 100, 0, 0.f, "Above halfway, the tape loop is held."),
        none(), none()
    };
    static const KnobInfo reverseR[kKnobs] = {
        K ("Size", "%", 0, 100, 0, 0.48f, "Room size inside the reverse tank."),
        K ("Decay", "s", 0.2f, 2.8f, 0, 0.45f, "How long the forward tank rings before it is reversed."),
        K ("Pre-delay", "ms", 0, 180, 1, 0.22f, "Delay before the tank."),
        K ("Liveness", "%", 0, 100, 0, 0.58f, "Highs in the tank. Left is darker."),
        K ("Reverse", "ms", 80, 1100, 1, 0.34f, "Length of the reversed swell."),
        K ("Mix", "%", 0, 100, 0, 0.8f, "Wet mix. Fully right is the reverse only."),
        K ("Width", "%", 0, 100, 0, 0.72f, "Stereo width of the wet path."),
        K ("Tone", "%", 0, 100, 0, 0.5f, "Tilt on the wet path.")
    };
    static const KnobInfo gated[kKnobs] = {
        K ("Size", "%", 0, 100, 0, 0.4f, "Room size."),
        K ("Decay", "s", 0.12f, 1.4f, 0, 0.35f, "Tank decay. Kept short so the gate can cut it."),
        K ("Pre-delay", "ms", 0, 180, 1, 0.18f, "Delay before the tank."),
        K ("Liveness", "%", 0, 100, 0, 0.5f, "Highs in the tank."),
        K ("Reverse", "ms", 60, 800, 1, 0.4f, "Length of the swell before the gate shuts."),
        K ("Mix", "%", 0, 100, 0, 0.75f, "Wet mix, up to fully wet."),
        K ("Width", "%", 0, 100, 0, 0.6f, "Stereo width of the wet path."),
        K ("Tone", "%", 0, 100, 0, 0.48f, "Tilt on the wet path.")
    };
    static const KnobInfo bloom[kKnobs] = {
        K ("Size", "%", 0, 100, 0, 0.5f, "Room size."),
        K ("Decay", "s", 0.4f, 8, 1, 0.4f, "Tail length."),
        K ("Pre-delay", "ms", 0, 180, 1, 0.16f, "Delay before the bloom."),
        K ("Liveness", "%", 0, 100, 0, 0.42f, "Highs. Left is the lo-fi dark side."),
        K ("Bloom", "%", 0, 100, 0, 0.55f, "How slowly the tail opens after the note."),
        K ("Mix", "%", 0, 100, 0, 0.28f, "Wet mix, up to fully wet."),
        K ("Width", "%", 0, 100, 0, 0.7f, "Stereo width of the wet path."),
        K ("Tone", "%", 0, 100, 0, 0.42f, "Tilt on the wet path.")
    };
    static const KnobInfo dark[kKnobs] = {
        K ("Size", "%", 0, 100, 0, 0.72f, "Size of the dark tank."),
        K ("Decay", "s", 2, 20, 1, 0.55f, "Tail length. The top is very long."),
        K ("Pre-delay", "ms", 0, 200, 1, 0.2f, "Delay before the tail."),
        K ("Liveness", "%", 0, 100, 0, 0.22f, "Highs. Leave this low for the dark tail."),
        K ("Mod", "%", 0, 100, 0, 0.4f, "Slow motion inside the tank."),
        K ("Mix", "%", 0, 100, 0, 0.4f, "Wet mix, up to fully wet."),
        K ("Width", "%", 0, 100, 0, 0.85f, "Stereo width of the wet path."),
        K ("Tone", "%", 0, 100, 0, 0.28f, "Tilt on the wet path.")
    };
    static const KnobInfo soft[kKnobs] = {
        K ("Size", "%", 0, 100, 0, 0.55f, "Room size."),
        K ("Decay", "s", 0.4f, 8, 1, 0.48f, "Tail length."),
        K ("Pre-delay", "ms", 0, 180, 1, 0.2f, "Delay before the wash."),
        K ("Liveness", "%", 0, 100, 0, 0.48f, "Highs in the tank."),
        K ("Mod", "%", 0, 100, 0, 0.46f, "Chorus depth on the wet path."),
        K ("Mix", "%", 0, 100, 0, 0.4f, "Wet mix, up to fully wet."),
        K ("Width", "%", 0, 100, 0, 0.8f, "Stereo width of the wet path."),
        K ("Tone", "%", 0, 100, 0, 0.4f, "Soft tilt on the wet path.")
    };
    static const KnobInfo stack[kKnobs] = {
        K ("Gain", "%", 0, 100, 0, 0.62f, "Preamp gain. The top is well into breakup."),
        K ("Bass", "dB", -12, 12, 0, 0.55f, "Low shelf."),
        K ("Mid", "dB", -12, 12, 0, 0.58f, "Mid peak."),
        K ("Treble", "dB", -12, 12, 0, 0.52f, "High shelf."),
        K ("Presence", "dB", -12, 12, 0, 0.56f, "Upper presence."),
        K ("Master", "dB", -18, 6, 0, 0.62f, "Power-amp level into the cab."),
        none(), none()
    };
    static const KnobInfo combo[kKnobs] = {
        K ("Gain", "%", 0, 100, 0, 0.2f, "Preamp gain. Low settings stay clean and bright."),
        K ("Bass", "dB", -12, 12, 0, 0.5f, "Low shelf."),
        K ("Treble", "dB", -12, 12, 0, 0.64f, "High shelf, the chime."),
        K ("Cut", "%", 0, 100, 0, 0.28f, "High cut. Fully left is the brightest."),
        K ("Master", "dB", -18, 6, 0, 0.6f, "Level into the cab."),
        none(), none(), none()
    };
    static const KnobInfo graphic[kKnobs] = {
        K ("100 Hz", "dB", -12, 12, 0, 0.5f, "100 Hz band."),
        K ("200 Hz", "dB", -12, 12, 0, 0.5f, "200 Hz band."),
        K ("400 Hz", "dB", -12, 12, 0, 0.5f, "400 Hz band."),
        K ("800 Hz", "dB", -12, 12, 0, 0.5f, "800 Hz band."),
        K ("1.6 kHz", "dB", -12, 12, 0, 0.5f, "1.6 kHz band."),
        K ("3.2 kHz", "dB", -12, 12, 0, 0.5f, "3.2 kHz band."),
        K ("6.4 kHz", "dB", -12, 12, 0, 0.5f, "6.4 kHz band."),
        K ("Level", "dB", -12, 12, 0, 0.5f, "Output level of the graphic.")
    };

    switch (type)
    {
        case Squeeze: return squeeze;
        case Lift: return lift;
        case Muffin: return muffin;
        case Bender: return bender;
        case Rodent: return rodent;
        case Screamer: return screamer;
        case Companion: return companion;
        case Dive: return dive;
        case Detune: return detune;
        case Glide: return glide;
        case Ensemble: return ensemble;
        case Dimension: return dimension;
        case Jet: return jet;
        case Phase: return phase;
        case Wobble: return wobble;
        case PanTrem: return pan;
        case Digital: return digital;
        case Tape: return tape;
        case ReverseRoom: return reverseR;
        case GatedReverse: return gated;
        case Bloom: return bloom;
        case DarkVast: return dark;
        case SoftFocus: return soft;
        case Stack: return stack;
        case Combo: return combo;
        case Graphic: return graphic;
        default: return emptyK;
    }
}

const char* kTypeNames[TypeCount] = {
    "Empty", "Squeeze", "Lift", "Muffin Fuzz", "Bender Fuzz", "Rodent", "Screamer", "Companion",
    "Dive", "Detune", "Glide", "Ensemble", "Dimension", "Jet", "Phaser", "Wobble", "Pan Trem",
    "Digital", "Tape Echo", "Reverse Room", "Gated Reverse", "Bloom", "Dark Vast", "Soft Focus",
    "Stack", "Combo", "Graphic"
};

} // namespace

const char* typeName (int type)
{
    if (type < 0 || type >= TypeCount)
        return "Empty";
    return kTypeNames[type];
}

const KnobInfo& knobInfo (int type, int knob)
{
    static const KnobInfo fallback = none();
    if (knob < 0 || knob >= kKnobs)
        return fallback;
    return tableFor (type)[knob];
}

int knobCount (int type)
{
    int n = 0;
    for (int i = 0; i < kKnobs; ++i)
        if (knobInfo (type, i).name != nullptr)
            ++n;
    return n;
}

float displayFromNorm (int type, int knob, float norm)
{
    const auto& info = knobInfo (type, knob);
    norm = clampf (norm, 0.f, 1.f);
    if (info.name == nullptr)
        return norm;
    if (info.curve == 2 && info.dmin > 0.f && info.dmax > info.dmin)
        return info.dmin * std::pow (info.dmax / info.dmin, norm);
    float t = norm;
    if (info.curve == 1)
        t = norm * norm;
    return info.dmin + (info.dmax - info.dmin) * t;
}

float normFromDisplay (int type, int knob, float display)
{
    const auto& info = knobInfo (type, knob);
    if (info.name == nullptr)
        return clampf (display, 0.f, 1.f);
    if (info.curve == 2 && info.dmin > 0.f && info.dmax > info.dmin)
    {
        display = clampf (display, info.dmin, info.dmax);
        return clampf (std::log (display / info.dmin) / std::log (info.dmax / info.dmin), 0.f, 1.f);
    }
    const float span = info.dmax - info.dmin;
    if (std::fabs (span) < 1.0e-8f)
        return 0.f;
    float t = clampf ((display - info.dmin) / span, 0.f, 1.f);
    if (info.curve == 1)
        return std::sqrt (t);
    return t;
}

float delayTimeSeconds (int type, float timeNorm, float syncNorm, float tempo)
{
    if (syncNorm >= 0.5f)
    {
        const float beats[9] = { 0.25f, 0.5f, 0.75f, 1.f, 1.5f, 2.f, 3.f, 4.f, 8.f };
        int i = (int) std::lround (clampf (timeNorm, 0.f, 1.f) * 8.f);
        i = std::max (0, std::min (8, i));
        const float bpm = clampf (tempo, 20.f, 400.f);
        return beats[i] * 60.f / bpm;
    }
    return std::max (0.001f, displayFromNorm (type, 0, timeNorm) / 1000.f);
}

int reverseSamples (int type, const float* k, double sr)
{
    if (! isReverseType (type) || k == nullptr || sr <= 0.0)
        return 0;
    const float ms = displayFromNorm (type, 4, k[4]);
    const int n = (int) std::lround (ms * 0.001 * sr);
    const int cap = (int) std::lround (sr * 1.3);
    return std::max (32, std::min (cap, n));
}

EngineState defaultState()
{
    EngineState s;
    s.inDb = 0.f;
    s.outDb = 0.f;
    s.width = 100.f;
    s.abMix = 50.f;
    s.wetHp = 30.f;
    s.wetLp = 18000.f;
    s.split = 0.f;
    s.wall = 0.f;
    s.limit = 1.f;
    const int types[8] = { Squeeze, Screamer, Detune, Ensemble, Digital, Bloom, Combo, Graphic };
    for (int i = 0; i < kSlots; ++i)
    {
        s.slot[i].type = (float) Empty;
        s.slot[i].bypass = 1.f;
        s.slot[i].path = 0.f;
        s.slot[i].pos = (float) i;
        for (int k = 0; k < kKnobs; ++k)
            s.slot[i].k[k] = 0.5f;
    }
    for (int i = 0; i < 8; ++i)
    {
        s.slot[i].type = (float) types[i];
        s.slot[i].bypass = 0.f;
        for (int k = 0; k < kKnobs; ++k)
            s.slot[i].k[k] = knobInfo (types[i], k).name != nullptr ? knobInfo (types[i], k).def : 0.5f;
    }
    return s;
}

float stateGet (const EngineState& s, int index)
{
    if (index < 0 || index >= kParamCount)
        return 0.f;
    switch (index)
    {
        case 0: return s.inDb;
        case 1: return s.outDb;
        case 2: return s.width;
        case 3: return s.abMix;
        case 4: return s.wetHp;
        case 5: return s.wetLp;
        case 6: return s.split;
        case 7: return s.wall;
        case 8: return s.limit;
        default: break;
    }
    const int rel = index - kGlobals;
    const int slot = rel / kPerSlot;
    const int field = rel % kPerSlot;
    const auto& sl = s.slot[slot];
    switch (field)
    {
        case 0: return sl.type;
        case 1: return sl.bypass;
        case 2: return sl.path;
        case 3: return sl.pos;
        default: return sl.k[field - 4];
    }
}

void stateSet (EngineState& s, int index, float value)
{
    if (index < 0 || index >= kParamCount)
        return;
    switch (index)
    {
        case 0: s.inDb = value; return;
        case 1: s.outDb = value; return;
        case 2: s.width = value; return;
        case 3: s.abMix = value; return;
        case 4: s.wetHp = value; return;
        case 5: s.wetLp = value; return;
        case 6: s.split = value; return;
        case 7: s.wall = value; return;
        case 8: s.limit = value; return;
        default: break;
    }
    const int rel = index - kGlobals;
    const int slot = rel / kPerSlot;
    const int field = rel % kPerSlot;
    auto& sl = s.slot[slot];
    switch (field)
    {
        case 0: sl.type = value; return;
        case 1: sl.bypass = value; return;
        case 2: sl.path = value; return;
        case 3: sl.pos = value; return;
        default: sl.k[field - 4] = value; return;
    }
}

OrderList computeOrder (const EngineState& s)
{
    OrderList out;
    const bool split = s.split >= 0.5f;
    const bool wall = s.wall >= 0.5f;

    auto pushSorted = [&] (int* dest, int& n, int pathFilter)
    {
        int idx[kSlots];
        int rank[kSlots];
        float pos[kSlots];
        int m = 0;
        for (int i = 0; i < kSlots; ++i)
        {
            const int type = (int) std::lround (s.slot[i].type);
            if (type <= Empty || type >= TypeCount)
                continue;
            if (categoryOf (type) == CatEq)
                continue;
            int path = split ? (int) std::lround (s.slot[i].path) : 0;
            path = std::max (0, std::min (2, path));
            if (path != pathFilter)
                continue;
            idx[m] = i;
            rank[m] = wall ? wallRank (categoryOf (type)) : 0;
            pos[m] = s.slot[i].pos;
            ++m;
        }
        for (int a = 0; a < m; ++a)
            for (int b = a + 1; b < m; ++b)
            {
                const bool swap = rank[b] < rank[a]
                                  || (rank[b] == rank[a] && (pos[b] < pos[a]
                                      || (pos[b] == pos[a] && idx[b] < idx[a])));
                if (swap)
                {
                    std::swap (idx[a], idx[b]);
                    std::swap (rank[a], rank[b]);
                    std::swap (pos[a], pos[b]);
                }
            }
        for (int i = 0; i < m; ++i)
            dest[i] = idx[i];
        n = m;
    };

    pushSorted (out.series, out.nSeries, 0);
    pushSorted (out.pathA, out.nA, 1);
    pushSorted (out.pathB, out.nB, 2);

    // The graphic is the end of the chain, after the series pedals and after
    // the A/B mix, so it trims the sound that leaves the board.
    int eq[kSlots];
    float eqPos[kSlots];
    int nEq = 0;
    for (int i = 0; i < kSlots; ++i)
    {
        const int type = (int) std::lround (s.slot[i].type);
        if (categoryOf (type) != CatEq)
            continue;
        eq[nEq] = i;
        eqPos[nEq] = s.slot[i].pos;
        ++nEq;
    }
    for (int a = 0; a < nEq; ++a)
        for (int b = a + 1; b < nEq; ++b)
            if (eqPos[b] < eqPos[a] || (eqPos[b] == eqPos[a] && eq[b] < eq[a]))
            {
                std::swap (eq[a], eq[b]);
                std::swap (eqPos[a], eqPos[b]);
            }
    for (int i = 0; i < nEq; ++i)
        out.post[i] = eq[i];
    out.nPost = nEq;
    return out;
}

const std::vector<Spec>& specs()
{
    static const std::vector<Spec> table = [] {
        std::vector<Spec> v;
        v.reserve (kParamCount);
        const EngineState def = defaultState();
        auto add = [&] (Spec s)
        {
            v.push_back (std::move (s));
        };
        auto flot = [&] (const char* id, const char* name, float min, float max, float skew, const char* unit, int index)
        {
            Spec s;
            s.id = id;
            s.name = name;
            s.unit = unit;
            s.kind = Kind::Float;
            s.min = min;
            s.max = max;
            s.def = stateGet (def, index);
            s.skew = skew;
            add (std::move (s));
        };
        auto boolean = [&] (const char* id, const char* name, int index)
        {
            Spec s;
            s.id = id;
            s.name = name;
            s.kind = Kind::Bool;
            s.min = 0.f;
            s.max = 1.f;
            s.def = stateGet (def, index);
            add (std::move (s));
        };
        auto choice = [&] (const char* id, const char* name, const std::vector<std::string>& choices, int index, int slot)
        {
            Spec s;
            s.id = id;
            s.name = name;
            s.kind = Kind::Choice;
            s.min = 0.f;
            s.max = (float) (choices.size() - 1);
            s.def = stateGet (def, index);
            s.choices = choices;
            s.slot = slot;
            add (std::move (s));
        };

        flot ("in_db", "Input Gain", -24.f, 24.f, 1.f, "dB", 0);
        flot ("out_db", "Output Gain", -24.f, 24.f, 1.f, "dB", 1);
        flot ("width", "Stereo Width", 0.f, 200.f, 1.f, "%", 2);
        flot ("ab_mix", "Path Mix", 0.f, 100.f, 1.f, "%", 3);
        flot ("wet_hp", "Wet Low Cut", 20.f, 800.f, 0.5f, "Hz", 4);
        flot ("wet_lp", "Wet High Cut", 1500.f, 20000.f, 0.4f, "Hz", 5);
        boolean ("split", "Split Paths", 6);
        boolean ("wall", "Wall Order", 7);
        boolean ("limit", "Safety Limit", 8);

        std::vector<std::string> types;
        for (int t = 0; t < TypeCount; ++t)
            types.emplace_back (kTypeNames[t]);
        const std::vector<std::string> paths = { "Series", "Path A", "Path B" };

        for (int slot = 0; slot < kSlots; ++slot)
        {
            const std::string sn = std::to_string (slot + 1);
            const int base = kGlobals + slot * kPerSlot;
            choice (("s" + sn + "_type").c_str(), ("Slot " + sn + " Type").c_str(), types, base + 0, slot);
            {
                Spec s;
                s.id = "s" + sn + "_bypass";
                s.name = "Slot " + sn + " Bypass";
                s.kind = Kind::Bool;
                s.min = 0.f;
                s.max = 1.f;
                s.def = stateGet (def, base + 1);
                s.slot = slot;
                add (std::move (s));
            }
            choice (("s" + sn + "_path").c_str(), ("Slot " + sn + " Path").c_str(), paths, base + 2, slot);
            {
                Spec s;
                s.id = "s" + sn + "_pos";
                s.name = "Slot " + sn + " Position";
                s.unit = "";
                s.kind = Kind::Float;
                s.min = 0.f;
                s.max = (float) (kSlots - 1);
                s.def = stateGet (def, base + 3);
                s.skew = 1.f;
                s.slot = slot;
                add (std::move (s));
            }
            for (int k = 0; k < kKnobs; ++k)
            {
                Spec s;
                s.id = "s" + sn + "_k" + std::to_string (k + 1);
                s.name = "Slot " + sn + " Knob " + std::to_string (k + 1);
                s.kind = Kind::Float;
                s.min = 0.f;
                s.max = 1.f;
                s.def = stateGet (def, base + 4 + k);
                s.skew = 1.f;
                s.slot = slot;
                s.knob = k;
                add (std::move (s));
            }
        }
        return v;
    }();
    return table;
}

std::string writePresetText (const std::string& name, const EngineState& s)
{
    std::ostringstream o;
    o.setf (std::ios::fixed);
    o.precision (7);
    o << "GAZEBOARD 1\n";
    o << "name=" << name << "\n";
    const auto& sp = specs();
    for (int i = 0; i < kParamCount; ++i)
        o << sp[(size_t) i].id << "=" << stateGet (s, i) << "\n";
    return o.str();
}

bool readPresetText (const std::string& text, std::string& name, EngineState& s)
{
    if (text.find ("GAZEBOARD 1") == std::string::npos)
        return false;
    s = defaultState();
    name.clear();
    std::istringstream in (text);
    std::string line;
    bool any = false;
    while (std::getline (in, line))
    {
        if (! line.empty() && line.back() == '\r')
            line.pop_back();
        const auto eq = line.find ('=');
        if (eq == std::string::npos)
            continue;
        const std::string key = line.substr (0, eq);
        const std::string val = line.substr (eq + 1);
        if (key == "name")
        {
            name = val;
            continue;
        }
        const auto& sp = specs();
        for (int i = 0; i < kParamCount; ++i)
        {
            if (sp[(size_t) i].id == key)
            {
                try
                {
                    stateSet (s, i, std::stof (val));
                    any = true;
                }
                catch (...)
                {
                    return false;
                }
                break;
            }
        }
    }
    return any;
}

} // namespace gb
