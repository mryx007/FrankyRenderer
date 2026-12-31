#include <streams.h>
#include <atomic>
#include <mutex>
#include <optional>
#include "Processor.h"
#include "Runtime.h"
#include "Transport.h"
#include "EnhancementReader.h"
#include "BlurayPlaylist.h"
#include "BaseLayerMetadataReader.h"
#include "../DirectShow/Include/ID3DVideoMemoryConfiguration.h"
#include "../DirectShow/Include/IMediaSideData.h"
extern "C"
{
#include <libavutil/mastering_display_metadata.h>
}
using Microsoft::WRL::ComPtr;
#include "Sample.h"
#include "../Renderer/MotionTiming.h"
#include "../Renderer/Trace.h"

static void LogDv(const char* event, LONGLONG time = 0, HRESULT result = S_OK)
{
    wchar_t path[32768];
    if (!GetEnvironmentVariableW(L"FEL_SUPPLEMENT_LOG", path, 32768))
        return;
    FILE* file = nullptr;
    if (!_wfopen_s(&file, path, L"a") && file)
    {
        fprintf(file, "pid=%lu %s time=%.6f result=%08lx\n", GetCurrentProcessId(), event, time / 1e7, result);
        fclose(file);
    }
}

class DeviceMutexGuard
{
    HANDLE held = nullptr;

  public:
    explicit DeviceMutexGuard(HANDLE mutex)
    {
        if (mutex)
        {
            DWORD wait = WaitForSingleObject(mutex, 5000);
            check(wait == WAIT_OBJECT_0 || wait == WAIT_ABANDONED, "decoder GPU mutex");
            held = mutex;
        }
    }

    ~DeviceMutexGuard()
    {
        if (held)
            ReleaseMutex(held);
    }
};

// Dolby Vision and HDR need more than 8 bits; only such pictures, or ones a
// decoder still marks as HDR after reducing them to 8 bits, justify looking
// into the source file.
static bool MayCarryHdr(const MediaFormat& format)
{
    return Layout(format.frame.format).depth > 8 || pl_color_transfer_is_hdr(format.frame.color.transfer);
}

// Follow only the connected video/stream path. During initial type negotiation
// the pin is not connected yet, so accept an unambiguous file source in the graph.
std::wstring SourcePath(IFilterGraph* graph, IPin* upstream)
{
    std::vector<ComPtr<IBaseFilter>> queue;
    std::vector<ComPtr<IUnknown>> visited;
    auto append = [&](IPin* pin)
    {
        PIN_INFO info = {};
        if (pin && SUCCEEDED(pin->QueryPinInfo(&info)) && info.pFilter)
        {
            ComPtr<IBaseFilter> filter;
            filter.Attach(info.pFilter);
            queue.push_back(std::move(filter));
        }
    };
    auto file = [](IBaseFilter* filter)
    {
        ComPtr<IFileSourceFilter> source;
        std::wstring result;
        if (SUCCEEDED(filter->QueryInterface(IID_PPV_ARGS(&source))))
        {
            LPOLESTR path = nullptr;
            if (SUCCEEDED(source->GetCurFile(&path, nullptr)) && path)
                result = path;
            CoTaskMemFree(path);
        }
        return result;
    };
    append(upstream);
    for (size_t i = 0; i < queue.size() && i < 32; ++i)
    {
        ComPtr<IUnknown> id;
        queue[i].As(&id);
        if (std::any_of(visited.begin(), visited.end(), [&](const auto& p) { return p.Get() == id.Get(); }))
            continue;
        visited.push_back(id);
        auto path = file(queue[i].Get());
        if (!path.empty())
            return path;
        ComPtr<IEnumPins> pins;
        if (FAILED(queue[i]->EnumPins(&pins)))
            continue;
        ComPtr<IPin> pin;
        while (pins->Next(1, &pin, nullptr) == S_OK)
        {
            PIN_DIRECTION direction;
            ComPtr<IPin> peer;
            if (SUCCEEDED(pin->QueryDirection(&direction)) && direction == PINDIR_INPUT &&
                SUCCEEDED(pin->ConnectedTo(&peer)))
            {
                CMediaType type;
                if (SUCCEEDED(pin->ConnectionMediaType(&type)) &&
                    (type.majortype == MEDIATYPE_Video || type.majortype == MEDIATYPE_Stream))
                    append(peer.Get());
            }
            pin.Reset();
        }
    }
    if (upstream || !graph)
        return {};
    ComPtr<IEnumFilters> filters;
    if (FAILED(graph->EnumFilters(&filters)))
        return {};
    std::wstring found;
    ComPtr<IBaseFilter> filter;
    while (filters->Next(1, &filter, nullptr) == S_OK)
    {
        auto path = file(filter.Get());
        filter.Reset();
        if (!path.empty())
        {
            if (!found.empty() && found != path)
                return {};
            found = path;
        }
    }
    return found;
}

static void ToSideData(const AVDOVIMetadata* metadata, std::vector<BYTE>& out);
static void ToHdr10PlusSideData(const AVDynamicHDRPlus* in, std::vector<BYTE>& out);

