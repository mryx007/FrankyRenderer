#include "DolbyVision/Processor.h"
extern "C"
{
#include <libavformat/avformat.h>
#include <libavutil/dovi_meta.h>
}
#include <libplacebo/colorspace.h>
#include <algorithm>
#include <atomic>

// The reader's helpers from DolbyVision/Runtime.h; Processor.cpp defines its
// libplacebo mapping.
void pl_map_dovi_metadata(pl_dovi_metadata*, const AVDOVIMetadata*);

static void check(bool good, const char* message)
{
    if (!good)
        throw std::runtime_error(message);
}

static void avcheck(int code, const char* message)
{
    if (code < 0)
        throw std::runtime_error(message);
}

#include "DolbyVision/BaseLayerMetadataReader.h"
#include "DirectShow/external/BaseClasses/streams.h"
#include "DirectShow/Include/IMediaSideData.h"
#include "Renderer/MediaFormat.h"
#include <filesystem>
#include <fstream>
#include <cstdio>
#include <stdexcept>
extern "C"
{
#include <libavutil/log.h>
}

using Microsoft::WRL::ComPtr;
HINSTANCE g_hInst = nullptr;
static bool scriptExecuted = false;

static void CaptureLog(void*, int level, const char* format, va_list args)
{
    if (level > av_log_get_level())
        return;
    char text[4096] = {};
    vsnprintf(text, sizeof(text), format, args);
    if (strstr(text, "FRANKY_PROBE_EXECUTED_SCRIPT"))
        scriptExecuted = true;
    fputs(text, stderr);
}

static void Check(HRESULT result, const char* message)
{
    if (FAILED(result))
    {
        printf("FAIL %s: %08lx\n", message, result);
        throw std::runtime_error(message);
    }
}

class FileSource final : public CBaseFilter, public IFileSourceFilter
{
    CCritSec lock;
    std::wstring path;

  public:
    FileSource(const wchar_t* file) : CBaseFilter(NAME("DV probe test source"), nullptr, &lock, CLSID_NULL), path(file)
    {
    }

    DECLARE_IUNKNOWN
    STDMETHODIMP NonDelegatingQueryInterface(REFIID id, void** out) override
    {
        if (id == IID_IFileSourceFilter)
            return GetInterface(static_cast<IFileSourceFilter*>(this), out);
        return CBaseFilter::NonDelegatingQueryInterface(id, out);
    }

    int GetPinCount() override
    {
        return 0;
    }

    CBasePin* GetPin(int) override
    {
        return nullptr;
    }

    STDMETHODIMP Load(LPCOLESTR, const AM_MEDIA_TYPE*) override
    {
        return E_NOTIMPL;
    }

    STDMETHODIMP GetCurFile(LPOLESTR* out, AM_MEDIA_TYPE* type) override
    {
        if (!out)
            return E_POINTER;
        *out = static_cast<LPOLESTR>(CoTaskMemAlloc((path.size() + 1) * sizeof(wchar_t)));
        if (!*out)
            return E_OUTOFMEMORY;
        wcscpy_s(*out, path.size() + 1, path.c_str());
        if (type)
            *type = {};
        return S_OK;
    }
};

static ComPtr<IFilterGraph> Graph(const std::filesystem::path& path)
{
    ComPtr<IFilterGraph> graph;
    Check(CoCreateInstance(CLSID_FilterGraph, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&graph)), "test graph");
    ComPtr<IBaseFilter> source;
    auto file = new FileSource(path.c_str());
    Check(file->QueryInterface(IID_PPV_ARGS(&source)), "source interface");
    Check(graph->AddFilter(source.Get(), L"Source"), "add file source");
    return graph;
}

