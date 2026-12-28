#pragma once
#include <libplacebo/common.h>
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <utility>

// Whether the player shows this window in full screen: its top-level window
// covers the whole display.
inline bool CoversDisplay(HWND window)
{
    const HWND root = window ? GetAncestor(window, GA_ROOT) : nullptr;
    MONITORINFO monitor = {sizeof(monitor)};
    RECT bounds = {};
    if (!root || !IsWindowVisible(window) || IsIconic(root) || !GetWindowRect(root, &bounds) ||
        !GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor))
        return false;
    const RECT& display = monitor.rcMonitor;
    return bounds.left <= display.left && bounds.top <= display.top && bounds.right >= display.right &&
           bounds.bottom >= display.bottom;
}

// Map detected content inside the sampled source to its final destination.
// Intersect in source space first so the same mapping covers player crops and auto crop.
inline pl_rect2df
MapVideoContent(const pl_rect2df& source, const pl_rect2df& target, const RECT& content, int rotation, bool flip)
{
    const float w = source.x1 - source.x0, h = source.y1 - source.y0;
    if (w <= 0.f || h <= 0.f)
        return target;
    float left = std::clamp((float(content.left) - source.x0) / w, 0.f, 1.f);
    float right = std::clamp((float(content.right) - source.x0) / w, 0.f, 1.f);
    const float top = std::clamp((float(content.top) - source.y0) / h, 0.f, 1.f);
    const float bottom = std::clamp((float(content.bottom) - source.y0) / h, 0.f, 1.f);
    if (right <= left || bottom <= top)
        return target;
    if (flip)
    {
        const float mirroredLeft = 1.f - right;
        right = 1.f - left;
        left = mirroredLeft;
    }
    pl_rect2df bounds = {left, top, right, bottom};
    switch (rotation)
    {
    case 90:
        bounds = {1.f - bottom, left, 1.f - top, right};
        break;
    case 180:
        bounds = {1.f - right, 1.f - bottom, 1.f - left, 1.f - top};
        break;
    case 270:
        bounds = {top, 1.f - right, bottom, 1.f - left};
        break;
    }
    return {std::lerp(target.x0, target.x1, bounds.x0),
            std::lerp(target.y0, target.y1, bounds.y0),
            std::lerp(target.x0, target.x1, bounds.x1),
            std::lerp(target.y0, target.y1, bounds.y1)};
}

// The other way round: which point of the source a point of the output shows.
inline std::pair<float, float>
MapToSource(const pl_rect2df& source, const pl_rect2df& target, float x, float y, int rotation, bool flip)
{
    const float u = (x - target.x0) / (target.x1 - target.x0), v = (y - target.y0) / (target.y1 - target.y0);
    std::pair<float, float> part = {u, v};
    switch (rotation)
    {
    case 90:
        part = {v, 1.f - u};
        break;
    case 180:
        part = {1.f - u, 1.f - v};
        break;
    case 270:
        part = {1.f - v, u};
        break;
    }
    if (flip)
        part.first = 1.f - part.first;
    return {source.x0 + part.first * (source.x1 - source.x0), source.y0 + part.second * (source.y1 - source.y0)};
}

// Fill Small Bars Only: how much larger the fitted picture must be to cover the
// output, or 1 when more than 5 % of it would be lost. edgeX and edgeY are the
// shares of the picture that may still be bar, the detector's safety margin.
inline float SmallBarsZoom(float width, float height, float outputWidth, float outputHeight, float edgeX, float edgeY)
{
    width *= 1.f - edgeX;
    height *= 1.f - edgeY;
    if (width <= 0 || height <= 0 || outputWidth <= 0 || outputHeight <= 0)
        return 1.f;
    const float zoom = std::max(outputWidth / width, outputHeight / height);
    const float kept = (outputWidth * outputHeight) / (width * height * zoom * zoom);
    return zoom > 1.f && kept >= .95f ? zoom : 1.f;
}

// Move the picture, preserving its scale and the player's horizontal geometry.
inline void AlignImageVertically(
    pl_rect2df& target, const pl_rect2df& source, const RECT& active, int rotation, int position, float outputHeight)
{
    if (!position || source.x1 <= source.x0 || source.y1 <= source.y0)
        return;
    float a, b;
    if (rotation % 180)
    {
        a = (active.left - source.x0) / (source.x1 - source.x0);
        b = (active.right - source.x0) / (source.x1 - source.x0);
    }
    else
    {
        a = (active.top - source.y0) / (source.y1 - source.y0);
        b = (active.bottom - source.y0) / (source.y1 - source.y0);
    }
    a = std::clamp(a, 0.f, 1.f);
    b = std::clamp(b, 0.f, 1.f);
    if (rotation == 90 || rotation == 180)
    {
        const float first = a;
        a = 1.f - b;
        b = 1.f - first;
    }
    const float height = target.y1 - target.y0;
    if (height <= 0 || b <= a || (b - a) * height > outputHeight + .5f)
        return; // A player zoom must not cut off a different part of the movie.
    const float shift = position == 1 ? outputHeight - (target.y0 + b * height) : -(target.y0 + a * height);
    target.y0 += shift;
    target.y1 += shift;
}

// Reproduce a cropped or off-screen subtitle bar at its original screen edge.
// Source coordinates always refer to the original, uncropped decoded frame.
inline bool HiddenSubtitleBar(const pl_rect2df& original,
                              const pl_rect2df& cropped,
                              const pl_rect2df& target,
                              const RECT& content,
                              float outputHeight,
                              pl_rect2df& sourceBar,
                              pl_rect2df& targetBar,
                              bool top = false)
{
    const float sourceHeight = cropped.y1 - cropped.y0;
    if (sourceHeight <= 0)
        return false;
    const float scale = (target.y1 - target.y0) / sourceHeight;
    const float edge = top ? float(content.top) : float(content.bottom);
    const float barHeight = (top ? edge - original.y0 : original.y1 - edge) * scale;
    // Even a bar whose natural position fits the window must be restored
    // when those source rows were removed by automatic crop (16:9 TVs).
    const bool sourceCropped = top ? cropped.y0 > original.y0 + .5f : cropped.y1 < original.y1 - .5f;
    const float naturalEdge = target.y0 + ((top ? original.y0 : original.y1) - cropped.y0) * scale;
    const bool offscreen = top ? naturalEdge < -.5f : naturalEdge > outputHeight + .5f;
    if (scale <= 0 || barHeight <= 0 || barHeight >= outputHeight || (!sourceCropped && !offscreen))
        return false;
    sourceBar = {original.x0, top ? original.y0 : edge, original.x1, top ? edge : original.y1};
    targetBar = {target.x0, top ? 0.f : outputHeight - barHeight, target.x1, top ? barHeight : outputHeight};
    return true;
}