struct DvProcessor::State
{
    std::mutex lock;
    std::atomic<bool> cancelled{false}, layered{false};
    std::atomic<bool> modeKnown{false};
    std::unique_ptr<DvGpu> gpu;
    std::unique_ptr<TitleEnhancementReader> reader;
    // Per-picture metadata for decoders that deliver pictures without it.
    std::unique_ptr<BaseLayerMetadataReader> metadataReader;
    bool metadataFailed = false;
    StaticHdr container;
    std::wstring filename;
    ComPtr<ID3D11Device> decoderDevice;
    HANDLE decoderMutex = nullptr;
    bool nativeActive = false;
    DolbyVisionSource source;
    // The base layer as the file stores it. A filter that scales or adds
    // pictures (SVP) delivers others, to which no enhancement layer belongs.
    int baseWidth = 0, baseHeight = 0;
    REFERENCE_TIME baseDuration = 0;
    std::optional<LONGLONG> layerOrigin; // time zero of this file's enhancement layer
    bool changed = false;

    ~State()
    {
        if (decoderMutex)
            CloseHandle(decoderMutex);
    }

    HRESULT SelectMode(IFilterGraph* graph, IPin* upstream)
    {
        if (modeKnown || !graph)
            return S_OK;
        try
        {
            const auto path = SourcePath(graph, upstream);
            bool profile7 = false;
            if (!path.empty())
            {
                filename = path;
                modeKnown = true;
                layered = false;
                source = {};
                container = {};
                baseWidth = baseHeight = 0;
                baseDuration = 0;
                layerOrigin.reset();
                changed = false;
            }
            // A Blu-ray playlist plays its clips; inspect the first one.
            const auto clips = ReadBlurayPlaylist(path);
            const auto& inspected = clips.empty() ? path : clips.front().path;
            if (!path.empty() && GetFileAttributesW(inspected.c_str()) != INVALID_FILE_ATTRIBUTES)
            {
                int count = WideCharToMultiByte(CP_UTF8, 0, inspected.c_str(), -1, nullptr, 0, nullptr, nullptr);
                std::string utf8(count, '\0');
                WideCharToMultiByte(CP_UTF8, 0, inspected.c_str(), -1, utf8.data(), count, nullptr, nullptr);
                AVFormatContext* context = nullptr;
                // This is passive DV-container inspection, not another source
                // filter. In particular, never execute AviSynth/VapourSynth or
                // reopen a capture device through a script demuxer.
                AVDictionary* options = nullptr;
                const int configured = av_dict_set(&options, "format_whitelist", "matroska,webm,mov,mpegts", 0);
                if (configured < 0)
                {
                    av_dict_free(&options);
                    avcheck(configured, "configure passive source probe");
                }
                const int opened = avformat_open_input(&context, utf8.c_str(), nullptr, &options);
                av_dict_free(&options);
                std::unique_ptr<AVFormatContext, void (*)(AVFormatContext*)> guard(
                    context, [](AVFormatContext* value) { avformat_close_input(&value); });
                avcheck(opened, "probe source container");
                // MKV/MP4 expose DV configuration in their headers. Transport
                // streams need stream inspection before that configuration exists.
                if (strstr(context->iformat->name, "mpegts"))
                    avcheck(avformat_find_stream_info(context, nullptr), "probe transport stream metadata");
                bool videoInspected = false;
                for (unsigned i = 0; i < context->nb_streams; ++i)
                {
                    auto parameters = context->streams[i]->codecpar;
                    if (!videoInspected && parameters->codec_type == AVMEDIA_TYPE_VIDEO &&
                        !(context->streams[i]->disposition & AV_DISPOSITION_ATTACHED_PIC))
                    {
                        videoInspected = true;
                        container = ReadStaticHdr(parameters);
                        baseWidth = parameters->width;
                        baseHeight = parameters->height;
                        const auto rate = context->streams[i]->avg_frame_rate;
                        baseDuration = rate.num > 0 && rate.den > 0 ? 10000000LL * rate.den / rate.num : 0;
                    }
                    auto data = av_packet_side_data_get(
                        parameters->coded_side_data, parameters->nb_coded_side_data, AV_PKT_DATA_DOVI_CONF);
                    if (parameters->codec_id != AV_CODEC_ID_HEVC || !data ||
                        data->size < sizeof(AVDOVIDecoderConfigurationRecord))
                        continue;
                    const auto record = reinterpret_cast<const AVDOVIDecoderConfigurationRecord*>(data->data);
                    source.present = record->rpu_present_flag != 0;
                    source.profile = record->dv_profile;
                    source.hdr10Base = record->dv_profile == 7 || record->dv_bl_signal_compatibility_id == 1;
                    source.compatibility = record->dv_bl_signal_compatibility_id;
                    profile7 |= record->dv_profile == 7 && record->el_present_flag && record->rpu_present_flag;
                }
                if (!profile7 && BlurayLayers(context).second >= 0)
                {
                    source.present = true;
                    source.profile = 7;
                    source.hdr10Base = true;
                    profile7 = true;
                }
            }
            if (path.empty())
            {
                if (upstream)
                {
                    modeKnown = true;
                    layered = false;
                }
                return S_OK;
            }
            layered = profile7;
            filename = path;
            modeKnown = true;
            LogDv(layered ? "Profile 7 processing selected" : "standard renderer input selected");
            return S_OK;
        }
        catch (const std::bad_alloc&)
        {
            return E_OUTOFMEMORY;
        }
        catch (const std::exception& error)
        {
            LogDv(error.what(), 0, E_FAIL);
            // The existing source/decoder can supply valid frames even if
            // FFmpeg cannot inspect its input. Cache the ordinary-input mode;
            // do not retry the failed optional probe on each decoded frame.
            modeKnown = true;
            layered = false;
            source = {};
            return S_OK;
        }
    }

