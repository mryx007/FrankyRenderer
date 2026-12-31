#pragma once
#include <windows.h>
#include <cmath>
#include <cstdint>

struct BlackBarSettings
{
    BOOL enabled = FALSE, crop = TRUE, keepSubtitles = TRUE;
    int zoom = 0;            // 0=fit all active content, 1=fill output (may crop content), 2=fill small bars only
    float threshold = 2.f;   // percent of decoded SDR white
    float delay = 2.f;       // no longer used; kept so saved settings and INI files still load
    BOOL stableZoom = FALSE; // no longer used; kept so saved settings and INI files still load
    BOOL dynamic = FALSE;    // crop again when bars return; last, older registry blocks end before it
};

struct BlackBarStatus
{
    RECT active = {};
    bool measured = false, failed = false, protectingSubtitles = false;
    uint64_t samples = 0;
};

inline bool ValidBlackBars(const BlackBarSettings& s)
{
    return (s.enabled == FALSE || s.enabled == TRUE) && (s.crop == FALSE || s.crop == TRUE) &&
           (s.keepSubtitles == FALSE || s.keepSubtitles == TRUE) && (s.dynamic == FALSE || s.dynamic == TRUE) &&
           (s.stableZoom == FALSE || s.stableZoom == TRUE) && s.zoom >= 0 && s.zoom <= 2 &&
           std::isfinite(s.threshold) && s.threshold >= 0 && s.threshold <= 10 && std::isfinite(s.delay) &&
           s.delay >= 0 && s.delay <= 10;
}
