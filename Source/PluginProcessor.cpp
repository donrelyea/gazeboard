#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Dsp/Presets.h"

namespace gb
{

class KnobParam : public juce::AudioParameterFloat
{
public:
    KnobParam (const Spec& spec)
        : juce::AudioParameterFloat ({ spec.id, 1 },
                                     spec.name,
                                     juce::NormalisableRange<float> (0.f, 1.f),
                                     spec.def),
          slotIndex (spec.slot),
          knobIndex (spec.knob)
    {
    }

    void bind (std::atomic<float>* type) { typeAtom = type; }

    juce::String getName (int maximumStringLength) const override
    {
        const int type = typeAtom != nullptr ? (int) std::lround (typeAtom->load()) : (int) Empty;
        const auto& info = knobInfo (type, knobIndex);
        juce::String label = "Slot " + juce::String (slotIndex + 1) + " ";
        label += info.name != nullptr ? info.name : ("Knob " + juce::String (knobIndex + 1));
        return label.substring (0, maximumStringLength);
    }

    juce::String getLabel() const override
    {
        const int type = typeAtom != nullptr ? (int) std::lround (typeAtom->load()) : (int) Empty;
        const auto& info = knobInfo (type, knobIndex);
        return info.name != nullptr && info.unit != nullptr ? info.unit : juce::String();
    }

    juce::String getText (float normalisedValue, int) const override
    {
        const int type = typeAtom != nullptr ? (int) std::lround (typeAtom->load()) : (int) Empty;
        const float shown = displayFromNorm (type, knobIndex, normalisedValue);
        return juce::String (shown, 4);
    }

    float getValueForText (const juce::String& text) const override
    {
        const int type = typeAtom != nullptr ? (int) std::lround (typeAtom->load()) : (int) Empty;
        return juce::jlimit (0.f, 1.f, normFromDisplay (type, knobIndex, text.getFloatValue()));
    }

    int slotIndex = -1;
    int knobIndex = -1;
    std::atomic<float>* typeAtom = nullptr;
};

Processor::Processor()
    : juce::AudioProcessor (BusesProperties()
                                .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "GazeBoard", createLayout())
{
    for (int i = 0; i < kParamCount; ++i)
        atoms[i] = apvts.getRawParameterValue (specs()[(size_t) i].id);

    for (auto* raw : getParameters())
        if (auto* knob = dynamic_cast<KnobParam*> (raw))
            if (knob->slotIndex >= 0 && knob->slotIndex < kSlots)
                knob->bind (atoms[kGlobals + knob->slotIndex * kPerSlot]);
}

Processor::~Processor() = default;

juce::AudioProcessorValueTreeState::ParameterLayout Processor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& spec : specs())
    {
        const juce::ParameterID id { spec.id, 1 };
        if (spec.kind == Kind::Bool)
        {
            layout.add (std::make_unique<juce::AudioParameterBool> (id, spec.name, spec.def >= 0.5f));
        }
        else if (spec.kind == Kind::Choice)
        {
            juce::StringArray choices;
            for (const auto& choice : spec.choices)
                choices.add (choice);
            layout.add (std::make_unique<juce::AudioParameterChoice> (id, spec.name, choices, (int) std::lround (spec.def)));
        }
        else if (spec.knob >= 0)
        {
            layout.add (std::make_unique<KnobParam> (spec));
        }
        else
        {
            juce::NormalisableRange<float> range (spec.min, spec.max, 0.f, spec.skew);
            layout.add (std::make_unique<juce::AudioParameterFloat> (
                id, spec.name, range, spec.def,
                juce::AudioParameterFloatAttributes().withLabel (spec.unit)));
        }
    }
    return layout;
}

EngineState Processor::readState() const
{
    EngineState state;
    for (int i = 0; i < kParamCount; ++i)
        if (atoms[i] != nullptr)
            stateSet (state, i, atoms[i]->load());
    return state;
}

EngineState Processor::currentState() const
{
    return readState();
}

void Processor::applyState (const EngineState& state)
{
    const juce::ScopedValueSetter<bool> guard (applying, true);
    for (int i = 0; i < kParamCount; ++i)
    {
        if (auto* param = apvts.getParameter (specs()[(size_t) i].id))
            param->setValueNotifyingHost (param->convertTo0to1 (stateGet (state, i)));
    }
}

void Processor::prepareToPlay (double sampleRate, int)
{
    engine.setState (readState());
    engine.setTempo (120.f);
    engine.prepare (sampleRate, getBlockSize() > 0 ? getBlockSize() : 512);
    engine.snap();
    setLatencySamples (engine.latencySamples());
}

void Processor::releaseResources() {}

bool Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    const auto in = layouts.getMainInputChannelSet();
    if (out != in)
        return false;
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, n);

    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition())
            if (auto bpm = pos->getBpm())
                engine.setTempo ((float) *bpm);

    engine.setState (readState());
    const int nCh = juce::jmin (2, buffer.getNumChannels());
    float* ptrs[2] = { nullptr, nullptr };
    for (int c = 0; c < nCh; ++c)
        ptrs[c] = buffer.getWritePointer (c);
    engine.process (ptrs, nCh, n);

    const int latency = engine.latencySamples();
    if (latency != getLatencySamples())
        setLatencySamples (latency);
}

juce::AudioProcessorEditor* Processor::createEditor()
{
    return new Editor (*this);
}

int Processor::getNumPrograms()
{
    return presetCount();
}

void Processor::setCurrentProgram (int index)
{
    if (presetCount() <= 0)
        return;
    index = juce::jlimit (0, presetCount() - 1, index);
    if (applying)
        return;
    program = index;
    applyState (preset (index).state);
    engine.setState (readState());
    engine.snap();
}

const juce::String Processor::getProgramName (int index)
{
    if (index < 0 || index >= presetCount())
        return {};
    return preset (index).name;
}

void Processor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("program", program, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void Processor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr)
        return;
    auto root = juce::ValueTree::fromXml (*xml);
    if (! root.isValid())
        return;
    program = juce::jlimit (0, juce::jmax (0, presetCount() - 1), (int) root.getProperty ("program", program));
    apvts.replaceState (root);
    engine.setState (readState());
    engine.snap();
}

} // namespace gb

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new gb::Processor();
}