    // Pictures changed upstream (another size or frame rate, e.g. SVP) match
    // no picture of the file: no enhancement layer, and the metadata of the
    // nearest original picture. Stays so for this file.
    void CheckChanged(const MediaFormat& format)
    {
        const bool size =
            baseWidth > 0 && baseHeight > 0 &&
            (std::abs(format.frame.width - baseWidth) > 16 || std::abs(format.frame.height - baseHeight) > 16);
        const auto duration = format.basic.AvgTimePerFrame;
        const bool rate = baseDuration > 0 && duration > 0 && std::abs(duration - baseDuration) * 100 > baseDuration;
        if (changed || (!size && !rate))
            return;
        changed = true;
        source.baseOnly = source.profile == 7;
        Trace("Pictures changed upstream (%dx%d, %lld instead of %dx%d, %lld): metadata of the nearest picture%s",
              format.frame.width,
              format.frame.height,
              static_cast<long long>(duration),
              baseWidth,
              baseHeight,
              static_cast<long long>(baseDuration),
              layered ? "; Dolby Vision Profile 7 enhancement layer off" : "");
        if (layered)
        {
            layered = false;
            Reset();
        }
    }

    // The film goes on with its base layer when the enhancement layer cannot
    // be read or fits none of its pictures; a lost device is another matter.
    bool LeaveLayer(const char* reason, ID3D11Device* fallback)
    {
        auto* device = decoderDevice ? decoderDevice.Get() : fallback;
        if (device && FAILED(device->GetDeviceRemovedReason()))
            return false;
        Trace("Dolby Vision Profile 7 enhancement layer off: %s", reason);
        changed = true;
        source.baseOnly = source.layerFailed = true;
        layered = false;
        Reset();
        return true;
    }

    void Open(ID3D11Device* fallback)
    {
        if (reader)
            return;
        check(layered && !filename.empty(), "local Profile 7 filename required");
        gpu = std::make_unique<DvGpu>(decoderDevice ? decoderDevice.Get() : fallback);
        reader = std::make_unique<TitleEnhancementReader>(filename, gpu->d3d->device, &cancelled, layerOrigin);
        LogDv("opened enhancement only; existing base decoder retained");
    }

    void Reset()
    {
        reader.reset();
        gpu.reset();
        // Keep the open file across seeks; only reposition on the next request.
        if (metadataReader)
            metadataReader->Invalidate();
    }

    void ForgetSource()
    {
        metadataReader.reset();
        metadataFailed = false;
        container = {};
    }

    // Reads one picture's Dolby Vision RPU and HDR10+ from the local file in one
    // pass; null outputs are not wanted. A failure other than cancellation
    // leaves this source on its static metadata.
    HRESULT ReadPicture(LONGLONG absolute, std::vector<BYTE>* dovi, std::vector<BYTE>* hdr10Plus, bool hold = false)
    {
        if (metadataFailed || filename.empty() || absolute < 0 || (!dovi && !hdr10Plus))
            return S_FALSE;
        try
        {
            if (!metadataReader)
            {
                int size = WideCharToMultiByte(CP_UTF8, 0, filename.c_str(), -1, nullptr, 0, nullptr, nullptr);
                std::string utf8(size, '\0');
                WideCharToMultiByte(CP_UTF8, 0, filename.c_str(), -1, utf8.data(), size, nullptr, nullptr);
                metadataReader = std::make_unique<BaseLayerMetadataReader>(utf8.c_str(), &cancelled);
                LogDv("opened base-layer metadata reader for decoder without picture metadata");
            }
            if (metadataReader->Absent())
                return S_FALSE;
            const auto found = metadataReader->ForTime(absolute, hold);
            const auto free = [](AVFrame* f) { av_frame_free(&f); };
            std::unique_ptr<AVFrame, decltype(free)> doviCarrier(found.dovi, free), plusCarrier(found.hdr10Plus, free);
            bool any = false;
            if (dovi && doviCarrier)
                if (const auto sd = av_frame_get_side_data(doviCarrier.get(), AV_FRAME_DATA_DOVI_METADATA))
                {
                    ToSideData(reinterpret_cast<const AVDOVIMetadata*>(sd->data), *dovi);
                    any = true;
                }
            if (hdr10Plus && plusCarrier)
                if (const auto sd = av_frame_get_side_data(plusCarrier.get(), AV_FRAME_DATA_DYNAMIC_HDR_PLUS))
                {
                    ToHdr10PlusSideData(reinterpret_cast<const AVDynamicHDRPlus*>(sd->data), *hdr10Plus);
                    any = true;
                }
            return any ? S_OK : S_FALSE;
        }
        catch (const std::bad_alloc&)
        {
            return E_OUTOFMEMORY;
        }
        catch (const std::exception& error)
        {
            // A cancelled read (Stop/flush) only drops the reader. Other failures
            // keep this source on its static metadata instead of retrying per frame.
            metadataReader.reset();
            if (!cancelled)
            {
                LogDv(error.what(), absolute, E_FAIL);
                metadataFailed = true;
            }
            return S_FALSE;
        }
    }

