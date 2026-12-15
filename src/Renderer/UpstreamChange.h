#pragma once
#include <atomic>

// Renderers whose pictures were changed upstream (another size or frame rate,
// e.g. SVP). They play as HDR10, so the menu shows the Dolby Vision and HDR10+
// switches disabled while any is playing; the settings stay unchanged.
inline std::atomic<int> upstreamChangedRenderers{0};

inline bool UpstreamChanged()
{
    return upstreamChangedRenderers.load() > 0;
}
