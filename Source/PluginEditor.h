#pragma once

#include "PluginProcessor.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace gb
{

class Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Editor (Processor&);
    ~Editor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    Processor& processor;

private:
    class Knob;
    class Pedal;
    class BoardLook;

    void timerCallback() override;
    void visibilityChanged() override;
    void parentHierarchyChanged() override;
    void scheduleScreenFit();
    void resetScreenFit();
    void applyScreenFit();
    void rebuildPresetList (bool syncToProgram);
    void selectEntry (int index);
    void saveUser();
    void renameUser();
    void deleteUser();
    void importFile();
    void exportFile();
    void finishDrag (int slot);
    void relayout();
    void assignType (int slot, int type);
    void assignPath (int slot, int path);
    void swapWithNext (int slot);
    bool wallOn() const;
    juce::File presetFolder() const;
    std::vector<int> signalOrder() const;

    struct Entry
    {
        bool user = false;
        int program = -1;
        juce::File file;
        juce::String name;
    };

    std::unique_ptr<BoardLook> look;
    juce::TooltipWindow tips;
    juce::TextButton prev { "<" };
    juce::TextButton next { ">" };
    juce::TextButton save { "Save" };
    juce::TextButton rename { "Rename" };
    juce::TextButton remove { "Delete" };
    juce::TextButton import { "Import" };
    juce::TextButton exportBtn { "Export" };
    juce::TextButton wall { "Wall" };
    juce::TextButton split { "Split" };
    juce::ComboBox category;
    juce::ComboBox presets;
    juce::TextEditor nameBox;
    std::unique_ptr<Knob> inKnob;
    std::unique_ptr<Knob> outKnob;
    std::unique_ptr<Knob> mixKnob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> wallAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> splitAtt;
    std::unique_ptr<Pedal> pedal[kSlots];
    std::unique_ptr<juce::FileChooser> chooser;
    std::vector<Entry> entries;
    int entryIndex = 0;
    int lastProgram = 0;
    int dragSlot = -1;
    bool suppress = false;
    bool userBoard = false;
    float inMeter = 0.f;
    float outMeter = 0.f;
    juce::Rectangle<int> boardArea;
    juce::String orderKey;
    int windowFitAttempt = 0;
    int windowFitPasses = 0;
    int windowFitSessions = 0;
    bool windowFitPending = false;
    bool windowFitSessionDone = false;
    bool windowFitApplying = false;
    bool windowFitNeedsVerify = false;
    bool windowFitCheckedWhileVisible = false;
    bool windowFitSawHide = false;
    bool windowFitAlive = true;

    friend class Pedal;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Editor)
};

} // namespace gb