    static StaticHdr ReadStaticHdr(const AVCodecParameters* parameters)
    {
        StaticHdr out;
        const auto unit = [](double v) { return std::isfinite(v) && v >= 0 && v <= 1; };
        const auto mastering = av_packet_side_data_get(
            parameters->coded_side_data, parameters->nb_coded_side_data, AV_PKT_DATA_MASTERING_DISPLAY_METADATA);
        if (mastering && mastering->size >= sizeof(AVMasteringDisplayMetadata))
        {
            const auto& m = *reinterpret_cast<const AVMasteringDisplayMetadata*>(mastering->data);
            const double minimum = av_q2d(m.min_luminance), maximum = av_q2d(m.max_luminance);
            if (m.has_luminance && std::isfinite(maximum) && maximum > 0 && maximum <= 10000 &&
                std::isfinite(minimum) && minimum >= 0 && minimum < maximum)
            {
                out.mastering = true;
                out.hdr.min_luma = float(minimum);
                out.hdr.max_luma = float(maximum);
            }
            pl_raw_primaries primaries = {};
            pl_cie_xy* points[] = {&primaries.red, &primaries.green, &primaries.blue};
            bool valid = m.has_primaries;
            for (int c = 0; c < 3; ++c)
            {
                points[c]->x = float(av_q2d(m.display_primaries[c][0]));
                points[c]->y = float(av_q2d(m.display_primaries[c][1]));
                valid &= unit(points[c]->x) && unit(points[c]->y);
            }
            primaries.white = {float(av_q2d(m.white_point[0])), float(av_q2d(m.white_point[1]))};
            valid &= unit(primaries.white.x) && unit(primaries.white.y);
            if (out.mastering && valid)
                out.hdr.prim = primaries;
        }
        const auto light = av_packet_side_data_get(
            parameters->coded_side_data, parameters->nb_coded_side_data, AV_PKT_DATA_CONTENT_LIGHT_LEVEL);
        if (light && light->size >= sizeof(AVContentLightMetadata))
        {
            const auto& l = *reinterpret_cast<const AVContentLightMetadata*>(light->data);
            if (l.MaxCLL > 0 && l.MaxCLL <= 10000 && l.MaxFALL <= l.MaxCLL)
            {
                out.light = true;
                out.hdr.max_cll = float(l.MaxCLL);
                out.hdr.max_fall = float(l.MaxFALL);
            }
        }
        return out;
    }
};

