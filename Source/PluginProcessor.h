#pragma once

#include "Dsp/Engine.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace gb
{

class Processor : public juce::AudioProcessor
{
public:
    Processor();
    ~Processor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "GazeBoard"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 16.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return program; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& dest) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    void applyState (const EngineState& state);
    EngineState currentState() const;

    juce::AudioProcessorValueTreeState apvts;
    float meterIn() const { return engine.meterInput(); }
    float meterOut() const { return engine.meterOutput(); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    EngineState readState() const;

    Engine engine;
    std::atomic<float>* atoms[kParamCount] {};
    int program = 0;
    bool applying = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Processor)
};

} // namespace gb
