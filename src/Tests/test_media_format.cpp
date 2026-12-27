#include "Renderer/HdrToneCurve.h"
#include "Renderer/MediaFormat.h"
#include "Renderer/LogDetails.h"
#include "DirectShow/Include/IMediaSideData.h"
#include <uuids.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

// RGB orientation from the media type: a positive height means a bottom-up
// DIB for BI_RGB and BI_BITFIELDS alike (issue #16); YUV is always top-down.
static void Require(bool ok, const char* text)
{
    if (!ok)
    {
        printf("FAIL %s\n", text);
        exit(1);
    }
}

static bool BottomUp(const GUID& subtype, DWORD compression, LONG height, WORD bits)
{
    VIDEOINFOHEADER2 info = {};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = 64;
    info.bmiHeader.biHeight = height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = bits;
    info.bmiHeader.biCompression = compression;
    info.dwPictAspectRatioX = info.dwPictAspectRatioY = 1;
    AM_MEDIA_TYPE type = {};
    type.majortype = MEDIATYPE_Video;
    type.subtype = subtype;
    type.formattype = FORMAT_VideoInfo2;
    type.cbFormat = sizeof(info);
    type.pbFormat = reinterpret_cast<BYTE*>(&info);
    MediaFormat format;
    Require(SUCCEEDED(ParseFormat(type, format)), "media type accepted");
    Require(format.frame.height == 64, "height is the absolute value");
    return format.frame.bottomUp;
}

static void SdrIgnoresHdrMetadata()
{
    const auto tagged = [](pl_color_transfer transfer)
    {
        VideoFrame frame;
        frame.color = {.primaries = PL_COLOR_PRIM_BT_709, .transfer = transfer};
        frame.color.hdr.max_cll = 1000;
        frame.color.hdr.max_fall = 400;
        frame.color.hdr.max_luma = 1000;
        frame.color.hdr.min_luma = .005f;
        frame.color.hdr.scene_avg = 100;
        frame.hdr10Plus = true;
        return frame;
    };
    for (auto transfer : {PL_COLOR_TRC_BT_1886, PL_COLOR_TRC_SRGB, PL_COLOR_TRC_GAMMA22})
    {
        auto frame = tagged(transfer);
        DropHdrMetadataOfSdr(frame);
        const pl_hdr_metadata none = {};
        Require(pl_hdr_metadata_equal(&frame.color.hdr, &none) && !frame.hdr10Plus, "SDR ignores HDR metadata");
        Require(frame.color.transfer == transfer && frame.color.primaries == PL_COLOR_PRIM_BT_709,
                "SDR keeps its own colour tags");
    }
    for (auto transfer : {PL_COLOR_TRC_PQ, PL_COLOR_TRC_HLG})
    {
        auto frame = tagged(transfer);
        DropHdrMetadataOfSdr(frame);
        Require(frame.color.hdr.max_cll == 1000 && frame.color.hdr.max_luma == 1000 && frame.hdr10Plus,
                "HDR keeps its metadata");
    }
    auto dolby = tagged(PL_COLOR_TRC_BT_1886);
    dolby.dovi = std::make_shared<pl_dovi_metadata>();
    DropHdrMetadataOfSdr(dolby);
    Require(dolby.color.hdr.max_luma == 1000, "Dolby Vision keeps its metadata");
}

