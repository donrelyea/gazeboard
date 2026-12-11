#include "Dsp/Presets.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <vector>

namespace gb
{
namespace
{

void blank (EngineState& s)
{
    s = defaultState();
    for (int i = 0; i < kSlots; ++i)
    {
        s.slot[i].type = (float) Empty;
        s.slot[i].bypass = 1.f;
        s.slot[i].path = 0.f;
        s.slot[i].pos = (float) i;
        for (int k = 0; k < kKnobs; ++k)
            s.slot[i].k[k] = knobInfo (Empty, k).def;
    }
}

void ensureFlatGraphic (EngineState& s)
{
    int others[kSlots];
    int nOthers = 0;
    int graphic = -1;
    for (int i = 0; i < kSlots; ++i)
    {
        const int type = (int) std::lround (s.slot[i].type);
        if (type == Empty)
            continue;
        if (type == Graphic)
            graphic = i;
        else
            others[nOthers++] = i;
    }

    const bool alreadyLast = graphic >= 0 && [&]
    {
        const float pos = s.slot[graphic].pos;
        for (int n = 0; n < nOthers; ++n)
        {
            const int i = others[n];
            if (s.slot[i].pos > pos || (s.slot[i].pos == pos && i > graphic))
                return false;
        }
        return true;
    }();

    if (alreadyLast)
    {
        s.slot[graphic].bypass = 0.f;
        s.slot[graphic].path = 0.f;
        for (int k = 0; k < kKnobs; ++k)
            s.slot[graphic].k[k] = 0.5f;
        return;
    }

    if (graphic >= 0)
    {
        s.slot[graphic].type = (float) Empty;
        s.slot[graphic].bypass = 1.f;
    }

    int dest = -1;
    for (int i = 0; i < kSlots; ++i)
        if ((int) std::lround (s.slot[i].type) == Empty)
        {
            dest = i;
            break;
        }
    if (dest < 0 && nOthers > 0)
    {
        // Every slot is full. Drop the last non-amp pedal so the graphic
        // can sit at the end. No current factory board hits this.
        dest = others[nOthers - 1];
        for (int n = nOthers - 1; n >= 0; --n)
        {
            const int type = (int) std::lround (s.slot[others[n]].type);
            if (categoryOf (type) != CatAmp)
            {
                dest = others[n];
                break;
            }
        }
    }
    if (dest < 0)
        return;

    float pos = 0.f;
    for (int n = 0; n < nOthers; ++n)
        if (others[n] != dest)
            pos = std::max (pos, s.slot[others[n]].pos + 1.f);
    s.slot[dest].type = (float) Graphic;
    s.slot[dest].bypass = 0.f;
    s.slot[dest].path = 0.f;
    s.slot[dest].pos = pos;
    for (int k = 0; k < kKnobs; ++k)
        s.slot[dest].k[k] = 0.5f;
}

int add (EngineState& s, int n, int type, std::initializer_list<float> ks, int path = 0)
{
    if (n < 0 || n >= kSlots)
        return n;
    auto& sl = s.slot[n];
    sl.type = (float) type;
    sl.bypass = 0.f;
    sl.path = (float) path;
    sl.pos = (float) n;
    for (int k = 0; k < kKnobs; ++k)
        sl.k[k] = knobInfo (type, k).name != nullptr ? knobInfo (type, k).def : 0.5f;
    int i = 0;
    for (float v : ks)
    {
        if (i < kKnobs)
            sl.k[i++] = v;
    }
    return n + 1;
}

const std::vector<Preset>& all()
{
    static const std::vector<Preset> table = [] {
        std::vector<Preset> p;
        auto push = [&] (const char* name, const char* cat, const char* source, const char* conf, bool ear, EngineState s)
        {
            ensureFlatGraphic (s);
            p.push_back ({ name, cat, source, conf, ear, std::move (s) });
        };

        push ("Init", "Init", "Default category order from the research block list.", "High", false, defaultState());

        {
            EngineState s;
            blank (s);
            int n = 0;
            n = add (s, n, Squeeze, { 0.3f, 0.56f, 0.4f, 0.25f, 0.35f, 0.52f });
            n = add (s, n, Rodent, { 0.48f, 0.42f, 0.58f });
            n = add (s, n, ReverseRoom, { 0.5f, 0.48f, 0.2f, 0.56f, 0.52f, 0.92f, 0.7f, 0.48f });
            n = add (s, n, Stack, { 0.7f, 0.56f, 0.6f, 0.54f, 0.58f, 0.58f });
            s.wall = 1.f;
            push ("Wall of Sound", "Generic",
                  "Generic form of the Shields order: reverb before drive and amp. The Wall switch is on, so the stored positions stay in the default category order while the engine plays reverb first.",
                  "High", true, s);
        }
        {
            EngineState s;
            blank (s);
            int n = 0;
            n = add (s, n, Lift, { 0.18f, 0.6f });
            n = add (s, n, Detune, { 0.34f, 0.48f });
            n = add (s, n, Ensemble, { 0.28f, 0.34f, 0.42f });
            n = add (s, n, Digital, { 0.34f, 0.38f, 0.34f, 0.18f, 0.f, 0.f });
            n = add (s, n, SoftFocus, { 0.58f, 0.52f, 0.22f, 0.5f, 0.55f, 0.48f, 0.82f, 0.38f });
            n = add (s, n, Combo, { 0.16f, 0.48f, 0.66f, 0.22f, 0.58f });
            push ("Dream Pop Shimmer", "Generic", "A clean, detuned, chorused wash. Not a specific rig.", "Voiced", true, s);
        }
        {
            EngineState s;
            blank (s);
            int n = 0;
            n = add (s, n, Glide, { 0.55f, 0.48f, 0.72f });
            n = add (s, n, ReverseRoom, { 0.46f, 0.4f, 0.16f, 0.52f, 0.48f, 0.55f, 0.6f, 0.5f });
            n = add (s, n, Combo, { 0.28f, 0.5f, 0.6f, 0.3f, 0.6f });
            push ("Glide", "Generic",
                  "Slow downward pitch bends in front of a reverse wash, in the spirit of a loose tremolo arm. The depth and speed are not from a measured take.",
                  "Low", true, s);
        }
        {
            EngineState s;
            blank (s);
            int n = 0;
            n = add (s, n, Bender, { 0.78f, 0.46f, 0.58f, 0.62f, 0.28f });
            n = add (s, n, Stack, { 0.58f, 0.52f, 0.6f, 0.5f, 0.52f, 0.56f });
            push ("Fuzz Gate Chug", "Generic",
                  "Gated octave fuzz into a cranked stack. Inspired by the gating Alan Moulder remembered from the Mayer fuzz pair, not a recalled knob setting.",
                  "Medium", true, s);
        }
        {
            EngineState s;
            blank (s);
            int n = 0;
            n = add (s, n, Glide, { 0.42f, 0.5f, 0.5f });
            n = add (s, n, ReverseRoom, { 0.4f, 0.5f, 0.28f, 0.6f, 0.56f, 1.f, 0.55f, 0.5f });
            n = add (s, n, Stack, { 0.78f, 0.54f, 0.62f, 0.56f, 0.6f, 0.57f });
            push ("Shields Reverse", "Signature",
                  "Kevin Shields, Loveless studio method, Sound On Sound (May 2018): reverse reverb at full mix into the amp that makes the distortion. Glide stands in for the tremolo-arm bend and sits in front of the reverse. Forum room-size numbers are not used. Knobs other than the full wet mix are voiced by ear.",
                  "High", true, s);
        }
        {
            EngineState s;
            blank (s);
            int n = 0;
            n = add (s, n, Rodent, { 0.42f, 0.5f, 0.56f });
            n = add (s, n, Screamer, { 0.34f, 0.55f, 0.58f });
            n = add (s, n, Ensemble, { 0.26f, 0.32f, 0.38f });
            n = add (s, n, Phase, { 0.16f, 0.48f, 0.22f, 0.4f });
            n = add (s, n, Digital, { 0.32f, 0.36f, 0.32f, 0.1f, 0.f, 0.f });
            n = add (s, n, SoftFocus, { 0.6f, 0.5f, 0.24f, 0.52f, 0.5f, 0.46f, 0.8f, 0.42f });
            n = add (s, n, Combo, { 0.14f, 0.5f, 0.62f, 0.24f, 0.6f });
            push ("Slowdive Savill", "Signature",
                  "Christian Savill, 1993, Guitar Geek diagram: RAT, OD-2, chorus, phaser, DD-3, FX500, into clean stereo amps. Soft Focus stands in for the FX500. Ensemble stands in for the Yamaha chorus. Knob positions are not on the diagram.",
                  "Medium", true, s);
        }
        {
            EngineState s;
            blank (s);
            int n = 0;
            n = add (s, n, PanTrem, { 0.26f, 0.45f, 0.f });
            n = add (s, n, Screamer, { 0.3f, 0.52f, 0.56f });
            n = add (s, n, Rodent, { 0.5f, 0.4f, 0.55f });
            n = add (s, n, Phase, { 0.14f, 0.55f, 0.2f, 0.42f });
            n = add (s, n, Detune, { 0.28f, 0.36f });
            n = add (s, n, Digital, { 0.3f, 0.4f, 0.3f, 0.12f, 0.f, 0.f });
            n = add (s, n, Tape, { 0.42f, 0.34f, 0.22f, 0.3f, 0.f, 0.f });
            n = add (s, n, Combo, { 0.12f, 0.48f, 0.58f, 0.2f, 0.58f });
            push ("Slowdive Halstead", "Signature",
                  "Neil Halstead, 1993, Guitar Geek diagram: PN-2, OD-2, RAT, phaser, pitch, two DD-3s, then a rack, into JC-120s. Detune stands in for the PS-2. The second delay is the tape echo. Knobs are voiced.",
                  "Medium", true, s);
        }
        {
            EngineState s;
            blank (s);
            int n = 0;
            n = add (s, n, Squeeze, { 0.48f, 0.6f, 0.25f, 0.22f, 0.4f, 0.5f });
            n = add (s, n, Lift, { 0.28f, 0.55f });
            n = add (s, n, Rodent, { 0.4f, 0.5f, 0.55f });
            n = add (s, n, Digital, { 0.36f, 0.42f, 0.4f, 0.12f, 0.f, 0.f });
            n = add (s, n, DarkVast, { 0.7f, 0.6f, 0.18f, 0.24f, 0.35f, 0.42f, 0.88f, 0.3f });
            n = add (s, n, Combo, { 0.22f, 0.5f, 0.58f, 0.32f, 0.58f });
            push ("Ride Bell", "Signature",
                  "Andy Bell, Premier Guitar (2015 and 2016): compressor always on, a boost, delays as the main space, RAT for general distortion, and the Eventide Space Black Hole setting as the shoegaze reverb. Dark Vast stands in for Black Hole. Knobs are voiced.",
                  "High", true, s);
        }
        {
            EngineState s;
            blank (s);
            int n = 0;
            n = add (s, n, Rodent, { 0.36f, 0.55f, 0.54f });
            n = add (s, n, Screamer, { 0.32f, 0.58f, 0.57f });
            n = add (s, n, Ensemble, { 0.3f, 0.36f, 0.4f });
            n = add (s, n, Graphic, { 0.52f, 0.5f, 0.48f, 0.5f, 0.54f, 0.56f, 0.52f, 0.58f });
            n = add (s, n, Digital, { 0.28f, 0.34f, 0.34f, 0.08f, 0.f, 0.f });
            n = add (s, n, Stack, { 0.4f, 0.52f, 0.56f, 0.54f, 0.5f, 0.58f });
            push ("Lush Berenyi", "Signature",
                  "Miki Berenyi, 1994 Guitar Geek diagram, and her later note that the Boss pedals were for delay and chorus ambience with dirt to cut through. Rodent stands in for the DS-1, Screamer for the SD-1, Ensemble for the CH-1. The graphic is a small level lift. Knobs are voiced.",
                  "Medium", true, s);
        }
        {
            EngineState s;
            blank (s);
            int n = 0;
            n = add (s, n, Rodent, { 0.52f, 0.46f, 0.55f });
            n = add (s, n, Screamer, { 0.3f, 0.5f, 0.56f });
            n = add (s, n, Bloom, { 0.48f, 0.42f, 0.12f, 0.4f, 0.5f, 0.4f, 0.66f, 0.4f });
            n = add (s, n, Stack, { 0.34f, 0.5f, 0.55f, 0.52f, 0.48f, 0.58f });
            push ("Chapterhouse", "Signature",
                  "Andrew Sherriff, 1992 Guitar Geek diagram, as read in the research: RAT into SD-1 into Midiverb III into the amp. Bloom stands in for the Midiverb. Knobs are voiced. Stephen Patman's Big Muff is a different Chapterhouse chain and is not this preset.",
                  "Medium", true, s);
        }
        {
            EngineState s;
            blank (s);
            int n = 0;
            n = add (s, n, Muffin, { 0.58f, 0.42f, 0.55f });
            n = add (s, n, Tape, { 0.4f, 0.48f, 0.38f, 0.42f, 0.f, 0.f });
            n = add (s, n, Ensemble, { 0.22f, 0.3f, 0.45f });
            n = add (s, n, Tape, { 0.48f, 0.4f, 0.32f, 0.36f, 0.f, 0.f });
            n = add (s, n, Combo, { 0.24f, 0.52f, 0.55f, 0.35f, 0.58f });
            push ("Guthrie Garlands", "Signature",
                  "Robin Guthrie, in his own words on cocteautwins.com: on Garlands the chain was Big Muff, then a Copicat, a Clone Theory, and a second Copicat. Two Tape Echo slots stand in for the two Copicats. Ensemble stands in for the Clone Theory. No knob settings were published.",
                  "High", true, s);
        }
        {
            EngineState s;
            blank (s);
            int n = 0;
            n = add (s, n, Squeeze, { 0.35f, 0.52f, 0.35f, 0.3f, 0.4f, 0.48f });
            n = add (s, n, Detune, { 0.333f, 0.62f });
            n = add (s, n, Dimension, { 0.45f, 0.55f });
            n = add (s, n, Digital, { 0.4f, 0.3f, 0.28f, 0.08f, 1.f, 0.f });
            n = add (s, n, Combo, { 0.08f, 0.48f, 0.6f, 0.18f, 0.62f });
            push ("Guthrie Detune", "Signature",
                  "Robin Guthrie, later chain, in his own words: clean guitar, Lexicon pitch at +10 and -10 cents, a Dimension D, and a tempo-synced delay. Detune is set to 10 cents. Sync is on. The compressor stands in for the desk compressor he described, lightly. Other knobs are voiced.",
                  "High", true, s);
        }
        {
            EngineState s;
            blank (s);
            int n = 0;
            n = add (s, n, Companion, { 0.84f, 0.78f, 0.52f, 0.28f });
            n = add (s, n, Combo, { 0.3f, 0.48f, 0.7f, 0.18f, 0.6f });
            n = add (s, n, Digital, { 0.22f, 0.18f, 0.16f, 0.05f, 0.f, 0.f });
            push ("Mary Chain", "Signature",
                  "William Reid, Psychocandy: a Shin-ei fuzz/wah bought second hand, a Gretsch, and a Twin, with feedback made in the room. Companion is the harsh fuzz. Combo is the cleaner amp. The short delay is not from a cited pedal; it is a small slap so the part reads on one guitar. Knobs are voiced.",
                  "Medium", true, s);
        }
        {
            EngineState s;
            blank (s);
            int n = 0;
            n = add (s, n, Screamer, { 0.4f, 0.5f, 0.55f });
            n = add (s, n, Bender, { 0.55f, 0.5f, 0.52f, 0.2f, 0.1f });
            n = add (s, n, Dive, { 0.28f, 0.7f, 1.f, 1.f });
            n = add (s, n, Tape, { 0.46f, 0.62f, 0.36f, 0.4f, 0.f, 0.f });
            n = add (s, n, Stack, { 0.48f, 0.54f, 0.58f, 0.52f, 0.5f, 0.56f });
            push ("Swervedriver", "Signature",
                  "Adam Franklin and Jimmy Hartridge, Premier Guitar (2015): an RE-20 for end-of-song swells, a Whammy kept for dives, and a lot of Boss dirt. Bender stands in for the broken feedbacker, which this board does not model as its own pedal. Dive is down-only. Knobs are voiced.",
                  "High", true, s);
        }
        {
            EngineState s;
            blank (s);
            int n = 0;
            n = add (s, n, Digital, { 0.3f, 0.28f, 0.3f, 0.08f, 0.f, 0.f });
            n = add (s, n, Rodent, { 0.46f, 0.48f, 0.55f });
            n = add (s, n, Wobble, { 0.24f, 0.4f, 0.2f, 0.f });
            n = add (s, n, Wobble, { 0.18f, 0.35f, 0.1f, 1.f });
            n = add (s, n, Phase, { 0.12f, 0.5f, 0.24f, 0.38f });
            n = add (s, n, Squeeze, { 0.4f, 0.55f, 0.3f, 0.3f, 0.4f, 0.5f });
            n = add (s, n, Stack, { 0.5f, 0.52f, 0.56f, 0.5f, 0.52f, 0.55f }, 1);
            n = add (s, n, Combo, { 0.32f, 0.5f, 0.62f, 0.28f, 0.58f }, 2);
            s.split = 1.f;
            s.abMix = 45.f;
            push ("Catherine Wheel", "Signature",
                  "Brian Futter, 1995 Guitar Geek diagram: delay sits before the distortion, then tremolo, vibrato, phaser and a compressor, into two amps. The second Wobble slot is in vibrato mode. Split paths stand in for the two stacks. Knobs are voiced. There is no interview detail behind the numbers.",
                  "Medium", true, s);
        }
        {
            EngineState s;
            blank (s);
            int n = 0;
            n = add (s, n, Rodent, { 0.5f, 0.45f, 0.54f });
            n = add (s, n, Screamer, { 0.36f, 0.52f, 0.56f });
            n = add (s, n, Digital, { 0.38f, 0.4f, 0.34f, 0.14f, 0.f, 0.f });
            n = add (s, n, DarkVast, { 0.66f, 0.5f, 0.16f, 0.3f, 0.32f, 0.4f, 0.8f, 0.34f });
            n = add (s, n, Stack, { 0.42f, 0.5f, 0.55f, 0.52f, 0.5f, 0.57f });
            push ("DIIV", "Signature",
                  "Cole and Bailey, Guitar World: RAT and other gain pedals, a TimeLine and a BigSky, into loud amps. The article does not give a confirmed series order. This preset puts dirt, then delay, then a long reverb, then the amp. Dark Vast stands in for the big modern reverb. Knobs are voiced.",
                  "High", true, s);
        }
        {
            EngineState s;
            blank (s);
            int n = 0;
            n = add (s, n, Rodent, { 0.4f, 0.5f, 0.55f });
            n = add (s, n, SoftFocus, { 0.55f, 0.48f, 0.18f, 0.5f, 0.62f, 0.42f, 0.78f, 0.4f });
            n = add (s, n, Bloom, { 0.6f, 0.55f, 0.14f, 0.38f, 0.48f, 0.36f, 0.74f, 0.36f });
            n = add (s, n, Digital, { 0.33f, 0.28f, 0.26f, 0.08f, 0.f, 0.f });
            n = add (s, n, Combo, { 0.18f, 0.5f, 0.6f, 0.26f, 0.58f });
            push ("Alcest", "Signature",
                  "Neige, MusicRadar (2022): one distortion, a Hall of Fame on the MOD preset, a second reverb, and a DD-3. He said two reverbs at once for a Slowdive-like ocean. The article lists the pedals; it does not confirm the cable order. Soft Focus carries the modulated reverb. Knobs are voiced.",
                  "Low", true, s);
        }
        {
            EngineState s;
            blank (s);
            int n = 0;
            n = add (s, n, Screamer, { 0.38f, 0.5f, 0.55f });
            n = add (s, n, Ensemble, { 0.24f, 0.3f, 0.34f });
            n = add (s, n, Phase, { 0.18f, 0.5f, 0.18f, 0.36f });
            n = add (s, n, Digital, { 0.36f, 0.34f, 0.28f, 0.1f, 0.f, 0.f });
            n = add (s, n, Stack, { 0.55f, 0.58f, 0.52f, 0.48f, 0.46f, 0.56f });
            push ("Hum", "Signature",
                  "Forum chain for Matt Talbott, low confidence: OD-1, chorus, Phase 90, delay, Orange amps. A later post disagrees about the exact pedals. Stack stands in for the Orange. Treat the order as a guess.",
                  "Low", true, s);
        }
        {
            EngineState s;
            blank (s);
            int n = 0;
            n = add (s, n, Detune, { 0.3f, 0.4f });
            n = add (s, n, Digital, { 0.42f, 0.36f, 0.32f, 0.16f, 0.f, 0.f });
            n = add (s, n, DarkVast, { 0.78f, 0.62f, 0.22f, 0.2f, 0.4f, 0.5f, 0.9f, 0.26f });
            n = add (s, n, Combo, { 0.1f, 0.48f, 0.55f, 0.3f, 0.6f });
            push ("Ambient Layer", "Signature",
                  "Stephen Carpenter, Premier Guitar rig rundown (2025), only the ambient layer: big modulated delay and reverb around a cleaner amp. This is not a picture of the high-gain Bogner rig. Knobs are voiced.",
                  "Medium", true, s);
        }
        {
            EngineState s;
            blank (s);
            int n = 0;
            n = add (s, n, Lift, { 0.22f, 0.55f });
            n = add (s, n, Screamer, { 0.28f, 0.54f, 0.56f });
            n = add (s, n, Phase, { 0.12f, 0.58f, 0.2f, 0.36f });
            n = add (s, n, Wobble, { 0.22f, 0.32f, 0.12f, 0.f });
            n = add (s, n, Tape, { 0.44f, 0.4f, 0.3f, 0.45f, 0.f, 0.f });
            n = add (s, n, Digital, { 0.36f, 0.32f, 0.24f, 0.1f, 0.f, 0.f });
            n = add (s, n, DarkVast, { 0.64f, 0.48f, 0.16f, 0.28f, 0.3f, 0.34f, 0.8f, 0.32f });
            n = add (s, n, Combo, { 0.14f, 0.5f, 0.6f, 0.22f, 0.58f });
            push ("Slowdive Reunion", "Signature",
                  "Neil Halstead, 2023, Space Echo write-up of a photo. The author says the path is presumed and the real routing is unknown. Boost, overdrive, phaser, tremolo, tape echo, digital delay, and a large reverb, into a cleaner amp. Low to medium confidence.",
                  "Low", true, s);
        }
        return p;
    }();
    return table;
}

} // namespace

int presetCount()
{
    return (int) all().size();
}

const Preset& preset (int index)
{
    const auto& t = all();
    if (index < 0 || index >= (int) t.size())
        return t.front();
    return t[(size_t) index];
}

} // namespace gb
