#pragma once
#include <cmath>
#include <libplacebo/colorspace.h>

// Whether HDR10+ metadata carries a real tone curve. Many files only have a
// straight line (knee 0, evenly spaced anchors): ST 2094-40 would darken the
// whole picture with it instead of only the highlights (issue 124).
inline bool HasStudioToneCurve(const pl_hdr_metadata& hdr)
{
    const auto& curve = hdr.ootf;
    if (curve.target_luma <= 0 || !curve.num_anchors)
        return false;
    if (curve.knee_x > 0 || curve.knee_y > 0)
        return true;
    // Anchors are stored in steps of 1/1023; the line is off by up to 0.0013.
    for (int i = 0; i < curve.num_anchors; i++)
        if (std::abs(curve.anchors[i] - float(i + 1) / float(curve.num_anchors + 1)) > .002f)
            return true;
    return false;
}