int main()
{
    SdrIgnoresHdrMetadata();
    Require(BottomUp(MEDIASUBTYPE_RGB32, BI_RGB, 64, 32), "RGB32 BI_RGB positive height is bottom-up");
    Require(!BottomUp(MEDIASUBTYPE_RGB32, BI_RGB, -64, 32), "RGB32 BI_RGB negative height is top-down");
    Require(BottomUp(MEDIASUBTYPE_RGB32, BI_BITFIELDS, 64, 32), "RGB32 BI_BITFIELDS positive height is bottom-up");
    Require(!BottomUp(MEDIASUBTYPE_RGB32, BI_BITFIELDS, -64, 32), "RGB32 BI_BITFIELDS negative height is top-down");
    Require(BottomUp(MEDIASUBTYPE_RGB24, BI_RGB, 64, 24), "RGB24 positive height is bottom-up");
    Require(!BottomUp(MEDIASUBTYPE_NV12, MAKEFOURCC('N', 'V', '1', '2'), 64, 12), "NV12 is always top-down");
    // Asking the upstream filter for top-down rows (DirectVobSub, issue #16).
    {
        VIDEOINFOHEADER2 info = {};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = 64;
        info.bmiHeader.biHeight = 64;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        info.dwPictAspectRatioX = info.dwPictAspectRatioY = 1;
        AM_MEDIA_TYPE type = {};
        type.majortype = MEDIATYPE_Video;
        type.subtype = MEDIASUBTYPE_RGB32;
        type.formattype = FORMAT_VideoInfo2;
        type.cbFormat = sizeof(info);
        type.pbFormat = reinterpret_cast<BYTE*>(&info);
        Require(MakePreferredLayout(type) && info.bmiHeader.biHeight == -64, "bottom-up RGB becomes top-down");
        MediaFormat format;
        Require(SUCCEEDED(ParseFormat(type, format)) && !format.frame.bottomUp, "the new type reads top-down");
        Require(!MakePreferredLayout(type) && info.bmiHeader.biHeight == -64, "top-down RGB stays as it is");
        type.subtype = MEDIASUBTYPE_NV12;
        info.bmiHeader.biCompression = MAKEFOURCC('N', 'V', '1', '2');
        info.bmiHeader.biBitCount = 12;
        info.bmiHeader.biHeight = 64;
        Require(!MakePreferredLayout(type) && info.bmiHeader.biHeight == 64, "YUV with 64-byte rows stays as it is");
        // P010 1490 pixels wide gets rows of 3008 bytes, the picture in rcSource (issue #70).
        type.subtype = MEDIASUBTYPE_P010;
        info.bmiHeader.biCompression = MAKEFOURCC('P', '0', '1', '0');
        info.bmiHeader.biBitCount = 24;
        info.bmiHeader.biWidth = 1490;
        info.bmiHeader.biHeight = 1080;
        info.rcSource = info.rcTarget = {};
        Require(MakePreferredLayout(type) && info.bmiHeader.biWidth == 1504 && info.rcSource.right == 1490 &&
                    info.rcSource.bottom == 1080 && info.bmiHeader.biSizeImage == 3008u * 1080 * 3 / 2,
                "narrow P010 rows widen to 64 bytes");
        Require(SUCCEEDED(ParseFormat(type, format)) && format.frame.stride == 3008 && format.source.right == 1490 &&
                    format.frame.width == 1490,
                "the widened type keeps the picture");
        Require(!MakePreferredLayout(type), "widened rows stay as they are");
    }
    puts("PASS RGB orientation follows the sign of biHeight for BI_RGB and BI_BITFIELDS");
    // The row pitch is biWidth, whatever spare room biSizeImage declares.
    {
        VIDEOINFOHEADER2 info = {};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = 854;
        info.bmiHeader.biHeight = 480;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 12;
        info.bmiHeader.biCompression = MAKEFOURCC('N', 'V', '1', '2');
        info.bmiHeader.biSizeImage = 616320; // MPC Video Decoder: 856 x 480 x 1.5
        info.dwPictAspectRatioX = 16;
        info.dwPictAspectRatioY = 9;
        AM_MEDIA_TYPE type = {};
        type.majortype = MEDIATYPE_Video;
        type.subtype = MEDIASUBTYPE_NV12;
        type.formattype = FORMAT_VideoInfo2;
        type.cbFormat = sizeof(info);
        type.pbFormat = reinterpret_cast<BYTE*>(&info);
        MediaFormat format;
        Require(SUCCEEDED(ParseFormat(type, format)) && format.frame.stride == 854, "NV12 854x480 rows are 854 bytes");
        info.bmiHeader.biWidth = 864; // wider rows, picture in rcSource
        info.rcSource = {0, 0, 854, 480};
        Require(SUCCEEDED(ParseFormat(type, format)) && format.frame.stride == 864 && format.source.right == 854,
                "a wider biWidth is the pitch, rcSource the picture");
        // The picture is only rcSource wide (issue #79): RAVU Zoom scaled the
        // padding too and the main scaler ran after it.
        Require(format.frame.width == 854, "the picture ends at rcSource, not at the pitch");
        info.rcSource = {0, 0, 853, 480};
        Require(SUCCEEDED(ParseFormat(type, format)) && format.frame.width == 854 && format.frame.stride == 864,
                "an odd rcSource keeps whole 4:2:0 chroma pairs");
        info.rcSource = {};
        type.subtype = MEDIASUBTYPE_RGB24;
        info.bmiHeader.biCompression = BI_RGB;
        info.bmiHeader.biBitCount = 24;
        info.bmiHeader.biWidth = 854;
        info.rcSource = {};
        info.bmiHeader.biSizeImage = 0;
        Require(SUCCEEDED(ParseFormat(type, format)) && format.frame.stride == 2564, "RGB24 rows round to DWORDs");
    }
    puts("PASS row pitch is biWidth; spare room in biSizeImage does not change it");
    {
        VideoFrame pq, hlg, ipt;
        pq.color.transfer = PL_COLOR_TRC_PQ;
        hlg.color.transfer = PL_COLOR_TRC_HLG;
        ipt.color.transfer = PL_COLOR_TRC_UNKNOWN;
        Require(!KeepsDolbyVision(pq, false, 8) && !KeepsDolbyVision(hlg, false, 8) && !KeepsDolbyVision(pq, false, 7),
                "off: Profile 7 and 8 play their HDR10 or HLG base layer");
        Require(!KeepsDolbyVision(pq, false, 0), "off: an HDR10 base layer of unknown profile is used as HDR10");
        Require(KeepsDolbyVision(pq, false, 5) && KeepsDolbyVision(ipt, false, 0),
                "Profile 5 always keeps Dolby Vision");
        Require(KeepsDolbyVision(pq, true, 8) && KeepsDolbyVision(hlg, true, 8), "on: Dolby Vision is used");
    }
    puts("PASS Use Dolby Vision: off leaves Profile 7 and 8 as HDR10 or HLG, Profile 5 keeps Dolby Vision");
    {
        // LAV Video passes FFmpeg's unset country code 0 (issue #57).
        MediaSideDataHDR10Plus hdr = {};
        hdr.application_version = 1;
        hdr.num_windows = 1;
        hdr.targeted_system_display_maximum_luminance = 400;
        auto& w = hdr.windows[0];
        w.maxscl[0] = .00804;
        w.maxscl[1] = .00805;
        w.maxscl[2] = .00811;
        w.average_maxrgb = .00008;
        w.tone_mapping_flag = 1;
        w.knee_point_x = w.knee_point_y = .1;
        const auto apply = [&](unsigned country, VideoFrame& frame)
        {
            hdr.itu_t_t35_country_code = country;
            std::vector<BYTE> data(sizeof(hdr));
            std::memcpy(data.data(), &hdr, sizeof(hdr));
            return ApplyHdr10PlusSideData(data, frame);
        };
        VideoFrame lav, marked, other;
        Require(apply(0, lav) && lav.color.hdr.scene_max[2] > 81 && lav.color.hdr.scene_max[2] < 81.2 &&
                    lav.color.hdr.ootf.target_luma == 400,
                "HDR10+ with country code 0 is used");
        Require(apply(0xb5, marked), "HDR10+ with country code 0xB5 is used");
        Require(!apply(0x26, other), "another country code is rejected");
    }
    puts("PASS HDR10+ side data: country code 0 (FFmpeg/LAV) and 0xB5 accepted, others rejected");
    {
        // The two curves of one real file, and Furiosa's from issue 124.
        const auto hdr = [](float target, float kneeX, float kneeY, std::initializer_list<int> anchors)
        {
            pl_hdr_metadata out = {};
            out.ootf.target_luma = target;
            out.ootf.knee_x = kneeX;
            out.ootf.knee_y = kneeY;
            for (int anchor : anchors)
                out.ootf.anchors[out.ootf.num_anchors++] = float(anchor) / 1023;
            return out;
        };
        const auto line = {102, 205, 307, 410, 512, 614, 717, 819, 922};
        const auto curve = {127, 253, 378, 495, 603, 713, 818, 881, 931};
        Require(!HasStudioToneCurve(hdr(500, 0, 0, line)), "a straight line is no studio curve");
        Require(HasStudioToneCurve(hdr(400, .044f, .059f, curve)), "a real curve is used");
        Require(HasStudioToneCurve(hdr(400, 0, 0, curve)), "a curve from knee 0 is used");
        Require(HasStudioToneCurve(hdr(400, .012f, .019f, line)), "a knee alone shapes the curve");
        Require(!HasStudioToneCurve(hdr(400, 0, 0, {})), "no anchors is no curve");
        Require(!HasStudioToneCurve({}), "no metadata is no curve");
    }
    puts("PASS HDR10+ tone curve: a straight line counts as none, real curves are used");

    // Diagnostic log details: the full type with the sign of the height, and
    // the file behind a filter (issue 64: one name, several DirectVobSub builds).
    {
        VIDEOINFOHEADER info = {};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = 1920;
        info.bmiHeader.biHeight = 1440;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        info.rcSource = info.rcTarget = {0, 0, 1920, 1440};
        AM_MEDIA_TYPE type = {};
        type.majortype = MEDIATYPE_Video;
        type.subtype = MEDIASUBTYPE_RGB32;
        type.formattype = FORMAT_VideoInfo;
        type.cbFormat = sizeof(info);
        type.pbFormat = reinterpret_cast<BYTE*>(&info);
        const auto text = LogDetails::MediaType(type);
        Require(text.find("RGB32 VIH 1920x1440 (height>0)") == 0 && text.find("BI_RGB") != text.npos,
                "media type text names subtype, block, signed height and compression");
        info.bmiHeader.biHeight = -1440;
        Require(LogDetails::MediaType(type).find("1920x-1440 (top-down)") != std::string::npos,
                "a negative height is shown as top-down");
        Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)), "COM");
        IUnknown* graph = nullptr;
        Require(SUCCEEDED(CoCreateInstance(
                    CLSID_FilterGraph, nullptr, CLSCTX_INPROC_SERVER, IID_IUnknown, reinterpret_cast<void**>(&graph))),
                "filter graph");
        const auto module = LogDetails::ObjectModule(graph);
        graph->Release();
        CoUninitialize();
        printf("filter graph module: %ls\n", module.c_str());
        Require(_wcsnicmp(module.c_str(), L"quartz.dll ", 11) == 0 && module.find(L'\\') == std::wstring::npos,
                "the module is the file name with its version, without the folder");
    }
    puts("PASS log details: media type with row order, filter file and version");
}