// Same layout a DirectShow decoder attaches as IID_MediaSideDataDOVIMetadataV2.
static void ToSideData(const AVDOVIMetadata* metadata, std::vector<BYTE>& out)
{
    MediaSideDataDOVIMetadata data = {};
    const auto* h = av_dovi_get_header(metadata);
    data.Header.rpu_type = h->rpu_type;
    data.Header.rpu_format = h->rpu_format;
    data.Header.vdr_rpu_profile = h->vdr_rpu_profile;
    data.Header.vdr_rpu_level = h->vdr_rpu_level;
    data.Header.chroma_resampling_explicit_filter_flag = h->chroma_resampling_explicit_filter_flag;
    data.Header.coef_data_type = h->coef_data_type;
    data.Header.coef_log2_denom = h->coef_log2_denom;
    data.Header.vdr_rpu_normalized_idc = h->vdr_rpu_normalized_idc;
    data.Header.bl_video_full_range_flag = h->bl_video_full_range_flag;
    data.Header.bl_bit_depth = h->bl_bit_depth;
    data.Header.el_bit_depth = h->el_bit_depth;
    data.Header.vdr_bit_depth = h->vdr_bit_depth;
    data.Header.spatial_resampling_filter_flag = h->spatial_resampling_filter_flag;
    data.Header.el_spatial_resampling_filter_flag = h->el_spatial_resampling_filter_flag;
    data.Header.disable_residual_flag = h->disable_residual_flag;
    const auto* m = av_dovi_get_mapping(metadata);
    data.Mapping.vdr_rpu_id = m->vdr_rpu_id;
    data.Mapping.mapping_color_space = m->mapping_color_space;
    data.Mapping.mapping_chroma_format_idc = m->mapping_chroma_format_idc;
    for (int c = 0; c < 3; ++c)
    {
        const auto& in = m->curves[c];
        auto& curve = data.Mapping.curves[c];
        curve.num_pivots = in.num_pivots;
        for (int p = 0; p < LAV_DOVI_MAX_PIECES + 1; ++p)
            curve.pivots[p] = in.pivots[p];
        for (int p = 0; p < LAV_DOVI_MAX_PIECES; ++p)
        {
            curve.mapping_idc[p] = uint8_t(in.mapping_idc[p]);
            curve.poly_order[p] = in.poly_order[p];
            curve.mmr_order[p] = in.mmr_order[p];
            curve.mmr_constant[p] = in.mmr_constant[p];
            for (int k = 0; k < 3; ++k)
                curve.poly_coef[p][k] = in.poly_coef[p][k];
            for (int j = 0; j < 3; ++j)
                for (int k = 0; k < 7; ++k)
                    curve.mmr_coef[p][j][k] = in.mmr_coef[p][j][k];
        }
        data.Mapping.nlq[c].nlq_offset = m->nlq[c].nlq_offset;
        data.Mapping.nlq[c].vdr_in_max = m->nlq[c].vdr_in_max;
        data.Mapping.nlq[c].linear_deadzone_slope = m->nlq[c].linear_deadzone_slope;
        data.Mapping.nlq[c].linear_deadzone_threshold = m->nlq[c].linear_deadzone_threshold;
    }
    data.Mapping.nlq_method_idc = uint8_t(m->nlq_method_idc);
    data.Mapping.num_x_partitions = m->num_x_partitions;
    data.Mapping.num_y_partitions = m->num_y_partitions;
    const auto* color = av_dovi_get_color(metadata);
    auto& target = data.ColorMetadata;
    target.dm_metadata_id = color->dm_metadata_id;
    target.scene_refresh_flag = color->scene_refresh_flag;
    for (int i = 0; i < 9; ++i)
    {
        target.ycc_to_rgb_matrix[i] = av_q2d(color->ycc_to_rgb_matrix[i]);
        target.rgb_to_lms_matrix[i] = av_q2d(color->rgb_to_lms_matrix[i]);
    }
    for (int i = 0; i < 3; ++i)
        target.ycc_to_rgb_offset[i] = av_q2d(color->ycc_to_rgb_offset[i]);
    target.signal_eotf = color->signal_eotf;
    target.signal_eotf_param0 = color->signal_eotf_param0;
    target.signal_eotf_param1 = color->signal_eotf_param1;
    target.signal_eotf_param2 = color->signal_eotf_param2;
    target.signal_bit_depth = color->signal_bit_depth;
    target.signal_color_space = color->signal_color_space;
    target.signal_chroma_format = color->signal_chroma_format;
    target.signal_full_range_flag = color->signal_full_range_flag;
    target.source_min_pq = color->source_min_pq;
    target.source_max_pq = color->source_max_pq;
    target.source_diagonal = color->source_diagonal;
    for (int i = 0, n = 0; i < metadata->num_ext_blocks && n < LAV_DOVI_MAX_EXTENSIONS; ++i)
    {
        const auto* block = av_dovi_get_ext(metadata, i);
        if (block->level != 1)
            continue;
        data.Extensions[n].level = 1;
        data.Extensions[n].Level1.min_pq = block->l1.min_pq;
        data.Extensions[n].Level1.max_pq = block->l1.max_pq;
        data.Extensions[n].Level1.avg_pq = block->l1.avg_pq;
        ++n;
    }
    out.resize(sizeof(data));
    memcpy(out.data(), &data, sizeof(data));
}

