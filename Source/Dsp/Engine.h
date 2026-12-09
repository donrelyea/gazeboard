#pragma once

#include "Dsp/Board.h"

#include <memory>

namespace gb
{

class Engine
{
public:
    Engine();
    ~Engine();
    Engine (const Engine&) = delete;
    Engine& operator= (const Engine&) = delete;

    void prepare (double sampleRate, int maxBlock);
    void reset();
    void setState (const EngineState& state);
    void setTempo (float bpm);
    void snap();
    void process (float** channels, int numChannels, int numSamples);

    int latencySamples() const;
    float meterInput() const;
    float meterOutput() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

} // namespace gb
