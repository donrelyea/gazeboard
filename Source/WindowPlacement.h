#pragma once

#include "WindowFit.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace gb
{

struct MeasuredWindow
{
    PxRect frame;
    bool valid = false;
};

// Frame of the top-level host or standalone window, in the same logical
// screen space as Component::getScreenBounds. Invalid until that window exists.
MeasuredWindow measureTopLevelWindow (juce::Component& editor);

// Move that window so its outer top-left is (x, y). Size is left alone.
void moveTopLevelWindow (juce::Component& editor, int x, int y);

enum class WindowFitResult
{
    notReady,
    alreadyOk,
    corrected
};

// One measurement. The caller repeats it briefly: hosts such as a DAW floating
// window restore saved coordinates just after the editor is attached, and that
// restore can land after the first correction.
WindowFitResult recoverEditorWindow (juce::AudioProcessorEditor& editor,
                                     int minW, int minH, int maxW, int maxH,
                                     double aspect);

} // namespace gb