// Same layout a DirectShow decoder attaches as IID_MediaSideDataHDR10Plus.
static void ToHdr10PlusSideData(const AVDynamicHDRPlus* in, std::vector<BYTE>& out)
{
    MediaSideDataHDR10Plus data = {};
    data.itu_t_t35_country_code = in->itu_t_t35_country_code;
    data.application_version = in->application_version;
    data.num_windows = (std::min)(unsigned(in->num_windows), 3u);
    for (unsigned w = 0; w < data.num_windows; ++w)
    {
        const auto& p = in->params[w];
        auto& o = data.windows[w];
        o.upper_left_corner_x = unsigned(av_q2d(p.window_upper_left_corner_x));
        o.upper_left_corner_y = unsigned(av_q2d(p.window_upper_left_corner_y));
        o.lower_right_corner_x = unsigned(av_q2d(p.window_lower_right_corner_x));
        o.lower_right_corner_y = unsigned(av_q2d(p.window_lower_right_corner_y));
        o.center_of_ellipse_x = p.center_of_ellipse_x;
        o.center_of_ellipse_y = p.center_of_ellipse_y;
        o.rotation_angle = p.rotation_angle;
        o.semimajor_axis_internal_ellipse = p.semimajor_axis_internal_ellipse;
        o.semimajor_axis_external_ellipse = p.semimajor_axis_external_ellipse;
        o.semiminor_axis_external_ellipse = p.semiminor_axis_external_ellipse;
        o.overlap_process_option = unsigned(p.overlap_process_option);
        for (int c = 0; c < 3; ++c)
            o.maxscl[c] = av_q2d(p.maxscl[c]);
        o.average_maxrgb = av_q2d(p.average_maxrgb);
        o.num_distribution_maxrgb_percentiles = (std::min)(unsigned(p.num_distribution_maxrgb_percentiles), 15u);
        for (unsigned i = 0; i < o.num_distribution_maxrgb_percentiles; ++i)
        {
            o.distribution_maxrgb_percentiles[i].percentage = p.distribution_maxrgb[i].percentage;
            o.distribution_maxrgb_percentiles[i].percentile = av_q2d(p.distribution_maxrgb[i].percentile);
        }
        o.fraction_bright_pixels = av_q2d(p.fraction_bright_pixels);
        o.tone_mapping_flag = p.tone_mapping_flag;
        o.knee_point_x = av_q2d(p.knee_point_x);
        o.knee_point_y = av_q2d(p.knee_point_y);
        o.num_bezier_curve_anchors = (std::min)(unsigned(p.num_bezier_curve_anchors), 15u);
        for (unsigned i = 0; i < o.num_bezier_curve_anchors; ++i)
            o.bezier_curve_anchors[i] = av_q2d(p.bezier_curve_anchors[i]);
        o.color_saturation_mapping_flag = p.color_saturation_mapping_flag;
        o.color_saturation_weight = av_q2d(p.color_saturation_weight);
    }
    data.targeted_system_display_maximum_luminance = av_q2d(in->targeted_system_display_maximum_luminance);
    data.targeted_system_display_actual_peak_luminance_flag = in->targeted_system_display_actual_peak_luminance_flag;
    data.num_rows_targeted_system_display_actual_peak_luminance =
        (std::min)(unsigned(in->num_rows_targeted_system_display_actual_peak_luminance), 25u);
    data.num_cols_targeted_system_display_actual_peak_luminance =
        (std::min)(unsigned(in->num_cols_targeted_system_display_actual_peak_luminance), 25u);
    data.mastering_display_actual_peak_luminance_flag = in->mastering_display_actual_peak_luminance_flag;
    data.num_rows_mastering_display_actual_peak_luminance =
        (std::min)(unsigned(in->num_rows_mastering_display_actual_peak_luminance), 25u);
    data.num_cols_mastering_display_actual_peak_luminance =
        (std::min)(unsigned(in->num_cols_mastering_display_actual_peak_luminance), 25u);
    for (int r = 0; r < 25; ++r)
        for (int c = 0; c < 25; ++c)
        {
            data.targeted_system_display_actual_peak_luminance[r][c] =
                av_q2d(in->targeted_system_display_actual_peak_luminance[r][c]);
            data.mastering_display_actual_peak_luminance[r][c] =
                av_q2d(in->mastering_display_actual_peak_luminance[r][c]);
        }
    out.resize(sizeof(data));
    memcpy(out.data(), &data, sizeof(data));
}

DvProcessor::DvProcessor() : state(std::make_unique<State>()) {}

DvProcessor::~DvProcessor() = default;

void DvProcessor::Cancel()
{
    state->cancelled = true;
}

void DvProcessor::Resume()
{
    state->cancelled = false;
}

bool DvProcessor::Active() const
{
    return state->layered;
}

bool DvProcessor::ShouldProcess() const
{
    return !state->modeKnown || state->layered;
}

DolbyVisionSource DvProcessor::SourceInfo() const
{
    std::lock_guard guard(state->lock);
    return state->source;
}

void DvProcessor::ResetTimeline()
{
    std::lock_guard guard(state->lock);
    state->Reset();
}

void DvProcessor::Disconnect()
{
    std::lock_guard guard(state->lock);
    state->Reset();
    state->modeKnown = false;
    state->layered = false;
    state->source = {};
    state->filename.clear();
    state->ForgetSource();
    state->changed = false;
    state->decoderDevice.Reset();
    state->nativeActive = false;
    if (state->decoderMutex)
    {
        CloseHandle(state->decoderMutex);
        state->decoderMutex = nullptr;
    }
}

HRESULT DvProcessor::SetDevice(ID3D11Device* device, HANDLE mutex)
{
    HANDLE copy = nullptr;
    if (mutex &&
        !DuplicateHandle(GetCurrentProcess(), mutex, GetCurrentProcess(), &copy, 0, FALSE, DUPLICATE_SAME_ACCESS))
        return HRESULT_FROM_WIN32(GetLastError());
    std::lock_guard guard(state->lock);
    state->Reset();
    if (state->decoderMutex)
        CloseHandle(state->decoderMutex);
    state->decoderMutex = copy;
    state->decoderDevice = device;
    state->nativeActive = device != nullptr;
    return S_OK;
}

void DvProcessor::RefreshSource(IFilterGraph* graph, IPin* peer)
{
    std::lock_guard guard(state->lock);
    auto path = SourcePath(graph, peer);
    if (path != state->filename)
    {
        state->Reset();
        state->modeKnown = false;
        state->layered = false;
        state->source = {};
        state->filename.clear();
        state->ForgetSource();
    }
}

