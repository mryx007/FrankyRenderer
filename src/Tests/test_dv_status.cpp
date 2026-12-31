#include "DolbyVision/DolbyVisionStatus.h"
#include <sstream>
#include <stdexcept>
#include <cstdio>

static std::wstring Status(DolbyVisionSource source, bool metadata, bool layered, bool hdr, bool hdr10Plus = false)
{
    auto output = hdr ? pl_color_space_hdr10 : pl_color_space_bt709;
    std::wostringstream text;
    AppendDolbyVisionStatus(text, source, metadata, layered, output, hdr10Plus);
    return text.str();
}

static void Require(bool ok, const char* message)
{
    if (!ok)
        throw std::runtime_error(message);
}

int main()
{
    try
    {
        using Layer = DolbyVisionSource::Layer;
        DolbyVisionSource source{true, true, 7, Layer::FEL};
        auto active = Status(source, true, true, true);
        Require(active.find(L"Profile 7 (FEL) / HDR10") != std::wstring::npos, "FEL source identity");
        Require(active.find(L"FEL processing active") != std::wstring::npos, "FEL reconstruction active");
        Require(active.find(L"Output: HDR/PQ") != std::wstring::npos, "HDR output is separate from DV source");
        auto partial = Status(source, true, false, true);
        Require(partial.find(L"FEL not processed") != std::wstring::npos, "metadata alone is not FEL reconstruction");
        Require(partial.find(L"FEL processing active") == std::wstring::npos, "no false FEL active status");
        auto fallback = Status(source, false, false, false);
        Require(fallback.find(L"not processed - HDR10 fallback") != std::wstring::npos, "HDR10 fallback");
        Require(fallback.find(L"Output: SDR") != std::wstring::npos, "tone mapped fallback output");
        source.layer = Layer::MEL;
        Require(Status(source, true, false, false).find(L"MEL processing active") != std::wstring::npos,
                "MEL needs no residual layer");
        // Behind SVP: the converted RPU on the base layer, no enhancement layer.
        source.baseOnly = true;
        Require(Status(source, true, false, false).find(L"enhancement layer off (SVP)") != std::wstring::npos,
                "Profile 7 behind SVP");
        source.layerFailed = true;
        Require(Status(source, true, false, false).find(L"enhancement layer not usable") != std::wstring::npos,
                "enhancement layer that cannot be read");
        source.baseOnly = source.layerFailed = false;
        for (int profile : {5, 8})
        {
            source = {true, profile == 8, profile, Layer::Unknown};
            auto text = Status(source, true, false, true);
            Require(text.find(L"Profile " + std::to_wstring(profile)) != std::wstring::npos, "other DV profile");
            Require(text.find(L"metadata processing active") != std::wstring::npos, "single layer DV active");
            Require(profile != 5 || text.find(L"/ HDR10") == std::wstring::npos, "P5 is not HDR10 compatible");
        }
        // Profile 8 names its base layer: 8.1 HDR10, 8.2 SDR, 8.4 HLG.
        for (int compatibility : {1, 2, 4})
        {
            source = {true, compatibility == 1, 8, Layer::Unknown, compatibility};
            auto text = Status(source, true, false, true);
            Require(text.find(L"Profile 8." + std::to_wstring(compatibility)) != std::wstring::npos,
                    "Profile 8 sub-profile");
            Require((compatibility == 1) == (text.find(L"/ HDR10") != std::wstring::npos),
                    "only 8.1 has an HDR10 base layer");
        }
        source = {true, false, 8, Layer::Unknown, 6};
        Require(Status(source, true, false, true).find(L"Profile 8\n") != std::wstring::npos,
                "unknown compatibility ID shows the plain profile");
        source = {true, true, 7, Layer::FEL, 6};
        Require(Status(source, true, true, true).find(L"Profile 7 (FEL)") != std::wstring::npos,
                "Profile 7 has no sub-profile");
        // An HDR10+ base layer is named as such, also for the fallback.
        source = {true, true, 8, Layer::Unknown, 1};
        Require(Status(source, true, false, true, true).find(L"Profile 8.1 / HDR10+") != std::wstring::npos,
                "HDR10+ base layer");
        Require(Status(source, false, false, false, true).find(L"not processed - HDR10+ fallback") !=
                    std::wstring::npos,
                "HDR10+ fallback");
        Require(Status(source, true, false, true, false).find(L"HDR10+") == std::wstring::npos,
                "no HDR10+ without its metadata");
        auto unknown = Status({}, true, false, false);
        Require(unknown.find(L"profile unknown") != std::wstring::npos, "do not invent profile from RPU profile field");
        Require(Status({}, false, false, true).empty(), "ordinary HDR10 must not claim Dolby Vision");
        puts("PASS DV status: FEL/MEL, P5/P8, 8.1/8.2/8.4, HDR10/HDR10+ base, metadata-only, fallback, HDR/SDR output, "
             "unknown profile and non-DV");
        return 0;
    }
    catch (const std::exception& error)
    {
        puts(error.what());
        return 1;
    }
}
