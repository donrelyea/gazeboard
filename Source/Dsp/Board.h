#pragma once

#include <string>
#include <vector>

namespace gb
{

constexpr int kSlots = 12;
constexpr int kKnobs = 8;
constexpr int kGlobals = 9;
constexpr int kPerSlot = 4 + kKnobs;
constexpr int kParamCount = kGlobals + kSlots * kPerSlot;
constexpr int kPitchDelay = 2048;

enum Type : int
{
    Empty = 0,
    Squeeze,
    Lift,
    Muffin,
    Bender,
    Rodent,
    Screamer,
    Companion,
    Dive,
    Detune,
    Glide,
    Ensemble,
    Dimension,
    Jet,
    Phase,
    Wobble,
    PanTrem,
    Digital,
    Tape,
    ReverseRoom,
    GatedReverse,
    Bloom,
    DarkVast,
    SoftFocus,
    Stack,
    Combo,
    Graphic,
    TypeCount
};

enum Cat : int
{
    CatEmpty = 0,
    CatComp,
    CatDrive,
    CatPitch,
    CatMod,
    CatDelay,
    CatReverb,
    CatAmp,
    CatEq
};

enum class Kind
{
    Float,
    Bool,
    Choice
};

struct KnobInfo
{
    const char* name;
    const char* unit;
    float dmin;
    float dmax;
    int curve;
    float def;
    const char* tip;
};

struct Spec
{
    std::string id;
    std::string name;
    std::string unit;
    Kind kind = Kind::Float;
    float min = 0.f;
    float max = 1.f;
    float def = 0.f;
    float skew = 1.f;
    std::vector<std::string> choices;
    int slot = -1;
    int knob = -1;
};

struct EngineState
{
    float inDb = 0.f;
    float outDb = 0.f;
    float width = 100.f;
    float abMix = 50.f;
    float wetHp = 30.f;
    float wetLp = 18000.f;
    float split = 0.f;
    float wall = 0.f;
    float limit = 1.f;

    struct Slot
    {
        float type = (float) Empty;
        float bypass = 1.f;
        float path = 0.f;
        float pos = 0.f;
        float k[kKnobs] = { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f };
    };

    Slot slot[kSlots];
};

struct OrderList
{
    int series[kSlots] {};
    int nSeries = 0;
    int pathA[kSlots] {};
    int nA = 0;
    int pathB[kSlots] {};
    int nB = 0;
    int post[kSlots] {};
    int nPost = 0;
};

inline int categoryOf (int type)
{
    switch (type)
    {
        case Squeeze:
        case Lift: return CatComp;
        case Muffin:
        case Bender:
        case Rodent:
        case Screamer:
        case Companion: return CatDrive;
        case Dive:
        case Detune:
        case Glide: return CatPitch;
        case Ensemble:
        case Dimension:
        case Jet:
        case Phase:
        case Wobble:
        case PanTrem: return CatMod;
        case Digital:
        case Tape: return CatDelay;
        case ReverseRoom:
        case GatedReverse:
        case Bloom:
        case DarkVast:
        case SoftFocus: return CatReverb;
        case Stack:
        case Combo: return CatAmp;
        case Graphic: return CatEq;
        default: return CatEmpty;
    }
}

inline int wallRank (int cat)
{
    switch (cat)
    {
        case CatComp: return 0;
        case CatReverb: return 1;
        case CatDrive: return 2;
        case CatPitch: return 3;
        case CatMod: return 4;
        case CatDelay: return 5;
        case CatAmp: return 6;
        case CatEq: return 7;
        default: return 8;
    }
}

inline bool isNonlinear (int type)
{
    switch (type)
    {
        case Muffin:
        case Bender:
        case Rodent:
        case Screamer:
        case Companion:
        case Stack:
        case Combo: return true;
        default: return false;
    }
}

inline bool isPitchType (int type)
{
    return type == Dive || type == Detune || type == Glide;
}

inline bool isReverseType (int type)
{
    return type == ReverseRoom || type == GatedReverse;
}

inline bool isTimeType (int type)
{
    return categoryOf (type) == CatDelay || categoryOf (type) == CatReverb;
}

const char* typeName (int type);
const KnobInfo& knobInfo (int type, int knob);
int knobCount (int type);
float displayFromNorm (int type, int knob, float norm);
float normFromDisplay (int type, int knob, float display);
float delayTimeSeconds (int type, float timeNorm, float syncNorm, float tempo);

const std::vector<Spec>& specs();
EngineState defaultState();
float stateGet (const EngineState& s, int index);
void stateSet (EngineState& s, int index, float value);
OrderList computeOrder (const EngineState& s);
int reverseSamples (int type, const float* k, double sr);

std::string writePresetText (const std::string& name, const EngineState& s);
bool readPresetText (const std::string& text, std::string& name, EngineState& s);

} // namespace gb