HRESULT DvProcessor::FileMetadata(
    IFilterGraph* graph, IPin* peer, REFERENCE_TIME fileTime, std::vector<BYTE>* dovi, std::vector<BYTE>* hdr10Plus)
{
    if (dovi)
        dovi->clear();
    if (hdr10Plus)
        hdr10Plus->clear();
    auto& s = *state;
    std::lock_guard guard(s.lock);
    if (s.cancelled)
        return S_FALSE;
    HRESULT hr = s.SelectMode(graph, peer);
    if (FAILED(hr))
        return hr;
    // Profile 7 reads its enhancement layer elsewhere.
    if (s.layered)
        return S_FALSE;
    // Pictures changed upstream match no picture of the file: they take the
    // metadata of the file's previous picture, Profile 7 converted for its
    // base layer alone (MetadataParser.h).
    const int profile = s.source.profile;
    if (!s.source.present || !(profile == 5 || profile == 8 || (profile == 7 && s.changed)))
        dovi = nullptr;
    return s.ReadPicture(fileTime, dovi, hdr10Plus, s.changed);
}

StaticHdr DvProcessor::StaticHdrInfo() const
{
    std::lock_guard guard(state->lock);
    // The header is authoritative; the stream SEI covers files without it.
    auto result = state->container;
    if (state->metadataReader)
    {
        const auto& stream = state->metadataReader->StreamStaticHdr();
        if (!result.mastering && stream.mastering)
        {
            result.mastering = true;
            result.hdr.prim = stream.hdr.prim;
            result.hdr.min_luma = stream.hdr.min_luma;
            result.hdr.max_luma = stream.hdr.max_luma;
        }
        if (!result.light && stream.light)
        {
            result.light = true;
            result.hdr.max_cll = stream.hdr.max_cll;
            result.hdr.max_fall = stream.hdr.max_fall;
        }
    }
    return result;
}

HRESULT DvProcessor::CheckFormat(IFilterGraph* graph, IPin* peer, const MediaFormat& format)
{
    RefreshSource(graph, peer);
    std::lock_guard guard(state->lock);
    // 8-bit SDR pictures carry neither Dolby Vision nor HDR, so their file is
    // not inspected. Decoders offer the source's own depth first, so a 10-bit
    // source still negotiates P010 before any 8-bit fallback.
    if (!state->modeKnown && !MayCarryHdr(format))
        return S_OK;
    auto hr = state->SelectMode(graph, peer);
    if (FAILED(hr))
        return hr;
    state->CheckChanged(format);
    return state->layered &&
                   (format.frame.format != PixelFormat::P010 || format.frame.width <= 0 || format.frame.height <= 0)
               ? VFW_E_TYPE_NOT_ACCEPTED
               : S_OK;
}

