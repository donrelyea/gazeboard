#include "WindowPlacement.h"

#if JUCE_WINDOWS

#ifndef NOMINMAX
 #define NOMINMAX
#endif
#include <windows.h>

namespace gb
{
namespace
{

struct NativeMetrics
{
    HWND root = nullptr;
    double scaleX = 1.0;
    double scaleY = 1.0;
    PxRect frame;
    bool valid = false;
};

HWND rootWindow (juce::Component& editor)
{
    auto* peer = editor.getPeer();
    if (peer == nullptr)
        return nullptr;
    auto* hwnd = (HWND) peer->getNativeHandle();
    if (hwnd == nullptr)
        return nullptr;
    // GA_ROOT walks parents, not owners, so a floating plugin window is moved
    // and the DAW frame that owns it is not.
    HWND root = GetAncestor (hwnd, GA_ROOT);
    return root != nullptr ? root : hwnd;
}

NativeMetrics metricsFor (juce::Component& editor)
{
    NativeMetrics result;
    auto* peer = editor.getPeer();
    HWND root = rootWindow (editor);
    if (peer == nullptr || root == nullptr)
        return result;

    auto* viewHwnd = (HWND) peer->getNativeHandle();
    if (viewHwnd == nullptr)
        return result;

    RECT windowRect {};
    RECT viewRect {};
    if (! GetWindowRect (root, &windowRect) || ! GetWindowRect (viewHwnd, &viewRect))
        return result;

    const auto juceView = peer->getComponent().getScreenBounds();
    if (juceView.isEmpty())
        return result;

    const double viewW = (double) (viewRect.right - viewRect.left);
    const double viewH = (double) (viewRect.bottom - viewRect.top);
    if (viewW < 1.0 || viewH < 1.0)
        return result;

    const double scaleX = viewW / (double) juceView.getWidth();
    const double scaleY = viewH / (double) juceView.getHeight();
    if (scaleX < 0.01 || scaleY < 0.01)
        return result;

    const double left = (double) (viewRect.left - windowRect.left);
    const double top = (double) (viewRect.top - windowRect.top);
    const double right = (double) (windowRect.right - viewRect.right);
    const double bottom = (double) (windowRect.bottom - viewRect.bottom);

    result.root = root;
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
    const auto metrics = metricsFor (editor);
    MeasuredWindow result;
    result.frame = metrics.frame;
    result.valid = metrics.valid;
    return result;
}

void moveTopLevelWindow (juce::Component& editor, int x, int y)
{
    const auto metrics = metricsFor (editor);
    if (! metrics.valid || metrics.root == nullptr)
        return;
    const int dx = x - metrics.frame.x;
    const int dy = y - metrics.frame.y;
    if (dx == 0 && dy == 0)
        return;

    RECT windowRect {};
    if (! GetWindowRect (metrics.root, &windowRect))
        return;

    const int physX = windowRect.left + (int) std::lround ((double) dx * metrics.scaleX);
    const int physY = windowRect.top + (int) std::lround ((double) dy * metrics.scaleY);
    SetWindowPos (metrics.root, nullptr, physX, physY, 0, 0,
                  SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
}

} // namespace gb

#endif
