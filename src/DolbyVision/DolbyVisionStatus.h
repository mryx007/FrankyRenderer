#pragma once
#include <ostream>
#include <libplacebo/colorspace.h>

struct DolbyVisionSource
{
    enum class Layer
    {
        Unknown,
        FEL,
        MEL
    };
    bool present = false, hdr10Base = false;
    int profile = 0;
    Layer layer = Layer::Unknown;
    int compatibility = -1; // base layer signal compatibility ID: 8.1 HDR10, 8.2 SDR, 8.4 HLG
    // Profile 7 behind a filter that changes the pictures (SVP): base layer
    // with the RPU of the nearest original picture, no enhancement layer.
    bool baseOnly = false;
    bool layerFailed = false; // baseOnly because the enhancement layer could not be used
};

// hdr10Plus: the base layer carries HDR10+ metadata.
inline void AppendDolbyVisionStatus(std::wostream& text,
                                    const DolbyVisionSource& source,
                                    bool metadataActive,
                                    bool layeredActive,
                                    const pl_color_space& output,
                                    bool hdr10Plus = false)
{
    if (!source.present && !metadataActive)
        return;
    text << L"\nSource: Dolby Vision";
    if (source.profile > 0)
    {
        text << L" Profile " << source.profile;
        if (source.profile == 8 &&
            (source.compatibility == 1 || source.compatibility == 2 || source.compatibility == 4))
            text << L"." << source.compatibility;
    }
    else
        text << L" (profile unknown)";
    if (source.layer != DolbyVisionSource::Layer::Unknown)
        text << (source.layer == DolbyVisionSource::Layer::FEL ? L" (FEL)" : L" (MEL)");
    const wchar_t* base = hdr10Plus ? L"HDR10+" : L"HDR10";
    if (source.hdr10Base)
        text << L" / " << base;
    text << L"\nDolby Vision: ";
    if (metadataActive && source.baseOnly)
        text << L"metadata processing active; enhancement layer "
             << (source.layerFailed ? L"not usable" : L"off (SVP)");
    else if (metadataActive && layeredActive && source.layer == DolbyVisionSource::Layer::FEL)
        text << L"FEL processing active";
    else if (metadataActive && source.layer == DolbyVisionSource::Layer::FEL)
        text << L"metadata processing active; FEL not processed";
    else if (metadataActive && source.layer == DolbyVisionSource::Layer::MEL)
        text << L"MEL processing active";
    else if (metadataActive)
        text << L"metadata processing active";
    else
    {
        text << L"not processed";
        if (source.hdr10Base)
            text << L" - " << base << L" fallback";
    }
    text << L"\nOutput: "
         << (pl_color_space_is_hdr(&output) ? (output.transfer == PL_COLOR_TRC_HLG ? L"HDR/HLG" : L"HDR/PQ") : L"SDR");
}