HRESULT DvProcessor::Prepare(IFilterGraph* graph,
                             IPin* peer,
                             IMediaSample* input,
                             const MediaFormat& format,
                             REFERENCE_TIME segment,
                             double rate,
                             ID3D11Device* fallback,
                             ComPtr<IMediaSample>& result)
{
    result.Reset();
    auto& s = *state;
    std::lock_guard guard(s.lock);
    if (s.cancelled)
        return S_OK;
    if (!s.modeKnown && !MayCarryHdr(format))
        return S_FALSE;
    auto hr = s.SelectMode(graph, peer);
    if (FAILED(hr))
        return hr;
    s.CheckChanged(format);
    if (!s.layered)
        return S_FALSE;
    if (format.frame.format != PixelFormat::P010 || format.frame.width <= 0 || format.frame.height <= 0)
        return VFW_E_TYPE_NOT_ACCEPTED;
    // MPC's decoder advertises a field-capable media type even for progressive
    // HEVC. Only actual sample flags determine whether this picture is interlaced.
    if (format.interlaced)
    {
        ComPtr<IMediaSample2> properties;
        AM_SAMPLE2_PROPERTIES value = {};
        if (FAILED(input->QueryInterface(IID_PPV_ARGS(&properties))) ||
            FAILED(properties->GetProperties(sizeof(value), reinterpret_cast<BYTE*>(&value))) ||
            !(value.dwTypeSpecificFlags & AM_VIDEO_FLAG_WEAVE))
        {
            LogDv("P7 sample is not marked progressive", 0, VFW_E_TYPE_NOT_ACCEPTED);
            return VFW_E_TYPE_NOT_ACCEPTED;
        }
    }
    try
    {
        auto& reader = s.reader;
        auto& gpu = s.gpu;
        auto decoderMutex = s.decoderMutex;
        auto nativeActive = s.nativeActive;
        if (input->IsPreroll() == S_OK)
            return S_OK;
        REFERENCE_TIME start = 0, stop = 0;
        check(SUCCEEDED(input->GetTime(&start, &stop)), "decoded base timestamps required");
        const LONGLONG absolute = FileTime(start, segment, rate);
        if (absolute < 0)
            return S_OK;
        auto deviceGuard = std::make_unique<DeviceMutexGuard>(decoderMutex);
        std::unique_ptr<AVFrame, void (*)(AVFrame*)> el(nullptr, [](AVFrame* f) { av_frame_free(&f); });
        // A second try from scratch gets over a passing fault of drive or driver.
        for (int attempt = 1; !el; ++attempt)
        {
            try
            {
                s.Open(fallback);
                el.reset(reader->ForTime(absolute));
            }
            catch (const std::exception& error)
            {
                LogDv(error.what(), absolute, E_FAIL);
                if (s.cancelled)
                    throw;
                if (attempt == 1)
                {
                    s.Reset();
                    s.layerOrigin.reset();
                }
                else if (s.LeaveLayer(error.what(), fallback))
                    return S_FALSE;
                else
                    throw;
            }
        }
        auto sd = av_frame_get_side_data(el.get(), AV_FRAME_DATA_DOVI_METADATA);
        check(sd != nullptr, "matched enhancement DV metadata");
        auto picture = std::make_shared<DvPicture>();
        auto& info = picture->info;
        info.version = DvTransportVersion;
        info.placeboApi = PL_API_VER;
        info.bytes = sizeof(info);
        info.pts = absolute;
        info.width[0] = format.frame.width;
        info.height[0] = format.frame.height;
        pl_color_repr repr = {};
        pl_map_avdovi_metadata(&info.color, &repr, &info.dovi, reinterpret_cast<const AVDOVIMetadata*>(sd->data));
        const bool residual = info.dovi.nlq_active;
        // Report the layer from the actual residual, not disable_residual_flag:
        // some discs flag FEL but carry a trivial NLQ throughout, which is MEL
        // in effect. Once a picture adds a residual the stream stays FEL, so
        // single pictures without one do not flip the status.
        if (residual)
            s.source.layer = DolbyVisionSource::Layer::FEL;
        else if (s.source.layer != DolbyVisionSource::Layer::FEL)
            s.source.layer = DolbyVisionSource::Layer::MEL;
        check(!residual || (el->width > 0 && el->height > 0), "decoded enhancement dimensions");
        info.width[1] = residual ? el->width : 0;
        info.height[1] = residual ? el->height : 0;
        ComPtr<IMediaSampleD3D11> native;
        input->QueryInterface(IID_PPV_ARGS(&native));
        check(!nativeActive || native, "native decoder must deliver actual GPU samples");
        std::vector<uint16_t> plane;
        if (native)
        {
            ComPtr<ID3D11Texture2D> texture;
            UINT slice = 0;
            check(SUCCEEDED(native->GetD3D11Texture(0, &texture, &slice)) && texture, "native decoded texture");
            D3D11_TEXTURE2D_DESC desc = {};
            texture->GetDesc(&desc);
            ComPtr<ID3D11Device> device;
            texture->GetDevice(&device);
            check(device.Get() == gpu->d3d->device && desc.Format == DXGI_FORMAT_P010 && desc.Width >= info.width[0] &&
                      desc.Height >= info.height[0] && slice < desc.ArraySize,
                  "native base texture layout/device");
            AVFrame frame = {};
            frame.format = AV_PIX_FMT_D3D11;
            frame.width = format.frame.width;
            frame.height = format.frame.height;
            frame.data[0] = reinterpret_cast<uint8_t*>(texture.Get());
            frame.data[1] = reinterpret_cast<uint8_t*>(UINT_PTR(slice));
            UploadDvPlanes(&frame, gpu->splitShader.Get(), picture->planes[0]);
        }
        else
        {
            BYTE* base = nullptr;
            check(SUCCEEDED(input->GetPointer(&base)), "decoded P010 buffer");
            check(size_t(input->GetActualDataLength()) >=
                      ImageBytes(format.frame.format, format.frame.stride, format.frame.height),
                  "complete P010 decoded base buffer");
            for (int p = 0; p < 3; ++p)
            {
                unsigned w = p ? (info.width[0] + 1) / 2 : info.width[0];
                unsigned h = p ? (info.height[0] + 1) / 2 : info.height[0];
                plane.resize(size_t(w) * h);
                auto source = reinterpret_cast<const uint16_t*>(base) +
                              (p ? size_t(format.frame.stride / 2) * info.height[0] : 0);
                for (unsigned y = 0; y < h; ++y)
                    for (unsigned x = 0; x < w; ++x)
                        plane[size_t(y) * w + x] =
                            source[size_t(y) * (format.frame.stride / 2) + (p ? x * 2 + p - 1 : x)] >> 6;
                D3D11_TEXTURE2D_DESC desc = {};
                desc.Width = w;
                desc.Height = h;
                desc.MipLevels = desc.ArraySize = 1;
                desc.Format = DXGI_FORMAT_R16_UNORM;
                desc.SampleDesc.Count = 1;
                desc.Usage = D3D11_USAGE_DEFAULT;
                desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
                D3D11_SUBRESOURCE_DATA data = {plane.data(), w * 2, 0};
                check(SUCCEEDED(gpu->d3d->device->CreateTexture2D(&desc, &data, &picture->planes[0][p])),
                      "upload externally decoded base plane");
            }
        }
        if (residual)
        {
            UploadDvPlanes(el.get(), gpu->splitShader.Get(), picture->planes[1]);
        }
        pl_gpu_finish(gpu->d3d->gpu);
        deviceGuard.reset(); // Never hold the decoder mutex while the renderer schedules/presents.

        if (s.cancelled)
            return S_OK;
        result.Attach(new (std::nothrow) DvSample(input, std::move(picture)));
        if (!result)
            return E_OUTOFMEMORY;
        return S_OK;
    }
    catch (const std::exception& error)
    {
        if (s.cancelled)
            return S_OK;
        LogDv(error.what(), 0, E_FAIL);
        return E_FAIL;
    }
}