// 10-bit pictures make the processor read the source file.
static void Probe(const std::filesystem::path& path, bool profile7 = false)
{
    const auto graph = Graph(path);
    MediaFormat format;
    format.frame.width = profile7 ? 3840 : 1280;
    format.frame.height = profile7 ? 2160 : 720;
    format.frame.format = PixelFormat::P010;
    DvProcessor processor;
    Check(processor.CheckFormat(graph.Get(), nullptr, format), "optional probe must not reject decoded input");
    if (processor.Active() != profile7 || processor.ShouldProcess() != profile7)
        throw std::runtime_error("Incorrect DV mode after probe");
    // Repeated negotiation must use the cached result rather than retrying a script.
    Check(processor.CheckFormat(graph.Get(), nullptr, format), "cached format check");
    printf("PASS source probe: %ls, profile7=%d\n", path.filename().c_str(), profile7);
}

// 8-bit SDR pictures carry neither Dolby Vision nor HDR: the source file stays
// untouched and the mode stays unknown until a deeper picture arrives.
static void ProbeEightBit(const std::filesystem::path& path)
{
    const auto graph = Graph(path);
    MediaFormat format;
    format.frame.width = 1280;
    format.frame.height = 720;
    format.frame.format = PixelFormat::BGR24;
    DvProcessor processor;
    Check(processor.CheckFormat(graph.Get(), nullptr, format), "8-bit format check");
    if (processor.Active() || !processor.ShouldProcess())
        throw std::runtime_error("8-bit SDR picture decided the DV mode");
    printf("PASS 8-bit SDR leaves the source alone: %ls\n", path.filename().c_str());
}

