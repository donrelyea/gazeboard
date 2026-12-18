#include "WindowPlacement.h"

#if JUCE_MAC

#import <Cocoa/Cocoa.h>

namespace gb
{
namespace
{

struct NativeMetrics
{
    NSWindow* window = nil;
    double scaleX = 1.0;
    double scaleY = 1.0;
    PxRect frame;
    bool valid = false;
};

NativeMetrics metricsFor (juce::Component& editor)
{
    NativeMetrics result;
    auto* peer = editor.getPeer();
    if (peer == nullptr)
        return result;

    id raw = (id) peer->getNativeHandle();
    if (raw == nil || ! [raw isKindOfClass: [NSView class]])
        return result;

    NSView* view = (NSView*) raw;
    NSWindow* window = [view window];
    if (window == nil)
        return result;

    const auto juceView = peer->getComponent().getScreenBounds();
    if (juceView.isEmpty())
        return result;

    const NSRect viewOnScreen = [window convertRectToScreen: [view convertRect: [view bounds] toView: nil]];
    const NSRect windowFrame = [window frame];
    if (viewOnScreen.size.width < 1.0 || viewOnScreen.size.height < 1.0)
        return result;

    const double scaleX = viewOnScreen.size.width / (double) juceView.getWidth();
    const double scaleY = viewOnScreen.size.height / (double) juceView.getHeight();
    if (scaleX < 0.01 || scaleY < 0.01)
        return result;

    const double left = viewOnScreen.origin.x - windowFrame.origin.x;
    const double right = (windowFrame.origin.x + windowFrame.size.width)
                       - (viewOnScreen.origin.x + viewOnScreen.size.width);
    const double top = (windowFrame.origin.y + windowFrame.size.height)
                     - (viewOnScreen.origin.y + viewOnScreen.size.height);
    const double bottom = viewOnScreen.origin.y - windowFrame.origin.y;

    result.window = window;
    result.scaleX = scaleX;
    result.scaleY = scaleY;
    result.frame.x = juceView.getX() - (int) std::lround (left / scaleX);
    result.frame.y = juceView.getY() - (int) std::lround (top / scaleY);
    result.frame.w = juceView.getWidth() + (int) std::lround ((left + right) / scaleX);
    result.frame.h = juceView.getHeight() + (int) std::lround ((top + bottom) / scaleY);
    result.valid = result.frame.w > 0 && result.frame.h > 0;
    return result;
}

} // namespace

MeasuredWindow measureTopLevelWindow (juce::Component& editor)
{
    @autoreleasepool
    {
        const auto metrics = metricsFor (editor);
        MeasuredWindow result;
        result.frame = metrics.frame;
        result.valid = metrics.valid;
        return result;
    }
}

void moveTopLevelWindow (juce::Component& editor, int x, int y)
{
    @autoreleasepool
    {
        const auto metrics = metricsFor (editor);
        if (! metrics.valid || metrics.window == nil)
            return;
        const int dx = x - metrics.frame.x;
        const int dy = y - metrics.frame.y;
        if (dx == 0 && dy == 0)
            return;
        NSRect frame = [metrics.window frame];
        frame.origin.x += (CGFloat) dx * (CGFloat) metrics.scaleX;
        frame.origin.y -= (CGFloat) dy * (CGFloat) metrics.scaleY;
        [metrics.window setFrameOrigin: frame.origin];
    }
}

} // namespace gb

#endif
