#pragma once
#include <windows.h>
#include <cmath>

struct AmbientBorderSettings
{
    BOOL enabled = FALSE;
    float intensity = 0.65f;  // [0.05..1.80] linear-light brightness multiplier
    float saturation = 1.25f; // [0.00..2.50] color saturation multiplier
    float blur = 1.0f;        // [0.35..2.50] gaussian blur strength multiplier
    float falloff = 1.35f;    // [0.00..4.00] edge-to-screen brightness decay
    float edgeInset = 0.008f; // [0.00..0.08] inset from video border to skip artifacts
};

inline bool ValidAmbientBorder(const AmbientBorderSettings& s)
{
    auto range = [](float v, float low, float high) { return std::isfinite(v) && v >= low && v <= high; };
    return (s.enabled == FALSE || s.enabled == TRUE) && range(s.intensity, 0.05f, 1.80f) &&
           range(s.saturation, 0.0f, 2.50f) && range(s.blur, 0.35f, 2.50f) && range(s.falloff, 0.0f, 4.0f) &&
           range(s.edgeInset, 0.0f, 0.08f);
}