// A filter between decoder and renderer that scales and adds pictures (SVP)
// delivers pictures that match none of the file: Profile 7 takes any format
// without its enhancement layer, with the RPU of the nearest original picture
// converted for the base layer alone; HDR10+ keeps its values too.
static void ChangedUpstream(const std::filesystem::path& path)
{
    const auto graph = Graph(path);
    MediaFormat format;
    format.frame.format = PixelFormat::P010;
    {
        // The file's own size and rate first.
        AVFormatContext* context = nullptr;
        avcheck(avformat_open_input(&context, reinterpret_cast<const char*>(path.u8string().c_str()), nullptr, nullptr),
                "open file");
        avcheck(avformat_find_stream_info(context, nullptr), "file streams");
        const int video = av_find_best_stream(context, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
        avcheck(video, "video stream");
        format.frame.width = context->streams[video]->codecpar->width;
        format.frame.height = context->streams[video]->codecpar->height;
        const auto rate = context->streams[video]->avg_frame_rate;
        format.basic.AvgTimePerFrame = 10000000LL * rate.den / rate.num;
        avformat_close_input(&context);
    }
    DvProcessor processor;
    Check(processor.CheckFormat(graph.Get(), nullptr, format), "decoder pictures");
    const bool profile7 = processor.SourceInfo().profile == 7;
    if (profile7 && !processor.Active())
        throw std::runtime_error("Profile 7 not processed with unchanged pictures");
    format.frame.width = 2560;
    format.frame.height = 1440;
    format.basic.AvgTimePerFrame = 166833;
    Check(processor.CheckFormat(graph.Get(), nullptr, format), "scaled 60 fps pictures");
    if (processor.Active() || processor.ShouldProcess())
        throw std::runtime_error("enhancement layer still used for changed pictures");
    format.frame.width = 3432;
    format.frame.format = PixelFormat::NV12;
    if (processor.CheckFormat(graph.Get(), nullptr, format) != S_OK)
        throw std::runtime_error("8-bit pictures from the filter rejected");
    // 2.0 s lies between two of the file's pictures.
    std::vector<BYTE> dovi, plus;
    processor.FileMetadata(graph.Get(), nullptr, 20000000, 0, &dovi, &plus);
    if (profile7)
    {
        if (dovi.size() != sizeof(MediaSideDataDOVIMetadata) || !processor.SourceInfo().baseOnly)
            throw std::runtime_error("no base-layer RPU for changed Profile 7 pictures");
        const auto& rpu = *reinterpret_cast<const MediaSideDataDOVIMetadata*>(dovi.data());
        for (const auto& curve : rpu.Mapping.curves)
            if (curve.num_pivots != 2 || curve.pivots[1] != (1 << rpu.Header.bl_bit_depth) - 1 ||
                curve.poly_coef[0][0] != 0 || curve.poly_coef[0][1] != int64_t(1) << rpu.Header.coef_log2_denom)
                throw std::runtime_error("Profile 7 curves not unchanged for the base layer");
        if (!rpu.Header.disable_residual_flag || !rpu.Extensions[0].level)
            throw std::runtime_error("residual kept or scene values lost");
        VideoFrame frame = {};
        frame.format = PixelFormat::P010;
        if (!ApplyDoviSideData(dovi, frame) || !frame.dovi)
            throw std::runtime_error("renderer refuses the converted RPU");
        printf("PASS changed Profile 7 pictures: base-layer RPU, scene max %u: %ls\n",
               unsigned(rpu.Extensions[0].Level1.max_pq),
               path.filename().c_str());
    }
    else if (plus.empty())
        throw std::runtime_error("no HDR10+ for changed pictures");
    else
        printf("PASS changed pictures keep HDR10+: %ls\n", path.filename().c_str());
    processor.Disconnect();
    if (processor.SourceInfo().baseOnly)
        throw std::runtime_error("base-layer state kept after the video");
}

// Profile 5 keeps its RPU behind such a filter: a picture between two of the
// file's gets the RPU of the earlier one.
static void HeldMetadata(const std::filesystem::path& path)
{
    const auto utf8 = path.u8string();
    std::atomic<bool> cancelled{false};
    const auto free = [](AVFrame* f) { av_frame_free(&f); };
    // 2.0 s lies between two pictures of a 23.976 fps file.
    BaseLayerMetadataReader exact(reinterpret_cast<const char*>(utf8.c_str()), &cancelled);
    std::unique_ptr<AVFrame, decltype(free)> none(exact.ForTime(20000000).dovi, free);
    BaseLayerMetadataReader held(reinterpret_cast<const char*>(utf8.c_str()), &cancelled);
    std::unique_ptr<AVFrame, decltype(free)> previous(held.ForTime(20000000, true).dovi, free);
    if (none || !previous)
        throw std::runtime_error("RPU not held for a picture between the file's");
    printf("PASS RPU held between pictures: %ls\n", path.filename().c_str());
}

int wmain(int argc, wchar_t** argv)
{
    try
    {
        Check(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED), "COM");
        av_log_set_callback(CaptureLog);
        const auto folder = std::filesystem::absolute(L"src/build/dv-source-probe");
        std::filesystem::create_directories(folder);
        const auto script = folder / L"exclusive-input.avs";
        // A renderer must consume decoded frames from the existing source,
        // never evaluate this script as another AviSynth source.
        std::ofstream(script) << "Assert(false, \"FRANKY_PROBE_EXECUTED_SCRIPT\")\n"
                                 "BlankClip(width=1280, height=720, fps=60, pixel_type=\"RGB24\")\n";
        ProbeEightBit(script);
        Probe(script);
        const auto unsupported = folder / L"player-supported-source.bin";
        std::ofstream(unsupported) << "Source handled by the player, not a DV container";
        Probe(unsupported);
        if (argc > 1)
            Probe(argv[1]);
        if (argc > 2)
            Probe(argv[2], true);
        if (argc > 1)
            HeldMetadata(argv[1]);
        for (int i = 2; i < argc; ++i)
            ChangedUpstream(argv[i]);
        if (scriptExecuted)
            throw std::runtime_error("DV probe executed the AviSynth source script");
        av_log_set_callback(av_log_default_callback);
        CoUninitialize();
        return 0;
    }
    catch (const std::exception& error)
    {
        puts(error.what());
        return 1;
    }
}
