#pragma once

#include <algorithm>
#include <cmath>

namespace gb
{

// Screen rectangles in one top-left, y-down logical pixel space.
struct PxRect
{
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;

    constexpr int right() const { return x + w; }
    constexpr int bottom() const { return y + h; }
    constexpr bool empty() const { return w <= 0 || h <= 0; }
};

struct WorkArea
{
    PxRect area;
    bool primary = false;
};

// Space around the editor that belongs to the host or standalone frame
// (title bar, borders). The draggable band is the top of that frame.
struct Chrome
{
    int left = 0;
    int top = 0;
    int right = 0;
    int bottom = 0;
};

struct FitRequest
{
    PxRect frame;
    int contentW = 0;
    int contentH = 0;
    Chrome chrome;
    int minW = 1;
    int minH = 1;
    int maxW = 100000;
    int maxH = 100000;
    double aspect = 1.0;
    const WorkArea* areas = nullptr;
    int areaCount = 0;
};

struct FitDecision
{
    bool move = false;
    int x = 0;
    int y = 0;
    bool resize = false;
    bool lowerMinimum = false;
    int contentW = 0;
    int contentH = 0;
    int minW = 0;
    int minH = 0;
};

inline PxRect intersection (PxRect a, PxRect b)
{
    const int x1 = std::max (a.x, b.x);
    const int y1 = std::max (a.y, b.y);
    const int x2 = std::min (a.right(), b.right());
    const int y2 = std::min (a.bottom(), b.bottom());
    if (x2 <= x1 || y2 <= y1)
        return {};
    return { x1, y1, x2 - x1, y2 - y1 };
}

// Top strip the user has to be able to grab. Host title bars and the
// standalone title bar both sit in this band.
inline PxRect titleBand (PxRect frame)
{
    constexpr int kBand = 28;
    const int h = std::min (kBand, std::max (frame.h, 0));
    return { frame.x, frame.y, frame.w, h };
}

// True when enough of the title band lies in the work area to grab it.
// Half the band (and at least a short grab) has to be visible, so a sliver
// peeking onto a display does not count. A window that clears this on a
// secondary display is left where it is.
inline bool titleBarReachable (PxRect frame, PxRect work)
{
    const auto band = titleBand (frame);
    const auto hit = intersection (band, work);
    if (hit.empty() || band.empty())
        return false;
    const int half = (band.w + 1) / 2;
    const int needW = std::min (band.w, std::max (96, half));
    const int needH = std::min (band.h, 16);
    return hit.w >= needW && hit.h >= needH;
}

inline void fitAspect (int availW, int availH, double aspect, int& w, int& h)
{
    if (availW < 1)
        availW = 1;
    if (availH < 1)
        availH = 1;
    if (aspect < 0.05)
        aspect = 0.05;
    w = (int) std::floor ((double) availH * aspect);
    h = availH;
    if (w > availW)
    {
        w = availW;
        h = (int) std::floor ((double) w / aspect);
    }
    if (w < 1)
        w = 1;
    if (h < 1)
        h = 1;
}

inline PxRect clampFrame (PxRect frame, PxRect work)
{
    constexpr int kMargin = 8;
    PxRect out = frame;
    const bool insideX = frame.x >= work.x && frame.right() <= work.right();
    const bool insideY = frame.y >= work.y && frame.bottom() <= work.bottom();
    const bool roomW = frame.w + kMargin * 2 <= work.w;
    const bool roomH = frame.h + kMargin * 2 <= work.h;

    int minX = work.x;
    int maxX = work.right() - frame.w;
    if (maxX < minX)
        minX = maxX = work.x;
    else if (! insideX && roomW)
    {
        minX += kMargin;
        maxX -= kMargin;
        if (maxX < minX)
            minX = maxX = work.x;
    }
    out.x = std::clamp (frame.x, std::min (minX, maxX), std::max (minX, maxX));

    int minY = work.y;
    int maxY = work.bottom() - frame.h;
    if (maxY < minY)
        minY = maxY = work.y;
    else if (! insideY && roomH)
    {
        minY += kMargin;
        maxY -= kMargin;
        if (maxY < minY)
            minY = maxY = work.y;
    }
    out.y = std::clamp (frame.y, std::min (minY, maxY), std::max (minY, maxY));
    return out;
}

// Decide a one-shot correction. Reachable windows stay put, including on a
// secondary display. Oversized content is shrunk into the work area, keeping
// the aspect ratio. The minimum is lowered only when the configured minimum
// itself cannot fit that display.
inline FitDecision decideWindowFit (const FitRequest& request)
{
    constexpr int kSlack = 2;
    FitDecision decision;
    decision.x = request.frame.x;
    decision.y = request.frame.y;
    decision.contentW = request.contentW;
    decision.contentH = request.contentH;
    decision.minW = request.minW;
    decision.minH = request.minH;

    if (request.areas == nullptr || request.areaCount <= 0 || request.frame.empty())
        return decision;

    int reachableIndex = -1;
    long long reachableArea = -1;
    int overlapIndex = -1;
    long long overlapArea = -1;
    int nearestIndex = 0;
    long long nearest = 0;
    bool haveNearest = false;

    for (int i = 0; i < request.areaCount; ++i)
    {
        const auto area = request.areas[i].area;
        if (area.empty())
            continue;
        if (titleBarReachable (request.frame, area))
        {
            const auto hit = intersection (request.frame, area);
            const long long amount = (long long) hit.w * (long long) hit.h;
            if (amount > reachableArea)
            {
                reachableArea = amount;
                reachableIndex = i;
            }
        }
        const auto overlap = intersection (request.frame, area);
        if (! overlap.empty())
        {
            const long long amount = (long long) overlap.w * (long long) overlap.h;
            if (amount > overlapArea)
            {
                overlapArea = amount;
                overlapIndex = i;
            }
        }
        const long long dx = (long long) (request.frame.x + request.frame.w / 2) - (area.x + area.w / 2);
        const long long dy = (long long) (request.frame.y + request.frame.h / 2) - (area.y + area.h / 2);
        const long long dist = dx * dx + dy * dy;
        if (! haveNearest || dist < nearest || (dist == nearest && request.areas[i].primary))
        {
            nearest = dist;
            nearestIndex = i;
            haveNearest = true;
        }
    }

    if (! haveNearest)
        return decision;

    const bool reachable = reachableIndex >= 0;
    const int chosen = reachable ? reachableIndex : (overlapIndex >= 0 ? overlapIndex : nearestIndex);
    const auto work = request.areas[chosen].area;

    const int chromeLeft = std::max (0, request.chrome.left);
    const int chromeTop = std::max (0, request.chrome.top);
    const int chromeRight = std::max (0, request.chrome.right);
    const int chromeBottom = std::max (0, request.chrome.bottom);
    const int availW = work.w - chromeLeft - chromeRight;
    const int availH = work.h - chromeTop - chromeBottom;

    int newW = request.contentW;
    int newH = request.contentH;
    bool resize = false;
    bool lower = false;

    if (availW >= 32 && availH >= 32
        && (request.contentW > availW + kSlack || request.contentH > availH + kSlack))
    {
        int boxW = availW;
        int boxH = availH;
        if (request.maxW > 0)
            boxW = std::min (boxW, request.maxW);
        if (request.maxH > 0)
            boxH = std::min (boxH, request.maxH);
        fitAspect (boxW, boxH, request.aspect, newW, newH);

        const bool grewW = newW > request.contentW + kSlack;
        const bool grewH = newH > request.contentH + kSlack;
        const bool shrunkW = request.contentW - newW > kSlack;
        const bool shrunkH = request.contentH - newH > kSlack;
        if (! grewW && ! grewH && (shrunkW || shrunkH))
        {
            resize = true;
            if (newW < request.minW || newH < request.minH)
            {
                lower = true;
                decision.minW = newW;
                decision.minH = newH;
            }
            decision.contentW = newW;
            decision.contentH = newH;
        }
    }

    decision.resize = resize;
    decision.lowerMinimum = lower;

    // Off-screen windows are pulled onto the nearest work area. A window that
    // was already reachable is only nudged when shrinking it would leave the
    // new frame hanging outside that display.
    if (! reachable || resize)
    {
        PxRect placed = request.frame;
        if (resize)
        {
            placed.w = decision.contentW + chromeLeft + chromeRight;
            placed.h = decision.contentH + chromeTop + chromeBottom;
        }
        const auto clamped = clampFrame (placed, work);
        const int dx = clamped.x > request.frame.x ? clamped.x - request.frame.x : request.frame.x - clamped.x;
        const int dy = clamped.y > request.frame.y ? clamped.y - request.frame.y : request.frame.y - clamped.y;
        if (dx > kSlack || dy > kSlack)
        {
            decision.move = true;
            decision.x = clamped.x;
            decision.y = clamped.y;
        }
    }

    return decision;
}

} // namespace gb
