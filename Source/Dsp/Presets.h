#pragma once

#include "Dsp/Board.h"

namespace gb
{

struct Preset
{
    const char* name = "";
    const char* category = "";
    const char* source = "";
    const char* confidence = "";
    bool byEar = true;
    EngineState state;
};

int presetCount();
const Preset& preset (int index);

} // namespace gb
