#include "WindowPlacement.h"

namespace gb
{
namespace
{

int nonNegativeChrome (int value, bool& bogus)
{
    if (value >= -2)
        return std::max (0, value);
    bogus = true;
    return 0;
}

} // namespace

#if ! JUCE_MAC && ! JUCE_WINDOWS

MeasuredWindow measureTopLevelWindow (juce::Component& editor)
{
    MeasuredWindow result;
    auto* peer = editor.getPeer();
    if (peer == nullptr)
        return result;
    auto bounds = peer->getComponent().getScreenBounds();
    if (const auto border = peer->getFrameSizeIfPresent())
        bounds = border->addedTo (bounds);
    if (bounds.isEmpty())
        return result;
    result.frame = { bounds.getX(), bounds.getY(), bounds.getWidth(), bounds.getHeight() };
    result.valid = true;
    return result;
}

void moveTopLevelWindow (juce::Component&, int, int) {}

#endif

WindowFitResult recoverEditorWindow (juce::AudioProcessorEditor& editor,
                                     int minW, int minH, int maxW, int maxH,
                                     double aspect)
{
    if (! editor.isShowing())
        return WindowFitResult::notReady;

    const auto measured = measureTopLevelWindow (editor);
    if (! measured.valid || measured.frame.empty())
        return WindowFitResult::notReady;

    const auto content = editor.getScreenBounds();
    if (content.isEmpty())
        return WindowFitResult::notReady;

    const int centreX = content.getCentreX();
    const int centreY = content.getCentreY();
    if (centreX < measured.frame.x - 4 || centreY < measured.frame.y - 4
        || centreX > measured.frame.right() + 4 || centreY > measured.frame.bottom() + 4)
        return WindowFitResult::notReady;

    bool bogus = false;
    Chrome chrome;
    chrome.left = nonNegativeChrome (content.getX() - measured.frame.x, bogus);
    chrome.top = nonNegativeChrome (content.getY() - measured.frame.y, bogus);
    chrome.right = nonNegativeChrome (measured.frame.right() - content.getRight(), bogus);
    chrome.bottom = nonNegativeChrome (measured.frame.bottom() - content.getBottom(), bogus);
    // A negative inset means the view is not in the window yet. A very large
    // inset means the view is embedded in the host's main frame; moving that
    // ancestor would drag the whole DAW. Try again until the floating window
    // exists, then give up for this pass if it never does.
    if (bogus || chrome.left > 320 || chrome.top > 320 || chrome.right > 320 || chrome.bottom > 320)
        return WindowFitResult::notReady;

    const auto& displays = juce::Desktop::getInstance().getDisplays();
    if (displays.displays.isEmpty())
        return WindowFitResult::notReady;

    WorkArea areas[16];
    int count = 0;
    for (int i = 0; i < displays.displays.size() && count < 16; ++i)
    {
        const auto& display = displays.displays.getReference (i);
        const auto area = display.userBounds.toNearestInt();
        if (area.isEmpty())
            continue;
        areas[count].area = { area.getX(), area.getY(), area.getWidth(), area.getHeight() };
        areas[count].primary = display.isMain;
        ++count;
    }
    if (count == 0)
        return WindowFitResult::notReady;

    FitRequest request;
    request.frame = measured.frame;
    request.contentW = editor.getWidth();
    request.contentH = editor.getHeight();
    request.chrome = chrome;
    request.minW = minW;
    request.minH = minH;
    request.maxW = maxW;
    request.maxH = maxH;
    request.aspect = aspect;
    request.areas = areas;
    request.areaCount = count;

    const auto decision = decideWindowFit (request);
    if (! decision.move && ! decision.resize)
        return WindowFitResult::alreadyOk;

    if (decision.lowerMinimum)
    {
        if (auto* constrainer = editor.getConstrainer())
        {
            constrainer->setSizeLimits (decision.minW, decision.minH, maxW, maxH);
            constrainer->setFixedAspectRatio (aspect);
        }
    }

    if (decision.resize)
        editor.setSize (decision.contentW, decision.contentH);

    if (decision.move)
        moveTopLevelWindow (editor, decision.x, decision.y);

    return WindowFitResult::corrected;
}

} // namespace gb
