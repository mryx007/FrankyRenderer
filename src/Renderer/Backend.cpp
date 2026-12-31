#include "DolbyVision/Transport.h"
// libplacebo integration uses only its public API. No existing MPC pixel path.
#include "Renderer/Backend.h"
#include "Renderer/BlackBarAnalysis.h"
#include "Renderer/FieldOrderAnalysis.h"
#include "Renderer/FilmPictures.h"
#include "Renderer/ImagePosition.h"
#include "Renderer/D3D11PipelineState.h"
#include "Renderer/GpuPacked422.h"
#include "Renderer/NativeHdrDisplay.h"
#include "Renderer/NativeHdrSwapchain.h"
#include "Renderer/ClockStatistics.h"
#include "Renderer/StreamInfo.h"
#include "Renderer/StatisticsGamma.h"
#include "Renderer/LoadMeter.h"
#include "Renderer/StatisticsOrder.h"
#include "Renderer/ColorManagement.h"
#include "Settings/SettingsChoices.h"
#include "Settings/HdrTuning.h"
#include "Renderer/StatisticsBitmap.h"
#include "Renderer/ImageAnalysis.h"
#include "Renderer/PresentationMeasurement.h"
#include "Renderer/GpuMeasurement.h"
#include "Renderer/RenderProbe.h"
#include "Renderer/MotionTiming.h"
#include "Renderer/ShaderCache.h"
#include <deque>
#include <filesystem>
#include <sstream>
#include <iomanip>
#pragma comment(lib, "gdi32.lib")
#include "Renderer/SharpenShader.h"
#include "Renderer/ShaderHooks.h"
#include "Renderer/RtxScaling.h"
#include "Renderer/BackgroundCompile.h"
#include "Renderer/NvidiaAppSettings.h"
#include "Renderer/RenderOptions.h"
#include "Renderer/TonalHook.h"
#include "Renderer/OutputGammaHook.h"
#include "Renderer/SdrWhiteLevel.h"
#include "Renderer/DisplayBitDepth.h"
#include "Renderer/HdrToneCurve.h"
#include <libplacebo/shaders/custom.h>
#include <libplacebo/shaders/sampling.h>
#include <libplacebo/shaders/dithering.h>
#include <libplacebo/dispatch.h>
#include <charconv>
#include "Renderer/Trace.h"
#include <libplacebo/d3d11.h>
#include <libplacebo/renderer.h>
#include <libplacebo/options.h>
#include <libplacebo/swapchain.h>
#include <libplacebo/utils/upload.h>
#include <dxgi1_6.h>
#include <d3d10.h>
#include <d3d11_1.h>
#include <vfwmsgs.h>
#include <wrl/client.h>
#include <mutex>
#include <algorithm>
#include <cstdio>
#include <optional>
#include <new>
#include <unordered_map>
#include <utility>
#include <cmath>
#include <atomic>
#include <bit>
#include "build/OverlayVS.h"
#include "build/OverlayPS.h"
#include "build/OverlayFullscreen.h"
#include "build/OverlayAlpha.h"
// Adopting an external device does not make libplacebo load D3D11.dll.
// Keep a normal loader dependency while our COM objects retain that device.
// Otherwise a dynamically loading host can unload the runtime before Release.
#pragma comment(linker, "/include:__imp_D3D11CreateDevice")
using Microsoft::WRL::ComPtr;

struct PlaceboBackend::State
{
    struct StoredFrame
    {
        pl_gpu gpu = nullptr;
        pl_frame image = {};
        pl_frame enhancement = {};
        VideoFrame description;
        pl_tex planes[4] = {};
        pl_tex enhancementPlanes[3] = {};
        ComPtr<ID3D11Texture2D> copy;

        ~StoredFrame()
        {
            for (auto& plane : planes)
                pl_tex_destroy(gpu, &plane);
            for (auto& plane : enhancementPlanes)
                pl_tex_destroy(gpu, &plane);
        }
    };

    std::unordered_map<uint64_t, std::unique_ptr<StoredFrame>> history;
    uint64_t nextFrame = 1;
    uint64_t rtxSerial = 0, rtxKey = 0;
    RtxScaling rtx;
    NvidiaAppSettings nvidiaApp;
    // The picture being drawn was upscaled by RTX (statistics).
    bool rtxUpscaled = false;
    // RTX read the decoder picture itself: the driver scaled its chroma.
    bool rtxDirect = false;

    // What the main scaler really did with user shaders on (statistics): a
    // shader may already reach the output size, then libplacebo skips it.
    // An observer right before the scaler (PL_HOOK_RGB, no input, so free)
    // sees the picture size there; the pass names tell which shaders ran.
    struct ScaleObserver
    {
        pl_hook hook = {};
        pl_rect2df from = {};
        pl_rect2d to = {};
        bool seen = false;
    } scaleObserver;

    std::vector<std::string> passNames;
    bool collectPasses = false;
    // Valid while user shaders run: -1 down, 0 skipped, 1 up.
    bool scaleKnown = false;
    int mainScale = 0;
    bool chromaByShader = false;
    bool shaderIdle[ShaderCount] = {};
    ID3D11DeviceContext* flushContext = nullptr;
    pl_frame mixFrames[16] = {};
    // Gamma for the frame being presented. SDR gamma processing: the gamma
    // x100 the SDR picture should have on the display (0 = off). Output
    // gamma: power raising the encoded output to a pure-power display gamma
    // between libplacebo's fixed curves (1 = none).
    int sdrGammaCurve = 0;
    // HDR to SDR gamma processing in use (statistics), x100.
    int hdrSdrGammaCurve = 0;
    float outputGamma = 1;
    // SDR on a plain SDR output without gamma processing: the signal reaches
    // the display unchanged (no BT.1886 to sRGB conversion).
    bool sdrUnchanged = false;
    OutputGammaHook outputGammaHook;
    // A 16-bit float (scRGB) output is rendered like the integer output into
    // this texture, then converted as Windows converts that output.
    pl_tex floatStage = nullptr;
    pl_dispatch floatDispatch = nullptr;
    pl_shader_obj floatDither = nullptr;
    char floatBody[1024] = {};
    uint64_t mixSignatures[16] = {};
    double mixTimes[16] = {}, mixDuration = 0;
    int mixCount = 0;
    bool mixing = false;
    // Untimed presents (paused, repaints) show the current frame alone; a
    // Smooth Motion blend of two frames would stay on screen as a ghost.
    bool stillPicture = false;
    pl_deinterlace_params deinterlace = pl_deinterlace_default_params;
    TonalHook tonalHook;
    const pl_hook* userHooks[ShaderCount] = {};
    std::string hostSource; // Reparse on the decoder's device if it changes.
    const pl_hook* hostHook = nullptr;
    bool hostBypassed = false, hostFailed = false;
    ShaderConfig userCached[ShaderCount];
    // Global anti-ringing strength each parsed shader was given (ANTIRING).
    float userAntiring[ShaderCount] = {};
    bool userFailed[ShaderCount] = {};
    uint64_t cacheSaveChecked = 0;

    std::wstring userShaderMessage;
    // Content profile in use, or why none applies; shown in the statistics.
    std::wstring contentProfile;
    std::wstring renderAdapter; // The GPU libplacebo renders on.

    void NameRenderGpu()
    {
        renderAdapter.clear();
        ComPtr<IDXGIDevice> dxgi;
        ComPtr<IDXGIAdapter> adapter;
        DXGI_ADAPTER_DESC desc = {};
        if (d3d && SUCCEEDED(d3d->device->QueryInterface(IID_PPV_ARGS(&dxgi))) &&
            SUCCEEDED(dxgi->GetAdapter(&adapter)) && SUCCEEDED(adapter->GetDesc(&desc)))
            renderAdapter = desc.Description;
        Trace("Render GPU: %ls", renderAdapter.empty() ? L"unknown" : renderAdapter.c_str());
    }

    bool PrepareUserShader(int id)
    {
        const auto& c = settings.userShaders.shaders[id];
        auto& cached = userCached[id];
        const float antiring = options ? options->params.antiringing_strength : 0.f;
        const bool same = c.enabled == cached.enabled && c.overrides == cached.overrides &&
                          std::equal(std::begin(c.values), std::end(c.values), std::begin(cached.values)) &&
                          userAntiring[id] == antiring;
        if (same && userFailed[id])
            return false;
        if (same && userHooks[id])
            return true;
        userFailed[id] = false;
        cached = c;
        userAntiring[id] = antiring;
        const pl_hook* hook = ParseUserShader(d3d->gpu, id, c, antiring);
        if (!hook)
        {
            Trace("Shader failed to load: %s", ShaderCatalog[id].file);
            userFailed[id] = true;
            userShaderMessage = std::wstring(L"shader failed: ") + ShaderCatalog[id].label;
            return false;
        }
        pl_mpv_user_shader_destroy(&userHooks[id]);
        userHooks[id] = hook;
        return true;
    }

    const pl_hook* sharpenHook = nullptr;
    float sharpenCached = -1;
    std::atomic<int> sharpenState = 0;
    StatisticsBitmap statisticsBitmap{true};
    // Shortcut feedback shown at the top centre until messageUntil.
    StatisticsBitmap messageBitmap;
    std::mutex messageLock;
    std::wstring message;
    uint64_t messageUntil = 0;
    ImageAnalysis imageAnalysis;
    std::atomic<bool> showStatistics = false;
    std::atomic<uint64_t> statisticsWantedUntil = 0, pictureWantedUntil = 0;
    std::atomic<bool> sourceInterlaced = false;
    std::atomic<int> cpuQueued = 0, cpuQueueSize = 0, gpuQueued = 0, gpuQueueSize = 0;
    // Field of the picture being rendered, kept before RTX Video replaces the
    // picture with its progressive output; the statistics report this one.
    pl_field statisticsField = PL_FIELD_NONE;
    std::string sourceCodec;
    // Ctrl+J audio and bitrate rows, read at stream start (Renderer/StreamInfo.h).
    std::wstring audioInput, audioOutput;
    double videoBitrate = 0, fileBitrate = 0;
    // statisticsFps is the rate the display receives (file rate × playback rate).
    double statisticsFps = 0, statisticsFileFps = 0, statisticsRate = 1;
    bool statisticsDirect = false;
    int statisticsDropped = -1;
    std::wstring statisticsText;
    bool statisticsShown = false;
    // Ctrl+J "Load" row: process CPU and GPU engine use, measured while shown.
    LoadMeter::Meter loadMeter;
    ULONGLONG statisticsUpdated = 0;
    PresentationMeasurement presentation;
    DropMeasurement drops;
    std::mutex dropsLock;
    DurationMeasurement renderCpu, presentCpu;
    RenderProbe renderProbe;
    GpuMeasurement renderGpu;
    uint64_t traceGpuCount = 0, traceSummary = 0, traceFrames = 0;
    double traceCpuMax = 0, traceGpuMax = 0;
    uint64_t traceMixedFrames = 0;

    // Opt-in diagnostics: render peaks and presentation queue every 10 s.
    void TraceRender(uint64_t now)
    {
        if (!TraceEnabled())
            return;
        ++traceFrames;
        if (mixing && settings.smoothMotion)
            ++traceMixedFrames;
        traceCpuMax = std::max(traceCpuMax, renderCpu.last);
        if (renderGpu.duration.count != traceGpuCount)
        {
            traceGpuCount = renderGpu.duration.count;
            traceGpuMax = std::max(traceGpuMax, renderGpu.duration.last);
        }
        if (!traceSummary)
            traceSummary = now;
        if (now - traceSummary < 10000)
            return;
        Trace(
            "Render summary %llu frames (%llu with frame mixing), peak %.2f ms CPU / %.2f ms GPU, present peak %.2f ms, "
            "queued 0/1/2/3+ %llu/%llu/%llu/%llu, ticks left out %llu drift / %llu queue, "
            "display %.6f Hz nominal / %.6f Hz measured",
            static_cast<unsigned long long>(traceFrames),
            static_cast<unsigned long long>(traceMixedFrames),
            traceCpuMax,
            traceGpuMax,
            presentCpu.Maximum(now),
            static_cast<unsigned long long>(traceQueued[0]),
            static_cast<unsigned long long>(traceQueued[1]),
            static_cast<unsigned long long>(traceQueued[2]),
            static_cast<unsigned long long>(traceQueued[3]),
            static_cast<unsigned long long>(driftSkips),
            static_cast<unsigned long long>(backlog.skipped),
            measuredPeriod > 0 ? 1e7 / measuredPeriod : 0.0,
            refreshFit.Span() >= 10 ? refreshFit.Hz() : 0.0);
        std::fill(std::begin(traceQueued), std::end(traceQueued), 0);
        traceSummary = now;
        traceFrames = 0;
        traceMixedFrames = 0;
        traceCpuMax = traceGpuMax = 0;
    }

    uint64_t DropTotal()
    {
        std::lock_guard guard(dropsLock);
        return drops.total;
    }

    uint64_t SkipTotal()
    {
        std::lock_guard guard(dropsLock);
        return drops.skipped;
    }

    std::atomic<unsigned> measurementReset = 0;

    void ApplyMeasurementReset()
    {
        auto value = measurementReset.exchange(0);
        if (value)
        {
            presentation.Reset(!!(value & 2), !(value & 2));
            if (value & 2)
            {
                std::lock_guard guard(dropsLock);
                drops.Reset();
            }
            if (value & 4)
            {
                renderCpu.Reset();
                renderGpu.duration.Reset();
                renderGpu.skipped = renderGpu.disjoint = 0;
                presentCpu.Reset();
            }
            statisticsText.clear();
            statisticsUpdated = 0;
        }
    }

    int64_t presentationDue = 0;
    int64_t presentationMediaTime = -1, presentationRefresh = 0;
    bool presentationTimed = false;
    int presentationLead = 0;
    ULONGLONG periodUpdated = 0;
    std::atomic<double> resumeDisplayPeriod = 0;
    HMONITOR measuredMonitor = nullptr;
    double measuredPeriod = 0;
    // Statistics "Clock": the reference clock and the display against real time.
    ClockStatistics::RateFit clockFit;
    ClockStatistics::RefreshFit refreshFit;
    int measuredWidth = 0, measuredHeight = 0;
    int64_t lastSyncQpc = 0;
    UINT lastSyncRefresh = 0;
    bool stableCadence = true;

    NativeHdrDisplay nativeHdr;
    NativeHdrSwapchain nativeSwapchain;
    HMONITOR failedNativeMonitor = nullptr;

    // Windows HDR switch, shared with the window thread.
    std::atomic<int> displayHdrInput = 0, displayHdrState = -1;
    std::atomic_bool displayHdrRebuild = false;
    std::function<void()> displayHdrListener;

    ComPtr<IDXGISwapChain> OutputSwapchain()
    {
        ComPtr<IDXGISwapChain> output;
        if (nativeSwapchain.Active())
            nativeSwapchain.Get()->QueryInterface(IID_PPV_ARGS(&output));
        else if (swapchain)
            output.Attach(pl_d3d11_swapchain_unwrap(swapchain));
        return output;
    }

    PresentBacklog backlog;
    uint64_t driftSkips = 0, traceQueued[4] = {};

    bool SkipForBacklog(int refreshLead)
    {
        // Drift is noticed from scanout latency before the queue deepens; the
        // queue depth remains the safety net when latency feedback is missing.
        // Refresh-locked ticks are measured against their own refresh. Their
        // reported depth also counts what the compositor and late frame
        // statistics hold (3 to 6 at a lead of one), so leaving ticks out by
        // it dropped one per second and caused repeats.
        if (refreshLead && presentation.delay.TakeSurplus())
        {
            ++driftSkips;
            Trace("Smooth Motion tick left out: pictures %.2f refreshes behind their own, %.2f accepted (total %llu)",
                  presentation.delay.Level(),
                  presentation.delay.Accepted(),
                  static_cast<unsigned long long>(driftSkips));
            return true;
        }
        if (presentation.drift.TakeSurplus() && !refreshLead)
        {
            backlog.Reset();
            ++driftSkips;
            Trace("Smooth Motion tick left out: reference clock ahead of scanout (total %llu)",
                  static_cast<unsigned long long>(driftSkips));
            return true;
        }
        ComPtr<IDXGISwapChain> native = OutputSwapchain();
        UINT submitted = 0;
        DXGI_FRAME_STATISTICS shown = {};
        if (!native || FAILED(native->GetLastPresentCount(&submitted)) || FAILED(native->GetFrameStatistics(&shown)) ||
            !shown.PresentCount || submitted < shown.PresentCount)
        {
            backlog.Reset();
            return false;
        }
        // Statistics stop advancing while nothing is composed (file change,
        // occlusion); a stale PresentCount is not a queue.
        LARGE_INTEGER now = {}, frequency = {};
        QueryPerformanceCounter(&now);
        QueryPerformanceFrequency(&frequency);
        const double period = measuredPeriod > 0 ? measuredPeriod : 1e6;
        if (now.QuadPart - shown.SyncQPCTime.QuadPart > 4 * period * frequency.QuadPart / 1e7)
        {
            backlog.Reset();
            return false;
        }
        const UINT queued = submitted - shown.PresentCount;
        ++traceQueued[std::min<UINT>(queued, 3)];
        if (refreshLead || !backlog.Skip(queued))
            return false;
        Trace("Smooth Motion tick left out: %u presents queued ahead of scanout (total %llu)",
              queued,
              static_cast<unsigned long long>(backlog.skipped));
        return true;
    }

    // A picture rendered ahead and not yet handed to DXGI (Present holdSwap).
    bool swapPending = false, pendingTimed = false;
    int64_t pendingDue = 0;
    int pendingTextureFormat = 0;

    void FinishSwap()
    {
        if (!swapPending)
            return;
        swapPending = false;
        LARGE_INTEGER begin = {}, end = {}, frequency = {};
        QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&begin);
        pl_swapchain_swap_buffers(swapchain);
        QueryPerformanceCounter(&end);
        const auto tick = GetTickCount64();
        const double presentMs = 1000. * (end.QuadPart - begin.QuadPart) / frequency.QuadPart;
        presentCpu.Add(tick, presentMs);
        MeasurePresentation(pendingDue, pendingTimed);
        if (pendingTimed && measuredPeriod > 0 && presentMs > 1.5 * measuredPeriod / 10000.0)
            Trace("Slow presentation: tick=%llu took %.3f ms, refresh interval %.3f ms",
                  static_cast<unsigned long long>(tick),
                  presentMs,
                  measuredPeriod / 10000.0);
        outputTextureFormat = pendingTextureFormat;
        RepaintPending();
    }

    void DestroySwapchain()
    {
        swapPending = false;
        nativeSwapchain.Destroy();
        pl_swapchain_destroy(&swapchain);
        presentation.Reset(false);
        presentationTimed = false;
        periodUpdated = 0;
        outputQueried = 0;
        measuredWidth = measuredHeight = 0;
        lastSyncQpc = 0;
        lastSyncRefresh = 0;
        stableCadence = true;
        backlog.Reset();
    }
#ifdef PLACEBO_TEST_PRESENT_PIXELS
    std::function<void(ID3D11Texture2D*)> presentProbe;
    std::function<void(const pl_color_space&)> presentColorProbe;

    void ProbePresent()
    {
        if (presentProbe)
        {
            ComPtr<IDXGISwapChain> native;
            native = OutputSwapchain();
            ComPtr<ID3D11Texture2D> buffer;
            if (native && SUCCEEDED(native->GetBuffer(0, IID_PPV_ARGS(&buffer))))
                presentProbe(buffer.Get());
        }
    }
#endif
    std::string actualTone = "n/a";
    float actualTarget = 0;
    std::atomic<int> outputTextureFormat = 0;
    std::atomic<int> outputLevels = 0, outputDitherDepth = 0;
    // Auto chose an 8-bit output because the display receives 8 bits.
    std::atomic<bool> autoEightBit = false;
    // Bits per colour Windows sends to the display (0 = unknown).
    int displayBits = 0;
    std::recursive_mutex lock;
    std::mutex settingsLock;
    std::optional<RenderSettings> pendingSettings;
    std::shared_ptr<ColorAssets> pendingColors, colors;
    HWND window = nullptr;
    HANDLE decoderMutex = nullptr;
    ShaderCache shaderCache;
    pl_log log = nullptr;
    pl_d3d11 d3d = nullptr;
    pl_renderer renderer = nullptr;
    pl_renderer subtitleRenderer = nullptr;
    // Draws the picture plainly while its shaders compile in the background.
    pl_renderer simpleRenderer = nullptr;
    // The full picture waits here while its shaders compile.
    BackgroundCompile::Gate compileGate;
    // The last picture was drawn plainly; for Ctrl+J and the repaint.
    std::atomic<bool> drawnPlainly = false;
    // User shaders left out of the picture until they are compiled.
    std::atomic<bool> shaderPreparing[ShaderCount] = {};
    pl_swapchain swapchain = nullptr;
    pl_options options = nullptr;
    pl_tex planes[4] = {};
    pl_frame image = {};
    pl_frame felEnhancement = {};
    pl_tex felPlanes[3] = {};
    std::vector<uint8_t> unpacked;
    ComPtr<ID3D11Texture2D> copy;
    // CPU memory NV12/P010 (copy-back decoders), written here outside `lock`
    // and imported like a decoder texture: copying a 4K picture took up to
    // 18 ms under `lock`, and presenting the previous one missed its refresh.
    // Several, used in turn: writing one rarely waits for the GPU's copy of the last.
    ComPtr<ID3D11Texture2D> semiPlanarUploads[3];
    int semiPlanarNext = 0;
    bool semiPlanarUploadTraced = false;
    std::mutex stagingLock; // the pool above; never taken while waiting for `lock`
    ComPtr<ID3D11DeviceContext> context;
    ComPtr<IDXGIDevice1> latencyDevice;
    UINT originalLatency = 0;
    bool latencyChanged = false;
    // Highest Smooth Motion lead the frame latency allows without blocking.
    std::atomic<int> presentCeiling = 2;
    OverlayPainter painter;
    ComPtr<ID3D11Texture2D> overlayTexture;
    ComPtr<ID3D11RenderTargetView> overlayView;
    pl_tex overlay = nullptr;
    D3D11PipelineState overlayState;
    ComPtr<ID3D11VertexShader> overlayVS;
    ComPtr<ID3D11PixelShader> overlayPS;
    ComPtr<ID3D11InputLayout> overlayLayout;
    bool inverseOverlayAlpha = false;
    ComPtr<ID3D11VertexShader> overlayFullscreen;
    ComPtr<ID3D11PixelShader> overlayAlpha;
    ComPtr<ID3D11BlendState> overlayInvertBlend;
    ComPtr<ID3D11RasterizerState> overlayRasterizer;
    GpuPacked422 unpack422;
    BlackBarAnalysis blackBars;
    // Field order measured from the picture; the frames SelectField chose.
    FieldOrderAnalysis fieldOrder;
    uint64_t fieldCurrent = 0, fieldNext = 0;
    FilmPictures film;
    std::atomic<bool> filmSearching = false;
    std::atomic<int> filmPlaying = 0;
    // The field order the filter took from the picture against the
    // decoder's flags (FieldOrderAnalysis values; 0: none).
    std::atomic<int> fieldOrderCorrected = 0;
    // Crop Black Bars is on, but the player chose another video frame than
    // touch window from inside (statistics).
    bool cropSuspended = false;
    float lensShown = 1; // anamorphic factor of the last window picture

    // Which part of the decoded picture the window shows, and where.
    struct Shown
    {
        pl_rect2df source = {}, target = {};
        int width = 0, height = 0, rotation = 0;
        bool flip = false;
    };

    std::mutex shownLock;
    Shown shown;
    // The player sends its rectangle, then the window size; the swapchain
    // follows with the next present. Between them the rectangle does not
    // match the drawing area, so the video frame decision is kept.
    int hostWindowW = 0, hostWindowH = 0;
    uint64_t targetChangedAt = 0;
    bool targetPending = false, lastPlayerFrame = false;
    std::string tracedGeometry; // diagnostic log: last traced window geometry
    RenderSettings settings;
    std::optional<pl_color_adjustment> procAmp;
    VideoFrame description;
    RECT source = {}, targetRect = {};
    std::atomic<bool> resizeHold = false, resizeResumed = false;
    int rotation = 0;
    bool flip = false;
    bool valid = false;
    std::string error;
    mutable std::mutex errorLock; // libplacebo also logs from its compile threads

    static void Log(void* opaque, pl_log_level level, const char* message)
    {
        if (BackgroundCompile::Hold(opaque, level, message))
            return;
        static_cast<State*>(opaque)->Pass(level, message);
    }

    void Pass(int level, const char* message)
    {
        if (level <= PL_LOG_ERR)
        {
            std::lock_guard guard(errorLock);
            error = message;
        }
        OutputDebugStringA(message);
        OutputDebugStringA("\n");
        Trace("libplacebo: %s", message);
    }

    State()
    {
        pl_log_params params = {};
        params.log_cb = Log;
        params.log_priv = this;
        BackgroundCompile::passLog = [](void* self, int level, const char* message)
        { static_cast<State*>(self)->Pass(level, message); };
        params.log_level = PL_LOG_WARN;
        log = pl_log_create(PL_API_VER, &params);
    }

    ~State()
    {
        Destroy();
        if (decoderMutex)
            CloseHandle(decoderMutex);
        pl_log_destroy(&log);
    }

    void ClearFrame()
    {
        mixing = false;
        if (d3d)
            for (auto& plane : planes)
                pl_tex_destroy(d3d->gpu, &plane);
        if (d3d)
            for (auto& plane : felPlanes)
                pl_tex_destroy(d3d->gpu, &plane);
        felEnhancement = {};
        copy.Reset();
        unpack422.ResetFrame();
        image = {};
        valid = false;
    }

    // Copies an NV12 or P010 picture from CPU memory into one texture with
    // both planes, as a hardware decoder delivers it.
    // Called with stagingLock held and without `lock`: device and context are
    // the caller's own references, so the device cannot go away meanwhile.
    HRESULT StageSemiPlanar(ID3D11Device* device,
                            ID3D11DeviceContext* immediate,
                            const VideoFrame& frame,
                            const uint8_t* data,
                            int stride,
                            ComPtr<ID3D11Texture2D>& staged)
    {
        auto& semiPlanarUpload = semiPlanarUploads[semiPlanarNext];
        semiPlanarNext = (semiPlanarNext + 1) % int(std::size(semiPlanarUploads));
        D3D11_TEXTURE2D_DESC have = {};
        if (semiPlanarUpload)
        {
            // Textures of a previous device cannot be imported.
            ComPtr<ID3D11Device> owner;
            semiPlanarUpload->GetDevice(&owner);
            if (owner.Get() != device)
                semiPlanarUpload.Reset();
        }
        if (semiPlanarUpload)
            semiPlanarUpload->GetDesc(&have);
        HRESULT hr = S_OK;
        const auto format = frame.format == PixelFormat::NV12 ? DXGI_FORMAT_NV12 : DXGI_FORMAT_P010;
        if (!semiPlanarUpload || have.Width != UINT(frame.width) || have.Height != UINT(frame.height) ||
            have.Format != format)
        {
            semiPlanarUpload.Reset();
            D3D11_TEXTURE2D_DESC desc = {};
            desc.Width = frame.width;
            desc.Height = frame.height;
            desc.MipLevels = desc.ArraySize = 1;
            desc.Format = format;
            desc.SampleDesc.Count = 1;
            desc.Usage = D3D11_USAGE_STAGING;
            desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
            hr = device->CreateTexture2D(&desc, nullptr, &semiPlanarUpload);
            if (FAILED(hr))
                return hr;
        }
        // A blocking Map would hold the multithreaded context's lock while
        // the GPU still copies from this texture, and stall presenting too.
        D3D11_MAPPED_SUBRESOURCE mapped = {};
        for (int attempt = 0;; ++attempt)
        {
            hr = immediate->Map(semiPlanarUpload.Get(), 0, D3D11_MAP_WRITE, D3D11_MAP_FLAG_DO_NOT_WAIT, &mapped);
            if (hr != DXGI_ERROR_WAS_STILL_DRAWING || attempt == 1000)
                break;
            Sleep(1);
        }
        if (FAILED(hr))
            return hr;
        const auto out = static_cast<uint8_t*>(mapped.pData);
        const size_t row = size_t(frame.width) * (frame.format == PixelFormat::NV12 ? 1 : 2);
        for (int y = 0; y < frame.height; ++y)
            memcpy(out + size_t(y) * mapped.RowPitch, data + size_t(y) * stride, row);
        // The chroma plane follows the luma rows of the mapped texture.
        const auto chroma = out + size_t(mapped.RowPitch) * frame.height;
        const auto source = data + size_t(stride) * frame.height;
        for (int y = 0; y < frame.height / 2; ++y)
            memcpy(chroma + size_t(y) * mapped.RowPitch, source + size_t(y) * stride, row);
        immediate->Unmap(semiPlanarUpload.Get(), 0);
        staged = semiPlanarUpload;
        return S_OK;
    }

    // Writes an NV12/P010 picture from CPU memory into a texture without
    // holding `lock` for the copy. S_FALSE: another format or layout.
    HRESULT StageCpuPicture(const VideoFrame& frame, const uint8_t* data, size_t bytes, ComPtr<ID3D11Texture2D>& staged)
    {
        if ((frame.format != PixelFormat::P010 && frame.format != PixelFormat::NV12) || frame.bottomUp || !data ||
            frame.width <= 0 || frame.height <= 0 || (frame.width & 1) || (frame.height & 1) ||
            frame.stride < MinimumStride(frame.format, frame.width) ||
            bytes < ImageBytes(frame.format, frame.stride, frame.height))
            return S_FALSE;
        ComPtr<ID3D11Device> device;
        ComPtr<ID3D11DeviceContext> immediate;
        {
            std::lock_guard guard(lock);
            HRESULT hr = Ensure();
            if (FAILED(hr))
                return hr;
            device = d3d->device;
            immediate = context;
        }
        std::lock_guard staging(stagingLock);
        return StageSemiPlanar(device.Get(), immediate.Get(), frame, data, frame.stride, staged);
    }

    void ClearOverlay()
    {
        if (d3d)
            pl_tex_destroy(d3d->gpu, &overlay);
        overlayView.Reset();
        overlayTexture.Reset();
    }

    // Smooth Motion presenting more than two refreshes ahead needs one more
    // frame in flight than the lead. Automatic may reach the highest lead:
    // copy-back decoding stalls the GPU for 25-40 ms and needs four.
    int FramesInFlight() const
    {
        const int lead = settings.presentAhead   ? settings.presentAhead
                         : settings.smoothMotion ? PresentLead::Maximum
                                                 : 0;
        return lead > 2 ? lead + 1 : 0;
    }

    HRESULT ConfigureLatency()
    {
        if (!d3d)
            return S_OK;
        const int requested = FramesInFlight();
        if (!latencyDevice)
        {
            // Without a deeper queue the device keeps its own value. Capture
            // the original only when one is first requested.
            if (!requested)
            {
                ComPtr<IDXGIDevice1> device;
                UINT current = 0;
                if (SUCCEEDED(d3d->device->QueryInterface(IID_PPV_ARGS(&device))) &&
                    SUCCEEDED(device->GetMaximumFrameLatency(&current)))
                    presentCeiling = std::max(1, int(current) - 1);
                return S_OK;
            }
            ComPtr<IDXGIDevice1> device;
            HRESULT hr = d3d->device->QueryInterface(IID_PPV_ARGS(&device));
            if (FAILED(hr))
                return hr;
            hr = device->GetMaximumFrameLatency(&originalLatency);
            if (FAILED(hr))
                return hr;
            latencyDevice = std::move(device);
        }
        const UINT wanted = requested ? static_cast<UINT>(requested) : originalLatency;
        UINT actual = 0;
        HRESULT hr = latencyDevice->GetMaximumFrameLatency(&actual);
        if (FAILED(hr))
            return hr;
        if (actual != wanted)
        {
            hr = latencyDevice->SetMaximumFrameLatency(wanted);
            if (FAILED(hr))
                return hr;
        }
        latencyChanged = wanted != originalLatency;
        presentCeiling = std::max(1, int(wanted) - 1);
        return S_OK;
    }

    void RestoreLatency()
    {
        if (latencyDevice && latencyChanged)
            latencyDevice->SetMaximumFrameLatency(originalLatency);
        latencyChanged = false;
        latencyDevice.Reset();
        originalLatency = 0;
    }

    void Destroy()
    {
        blackBars.Reset();
        fieldOrder.Reset();
        film.Reset();
        rtx.Reset();
        unpack422.Reset();
        renderGpu.Reset();
        renderCpu.Reset();
        renderProbe.Reset();
        presentCpu.Reset();
        presentation.Reset(false);
        statisticsBitmap.Reset();
        messageBitmap.Reset();
        imageAnalysis.Reset();
        statisticsText.clear();
        statisticsUpdated = 0;
        RestoreLatency();
        ClearFrame();
        history.clear();
        ClearOverlay();
        overlayState.Reset();
        overlayVS.Reset();
        overlayPS.Reset();
        overlayLayout.Reset();
        overlayFullscreen.Reset();
        overlayAlpha.Reset();
        overlayInvertBlend.Reset();
        overlayRasterizer.Reset();
        DestroySwapchain();
        nativeHdr.Restore();
        nativeHdr.RestoreColorimetry();
        failedNativeMonitor = nullptr;
        pl_options_free(&options);
        if (d3d)
            pl_tex_destroy(d3d->gpu, &floatStage);
        pl_shader_obj_destroy(&floatDither);
        pl_dispatch_destroy(&floatDispatch);
        pl_renderer_destroy(&renderer);
        pl_renderer_destroy(&subtitleRenderer);
        pl_renderer_destroy(&simpleRenderer);
        pl_mpv_user_shader_destroy(&sharpenHook);
        pl_mpv_user_shader_destroy(&hostHook);
        hostFailed = false;
        sharpenCached = -1;
        for (int i = 0; i < ShaderCount; i++)
        {
            pl_mpv_user_shader_destroy(&userHooks[i]);
            userFailed[i] = false;
            userCached[i] = {};
        }
        userShaderMessage.clear();
        pl_d3d11_destroy(&d3d);
        context.Reset();
        shaderCache.Save();
    }

    // The D3D11 texture behind a picture, when it is one decoder picture.
    ID3D11Texture2D* NativePicture(const pl_frame& frame) const
    {
        const auto texture = frame.planes[0].texture;
        if (!texture)
            return nullptr;
        if (copy && planes[0] == texture)
            return copy.Get();
        for (const auto& [id, stored] : history)
            if (stored->copy && stored->image.planes[0].texture == texture)
                return stored->copy.Get();
        return nullptr;
    }

    bool DisplayReferences(const StoredFrame& stored) const
    {
        const auto texture = stored.image.planes[0].texture;
        auto uses = [&](const pl_frame& frame)
        {
            return (texture && frame.planes[0].texture == texture) || frame.prev == &stored.image ||
                   frame.next == &stored.image;
        };
        if (uses(image))
            return true;
        if (mixing)
            for (int i = 0; i < mixCount; i++)
                if (uses(mixFrames[i]))
                    return true;
        return false;
    }

    uint64_t StoreCurrent()
    {
        auto saved = std::make_unique<StoredFrame>();
        saved->gpu = d3d->gpu;
        saved->image = image;
        saved->enhancement = felEnhancement;
        if (image.enhancement_layer)
            saved->image.enhancement_layer = &saved->enhancement;
        saved->description = description;
        saved->copy = std::move(copy);
        for (int i = 0; i < 4; i++)
            saved->planes[i] = std::exchange(planes[i], nullptr);
        for (int i = 0; i < 3; i++)
            saved->enhancementPlanes[i] = std::exchange(felPlanes[i], nullptr);
        // Buffered unpacked planes own their output textures. The packed input
        // copy is no longer needed once dispatch has consumed it.
        if (unpack422.HasFrame())
            saved->copy.Reset();
        unpack422.ResetFrame();
        const uint64_t id = nextFrame++;
        history.emplace(id, std::move(saved));
        image = {};
        felEnhancement = {};
        valid = false;
        return id;
    }

    template <class Import> HRESULT Capture(Import&& import, uint64_t& id)
    {
        std::lock_guard guard(lock);
        id = 0;
        auto displayed = image;
        const auto displayedRtxKey = rtxKey;
        const auto displayedDescription = description;
        const bool wasValid = valid, wasMixing = mixing;
        HRESULT hr;
        try
        {
            // Transfer directly owned planes before importing the next frame.
            // Both BL and EL pointers must refer to their stable history owner.
            if (valid && (copy || planes[0]))
            {
                const auto held = StoreCurrent();
                displayed = history.at(held)->image;
            }
            hr = import();
            if (SUCCEEDED(hr))
                id = StoreCurrent();
        }
        catch (const std::bad_alloc&)
        {
            hr = E_OUTOFMEMORY;
        }
        if (FAILED(hr))
        {
            ClearFrame();
            return hr;
        }
        image = displayed;
        rtxKey = displayedRtxKey;
        description = displayedDescription;
        valid = wasValid;
        mixing = wasMixing;
        // Smooth Motion's GPU Queue holds this many pictures ahead of the shown
        // one; after the setting is lowered it holds more until it has shrunk.
        const int ahead = std::max(settings.gpuQueue, gpuQueued.load());
        // Woven film pictures come on top of the captured frames.
        const uint64_t kept = static_cast<uint64_t>(2 * std::ceil(settings.motionRadius) + 4 + ahead)
                              << int(filmSearching);
        for (auto it = history.begin(); it != history.end();)
            if (it->first + kept < id && !DisplayReferences(*it->second))
                it = history.erase(it);
            else
                ++it;
        return hr;
    }

    HRESULT PaintOverlay(int width, int height, const RECT& video)
    {
        if (!overlayPS)
        {
            HRESULT hr = d3d->device->CreateVertexShader(OverlayVS, sizeof(OverlayVS), nullptr, &overlayVS);
            if (FAILED(hr))
                return hr;
            const D3D11_INPUT_ELEMENT_DESC elements[] = {
                {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
                {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0}};
            hr = d3d->device->CreateInputLayout(elements, 2, OverlayVS, sizeof(OverlayVS), &overlayLayout);
            if (FAILED(hr))
                return hr;
            hr = d3d->device->CreatePixelShader(OverlayPS, sizeof(OverlayPS), nullptr, &overlayPS);
            if (FAILED(hr))
                return hr;
        }
        if (inverseOverlayAlpha && !overlayInvertBlend)
        {
            HRESULT hr = d3d->device->CreateVertexShader(
                OverlayFullscreen, sizeof(OverlayFullscreen), nullptr, &overlayFullscreen);
            if (FAILED(hr))
                return hr;
            hr = d3d->device->CreatePixelShader(OverlayAlpha, sizeof(OverlayAlpha), nullptr, &overlayAlpha);
            if (FAILED(hr))
                return hr;
            D3D11_RASTERIZER_DESC raster = {};
            raster.FillMode = D3D11_FILL_SOLID;
            raster.CullMode = D3D11_CULL_NONE;
            raster.DepthClipEnable = TRUE;
            hr = d3d->device->CreateRasterizerState(&raster, &overlayRasterizer);
            if (FAILED(hr))
                return hr;
            // Host bitmaps use 0=opaque, 1=transparent. Normalize only alpha
            // in place: source(1) - destination(alpha), preserving all RGB.
            D3D11_BLEND_DESC blend = {};
            auto& output = blend.RenderTarget[0];
            output.BlendEnable = TRUE;
            output.SrcBlend = D3D11_BLEND_ONE;
            output.DestBlend = D3D11_BLEND_ZERO;
            output.BlendOp = D3D11_BLEND_OP_ADD;
            output.SrcBlendAlpha = output.DestBlendAlpha = D3D11_BLEND_ONE;
            output.BlendOpAlpha = D3D11_BLEND_OP_SUBTRACT;
            output.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALPHA;
            hr = d3d->device->CreateBlendState(&blend, &overlayInvertBlend);
            if (FAILED(hr))
                return hr;
        }
        D3D11_TEXTURE2D_DESC desc = {};
        if (overlayTexture)
            overlayTexture->GetDesc(&desc);
        if (!overlayTexture || desc.Width != static_cast<UINT>(width) || desc.Height != static_cast<UINT>(height))
        {
            ClearOverlay();
            desc = {};
            desc.Width = width;
            desc.Height = height;
            desc.MipLevels = desc.ArraySize = 1;
            desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
            desc.SampleDesc.Count = 1;
            desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
            HRESULT hr = d3d->device->CreateTexture2D(&desc, nullptr, &overlayTexture);
            if (FAILED(hr))
                return hr;
            hr = d3d->device->CreateRenderTargetView(overlayTexture.Get(), nullptr, &overlayView);
            if (FAILED(hr))
            {
                ClearOverlay();
                return hr;
            }
            pl_d3d11_wrap_params wrap = {};
            wrap.tex = overlayTexture.Get();
            overlay = pl_d3d11_wrap(d3d->gpu, &wrap);
            if (!overlay)
            {
                ClearOverlay();
                return E_FAIL;
            }
        }
        // The host keeps its own pipeline state between frames, apart from
        // libplacebo's. libplacebo sets what it needs per pass and expects
        // the rest at defaults, so the cleared context is all it gets back.
        context->ClearState();
        overlayState.Restore(context.Get());
        const float transparent[4] = {0, 0, 0, inverseOverlayAlpha ? 1.f : 0.f};
        context->ClearRenderTargetView(overlayView.Get(), transparent);
        auto view = overlayView.Get();
        context->OMSetRenderTargets(1, &view, nullptr);
        D3D11_VIEWPORT viewport = {0.f, 0.f, static_cast<float>(width), static_cast<float>(height), 0.f, 1.f};
        context->RSSetViewports(1, &viewport);
        context->IASetInputLayout(overlayLayout.Get());
        context->VSSetShader(overlayVS.Get(), nullptr, 0);
        context->PSSetShader(overlayPS.Get(), nullptr, 0);
        // Alpha normalization below leaves an alpha-only write mask in this
        // saved context. Restore normal writes before the next host bitmap.
        context->OMSetBlendState(nullptr, nullptr, 0xffffffff);
        HRESULT hr = painter(d3d->device, context.Get(), width, height, video);
        if (SUCCEEDED(hr) && inverseOverlayAlpha)
        {
            context->OMSetRenderTargets(1, &view, nullptr);
            context->RSSetViewports(1, &viewport);
            context->RSSetState(overlayRasterizer.Get());
            context->OMSetDepthStencilState(nullptr, 0);
            context->IASetInputLayout(nullptr);
            context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            context->VSSetShader(overlayFullscreen.Get(), nullptr, 0);
            context->GSSetShader(nullptr, nullptr, 0);
            context->HSSetShader(nullptr, nullptr, 0);
            context->DSSetShader(nullptr, nullptr, 0);
            context->PSSetShader(overlayAlpha.Get(), nullptr, 0);
            context->OMSetBlendState(overlayInvertBlend.Get(), nullptr, 0xffffffff);
            context->Draw(3, 0);
        }
        overlayState.Save(context.Get());
        context->ClearState();
        return hr;
    }

    HRESULT EnsureDevice()
    {
        if (!d3d)
        {
            pl_d3d11_params params = pl_d3d11_default_params;
            params.min_feature_level = D3D_FEATURE_LEVEL_11_0;
            params.flags |= D3D11_CREATE_DEVICE_VIDEO_SUPPORT;
            // Tests only: the Windows software adapter (WARP), a second driver
            // besides the developer's GPU (Tests/run_tests.py --warp).
            wchar_t adapter[8] = {};
            params.force_software = GetEnvironmentVariableW(L"PLACEBO_RENDERER_TEST_ROOT", nullptr, 0) &&
                                    GetEnvironmentVariableW(L"PLACEBO_RENDERER_TEST_ADAPTER", adapter, 8) == 4 &&
                                    !wcscmp(adapter, L"warp");
            d3d = pl_d3d11_create(log, &params);
            if (!d3d && params.force_software)
            {
                params.flags &= ~D3D11_CREATE_DEVICE_VIDEO_SUPPORT;
                d3d = pl_d3d11_create(log, &params);
            }
            if (!d3d)
                return E_FAIL;
            NameRenderGpu();
        }
        return S_OK;
    }

    HRESULT Ensure()
    {
        if (FAILED(EnsureDevice()))
            return E_FAIL;
        if (!context)
            d3d->device->GetImmediateContext(&context);
        ComPtr<ID3D10Multithread> multithread;
        if (SUCCEEDED(d3d->device->QueryInterface(IID_PPV_ARGS(&multithread))))
            multithread->SetMultithreadProtected(TRUE);
        if (!renderer)
        {
            shaderCache.Attach(d3d->gpu);
            BackgroundCompile::Enable(d3d->gpu);
            renderer = pl_renderer_create(log, d3d->gpu);
            if (!hostHook && !hostSource.empty())
                hostHook = pl_mpv_user_shader_parse(d3d->gpu, hostSource.c_str(), hostSource.size());
        }
        if (!options)
            options = pl_options_alloc(log);
        if (!renderer || !options)
            return E_FAIL;
        HRESULT hr = ApplySettings();
        return FAILED(hr) ? hr : Configure();
    }

    HRESULT ApplySettings()
    {
        std::optional<RenderSettings> next;
        std::shared_ptr<ColorAssets> nextColors;
        {
            std::lock_guard guard(settingsLock);
            next.swap(pendingSettings);
            if (next)
                nextColors = std::move(pendingColors);
        }
        if (!next)
            return S_OK;
        const auto oldBars = settings.blackBars;
        auto previous = settings;
        auto previousColors = colors;
        settings = std::move(*next);
        colors = std::move(nextColors);
        HRESULT hr = Configure();
        Trace("Backend settings applied HDRMode=%d brightness=%.4f result=%08lX",
              settings.hdrMode,
              settings.brightness,
              static_cast<unsigned long>(hr));
        if (FAILED(hr))
        {
            settings = std::move(previous);
            colors = std::move(previousColors);
            Configure();
        }
        else
        {
            // Switching the analysis adds or removes its hooks: start over and
            // render cached frames again. Any other change only needs a new
            // sample; libplacebo renders again by itself when its parameters
            // change, and peak detection and Smooth Motion keep their state.
            const bool hdr10PlusChanged = previous.useHdr10Plus != settings.useHdr10Plus;
            if (previous.imageAnalysis != settings.imageAnalysis || hdr10PlusChanged)
            {
                imageAnalysis.Reset();
                if (renderer)
                    pl_renderer_flush_cache(renderer);
            }
            else if (settings.imageAnalysis)
                imageAnalysis.Refresh();
            const bool scalingChanged = previous.scaling.has_value() != settings.scaling.has_value() ||
                                        (previous.scaling && settings.scaling &&
                                         memcmp(&*previous.scaling, &*settings.scaling, sizeof(ScalingSettings))) ||
                                        previous.linearDownscaling != settings.linearDownscaling;
            if (!settings.rtxSuperResolution && !settings.rtxHdr)
                rtx.Reset();
            else if (previous.rtxSuperResolution != settings.rtxSuperResolution || previous.rtxHdr != settings.rtxHdr ||
                     previous.deinterlacing != settings.deinterlacing ||
                     previous.chromaUpscaler != settings.chromaUpscaler || scalingChanged || hdr10PlusChanged)
                rtx.Invalidate();
            if (memcmp(&previous.tonal, &settings.tonal, sizeof(settings.tonal)) && renderer)
                pl_renderer_flush_cache(renderer);
            // Timing and presentation changes keep the measured movie bounds.
            // Throwing them away would briefly fit the encoded bars again.
            if (oldBars.enabled != settings.blackBars.enabled || oldBars.threshold != settings.blackBars.threshold ||
                oldBars.keepSubtitles != settings.blackBars.keepSubtitles ||
                oldBars.dynamic != settings.blackBars.dynamic)
                blackBars.Reset();
            if (previous.outputFormat != settings.outputFormat)
            {
                DestroySwapchain();
                outputTextureFormat = 0;
            }
        }
        return hr;
    }

    void RepaintPending()
    {
        std::lock_guard guard(settingsLock);
        if (pendingSettings && window)
            PostMessageW(window, WM_PAINT, 0, 0);
    }

    HRESULT Configure()
    {
        if (!options)
            return S_OK;
        HRESULT latency = ConfigureLatency();
        if (FAILED(latency))
            return latency;
        if (HRESULT hr = BuildRenderOptions(options, settings); FAILED(hr))
            return hr;
        deinterlace.algo = settings.deinterlacing == 2 ? PL_DEINTERLACE_YADIF : PL_DEINTERLACE_BWDIF;
        options->params.deinterlace_params = settings.deinterlacing ? &deinterlace : nullptr;
        return S_OK;
    }

    bool PrepareSharpen()
    {
        if (sharpenHook && sharpenCached == settings.sharpenStrength)
            return true;
        const pl_hook* next = ParseSharpenShader(d3d->gpu, settings.sharpenStrength);
        if (!next)
            return false;
        pl_mpv_user_shader_destroy(&sharpenHook);
        sharpenHook = next;
        sharpenCached = settings.sharpenStrength;
        return true;
    }

    void MeasurePresentation(int64_t due, bool timed)
    {
        const auto now = GetTickCount64();
        auto monitor = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
        if (!periodUpdated || now - periodUpdated > 1000 || monitor != measuredMonitor)
        {
            measuredMonitor = monitor;
            measuredPeriod = MonitorPeriod(window);
            periodUpdated = now;
        }
        LARGE_INTEGER frequency = {};
        QueryPerformanceFrequency(&frequency);
        presentation.Period(measuredPeriod * frequency.QuadPart / 1e7);
        ComPtr<IDXGISwapChain> native;
        native = OutputSwapchain();
        if (!native)
        {
            presentation.Unavailable();
            return;
        }
        UINT submitted = 0;
        if (FAILED(native->GetLastPresentCount(&submitted)))
        {
            presentation.Unavailable();
            return;
        }
        const int64_t timeline =
            presentationMediaTime >= 0
                ? static_cast<int64_t>(std::llround(double(presentationMediaTime) * frequency.QuadPart / 1e7))
                : due;
        presentation.Submit(submitted, due, timed, timeline, presentationRefresh);
        DXGI_FRAME_STATISTICS result = {};
        auto hr = native->GetFrameStatistics(&result);
        if (hr == DXGI_ERROR_FRAME_STATISTICS_DISJOINT)
        {
            presentation.Disjoint();
            refreshFit.Reset();
            lastSyncQpc = 0;
            lastSyncRefresh = 0;
            stableCadence = true;
        }
        else if (FAILED(hr))
            presentation.Unavailable();
        else
        {
            // A fixed nominal display rate cannot predict variable-refresh
            // scanout. Gate the error counters if DXGI's clock samples disagree.
            if (lastSyncQpc && result.SyncRefreshCount > lastSyncRefresh && measuredPeriod > 0)
            {
                const double expected =
                    (result.SyncRefreshCount - lastSyncRefresh) * measuredPeriod * frequency.QuadPart / 1e7;
                stableCadence = std::abs((result.SyncQPCTime.QuadPart - lastSyncQpc) / expected - 1) < .1;
            }
            if (result.SyncQPCTime.QuadPart > 0)
            {
                lastSyncQpc = result.SyncQPCTime.QuadPart;
                lastSyncRefresh = result.SyncRefreshCount;
                refreshFit.Add(double(result.SyncQPCTime.QuadPart) / double(frequency.QuadPart),
                               result.SyncRefreshCount,
                               measuredPeriod > 0 ? 1e7 / measuredPeriod : 0);
            }
            const auto refreshDelta = static_cast<int64_t>(result.PresentRefreshCount) - result.SyncRefreshCount;
            const auto actual = result.SyncQPCTime.QuadPart +
                                static_cast<int64_t>(refreshDelta * measuredPeriod * frequency.QuadPart / 1e7);
            presentation.Observe(result.PresentCount,
                                 result.PresentRefreshCount,
                                 result.SyncQPCTime.QuadPart > 0,
                                 stableCadence,
                                 actual);
        }
    }

    // Width to height of the picture without its bars, before turning; 0 while
    // it is not measured.
    double PictureRatio() const
    {
        const auto& d = description;
        if (!blackBars.detector.measured || blackBars.failed || d.width <= 0 || d.height <= 0)
            return 0;
        // The video's aspect ratio belongs to the visible part of the decoded frame.
        RECT visible = {0, 0, d.width, d.height}, picture = {};
        if (!IsRectEmpty(&source))
            visible = source;
        const RECT content = blackBars.detector.ContentBounds(d.width, d.height);
        if (!IntersectRect(&picture, &content, &visible))
            return 0;
        // At a bar the crop keeps about one and a half measured rows of it as a
        // safety margin; they do not belong to the picture.
        const auto length = [](LONG from, LONG to, LONG first, LONG last, int size, int measured)
        {
            const double margin = 1.5 * size / std::min(size, measured);
            return std::max(1.0, to - from - margin * ((from > first) + (to < last)));
        };
        const double pictureW =
            length(picture.left, picture.right, visible.left, visible.right, d.width, BlackBarAnalysis::MaxWidth);
        const double pictureH =
            length(picture.top, picture.bottom, visible.top, visible.bottom, d.height, BlackBarAnalysis::MaxHeight);
        const double visibleW = visible.right - visible.left, visibleH = visible.bottom - visible.top;
        const double whole = d.aspectX > 0 && d.aspectY > 0 ? double(d.aspectX) / d.aspectY : visibleW / visibleH;
        return whole * (pictureW / visibleW) / (pictureH / visibleH);
    }

    void UpdateStatistics(const pl_frame& output)
    {
        const auto now = GetTickCount64();
        if (!statisticsText.empty() && now - statisticsUpdated < 250)
            return;
        statisticsUpdated = now;
        std::wostringstream text;
        text.imbue(std::locale::classic());
        text << std::fixed;
        auto wide = [](const std::string& s) { return std::wstring(s.begin(), s.end()); };
        const double period = window ? MonitorPeriod(window) : 0;
        DXGI_OUTPUT_DESC1 display = {};
        bool haveDisplay = false;
        if (swapchain || nativeSwapchain.Active())
            haveDisplay = OutputDesc(display);
        // Markup for StatisticsRasterizer: headings, label/value rows, colours.
        const auto heading = [&](const wchar_t* title)
        {
            if (text.tellp() > 0)
                text << L"\n";
            text << L'\x01' << title;
        };
        const auto row = [&](const wchar_t* label) -> std::wostream& { return text << L"\n"
                                                                                   << label << L'\t'; };
        constexpr wchar_t dot[] = L" · ", arrow[] = L" → ";

        heading(L"Display");
        if (period > 0 || haveDisplay)
        {
            auto& value = row(L"Signal");
            if (period > 0)
                value << std::setprecision(3) << 1e7 / period << L" Hz";
            if (haveDisplay)
            {
                value << (period > 0 ? dot : L"") << display.BitsPerColor << L" bit ";
                if (display.ColorSpace == DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020)
                    value << L"RGB full" << dot << L"Windows HDR";
                else if (display.ColorSpace == DXGI_COLOR_SPACE_RGB_FULL_G22_NONE_P709 ||
                         display.ColorSpace == DXGI_COLOR_SPACE_RGB_FULL_G10_NONE_P709)
                    value << L"RGB full";
                else
                    value << L"DXGI color space " << display.ColorSpace;
            }
            if (const auto colorimetry = nativeHdr.ColorimetryStatus())
                value << dot << colorimetry;
        }
        {
            auto& value = row(L"Output");
            value << output.planes[0].texture->params.format->component_depth[0] << L" bit "
                  << (output.planes[0].texture->params.format->type == PL_FMT_FLOAT ? L"float" : L"integer") << dot
                  << (outputLevels == 2 ? L"TV levels" : L"PC levels") << dot << L"dither ";
            if (outputDitherDepth)
                value << outputDitherDepth.load() << L" bit";
            else
                value << L"auto / float";
            if (autoEightBit)
                value << dot << L"8 bit display";
        }
        row(L"Window") << (window && IsZoomed(GetAncestor(window, GA_ROOT)) ? L"D3D11 maximized"
                                                                            : L"D3D11 windowed / borderless");
        if (settings.hdrMode == 1 && !nativeHdr.Status().empty())
            row(L"HDR output") << wide(nativeHdr.Status());

        heading(L"Video");
        const auto layout = Layout(description.format);
        row(L"Source") << (sourceCodec.empty() ? L"" : wide(sourceCodec) + arrow) << wide(layout.name) << dot
                       << layout.depth << L" bit "
                       << (layout.rgb                           ? L"RGB"
                           : !layout.chromaX && !layout.chromaY ? L"4:4:4"
                           : layout.chromaY                     ? L"4:2:0"
                                                                : L"4:2:2");
        if (videoBitrate > 0 || fileBitrate > 0)
        {
            auto& value = row(L"Bitrate");
            if (videoBitrate > 0)
                value << L"video " << StreamInfo::Rate(videoBitrate);
            if (fileBitrate > 0)
                value << (videoBitrate > 0 ? dot : L"") << L"file " << StreamInfo::Rate(fileBitrate);
        }
        if (statisticsFps > 0 || period > 0)
        {
            auto& value = row(L"Timing");
            if (statisticsFps > 0 && statisticsRate != 1)
                value << std::setprecision(3) << statisticsFileFps << L" fps × " << std::setprecision(2)
                      << statisticsRate << L" = ";
            if (statisticsFps > 0)
                value << std::setprecision(3) << statisticsFps << L" fps (" << std::setprecision(2)
                      << 1000 / statisticsFps << L" ms)";
            if (period > 0)
                value << (statisticsFps > 0 ? dot : L"") << L"vsync " << std::setprecision(2) << period / 1e4 << L" ms";
            // A video faster than the display shows one frame per refresh; the
            // frames in between are left out on purpose and not listed as drops.
            if (statisticsFps > 0 && period > 0 && 1000 / statisticsFps < 0.95 * period / 1e4)
                value << dot << std::setprecision(0) << 1e7 / period << L" fps shown";
        }
        {
            // How far the audio clock deviates and how often that repeats or drops a frame.
            ClockStatistics::Input clock;
            clock.deviation = clockFit.Deviation();
            clock.clockSpan = clockFit.Span();
            clock.displayHz = refreshFit.Span() >= 10 ? refreshFit.Hz() : period > 0 ? 1e7 / period : 0;
            clock.nominalHz = measuredPeriod > 0 ? 1e7 / measuredPeriod : clock.displayHz;
            clock.fps = statisticsFps;
            clock.smoothMotion = settings.smoothMotion;
            row(L"Clock") << ClockStatistics::Text(clock);
        }
        const double shape = double(description.aspectX > 0 ? description.aspectX : description.width) /
                             (description.aspectY > 0 ? description.aspectY : description.height);
        const double picture = PictureRatio();
        // The visible picture; wider decoder rows only pad it (issue #70).
        auto& size = row(L"Size");
        size << (IsRectEmpty(&source) ? description.width : int(source.right - source.left)) << L"×"
             << (IsRectEmpty(&source) ? description.height : int(source.bottom - source.top)) << arrow
             << int(output.crop.x1 - output.crop.x0) << L"×" << int(output.crop.y1 - output.crop.y0) << dot
             << std::setprecision(2) << shape << L":1";
        if (picture > 0 && std::abs(picture / shape - 1) > .01)
            size << dot << L"picture " << picture << L":1";
        row(L"Crop") << int(image.crop.x0) << L"," << int(image.crop.y0) << L"," << int(image.crop.x1) << L","
                     << int(image.crop.y1) << arrow << int(output.crop.x0) << L"," << int(output.crop.y0) << L","
                     << int(output.crop.x1) << L"," << int(output.crop.y1);
        const char* matrix =
            description.matrix == PL_COLOR_SYSTEM_BT_2020_NC || description.matrix == PL_COLOR_SYSTEM_BT_2020_C
                ? "BT.2020"
            : description.matrix == PL_COLOR_SYSTEM_BT_709 ? "BT.709"
            : description.matrix == PL_COLOR_SYSTEM_BT_601 ? "BT.601"
                                                           : "other/unknown";
        auto prim = [](pl_color_primaries p)
        {
            return p == PL_COLOR_PRIM_BT_2020      ? L"BT.2020"
                   : p == PL_COLOR_PRIM_BT_709     ? L"BT.709"
                   : p == PL_COLOR_PRIM_DCI_P3     ? L"DCI-P3"
                   : p == PL_COLOR_PRIM_DISPLAY_P3 ? L"Display-P3"
                                                   : L"other/unknown";
        };
        row(L"Color") << L"matrix " << wide(matrix) << dot << prim(description.color.primaries) << arrow
                      << prim(output.color.primaries) << dot
                      << (description.levels == PL_COLOR_LEVELS_LIMITED ? L"limited range"
                          : description.levels == PL_COLOR_LEVELS_FULL  ? L"full range"
                                                                        : L"unknown range");
        {
            // The source's gamma and what the display gets (as during this render).
            StatisticsGamma::Output gamma;
            gamma.transfer = output.color.transfer;
            gamma.hdr = pl_color_transfer_is_hdr(output.color.transfer);
            gamma.icc = settings.iccEnabled;
            gamma.sdrGamma = sdrGammaCurve ? sdrGammaCurve : hdrSdrGammaCurve;
            gamma.unchanged = sdrUnchanged;
            gamma.displayGamma = settings.displayGammaCurve;
            gamma.displayContrast = settings.displayContrast;
            row(L"Gamma") << StatisticsGamma::Text(description.color.transfer, gamma);
        }
        {
            // Dolby Vision status lines "Name: value" become rows, without colour.
            std::wostringstream dv;
            // Dolby Vision switched off: the picture plays as its HDR10 or HLG
            // base layer, and the file's profile is named, without colour.
            if (description.dvSource.present && !image.repr.dovi && !settings.useDolbyVision &&
                pl_color_transfer_is_hdr(description.color.transfer))
            {
                const bool plus = pl_hdr_metadata_contains(&description.color.hdr, PL_HDR_METADATA_HDR10PLUS);
                row(L"Format") << (description.color.transfer == PL_COLOR_TRC_HLG ? L"HLG"
                                   : plus                                         ? L"HDR10+"
                                                                                  : L"HDR10");
                auto& off = row(L"Dolby Vision");
                off << L"off";
                if (description.dvSource.profile > 0)
                    off << dot << L"Profile " << description.dvSource.profile;
            }
            else
                AppendDolbyVisionStatus(dv,
                                        description.dvSource,
                                        bool(image.repr.dovi),
                                        description.dvLayered,
                                        output.color,
                                        description.hdr10Plus || pl_hdr_metadata_contains(&description.color.hdr,
                                                                                          PL_HDR_METADATA_HDR10PLUS));
            std::wistringstream lines(dv.str());
            for (std::wstring line; std::getline(lines, line);)
            {
                const auto colon = line.find(L": ");
                if (colon == std::wstring::npos)
                    continue;
                const auto label = line.substr(0, colon), value = line.substr(colon + 2);
                // The output follows below for every video.
                if (label == L"Output")
                    continue;
                row(label == L"Source" ? L"Format" : label.c_str()) << value;
            }
        }
        // What the display gets, for every video at the same place.
        const auto outputRow = [&]
        {
            row(L"Output") << (pl_color_space_is_hdr(&output.color)
                                   ? (output.color.transfer == PL_COLOR_TRC_HLG ? L"HDR/HLG" : L"HDR/PQ")
                                   : L"SDR");
        };
        if (!pl_color_space_is_hdr(&description.color))
            outputRow();
        else
        {
            const bool dovi = bool(image.repr.dovi),
                       plus = pl_hdr_metadata_contains(&description.color.hdr, PL_HDR_METADATA_HDR10PLUS);
            if (!description.dvSource.present && !dovi)
                row(L"HDR") << (plus && settings.useHdr10Plus                    ? L"HDR10+"
                                : description.color.transfer == PL_COLOR_TRC_HLG ? L"HLG"
                                                                                 : L"HDR10");
            if (plus && !settings.useHdr10Plus)
                row(L"HDR10+") << L"off";
            outputRow();
            pl_hdr_metadata measured = {};
            const bool haveMeasured = pl_renderer_get_hdr_metadata(renderer, &measured);
            // Dolby Vision and HDR10+ bring each scene's brightness, used instead
            // of measuring (issue #74: Ctrl+J looked static for Dolby Vision).
            const auto& hdr = image.color.hdr;
            const float scene = dovi && hdr.max_pq_y > 0 ? pl_hdr_rescale(PL_HDR_PQ, PL_HDR_NITS, hdr.max_pq_y)
                                : !dovi && plus ? std::max({hdr.scene_max[0], hdr.scene_max[1], hdr.scene_max[2]})
                                                : 0.f;
            const bool haveSource = std::isfinite(description.color.hdr.max_luma) && description.color.hdr.max_luma > 0;
            if (haveSource || haveMeasured || scene > 0)
            {
                auto& value = row(L"Peak");
                const wchar_t* separator = L"";
                if (haveSource)
                {
                    value << std::setprecision(0) << description.color.hdr.max_luma << L" nits source";
                    separator = dot;
                }
                if (scene > 0)
                {
                    value << separator << std::setprecision(0) << scene << L" nits scene ("
                          << (dovi ? L"DV" : L"HDR10+") << L")";
                    separator = dot;
                }
                if (haveMeasured)
                    value << separator << std::setprecision(1)
                          << pl_hdr_rescale(PL_HDR_PQ, PL_HDR_NITS, measured.max_pq_y) << L" nits measured";
            }
            if (!actualTone.empty() && actualTone != "n/a")
            {
                auto& value = row(L"Tone mapping");
                value << wide(actualTone);
                if (std::isfinite(actualTarget) && actualTarget > 0)
                    value << arrow << std::setprecision(0) << actualTarget << L" nits";
            }
        }

        if (!audioOutput.empty())
        {
            heading(L"Audio");
            if (audioInput != audioOutput)
                row(L"Input") << audioInput;
            row(L"Output") << audioOutput;
        }

        heading(L"Processing");
        // libplacebo names a filter built from parts "custom"; spell out its
        // preset, kernel and window, e.g. "custom (ewa_lanczos: jinc / jinc, EWA)".
        // role indexes ScalingSettings::filters for the preset it started from.
        const auto filterName = [&](const pl_filter_config* f, const char* none, int role) -> std::wstring
        {
            if (!f)
                return wide(none);
            if (!f->name || strcmp(f->name, "custom"))
                return wide(f->name ? f->name : none);
            std::wstring detail;
            if (settings.scaling && strcmp(settings.scaling->filters[role].preset, "auto"))
                detail = wide(settings.scaling->filters[role].preset) + L": ";
            detail += wide(f->kernel && f->kernel->name ? f->kernel->name : "?");
            if (f->window && f->window->name)
                detail += L" / " + wide(f->window->name);
            if (f->polar)
                detail += L", EWA";
            return L"custom (" + detail + L")";
        };
        // A custom filter's radius and blur (and anti-ringing, taper when used)
        // on a row of their own below it, so the filter row stays short.
        const auto filterValues = [&](const pl_filter_config* f)
        {
            if (!f || !f->name || strcmp(f->name, "custom") || !f->kernel)
                return;
            std::wostringstream values;
            values << std::setprecision(4) << L"radius " << (f->radius > 0 ? f->radius : f->kernel->radius) << dot
                   << L"blur " << (f->blur > 0 ? f->blur : 1.f);
            if (f->antiring > 0)
                values << dot << L"anti-ringing " << f->antiring;
            if (f->taper > 0)
                values << dot << L"taper " << f->taper;
            row(L"") << values.str();
        };
        const bool chromaPlane = options->params.plane_upscaler != nullptr;
        const auto* chromaFilter = chromaPlane ? options->params.plane_upscaler : options->params.upscaler;
        // Named as in the menu (Upscaler / Downscaler and the filter's name);
        // without a filter the GPU's own texture sampling scales.
        constexpr const char* plainScaling = "none (simple GPU scaling)";
        if (rtxDirect)
            row(L"Chroma") << L"Upscaler: NVIDIA driver (RTX)";
        else if (scaleKnown && chromaByShader)
            row(L"Chroma") << L"Upscaler: skipped (done by shader)";
        else
        {
            row(L"Chroma") << L"Upscaler: " << filterName(chromaFilter, plainScaling, chromaPlane ? 2 : 0);
            filterValues(chromaFilter);
        }
        bool down = output.crop.x1 - output.crop.x0 < image.crop.x1 - image.crop.x0 ||
                    output.crop.y1 - output.crop.y0 < image.crop.y1 - image.crop.y0;
        const bool same = output.crop.x1 - output.crop.x0 == image.crop.x1 - image.crop.x0 &&
                          output.crop.y1 - output.crop.y0 == image.crop.y1 - image.crop.y0;
        // With user shaders the scaler works on their output, not the source.
        const bool skipped = !same && scaleKnown && mainScale == 0;
        if (!same && scaleKnown && mainScale)
            down = mainScale < 0;
        row(L"Image") << (same && rtxUpscaled ? L"RTX Super Resolution"
                          : same              ? L"native size"
                          : down              ? L"Downscaler: "
                                              : L"Upscaler: ")
                      << (same      ? L""
                          : skipped ? L"skipped (done by shader)"
                                    : filterName(down ? options->params.downscaler : options->params.upscaler,
                                                 plainScaling,
                                                 down ? 1 : 0));
        if (!same && !skipped)
            filterValues(down ? options->params.downscaler : options->params.upscaler);
        // Shaders right below the image scaler: some build on it (SSimDownscaler).
        {
            // A long chain continues on further rows so the box fits the picture.
            std::wstring shaders;
            const wchar_t* label = L"Shaders";
            const auto finishRow = [&]
            {
                row(label) << shaders;
                label = L"";
                shaders.clear();
            };
            for (int id : ShaderChainOrder(settings.userShaders, settings.shaderAutoOrder))
            {
                if (!settings.userShaders.shaders[id].enabled || !ShaderListed(id))
                    continue;
                std::wstring name = ShaderCatalog[id].label;
                if (shaderPreparing[id])
                    name += L" (preparing)";
                else if (scaleKnown && shaderIdle[id])
                    name += L" (off at this size)";
                if (!shaders.empty() && shaders.size() + name.size() > 70)
                {
                    shaders += L",";
                    finishRow();
                }
                shaders += (shaders.empty() ? L"" : L", ") + name;
            }
            if (!shaders.empty())
                finishRow();
            if (!userShaderMessage.empty())
                row(L"Shaders") << userShaderMessage;
        }
        row(L"Sharpening") << L"adaptive sharpen "
                           << (sharpenState == 1   ? L"on"
                               : sharpenState == 2 ? L"bypassed"
                                                   : L"off");
        {
            auto& value = row(L"Smooth motion");
            if (mixing && settings.smoothMotion)
                value << L"on (" << filterName(options->params.frame_mixer, "none", 4) << L")";
            else
                value << (settings.smoothMotion ? L"off (not needed / no frame mix)" : L"off (settings)");
        }
        if (mixing && settings.smoothMotion)
            filterValues(options->params.frame_mixer);
        {
            auto& value = row(L"Deinterlacing");
            value << (statisticsField == PL_FIELD_NONE && filmPlaying
                          ? (filmPlaying == 2 ? L"off (whole pictures)" : L"Film (IVTC)")
                      : statisticsField != PL_FIELD_NONE ? (settings.deinterlacing == 2 ? L"Yadif" : L"Bwdif")
                      : sourceInterlaced && !settings.deinterlacing ? L"off (settings)"
                                                                    : L"off (progressive / not active)");
            if (statisticsField != PL_FIELD_NONE && fieldOrderCorrected)
                value << dot << (fieldOrderCorrected == 1 ? L"TFF" : L"BFF") << L" (detected)";
        }
        row(L"Debanding") << (settings.deband ? L"on" : L"off");
        {
            auto& value = row(L"RTX Video");
            const bool appOff =
                (!settings.rtxSuperResolution || nvidiaApp.SuperResolution() == NvidiaAppSettings::State::Off) &&
                (!settings.rtxHdr || nvidiaApp.TrueHdr() == NvidiaAppSettings::State::Off);
            if ((settings.rtxSuperResolution || settings.rtxHdr) && appOff)
                value << L"off in the NVIDIA app";
            else
            {
                value << rtx.Status();
                if (settings.rtxSuperResolution || settings.rtxHdr)
                    value << dot << rtx.Evaluations() << L" frames";
            }
        }
        if (settings.anamorphic > 1)
            row(L"Anamorphic") << std::setprecision(3) << settings.anamorphic << L"×" << dot
                               << (lensShown > 1 ? L"on" : L"off (not full screen)");
        if (settings.blackBars.enabled || settings.imagePosition || settings.anamorphic > 1)
        {
            const RECT r = blackBars.detector.Bounds(description.width, description.height);
            auto& value = row(L"Black bars");
            if (blackBars.failed)
                value << L"analysis unavailable (uncropped)";
            else if (!blackBars.detector.measured)
                value << L"detecting";
            else
                value << L"L " << r.left << L", T " << r.top << L", R " << description.width - r.right << L", B "
                      << description.height - r.bottom << L" px" << dot
                      << (cropSuspended ? L"crop off (video frame)"
                          : lensShown > 1 || (settings.blackBars.enabled && settings.blackBars.crop) ? L"crop on"
                                                                                                     : L"detect only");
        }
        row(L"Profile") << (contentProfile.empty() ? L"Main" : contentProfile);
        // The 3D LUT that applies to this output: the SDR one (configured or
        // from the video's folder) or the HDR one.
        if (pl_color_space_is_hdr(&output.color) ? settings.hdrLutEnabled && colors && colors->hdrLut
                                                 : settings.lutEnabled && colors && colors->lut)
            row(L"3D LUT") << std::filesystem::path(pl_color_space_is_hdr(&output.color) ? settings.hdrLutPath
                                                                                         : settings.lutPath)
                                  .filename()
                                  .wstring()
                           << (pl_color_space_is_hdr(&output.color) ? L" (HDR)" : L" (SDR)");
        row(L"Transfer") << (statisticsDirect ? L"D3D11 texture (GPU direct)" : L"CPU memory → GPU upload");

        heading(L"Performance");
        if (!renderAdapter.empty())
            row(L"GPU") << renderAdapter;
        // Time available per rendered picture: one refresh with Smooth Motion,
        // otherwise one video frame (one field when deinterlacing), but never
        // less than a refresh: a faster video only shows one picture per refresh.
        const double frameBudget =
            statisticsFps > 0 ? 1000 / statisticsFps / (statisticsField != PL_FIELD_NONE ? 2 : 1) : 0;
        const double budget = mixing && settings.smoothMotion && period > 0 ? period / 1e4
                              : period > 0                                  ? std::max(frameBudget, period / 1e4)
                                                                            : frameBudget;
        // Show recent sustained render load. A single expensive cache build
        // must not dominate the display for five seconds as a peak did.
        const auto render = [&]()
        {
            if (!renderCpu.count && !renderGpu.duration.count)
                return;
            double slowest = 0;
            std::wostringstream value;
            value.imbue(std::locale::classic());
            value << std::fixed << std::setprecision(2);
            if (renderCpu.count)
            {
                slowest = renderCpu.RecentAverage(now);
                value << slowest << L" ms CPU";
            }
            if (renderGpu.duration.count)
            {
                const double gpu = renderGpu.duration.RecentAverage(now);
                slowest = std::max(slowest, gpu);
                value << (renderCpu.count ? dot : L"") << gpu << L" ms GPU";
            }
            // CPU and GPU work overlap; the slower one must fit the budget.
            // Plain text: actual problems show in the Drops row.
            if (budget > 0)
            {
                const double load = 100 * slowest / budget;
                value << dot << std::setprecision(0) << load << L"% of " << std::setprecision(2) << budget << L" ms"
                      << (load > 100   ? L", over budget"
                          : load >= 80 ? L", near limit"
                                       : L"");
            }
            row(L"Render") << value.str();
        };
        render();
        if (const auto load = loadMeter.Latest(!statisticsDirect); !load.empty())
            row(L"Load") << load;
        if (const auto* peak = renderProbe.Peak(now))
        {
            int first = 0, second = 1;
            if (peak->ms[second] > peak->ms[first])
                std::swap(first, second);
            for (int i = 2; i < RenderProbe::Count; ++i)
                if (peak->ms[i] > peak->ms[first])
                {
                    second = first;
                    first = i;
                }
                else if (peak->ms[i] > peak->ms[second])
                    second = i;
            row(L"CPU peak work") << std::setprecision(2) << RenderProbe::Names[first] << L" " << peak->ms[first]
                                  << L" ms" << dot << RenderProbe::Names[second] << L" " << peak->ms[second] << L" ms";
        }
        if (presentCpu.count)
            row(L"Present") << std::setprecision(2) << presentCpu.Average() << L" ms" << dot << L"peak "
                            << presentCpu.Maximum(now) << L" ms (CPU call)";
        if (presentation.feedback)
        {
            auto& value = row(L"Queue");
            value << presentation.pending;
            UINT latency = 0;
            ComPtr<IDXGIDevice1> dxgi;
            if (SUCCEEDED(d3d->device->QueryInterface(IID_PPV_ARGS(&dxgi))) &&
                SUCCEEDED(dxgi->GetMaximumFrameLatency(&latency)))
                value << L" / " << latency << L" (DXGI pending / limit)";
            else
                value << L" (DXGI pending)";
        }
        if (cpuQueueSize > 0)
        {
            auto& value = row(L"Buffers");
            value << L"CPU " << cpuQueued.load() << L"/" << cpuQueueSize.load();
            if (gpuQueueSize > 0)
                value << dot << L"GPU " << gpuQueued.load() << L"/" << gpuQueueSize.load();
        }
        if (statisticsDropped >= 0 || presentation.haveCounters)
        {
            // Only the counts that are not zero are coloured.
            const auto drops = statisticsDropped >= 0 ? DropTotal() : 0;
            const auto mark = [](bool problem, const wchar_t* code) { return problem ? code : L"\x02w"; };
            auto& value = row(L"Drops");
            if (statisticsDropped >= 0)
                value << mark(drops > 0, L"\x02r") << drops << L" dropped" << L"\x02w";
            if (presentation.haveCounters)
                value << (statisticsDropped >= 0 ? dot : L"") << mark(presentation.repeatedRefreshes > 0, L"\x02y")
                      << presentation.repeatedRefreshes << L" repeated (extra refresh)" << L"\x02w" << dot
                      << mark(presentation.glitches > 0, L"\x02y") << presentation.glitches << L" late (>1 vsync)"
                      << L"\x02w";
        }
        row(L"DXGI timing") << presentation.confirmed << L" confirmed" << dot << presentation.resets << L" resets ("
                            << (presentation.timing ? L"active" : L"collecting") << L")";
        statisticsText = StatisticsOrder::Arrange(text.str());
    }

    void Describe(const VideoFrame& frame)
    {
        rtxKey = (uint64_t(1) << 63) | (++rtxSerial << 2);
        const auto layout = Layout(frame.format);
        if (frame.width != description.width || frame.height != description.height ||
            frame.format != description.format || frame.color.transfer != description.color.transfer)
            Trace("Video %dx%d %s %d bit, transfer %d, primaries %d",
                  frame.width,
                  frame.height,
                  layout.name,
                  layout.depth,
                  int(frame.color.transfer),
                  int(frame.color.primaries));
        description = frame;
        image = {};
        image.num_planes = layout.planes;
        image.repr.sys = layout.rgb ? PL_COLOR_SYSTEM_RGB : frame.matrix;
        image.repr.levels = layout.rgb ? PL_COLOR_LEVELS_FULL : frame.levels;
        image.repr.alpha = layout.alpha ? PL_ALPHA_INDEPENDENT : PL_ALPHA_UNKNOWN;
        image.repr.bits.sample_depth = layout.bytes * 8;
        image.repr.bits.color_depth = layout.depth;
        image.repr.bits.bit_shift = layout.shift;
        image.color = frame.color;
        if (image.color.primaries == PL_COLOR_PRIM_UNKNOWN)
            image.color.primaries = PL_COLOR_PRIM_BT_709;
        if (image.color.transfer == PL_COLOR_TRC_UNKNOWN)
            image.color.transfer = PL_COLOR_TRC_BT_1886;
        if (frame.dovi && !layout.rgb)
        {
            image.repr.sys = PL_COLOR_SYSTEM_DOLBYVISION;
            image.repr.dovi = description.dovi.get();
        }
        image.crop = {0.f, 0.f, static_cast<float>(frame.width), static_cast<float>(frame.height)};
        if (!IsRectEmpty(&source))
            image.crop = {static_cast<float>(source.left),
                          static_cast<float>(source.top),
                          static_cast<float>(source.right),
                          static_cast<float>(source.bottom)};
    }

    void Chroma()
    {
        pl_chroma_location_offset(description.chroma, &image.planes[1].shift_x, &image.planes[1].shift_y);
    }

    // SDR-to-SDR is display-referred: changing the assumed display peak must
    // not trigger HDR classification or inverse tone mapping. Keep its normal
    // reference white. The user peak remains active for HDR-to-SDR mapping;
    // ICC calibration separately receives the physical display peak.
    float SdrTargetNits() const
    {
        return pl_color_space_is_hdr(&description.color) ? settings.sdrNits : PL_COLOR_SDR_WHITE;
    }

    // Peak luminance Windows reports for the display in HDR mode, in nits; 0 if
    // unknown or not in HDR mode. On some laptops it follows the brightness slider.
    // What Windows reports for the display: read at most once a second (and
    // at once on another monitor or swapchain), since GetDesc1 is slow on
    // some drivers and these are asked for every frame.
    ULONGLONG outputQueried = 0;
    HMONITOR outputMonitor = nullptr;
    bool outputHdr = false;
    float outputPeak = 0, outputSdrWhite = 0;
    // Set when Windows HDR was switched: read again on the next frame.
    std::atomic<bool> outputStale = false;

    // The DXGI factory a swapchain was made with keeps describing its outputs
    // as they were then: after Windows HDR was switched during playback it
    // still reports SDR, 8 bits and no peak (issue 65). This one is made anew
    // whenever Windows changed the display configuration.
    std::mutex displayLock;
    ComPtr<IDXGIFactory1> displayFactory;
    ComPtr<IDXGIOutput6> displayOutput;
    HMONITOR displayOutputMonitor = nullptr;

    bool CurrentOutputDesc(HMONITOR monitor, DXGI_OUTPUT_DESC1& desc)
    {
        if (!monitor)
            return false;
        std::lock_guard guard(displayLock);
        if (!displayFactory || !displayFactory->IsCurrent())
        {
            displayFactory.Reset();
            displayOutput.Reset();
            if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&displayFactory))))
                return false;
        }
        if (displayOutput && displayOutputMonitor == monitor && SUCCEEDED(displayOutput->GetDesc1(&desc)) &&
            desc.Monitor == monitor)
            return true;
        displayOutput.Reset();
        ComPtr<IDXGIAdapter1> adapter;
        for (UINT a = 0; displayFactory->EnumAdapters1(a, &adapter) != DXGI_ERROR_NOT_FOUND; ++a, adapter.Reset())
        {
            ComPtr<IDXGIOutput> output;
            for (UINT o = 0; adapter->EnumOutputs(o, &output) != DXGI_ERROR_NOT_FOUND; ++o, output.Reset())
            {
                ComPtr<IDXGIOutput6> output6;
                if (SUCCEEDED(output.As(&output6)) && SUCCEEDED(output6->GetDesc1(&desc)) && desc.Monitor == monitor)
                {
                    displayOutput = output6;
                    displayOutputMonitor = monitor;
                    return true;
                }
            }
        }
        return false;
    }

    // The output showing the picture: the current description of the window's
    // monitor, else what the swapchain's own output reports.
    bool OutputDesc(DXGI_OUTPUT_DESC1& desc)
    {
        bool found = window && CurrentOutputDesc(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), desc);
        if (!found)
        {
            ComPtr<IDXGIOutput> output;
            ComPtr<IDXGIOutput6> output6;
            // unwrap returns an owned reference. Retaining it prevents replacement
            // of the flip-model swapchain on this HWND after an HDR mode change.
            ComPtr<IDXGISwapChain> native;
            native = OutputSwapchain();
            found = native && SUCCEEDED(native->GetContainingOutput(&output)) && SUCCEEDED(output.As(&output6)) &&
                    SUCCEEDED(output6->GetDesc1(&desc));
        }
        if (found)
            TraceDisplay(desc);
        return found;
    }

    // The display as Windows reports it now, when first seen and on every
    // change (diagnostic log only).
    std::string tracedDisplay;

    void TraceDisplay(const DXGI_OUTPUT_DESC1& desc)
    {
        if (!TraceEnabled())
            return;
        const double period = window ? MonitorPeriod(window) : 0;
        const bool pq = desc.ColorSpace == DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020;
        char text[512];
        snprintf(text,
                 sizeof(text),
                 "%ls %ldx%ld %.3f Hz, %u bit, %s (DXGI color space %d), peak %.1f nits, full-frame %.1f, black %.4f, "
                 "SDR white %.1f nits",
                 desc.DeviceName,
                 desc.DesktopCoordinates.right - desc.DesktopCoordinates.left,
                 desc.DesktopCoordinates.bottom - desc.DesktopCoordinates.top,
                 period > 0 ? 1e7 / period : 0.0,
                 desc.BitsPerColor,
                 pq ? "Windows HDR on" : "Windows HDR off",
                 int(desc.ColorSpace),
                 desc.MaxLuminance,
                 desc.MaxFullFrameLuminance,
                 desc.MinLuminance,
                 SdrWhiteLevel::Nits(desc.DeviceName));
        if (tracedDisplay == text)
            return;
        tracedDisplay = text;
        Trace("Display now: %s", text);
    }

    void QueryOutput()
    {
        const auto now = GetTickCount64();
        const auto monitor = window ? MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST) : nullptr;
        if (!outputStale.exchange(false) && outputQueried && now - outputQueried < 1000 && monitor == outputMonitor)
            return;
        outputQueried = now;
        outputMonitor = monitor;
        outputHdr = false;
        outputPeak = outputSdrWhite = 0;
        DXGI_OUTPUT_DESC1 desc = {};
        if (!OutputDesc(desc) || desc.ColorSpace != DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020)
            return;
        outputHdr = true;
        outputPeak = std::isfinite(desc.MaxLuminance) && desc.MaxLuminance >= 80 ? desc.MaxLuminance : 0;
        outputSdrWhite = SdrWhiteLevel::Nits(desc.DeviceName);
    }

    // The float stage (an integer output's picture) into the scRGB swapchain,
    // as Windows converts the integer output: SDR clamped to 0..1 like an
    // integer signal, as sRGB times gain (Windows' SDR white / 80); HDR10 as PQ
    // BT.2020 to linear BT.709 nits / 80, colours outside BT.709 kept as
    // negative values.
    // wide: the stage holds SDR in BT.2020 primaries instead of BT.709. An
    // integer output is then PQ BT.2020, dithered to ditherBits as stored.
    bool ConvertFloatStage(pl_tex output, bool hdr10, bool wide, float gain, int ditherBits)
    {
        if (!floatDispatch)
            floatDispatch = pl_dispatch_create(log, d3d->gpu);
        if (!floatDispatch)
            return false;
        const pl_matrix3x3 m = pl_get_color_mapping_matrix(pl_raw_primaries_get(PL_COLOR_PRIM_BT_2020),
                                                           pl_raw_primaries_get(PL_COLOR_PRIM_BT_709),
                                                           PL_INTENT_RELATIVE_COLORIMETRIC);
        const bool pq = wide && output->params.format->type != PL_FMT_FLOAT;
        if (pq)
        {
            const bool limited = settings.outputLevels == 2;
            sprintf_s(floatBody,
                      "{ const float m1 = 2610.0 / 16384.0, m2 = 2523.0 / 32.0, c1 = 3424.0 / 4096.0,"
                      " c2 = 2413.0 / 128.0, c3 = 2392.0 / 128.0;"
                      " vec3 c = clamp(color.rgb, vec3(0.0), vec3(1.0));"
                      " c = mix(c / 12.92, pow((c + vec3(0.055)) / 1.055, vec3(2.4)), step(vec3(0.04045), c));"
                      " vec3 y = pow(c * %.9f, vec3(m1));"
                      " color.rgb = pow((vec3(c1) + c2 * y) / (vec3(1.0) + c3 * y), vec3(m2)) * %.9f + vec3(%.9f); }",
                      double(gain) * 80 / 10000,
                      limited ? 876. / 1023 : 1.,
                      limited ? 64. / 1023 : 0.);
        }
        else if (wide)
            sprintf_s(floatBody,
                      "{ vec3 c = clamp(color.rgb, vec3(0.0), vec3(1.0));"
                      " c = mix(c / 12.92, pow((c + vec3(0.055)) / 1.055, vec3(2.4)), step(vec3(0.04045), c));"
                      " color.rgb = mat3(%.9f, %.9f, %.9f, %.9f, %.9f, %.9f, %.9f, %.9f, %.9f) * c * %.9f; }",
                      m.m[0][0],
                      m.m[1][0],
                      m.m[2][0],
                      m.m[0][1],
                      m.m[1][1],
                      m.m[2][1],
                      m.m[0][2],
                      m.m[1][2],
                      m.m[2][2],
                      double(gain));
        else if (hdr10)
            sprintf_s(floatBody,
                      "{ const float m1 = 2610.0 / 16384.0, m2 = 2523.0 / 32.0, c1 = 3424.0 / 4096.0,"
                      " c2 = 2413.0 / 128.0, c3 = 2392.0 / 128.0;"
                      " vec3 p = pow(max(color.rgb, vec3(0.0)), vec3(1.0 / m2));"
                      " vec3 nits = 10000.0 * pow(max(p - vec3(c1), vec3(0.0)) / (vec3(c2) - c3 * p), vec3(1.0 / m1));"
                      " color.rgb = mat3(%.9f, %.9f, %.9f, %.9f, %.9f, %.9f, %.9f, %.9f, %.9f) * (nits / 80.0); }",
                      m.m[0][0],
                      m.m[1][0],
                      m.m[2][0],
                      m.m[0][1],
                      m.m[1][1],
                      m.m[2][1],
                      m.m[0][2],
                      m.m[1][2],
                      m.m[2][2]);
        else
            sprintf_s(floatBody,
                      "{ vec3 c = clamp(color.rgb, vec3(0.0), vec3(1.0));"
                      " color.rgb = mix(c / 12.92, pow((c + vec3(0.055)) / 1.055, vec3(2.4)),"
                      " step(vec3(0.04045), c)) * %.9f; }",
                      double(gain));
        pl_shader sh = pl_dispatch_begin(floatDispatch);
        pl_sample_src src = {};
        src.tex = floatStage;
        if (!pl_shader_sample_direct(sh, &src))
        {
            pl_dispatch_abort(floatDispatch, &sh);
            return false;
        }
        // Dither the integer-like signal to the depth the display receives,
        // with the chosen method (error diffusion falls back to blue noise).
        const auto dither = [&]
        {
            if (ditherBits && options && options->params.dither_params)
                pl_shader_dither(sh, ditherBits, &floatDither, options->params.dither_params);
        };
        if (!pq)
            dither();
        pl_custom_shader custom = {};
        custom.description = "16-bit float output";
        custom.input = custom.output = PL_SHADER_SIG_COLOR;
        custom.body = floatBody;
        if (!pl_shader_custom(sh, &custom))
        {
            pl_dispatch_abort(floatDispatch, &sh);
            return false;
        }
        if (pq)
            dither();
        pl_dispatch_params params = {};
        params.shader = &sh;
        params.target = output;
        return pl_dispatch_finish(floatDispatch, &params);
    }

    // How bright Windows shows SDR white in HDR mode, in nits; 0 if unknown.
    float SdrWhite()
    {
        if (!swapchain)
            return 0;
        QueryOutput();
        return outputSdrWhite;
    }

    float DisplayPeak()
    {
        if (!swapchain)
            return 0;
        QueryOutput();
        return outputPeak;
    }

    bool HdrActive()
    {
        if (!swapchain)
            return false;
        if (const int known = displayHdrState.load(); known >= 0)
            return known != 0;
        QueryOutput();
        return outputHdr;
    }

    void ApplyHdr10PlusPreference(pl_color_space& color) const
    {
        if (settings.useHdr10Plus)
            return;
        auto& hdr = color.hdr;
        hdr.scene_max[0] = hdr.scene_max[1] = hdr.scene_max[2] = hdr.scene_avg = 0;
        hdr.ootf = {};
    }

    HRESULT PresentNative(int64_t due, bool timed)
    {
        pl_frame target = {};
        target.num_planes = 1;
        target.planes[0].texture = nativeSwapchain.Target();
        target.planes[0].components = 4;
        for (int i = 0; i < 4; ++i)
            target.planes[0].component_mapping[i] = i;
        target.crop = {0, 0, float(target.planes[0].texture->params.w), float(target.planes[0].texture->params.h)};
        target.repr.sys = PL_COLOR_SYSTEM_RGB;
        target.repr.levels = PL_COLOR_LEVELS_FULL;
        target.repr.alpha = PL_ALPHA_INDEPENDENT;
        target.color = pl_color_space_hdr10;
        target.color.hdr = image.color.hdr;
        ApplyHdr10PlusPreference(target.color);
#ifdef PLACEBO_TEST_PRESENT_PIXELS
        if (presentColorProbe)
            presentColorProbe(target.color);
#endif
        LARGE_INTEGER begin = {}, end = {}, frequency = {};
        QueryPerformanceFrequency(&frequency);
        renderGpu.Begin(d3d->device, context.Get());
        QueryPerformanceCounter(&begin);
        lensShown = WindowLens();
        const bool rendered = Render(target, true, true, true, lensShown);
        QueryPerformanceCounter(&end);
        renderGpu.End(context.Get());
        if (!rendered)
            return E_FAIL;
        renderCpu.Add(GetTickCount64(), 1000. * (end.QuadPart - begin.QuadPart) / frequency.QuadPart);
        renderProbe.Record(GetTickCount64(), renderCpu.last);
        TraceRender(GetTickCount64());
        QueryPerformanceCounter(&begin);
        const HRESULT result = nativeSwapchain.Submit();
        QueryPerformanceCounter(&end);
        presentCpu.Add(GetTickCount64(), 1000. * (end.QuadPart - begin.QuadPart) / frequency.QuadPart);
        if (FAILED(result))
            return result;
        outputTextureFormat = 10;
        MeasurePresentation(due, timed);
        RepaintPending();
        return S_OK;
    }

    // After a render with user shaders: how the main scaler ran and which
    // shaders had no pass (their WHEN condition did not hold). A render that
    // drew no new frame (Smooth Motion reusing cached frames) keeps the last.
    void ObserveScaling(const int* hookIds, int users)
    {
        if (!users)
        {
            scaleKnown = false;
            return;
        }
        if (!scaleObserver.seen)
            return;
        const float fromW = std::abs(pl_rect_w(scaleObserver.from)), fromH = std::abs(pl_rect_h(scaleObserver.from));
        const float toW = std::abs(float(pl_rect_w(scaleObserver.to))),
                    toH = std::abs(float(pl_rect_h(scaleObserver.to)));
        // As libplacebo decides: shrinking in either direction is downscaling.
        const auto axis = [](float from, float to) { return to < from * (1 - 1e-6f) ? -1 : to > from * (1 + 1e-6f); };
        const int x = axis(fromW, toW), y = axis(fromH, toH);
        mainScale = x < 0 || y < 0 ? -1 : x || y ? 1 : 0;
        std::fill(std::begin(shaderIdle), std::end(shaderIdle), false);
        chromaByShader = false;
        const auto ranPass = [&](const std::string& name)
        {
            for (const auto& pass : passNames)
                if (pass.find(name) != std::string::npos)
                    return true;
            return false;
        };
        for (int n = 0; n < users; n++)
        {
            const auto traits = ShaderTraits(hookIds[n]);
            for (const auto& name : traits.chromaPasses)
                chromaByShader |= ranPass(name);
            const auto& names = traits.passes;
            // Without pass names it cannot be told apart; never call it idle.
            bool ran = names.empty();
            for (const auto& name : names)
                ran |= ranPass(name);
            shaderIdle[hookIds[n]] = !ran;
        }
        scaleKnown = true;
    }

    // Whether the main scaler shrinks the picture. User shaders may enlarge it
    // first; then the last observed direction counts.
    bool Downscales(const pl_frame& target) const
    {
        if (scaleKnown && mainScale)
            return mainScale < 0;
        float outW = std::abs(pl_rect_w(target.crop)), outH = std::abs(pl_rect_h(target.crop));
        if (rotation % 180)
            std::swap(outW, outH);
        return outW < std::abs(pl_rect_w(image.crop)) || outH < std::abs(pl_rect_h(image.crop));
    }

    // The picture without the user shaders, with a simple scaler and the same
    // colours (built-in hooks such as output gamma stay), while the shaders
    // it needs compile in the background. Its few small shaders hardly depend
    // on the size: compiled in place, once.
    bool DrawPlainly(const pl_frame& image,
                     const pl_frame& target,
                     const pl_render_params& full,
                     const pl_hook* const* kept,
                     int keptCount)
    {
        if (!simpleRenderer)
            simpleRenderer = pl_renderer_create(log, d3d->gpu);
        if (!simpleRenderer)
            return false;
        pl_render_params simple = full;
        simple.hooks = kept;
        simple.num_hooks = keptCount;
        simple.upscaler = simple.downscaler = &pl_filter_bilinear;
        simple.plane_upscaler = simple.plane_downscaler = &pl_filter_bilinear;
        simple.frame_mixer = nullptr;
        simple.deband_params = nullptr;
        simple.sigmoid_params = nullptr;
        simple.cone_params = nullptr;
        simple.antiringing_strength = 0;
        simple.error_diffusion = nullptr;
        simple.info_callback = nullptr;
        simple.info_priv = nullptr;
        simple.dynamic_constants = true;
        return pl_render_image(simpleRenderer, &image, &target, &simple);
    }

    // The anamorphic lens only counts in full screen; a window looks normal.
    float WindowLens() const
    {
        return settings.anamorphic > 1 && CoversDisplay(window) ? settings.anamorphic : 1.f;
    }

    // lens: the picture and everything over it is laid out for an output this
    // much wider and squeezed into the real one. The lens widens it again.
    bool Render(pl_frame& target,
                bool hdrOutput = false,
                bool nativeOutput = false,
                bool windowGeometry = true,
                float lens = 1.f)
    {
        // With the diagnostic log on, note the display once a second if it
        // changed (Windows HDR, bit depth, peak); nothing when it is off.
        if (TraceEnabled())
        {
            static thread_local ULONGLONG displayChecked = 0;
            if (const ULONGLONG now = GetTickCount64(); now - displayChecked >= 1000)
            {
                displayChecked = now;
                DXGI_OUTPUT_DESC1 display = {};
                OutputDesc(display);
            }
        }

        // Keep the decoded metadata for toggling during pause and for frames
        // held by Smooth Motion. Only the copies being rendered are filtered.
        struct RestoreHdr10Plus
        {
            pl_frame& image;
            pl_frame* mix;
            int count;
            pl_hdr_metadata main;
            pl_hdr_metadata frames[16];

            ~RestoreHdr10Plus()
            {
                if (count < 0)
                    return;
                image.color.hdr = main;
                for (int i = 0; i < count; ++i)
                    mix[i].color.hdr = frames[i];
            }
        } hdrMetadata{image, mixFrames, settings.useHdr10Plus ? -1 : mixCount, image.color.hdr, {}};

        if (!settings.useHdr10Plus)
        {
            ApplyHdr10PlusPreference(image.color);
            for (int i = 0; i < mixCount; ++i)
            {
                hdrMetadata.frames[i] = mixFrames[i].color.hdr;
                ApplyHdr10PlusPreference(mixFrames[i].color);
            }
        }
        const bool statistics = showStatistics.load();
        RenderProbe::Scope probe(renderProbe, statistics);
        // Without cropping a lens is of no use: scope films would stay small.
        // Analysed in a window too, so full screen starts with known bars.
        auto bars = settings.blackBars;
        if (lens > 1)
            bars.enabled = bars.crop = TRUE;
        auto analysisSettings = bars;
        const bool geometryUsesBars = bars.enabled || settings.imagePosition != 0 || settings.anamorphic > 1;
        analysisSettings.enabled = geometryUsesBars || statistics || GetTickCount64() < pictureWantedUntil.load();
        if (!geometryUsesBars)
            analysisSettings.keepSubtitles = FALSE;
        // Crop Black Bars fits the cropped picture like MPC-HC's default video
        // frame, touch window from inside. Any other frame the player chose
        // (touch window from outside, stretch, normal size, zoom, pan and scan)
        // is drawn exactly into its rectangle, without cropping, as other
        // renderers do. Its rectangle for the whole video tells the frame: the
        // inside fit of its own shape, or the whole window in the video's shape.
        bool playerFrame = false;
        const bool resizing = hostWindowW > 0 && ((targetPending && GetTickCount64() - targetChangedAt < 200) ||
                                                  target.planes[0].texture->params.w != hostWindowW ||
                                                  target.planes[0].texture->params.h != hostWindowH);
        if (windowGeometry && !IsRectEmpty(&targetRect) && resizing)
            playerFrame = lastPlayerFrame;
        else if (windowGeometry && !IsRectEmpty(&targetRect))
        {
            const float windowW = float(target.planes[0].texture->params.w),
                        windowH = float(target.planes[0].texture->params.h);
            const float playerW = float(targetRect.right - targetRect.left),
                        playerH = float(targetRect.bottom - targetRect.top);
            float videoAspect = description.aspectX > 0 && description.aspectY > 0
                                    ? float(description.aspectX) / float(description.aspectY)
                                    : float(description.width) / float(description.height);
            if (rotation % 180)
                videoAspect = 1.f / videoAspect;
            if (targetRect.left == 0 && targetRect.top == 0 && playerW == windowW && playerH == windowH)
                playerFrame = std::abs(windowW / windowH / videoAspect - 1.f) > .01f;
            else
            {
                // MPC-HC rounds its rectangle to whole pixels.
                const bool wider = windowW / windowH > playerW / playerH;
                const float insideW = wider ? windowH * playerW / playerH : windowW,
                            insideH = wider ? windowH : windowW * playerH / playerW;
                playerFrame = std::abs(playerW - insideW) > 2.f || std::abs(playerH - insideH) > 2.f;
            }
            lastPlayerFrame = playerFrame;
        }
        const bool cropWanted = bars.enabled && bars.crop && !playerFrame;
        if (windowGeometry)
            cropSuspended = bars.enabled && bars.crop && playerFrame;
        // Keep the movie geometry stable while the original subtitle bar is composited.
        const bool relocateSubtitles = (settings.imagePosition || cropWanted) && bars.keepSubtitles && rotation == 0;
        pl_frame originalImage = image;
        // The host's source rectangle may trim blank rows from the decoded
        // frame. The caption bar still needs the original bottom padding.
        originalImage.crop.y0 = 0;
        originalImage.crop.y1 = float(description.height);
        blackBars.Analyze(d3d, context.Get(), image, description.width, description.height, analysisSettings, &probe);
        if (image.field != PL_FIELD_NONE && image.next && fieldNext != fieldCurrent)
            fieldOrder.Analyze(
                d3d, context.Get(), image, *image.next, fieldCurrent, fieldNext, description.width, description.height);
        const RECT contentBounds = blackBars.failed
                                       ? RECT{0, 0, description.width, description.height}
                                       : blackBars.detector.ContentBounds(description.width, description.height);
        const RECT visibleBounds = blackBars.failed ? RECT{0, 0, description.width, description.height}
                                                    : blackBars.detector.Bounds(description.width, description.height);
        const RECT pictureBounds = contentBounds;
        probe.Next(RenderProbe::Setup);
        const bool autoZoom = cropWanted && !blackBars.failed;
        // Text in a bar is shown over the cropped picture. Without that (a
        // rotated picture) protected subtitles keep the bars.
        bool cropBars = autoZoom && blackBars.detector.measured && (relocateSubtitles || !bars.keepSubtitles);

        // Apply only temporary crops: stored frames and decoder references keep
        // their original geometry. Every temporal sample uses identical bounds.
        struct RestoreCrops
        {
            pl_frame& image;
            pl_frame* mix;
            pl_rect2df main;
            pl_rect2df saved[16];
            pl_rotation rotation;
            pl_rotation rotations[16];
            int count;

            RestoreCrops(pl_frame& i, pl_frame* m, int n)
                : image(i), mix(m), main(i.crop), rotation(i.rotation), count(n)
            {
                for (int k = 0; k < n; k++)
                {
                    saved[k] = m[k].crop;
                    rotations[k] = m[k].rotation;
                }
            }

            ~RestoreCrops()
            {
                image.crop = main;
                image.rotation = rotation;
                for (int k = 0; k < count; k++)
                {
                    mix[k].crop = saved[k];
                    mix[k].rotation = rotations[k];
                }
            }
        } restore(image, mixFrames, mixCount);

        if (cropBars)
        {
            const RECT r = pictureBounds;
            auto crop = [&](pl_frame& f)
            {
                f.crop.x0 = std::max(f.crop.x0, float(r.left));
                f.crop.y0 = std::max(f.crop.y0, float(r.top));
                f.crop.x1 = std::min(f.crop.x1, float(r.right));
                f.crop.y1 = std::min(f.crop.y1, float(r.bottom));
            };
            if (r.left < image.crop.x1 && r.right > image.crop.x0 && r.top < image.crop.y1 && r.bottom > image.crop.y0)
            {
                crop(image);
                for (int i = 0; i < mixCount; i++)
                    crop(mixFrames[i]);
            }
            else
                cropBars = false;
        }
        // A float output has no levels; the driver applies its own range.
        if (settings.outputLevels && target.planes[0].texture->params.format->type != PL_FMT_FLOAT)
            target.repr.levels = settings.outputLevels == 1 ? PL_COLOR_LEVELS_FULL : PL_COLOR_LEVELS_LIMITED;
        // With the default premultiplied alpha libplacebo adds the black offset
        // of 16 to transparent parts of the subtitle layer too, which raised
        // the whole picture (issue 121).
        if (target.repr.levels == PL_COLOR_LEVELS_LIMITED)
            target.repr.alpha = PL_ALPHA_INDEPENDENT;
        if (settings.displayDepth)
        {
            const auto fmt = target.planes[0].texture->params.format;
            const int depth = fmt->type == PL_FMT_FLOAT ? settings.displayDepth
                                                        : std::min(settings.displayDepth, fmt->component_depth[0]);
            target.repr.bits.sample_depth = target.repr.bits.color_depth = depth;
            target.repr.bits.bit_shift = 0;
        }
        outputLevels = target.repr.levels == PL_COLOR_LEVELS_LIMITED ? 2 : 1;
        outputDitherDepth = target.repr.bits.color_depth ? target.repr.bits.color_depth
                            : target.planes[0].texture->params.format->type == PL_FMT_UNORM
                                ? target.planes[0].texture->params.format->component_depth[0]
                                : 0;
        if (!hdrOutput && colors)
        {
            target.icc = colors->icc;
            target.lut = colors->lut;
            target.lut_type = PL_LUT_NATIVE;
        }
        // Windows HDR output: its own LUT on the final PQ BT.2020 signal, like
        // mpv's --target-lut. A 16-bit output renders that signal first too.
        if (hdrOutput && colors && colors->hdrLut)
        {
            target.lut = colors->hdrLut;
            target.lut_type = PL_LUT_NATIVE;
        }
        if (windowGeometry && !IsRectEmpty(&targetRect))
            target.crop = {static_cast<float>(targetRect.left),
                           static_cast<float>(targetRect.top),
                           static_cast<float>(targetRect.right),
                           static_cast<float>(targetRect.bottom)};
        const float originalAspect = description.aspectX > 0 && description.aspectY > 0
                                         ? static_cast<float>(description.aspectX) / description.aspectY
                                         : static_cast<float>(description.width) / description.height;
        // The aspect ratio belongs to the visible picture (the crop before the
        // bars), not to the decoded frame: wider decoder rows only pad it.
        float aspect = cropBars
                           ? originalAspect * ((image.crop.x1 - image.crop.x0) / (restore.main.x1 - restore.main.x0)) /
                                 ((image.crop.y1 - image.crop.y0) / (restore.main.y1 - restore.main.y0))
                           : originalAspect;
        // With automatic crop the renderer chooses the frame, but an aspect ratio
        // the player set (an override in MPC-HC or MPC-BE) still applies: its
        // rectangle then has another shape than the video. A player that only
        // reports the whole window sets no aspect ratio.
        if (autoZoom && windowGeometry && !IsRectEmpty(&targetRect))
        {
            const auto* texture = target.planes[0].texture;
            const bool wholeWindow = texture && targetRect.left == 0 && targetRect.top == 0 &&
                                     targetRect.right == texture->params.w && targetRect.bottom == texture->params.h;
            const float playerAspect =
                float(targetRect.right - targetRect.left) / float(targetRect.bottom - targetRect.top);
            if (!wholeWindow)
                aspect *= (rotation % 180 ? 1.f / playerAspect : playerAspect) / originalAspect;
        }
        if (rotation % 180)
            aspect = 1.f / aspect;
        aspect /= lens;
        // With automatic crop, fit the active image into the complete output;
        // the player's old destination can still include encoded letterboxing.
        if (autoZoom)
            target.crop = {0, 0, float(target.planes[0].texture->params.w), float(target.planes[0].texture->params.h)};
        float width = target.crop.x1 - target.crop.x0, height = target.crop.y1 - target.crop.y0;
        const bool mayFill = autoZoom && (relocateSubtitles || !blackBars.detector.subtitleProtection);
        const bool fill = mayFill && bars.zoom == 1;
        // MPC-HC and MPC-BE compute the video rectangle themselves, with the
        // aspect ratio, an override, stretching and zoom, like for MPC Video
        // Renderer, also for a turned picture (issue 113); draw exactly into
        // it. The renderer fits the picture itself only when it decides the
        // frame: automatic crop, or no rectangle from the player. libplacebo clips a zoomed rectangle
        // that reaches past the window.
        const bool playerRectangle = windowGeometry && !IsRectEmpty(&targetRect) && !autoZoom;
        if (playerRectangle)
        {
            const float centre = float(target.planes[0].texture->params.w) * .5f;
            target.crop.x0 = centre + (target.crop.x0 - centre) / lens;
            target.crop.x1 = centre + (target.crop.x1 - centre) / lens;
        }
        else if ((width / height > aspect) != fill)
        {
            float pad = (width - height * aspect) * .5f;
            target.crop.x0 += pad;
            target.crop.x1 -= pad;
        }
        else
        {
            float pad = (height - width / aspect) * .5f;
            target.crop.y0 += pad;
            target.crop.y1 -= pad;
        }
        if (mayFill && bars.zoom == 2)
        {
            const auto edge = [&](bool cropped, int size, int probe, float shown)
            { return cropBars && cropped ? 2.f * BlackBarDetector::SafetyMargin(size, probe) / shown : 0.f; };
            float edgeX = edge(contentBounds.left > 0 || contentBounds.right < description.width,
                               description.width,
                               BlackBarAnalysis::MaxWidth,
                               image.crop.x1 - image.crop.x0);
            float edgeY = edge(contentBounds.top > 0 || contentBounds.bottom < description.height,
                               description.height,
                               BlackBarAnalysis::MaxHeight,
                               image.crop.y1 - image.crop.y0);
            if (rotation % 180)
                std::swap(edgeX, edgeY);
            const float w = target.crop.x1 - target.crop.x0, h = target.crop.y1 - target.crop.y0;
            const float grow = (SmallBarsZoom(w, h, width, height, edgeX, edgeY) - 1.f) * .5f;
            target.crop.x0 -= w * grow;
            target.crop.x1 += w * grow;
            target.crop.y0 -= h * grow;
            target.crop.y1 += h * grow;
        }
        if (windowGeometry && TraceEnabled())
        {
            char line[320];
            snprintf(line,
                     sizeof(line),
                     "Geometry output %dx%d player %ld,%ld,%ld,%ld crop=%d playerFrame=%d content %.0f,%.0f,%.0f,%.0f "
                     "-> %.0f,%.0f,%.0f,%.0f lens %.3f",
                     target.planes[0].texture->params.w,
                     target.planes[0].texture->params.h,
                     targetRect.left,
                     targetRect.top,
                     targetRect.right,
                     targetRect.bottom,
                     autoZoom,
                     playerFrame,
                     image.crop.x0,
                     image.crop.y0,
                     image.crop.x1,
                     image.crop.y1,
                     target.crop.x0,
                     target.crop.y0,
                     target.crop.x1,
                     target.crop.y1,
                     lens);
            if (tracedGeometry != line)
            {
                tracedGeometry = line;
                Trace("%s", line);
            }
        }

        if (settings.imagePosition)
            AlignImageVertically(target.crop,
                                 image.crop,
                                 pictureBounds,
                                 rotation,
                                 settings.imagePosition,
                                 float(target.planes[0].texture->params.h));
        if (windowGeometry)
        {
            const auto& output = target.planes[0].texture->params;
            std::lock_guard guard(shownLock);
            shown = {image.crop, target.crop, output.w, output.h, rotation, flip};
        }
        pl_rect2df sourceBars[2] = {}, destinationBars[2] = {};
        int subtitleBarCount = 0;
        if (relocateSubtitles && blackBars.detector.subtitleProtection)
            for (bool top : {true, false})
            {
                const bool textInBar =
                    top ? visibleBounds.top < contentBounds.top : visibleBounds.bottom > contentBounds.bottom;
                if (textInBar && HiddenSubtitleBar(originalImage.crop,
                                                   image.crop,
                                                   target.crop,
                                                   contentBounds,
                                                   float(target.planes[0].texture->params.h),
                                                   sourceBars[subtitleBarCount],
                                                   destinationBars[subtitleBarCount],
                                                   top))
                    ++subtitleBarCount;
            }
        const bool drawSubtitleBar = subtitleBarCount != 0;
        // Preprocessing can replace the source texture. Keep the crop in the
        // decoded coordinates used by the detector.
        const auto statisticsSource = image.crop;

        struct RestoreProcessed
        {
            pl_frame& image;
            pl_frame* mix;
            pl_frame original;
            std::vector<pl_frame> originals;
            bool active = false;

            ~RestoreProcessed()
            {
                if (active)
                {
                    image = original;
                    std::copy(originals.begin(), originals.end(), mix);
                }
            }
        } processed{image, mixFrames, image};

        statisticsField = image.field;
        // The switches only take effect when the NVIDIA app has the feature on;
        // otherwise the driver would just scale plainly instead of libplacebo.
        const bool rtxUpscale =
            settings.rtxSuperResolution && nvidiaApp.SuperResolution() != NvidiaAppSettings::State::Off;
        // RTX Video HDR: an SDR source on HDR output becomes HDR10 in the driver.
        const bool rtxHdr = settings.rtxHdr && nvidiaApp.TrueHdr() != NvidiaAppSettings::State::Off && hdrOutput &&
                            !pl_color_space_is_hdr(&image.color);
        // The user shaders ready for this frame, in chain order.
        userShaderMessage.clear();
        int readyIds[ShaderCount] = {};
        int readyCount = 0;
        for (int id : ShaderChainOrder(settings.userShaders, settings.shaderAutoOrder))
        {
            // A custom shader whose file was deleted simply drops out.
            if (!settings.userShaders.shaders[id].enabled || !ShaderListed(id))
            {
                pl_mpv_user_shader_destroy(&userHooks[id]);
                userCached[id] = {};
                userFailed[id] = false;
                continue;
            }
            if (PrepareUserShader(id))
                readyIds[readyCount++] = id;
            else
                userShaderMessage = std::wstring(L"shader failed: ") + ShaderCatalog[id].label;
        }
        // Shaders that work only before scaling go into RTX's conversion pass:
        // the driver returns a scaled RGB picture, on which LUMA, CHROMA and
        // NATIVE hooks never run (issue #51). The order holds, since
        // libplacebo runs hooks by stage. A shader that also hooks after
        // scaling stays in the main pass.
        const pl_hook* rtxHooks[ShaderCount + 1] = {};
        int rtxHookIds[ShaderCount] = {};
        int rtxHookCount = 0;
        uint64_t rtxHookKey = 0;
        constexpr unsigned beforeScaling = PL_HOOK_SIGMOID - 1;
        for (int n = 0; n < readyCount; ++n)
        {
            const int id = readyIds[n];
            const unsigned stages = userHooks[id]->stages;
            if (!stages || (stages & ~beforeScaling))
                continue;
            rtxHooks[rtxHookCount] = userHooks[id];
            rtxHookIds[rtxHookCount++] = id;
            // The parameter values live in the hook: a new value parses a new one.
            auto mixKey = [&](uint64_t v) { rtxHookKey = (rtxHookKey ^ v) * 0x100000001b3ULL; };
            if (!rtxHookKey)
                rtxHookKey = 0xcbf29ce484222325ULL;
            mixKey(uint64_t(id));
            mixKey(uint64_t(reinterpret_cast<uintptr_t>(userHooks[id])));
            mixKey(userCached[id].overrides);
            for (float v : userCached[id].values)
                mixKey(std::bit_cast<uint32_t>(v));
            mixKey(std::bit_cast<uint32_t>(userAntiring[id]));
        }
        const auto* host = hostBypassed || hostFailed ? nullptr : hostHook;
        const bool earlyHost = host && !(host->stages & ~beforeScaling);
        if (earlyHost)
        {
            rtxHooks[rtxHookCount] = host;
            rtxHookKey = (rtxHookKey ^ host->signature) * 0x100000001b3ULL;
        }
        bool rtxShaders = false;
        // A shader of this picture is still compiling in the background.
        bool compiling = false;
        // Drawn with the user shaders that are ready; the others still compile.
        bool partial = false;
        std::vector<std::shared_ptr<RtxScaling::Frame>> rtxFrames;
        rtxUpscaled = rtxDirect = false;
        options->params.disable_linear_scaling = !settings.linearDownscaling && Downscales(target);
        probe.Next(RenderProbe::Rtx);
        if (rtxUpscale || rtxHdr)
        {
            int outW = int(std::lround(target.crop.x1 - target.crop.x0));
            int outH = int(std::lround(target.crop.y1 - target.crop.y0));
            // The largest picture: the whole target. A crop that follows black
            // bars or a zoom then only moves the driver's rectangles.
            int targetW = target.planes[0].texture ? target.planes[0].texture->params.w : outW;
            int targetH = target.planes[0].texture ? target.planes[0].texture->params.h : outH;
            // A player zoom can make the rectangle larger than the window; the
            // driver need not produce more than twice the window.
            outW = std::min(outW, 2 * targetW);
            outH = std::min(outH, 2 * targetH);
            if (rotation % 180)
            {
                std::swap(outW, outH);
                std::swap(targetW, targetH);
            }
            auto current = rtx.Get(d3d,
                                   context.Get(),
                                   image,
                                   rtxKey,
                                   outW,
                                   outH,
                                   options->params,
                                   rtxUpscale,
                                   rtxHdr,
                                   &restore.main,
                                   targetW,
                                   targetH,
                                   NativePicture(image),
                                   rtxHooks,
                                   rtxHookCount + earlyHost,
                                   rtxHookKey,
                                   true);
            bool ready = bool(current);
            if (current)
                rtxFrames.push_back(std::move(current));
            for (int i = 0; ready && mixing && i < mixCount; ++i)
            {
                auto mixed = rtx.Get(d3d,
                                     context.Get(),
                                     mixFrames[i],
                                     mixSignatures[i],
                                     outW,
                                     outH,
                                     options->params,
                                     rtxUpscale,
                                     rtxHdr,
                                     &restore.saved[i],
                                     targetW,
                                     targetH,
                                     NativePicture(mixFrames[i]),
                                     rtxHooks,
                                     rtxHookCount + earlyHost,
                                     rtxHookKey,
                                     true);
                ready = bool(mixed);
                if (mixed)
                    rtxFrames.push_back(std::move(mixed));
            }
            if (rtx.TakeCompiling())
                compiling = true;
            // A shader that broke the conversion pass is bypassed from now on.
            if (rtx.TakeHooksFailed())
            {
                if (earlyHost)
                    hostFailed = true;
                else
                    for (int n = 0; n < rtxHookCount; n++)
                        userFailed[rtxHookIds[n]] = true;
                userShaderMessage = L"custom shaders bypassed after a render error";
                rtxHookCount = 0;
            }
            const auto converterErrors = rtx.ConverterErrors();
            for (int i = 0; i < converterErrors.num_disabled_hooks; i++)
                for (int n = 0; n < rtxHookCount; n++)
                    if (rtxHooks[n]->signature == converterErrors.disabled_hooks[i])
                        userShaderMessage = std::wstring(L"shader failed: ") + ShaderCatalog[rtxHookIds[n]].label;
            if (ready)
            {
                processed.active = true;
                rtxShaders = rtxHookCount > 0;
                rtxUpscaled = rtx.Upscaling();
                rtxDirect = rtx.DecoderPicture();
                processed.originals.assign(mixFrames, mixFrames + mixCount);
                image = rtxFrames[0]->image;
                if (mixing)
                    for (int i = 0; i < mixCount; ++i)
                        mixFrames[i] = rtxFrames[i + 1]->image;
                // The driver maps to the brightness set in the NVIDIA app; treat
                // its output as mastered for this display so it is not tone mapped.
                auto display = [&](pl_frame& frame)
                {
                    if (!pl_color_space_is_hdr(&frame.color) || !rtxHdr)
                        return;
                    frame.color.hdr = {};
                    frame.color.hdr.max_luma = target.color.hdr.max_luma > 0 ? target.color.hdr.max_luma : 1000;
                    frame.color.hdr.min_luma = target.color.hdr.min_luma;
                };
                display(image);
                for (int i = 0; mixing && i < mixCount; ++i)
                    display(mixFrames[i]);
                // RTX delivers whole pixels of the rounded size. Put the picture
                // on whole pixels of that size, so libplacebo shows it 1:1
                // instead of resampling it by a fraction of a pixel.
                auto snap = [](float& a, float& b)
                {
                    const bool reversed = b < a;
                    const float low = std::min(a, b), size = std::round(std::abs(b - a));
                    const float start = std::round(low);
                    a = reversed ? start + size : start;
                    b = reversed ? start : start + size;
                };
                snap(target.crop.x0, target.crop.x1);
                snap(target.crop.y0, target.crop.y1);
            }
        }
        // Apply after preprocessing, to the main image and every temporal sample.
        probe.Next(RenderProbe::Hooks);
        // MPC-HC's SetFlip convention mirrors the source horizontally.
        auto transform = [&](pl_frame& frame)
        {
            frame.rotation = static_cast<pl_rotation>(rotation / 90);
            if (flip)
                std::swap(frame.crop.x0, frame.crop.x1);
        };
        transform(image);
        for (int i = 0; i < mixCount; ++i)
            transform(mixFrames[i]);
        pl_color_adjustment adjustment = pl_color_adjustment_neutral;
        if (settings.colorAdjustment)
        {
            adjustment.saturation = settings.saturation;
            adjustment.contrast = settings.contrast;
            adjustment.brightness = settings.brightness;
            adjustment.gamma = settings.gamma;
            adjustment.hue = settings.hue;
            adjustment.temperature = settings.temperature;
        }
        if (procAmp)
        {
            adjustment.brightness += procAmp->brightness;
            adjustment.contrast *= procAmp->contrast;
            adjustment.hue += procAmp->hue;
            adjustment.saturation *= procAmp->saturation;
        }
        // SDR gamma processing: the picture is decoded as gamma 2.2 after
        // this power on its signal, so its light follows the chosen gamma.
        if (sdrGammaCurve)
            adjustment.gamma *= 220.f / float(sdrGammaCurve);
        pl_render_params params = options->params;
        // Sizes and parameters as runtime values, not compile-time constants:
        // a new window or video area size (full screen, player panels, window
        // resize) then mostly needs no shader recompile, which took 0.3-1.2 s
        // per new size and dropped frames (issue #49). A polar (EWA) scaler
        // still compiles once per scaling ratio step (its shared memory is
        // sized by the ratio), into the disk cache. Measured GPU cost: none.
        params.dynamic_constants = true;
        // Hand each finished render step to the GPU (madVR: flush after
        // intermediate render steps). One frame as one long submission keeps
        // the desktop compositor off a GPU that cannot interrupt it finely
        // (integrated AMD), and a window misses refreshes.
        // With user shaders, also note the passes of each frame (statistics).
        flushContext = context.Get();
        passNames.clear();
        params.info_callback = [](void* priv, const pl_render_info* info)
        {
            auto* self = static_cast<State*>(priv);
            self->flushContext->Flush();
            if (self->collectPasses && info->stage == PL_RENDER_STAGE_FRAME && info->pass && info->pass->shader &&
                info->pass->shader->description)
                self->passNames.emplace_back(info->pass->shader->description);
        };
        params.info_priv = this;
        params.color_adjustment = settings.colorAdjustment || sdrGammaCurve || procAmp ? &adjustment : nullptr;
        // Default preserves the established output-calibration stage. Manual
        // LUT types use libplacebo's actual color-mapping LUT semantics.
        if (!hdrOutput && colors && colors->lut && settings.extras.values[14] >= 0)
        {
            params.lut = colors->lut;
            params.lut_type = static_cast<pl_lut_type>(static_cast<int>(settings.extras.values[14]));
            target.lut = nullptr;
        }
        sharpenState = 0;
        if (settings.adaptiveSharpen && settings.sharpenStrength > 0)
        {
            // Upstream filter expects bounded non-linear RGB. Do not apply it
            // to linear scRGB/float output, where valid HDR values exceed 1.
            const bool supported =
                target.color.transfer != PL_COLOR_TRC_LINEAR && target.color.transfer != PL_COLOR_TRC_UNKNOWN &&
                (!pl_color_transfer_is_hdr(target.color.transfer) || target.color.transfer == PL_COLOR_TRC_PQ);
            if (supported)
            {
                if (!PrepareSharpen())
                    return false;
                params.hooks = &sharpenHook;
                params.num_hooks = 1;
                sharpenState = 1;
            }
            else
                sharpenState = 2;
        }

        const pl_hook* hooks[ShaderCount + 7] = {};
        int hookIds[ShaderCount] = {};
        int users = 0, count = 0;
        if (params.num_hooks)
            hooks[count++] = sharpenHook;
        tonalHook.settings = settings.tonal;
        if (ActiveTonal(settings.tonal) && pl_color_space_is_hdr(&image.color))
            hooks[count++] = &tonalHook.hook;
        // A target LUT is applied before output hooks and already describes
        // the display.
        if (outputGamma != 1 && !target.lut)
            hooks[count++] = outputGammaHook.Prepare(outputGamma, target.repr);
        const pl_hook* analysisHooks[2] = {};
        int analysisCount = 0;
        if (settings.imageAnalysis)
        {
            // Include geometry so resizing/cropping a paused frame refreshes
            // its sample without repeatedly analysing the same image.
            uint64_t sampleKey = rtxKey;
            for (int v : {target.planes[0].texture->params.w,
                          target.planes[0].texture->params.h,
                          int(target.crop.x0),
                          int(target.crop.y0),
                          int(target.crop.x1),
                          int(target.crop.y1),
                          rotation,
                          int(flip)})
                sampleKey = (sampleKey ^ uint64_t(v)) * 0x100000001b3ULL;
            imageAnalysis.Begin(d3d, context.Get(), window, sampleKey, mixing && settings.smoothMotion && mixCount > 1);
            analysisHooks[analysisCount++] = imageAnalysis.Observer();
            if (const auto* ramp = imageAnalysis.Ramp(target.color, target.repr))
                analysisHooks[analysisCount++] = ramp;
        }
        const int builtins = count;
        for (int n = 0; n < readyCount; n++)
        {
            const int id = readyIds[n];
            // Ran in RTX's conversion pass already, or broke it.
            if (userFailed[id] || (rtxShaders && std::count(rtxHookIds, rtxHookIds + rtxHookCount, id)))
                continue;
            hooks[count++] = userHooks[id];
            hookIds[users++] = id;
            // SSimDownscaler is tuned for gamma light (mpv: linear-downscaling=no);
            // in linear light it overshoots into ringing.
            const float source = pl_rect_w(image.crop) * pl_rect_h(image.crop),
                        output = pl_rect_w(target.crop) * pl_rect_h(target.crop);
            if (IsSsimDownscaler(ShaderCatalog[id].file) && std::abs(output) < std::abs(source))
                params.disable_linear_scaling = true;
        }
        // libplacebo turns off a shader that does not compile on this GPU.
        const auto renderErrors = pl_renderer_get_errors(renderer);
        for (int i = 0; i < renderErrors.num_disabled_hooks; i++)
            for (int n = 0; n < users; n++)
                if (userHooks[hookIds[n]]->signature == renderErrors.disabled_hooks[i])
                    userShaderMessage = std::wstring(L"shader failed: ") + ShaderCatalog[hookIds[n]].label;
        const int hostIndex = count;
        bool mainHost = host && !hostFailed && !(earlyHost && processed.active);
        if (mainHost)
            hooks[count++] = host;
        collectPasses = users > 0;
        scaleObserver.seen = false;
        if (users)
        {
            if (!scaleObserver.hook.hook)
            {
                scaleObserver.hook.stages = PL_HOOK_RGB;
                scaleObserver.hook.input = PL_HOOK_SIG_NONE;
                scaleObserver.hook.signature = 0x5343414c454f4253ULL;
                scaleObserver.hook.priv = &scaleObserver;
                scaleObserver.hook.hook = [](void* priv, const pl_hook_params* p)
                {
                    auto* observer = static_cast<ScaleObserver*>(priv);
                    observer->from = p->rect;
                    observer->to = p->dst_rect;
                    observer->seen = true;
                    return pl_hook_res{}; // Observation only.
                };
            }
            hooks[count++] = &scaleObserver.hook;
        }
        // Observe after user filters; inject the test ramp last, immediately
        // before libplacebo's output dithering and target overlays.
        for (int i = 0; i < analysisCount; ++i)
            hooks[count++] = analysisHooks[i];
        params.hooks = hooks;
        params.num_hooks = count;
        // Kept in the plain picture: everything but the user shaders.
        const pl_hook* plainHooks[8] = {};
        int plainCount = 0;
        for (int i = 0; i < builtins; i++)
            plainHooks[plainCount++] = hooks[i];
        for (int i = 0; i < analysisCount; ++i)
            plainHooks[plainCount++] = analysisHooks[i];
        auto timedDraw = [&](auto&& draw)
        {
            // A render that compiles a shader stops playback; say which.
            const uint64_t begin = GetTickCount64();
            const size_t cached = pl_cache_size(shaderCache.Handle());
            const bool drawn = draw();
            const uint64_t took = GetTickCount64() - begin;
            if (took > 500)
            {
                std::string names;
                for (int n = 0; n < users; n++)
                    names += std::string(n ? ", " : "") + ShaderCatalog[hookIds[n]].file;
                Trace("Slow render %llu ms, shader cache %zu -> %zu bytes, shaders: %s",
                      took,
                      cached,
                      pl_cache_size(shaderCache.Handle()),
                      names.empty() ? "none" : names.c_str());
            }
            return drawn;
        };
        auto renderWithRecovery = [&](auto&& draw)
        {
            if (compiling)
                return true; // The plain picture follows.
            uint64_t hookKey = 0;
            for (int i = 0; i < params.num_hooks; i++)
                hookKey = (hookKey ^ params.hooks[i]->signature) * 0x100000001b3ULL;
            // While some user shaders compile, the ready ones run already.
            auto drawPart = [&]()
            {
                if (!users)
                    return false;
                bool optional[ShaderCount + 7] = {};
                for (int n = 0; n < users; n++)
                    optional[builtins + n] = true;
                const pl_hook* const* full = params.hooks;
                const int fullCount = params.num_hooks;
                auto drawWith = [&](const pl_hook* const* list, int listCount)
                {
                    params.hooks = list;
                    params.num_hooks = listCount;
                    const bool ok = draw();
                    params.hooks = full;
                    params.num_hooks = fullCount;
                    return ok;
                };
                std::vector<const pl_hook*> part;
                if (!compileGate.Part(d3d->gpu, renderer, full, fullCount, optional, drawWith, part))
                    return false;
                BackgroundCompile::Render render(d3d->gpu, renderer);
                const bool drawn = timedDraw([&]() { return drawWith(part.data(), int(part.size())); });
                if (render.Incomplete() || !drawn)
                {
                    compileGate.Recheck();
                    return false;
                }
                return partial = true;
            };
            if (!compileGate.Ready(d3d->gpu, renderer, hookKey, draw))
            {
                compiling = !drawPart();
                return true;
            }
            bool drawn, incomplete;
            {
                BackgroundCompile::Render render(d3d->gpu, renderer);
                drawn = timedDraw(draw);
                incomplete = render.Incomplete();
            }
            if (incomplete)
            {
                compileGate.Wait(d3d->gpu, renderer, hookKey, draw);
                compiling = !drawPart();
                return true;
            }
            if (drawn)
                return true;
            if (mainHost)
            {
                mainHost = false;
                hostFailed = true;
                // Drop it from the list; the observer and analysis hooks move up.
                std::copy(hooks + hostIndex + 1, hooks + params.num_hooks, hooks + hostIndex);
                --params.num_hooks;
                pl_renderer_flush_cache(renderer);
                if (draw())
                    return true;
            }
            if (!users)
                return false;
            for (int n = 0; n < users; n++)
                userFailed[hookIds[n]] = true;
            userShaderMessage = L"custom shaders bypassed after a render error";
            for (int i = 0; i < analysisCount; ++i)
                hooks[builtins + i] = analysisHooks[i];
            params.hooks = hooks;
            params.num_hooks = builtins + analysisCount;
            pl_renderer_flush_cache(renderer);
            return draw();
        };
        // For Ctrl+J and the repaint while paused: which shaders are not in the picture yet.
        auto notePreparing = [&]()
        {
            drawnPlainly = compiling || partial;
            for (auto& preparing : shaderPreparing)
                preparing = compiling;
            for (int n = 0; partial && n < users; n++)
                shaderPreparing[hookIds[n]] = compileGate.LeftOut(userHooks[hookIds[n]]->signature);
        };
        pl_color_map_params dynamicMap =
            params.color_map_params ? *params.color_map_params : pl_color_map_default_params;
        if (!settings.useHdr10Plus && dynamicMap.metadata == PL_HDR_METADATA_HDR10PLUS)
        {
            dynamicMap.metadata = PL_HDR_METADATA_HDR10;
            params.color_map_params = &dynamicMap;
        }
        // The menu stores Auto (Metadata) as "any"; only a specific type is explicit.
        const char* metadataChoice = settings.colorMapping.values[MappingIndex("tone_map_metadata")];
        const bool explicitMetadata = metadataChoice[0] != 0 && strcmp(metadataChoice, "any") != 0;
        if (image.repr.dovi && !explicitMetadata)
        {
            const bool authoredBrightness = pl_hdr_metadata_contains(&image.color.hdr, PL_HDR_METADATA_CIE_Y);
            dynamicMap.metadata = authoredBrightness ? PL_HDR_METADATA_CIE_Y : PL_HDR_METADATA_ANY;
            if (authoredBrightness)
                params.peak_detect_params = nullptr;
            params.color_map_params = &dynamicMap;
        }
        else if (!explicitMetadata && pl_hdr_metadata_contains(&image.color.hdr, PL_HDR_METADATA_HDR10PLUS))
        {
            // Prefer authored scene metadata to libplacebo's measured peak.
            dynamicMap.metadata = PL_HDR_METADATA_HDR10PLUS;
            if (settings.toneMapping == "auto" && HasStudioToneCurve(image.color.hdr))
                dynamicMap.tone_mapping_function = &pl_tone_map_st2094_40;
            params.color_map_params = &dynamicMap;
        }
        // HDR to SDR keeps the film's light down to black. libplacebo would pull
        // the shadows down to map the mastering display's black (often 0.005
        // nits) to the display's (issue #129).
        if (!hdrOutput && !pl_color_space_is_hdr(&target.color))
        {
            const auto ignoreFilmBlack = [](pl_frame& frame)
            {
                if (pl_color_space_is_hdr(&frame.color))
                    frame.color.hdr.min_luma = 0;
            };
            ignoreFilmBlack(image);
            for (int i = 0; i < mixCount; ++i)
                ignoreFilmBlack(mixFrames[i]);
        }
        if (hdrOutput && settings.hdrMode == 1)
        {
            // Preserve source luminance/gamut for the HDR display. Decoder DV
            // reshaping and required transfer/format conversion remain active.
            if (!nativeOutput)
                target.color.primaries = image.color.primaries;
            target.color.hdr = image.color.hdr;
            // HLG states no peak; without one it was shown for 10000 nits.
            if (image.color.transfer == PL_COLOR_TRC_HLG && !(target.color.hdr.max_luma > 0))
                target.color.hdr.max_luma = PL_COLOR_HLG_PEAK;
            dynamicMap.tone_mapping_function = &pl_tone_map_clip;
            dynamicMap.gamut_mapping = &pl_gamut_map_clip;
            dynamicMap.contrast_recovery = 0;
            dynamicMap.inverse_tone_mapping = false;
            dynamicMap.show_clipping = false;
            params.color_map_params = &dynamicMap;
            params.peak_detect_params = nullptr;
        }
        actualTone = dynamicMap.tone_mapping_function ? dynamicMap.tone_mapping_function->name : "n/a";
        actualTarget = target.color.hdr.max_luma;
        pl_overlay overlays[4] = {};
        pl_overlay_part parts[4] = {};
        auto& overlayInfo = overlays[0];
        auto& part = parts[0];

        // Subtitles, statistics and messages are laid out on the wider view and
        // squeezed like the picture, so the lens shows them undistorted.
        const float viewW = std::round(float(target.planes[0].texture->params.w) * lens),
                    viewH = float(target.planes[0].texture->params.h);
        const float squeezed = float(target.planes[0].texture->params.w) / viewW;
        const auto squeeze = [squeezed](pl_overlay_part& drawn)
        {
            drawn.dst.x0 *= squeezed;
            drawn.dst.x1 *= squeezed;
        };
        probe.Next(RenderProbe::PlayerOverlay);
        if (painter)
        {
            const int w = int(viewW), h = int(viewH);
            RECT video = {static_cast<LONG>(target.crop.x0 * lens),
                          static_cast<LONG>(target.crop.y0),
                          static_cast<LONG>(target.crop.x1 * lens),
                          static_cast<LONG>(target.crop.y1)};
            if (autoZoom || settings.imagePosition || lens > 1)
            {
                video.left = std::max<LONG>(0, video.left);
                video.top = std::max<LONG>(0, video.top);
                video.right = std::min<LONG>(w, video.right);
                video.bottom = std::min<LONG>(h, video.bottom);
            }
            if (FAILED(PaintOverlay(w, h, video)))
                return false;
            part.src = part.dst = {0.f, 0.f, static_cast<float>(w), static_cast<float>(h)};
            squeeze(part);
            overlayInfo.tex = overlay;
            overlayInfo.mode = PL_OVERLAY_NORMAL;
            overlayInfo.coords = PL_OVERLAY_COORDS_DST_FRAME;
            overlayInfo.repr.sys = PL_COLOR_SYSTEM_RGB;
            overlayInfo.repr.levels = PL_COLOR_LEVELS_FULL;
            overlayInfo.repr.alpha = PL_ALPHA_PREMULTIPLIED;
            overlayInfo.color = pl_color_space_srgb;
            overlayInfo.parts = &part;
            overlayInfo.num_parts = 1;
            target.overlays = &overlayInfo;
            target.num_overlays = 1;
        }
        const auto clipToView = [viewW, viewH, lens](const pl_rect2df& rect)
        {
            return pl_rect2df{std::clamp(std::min(rect.x0, rect.x1) * lens, 0.f, viewW),
                              std::clamp(std::min(rect.y0, rect.y1), 0.f, viewH),
                              std::clamp(std::max(rect.x0, rect.x1) * lens, 0.f, viewW),
                              std::clamp(std::max(rect.y0, rect.y1), 0.f, viewH)};
        };
        const auto picture = clipToView(target.crop);
        const pl_rect2df* placement = &picture;
        probe.Next(RenderProbe::StatisticsInfo);
        // The overlay box keeps its largest size while shown; start over each
        // time the statistics are switched on.
        loadMeter.SetActive(statistics);
        if (statistics && !statisticsShown)
            statisticsBitmap.Reset();
        statisticsShown = statistics;
        if (statistics)
        {
            const auto content =
                blackBars.detector.measured && !blackBars.failed
                    ? clipToView(MapVideoContent(statisticsSource, target.crop, contentBounds, rotation, flip))
                    : picture;
            // Top left in the picture; with the settings it may start in the
            // black bar above it and reach down over the black bar below it.
            auto statsArea = content;
            if (settings.statisticsOverTopBar)
                statsArea.y0 = 0;
            if (settings.statisticsOverBottomBar)
                statsArea.y1 = viewH;
            // The box may use the whole window width. With a black bar left of
            // the picture (portrait video) it sits in the bar, right against
            // the picture; as the bar narrows it slides into the picture.
            statsArea.x0 = 0, statsArea.x1 = viewW;
            UpdateStatistics(target);
            probe.Next(RenderProbe::StatisticsUpload);
            if (statisticsBitmap.Update(d3d->gpu,
                                        statisticsText,
                                        int(statsArea.x1 - statsArea.x0),
                                        int(statsArea.y1 - statsArea.y0),
                                        window,
                                        true,
                                        int(content.y1 - content.y0)))
            {
                const int index = target.num_overlays;
                statsArea.x0 = std::max(0.f, content.x0 - statisticsBitmap.ShownWidth());
                statisticsBitmap.Describe(overlays[index], parts[index], &statsArea);
                squeeze(parts[index]);
                target.overlays = overlays;
                target.num_overlays = index + 1;
            }
        }
        else if (GetTickCount64() < statisticsWantedUntil.load())
            UpdateStatistics(target);
        {
            std::wstring note;
            {
                std::lock_guard guard(messageLock);
                if (GetTickCount64() < messageUntil)
                    note = message;
            }
            if (note.empty())
            {
                if (messageBitmap.Width())
                    messageBitmap.Reset();
            }
            else if (messageBitmap.Update(d3d->gpu, note, int(viewW), int(viewH), window) && messageBitmap.Width())
            {
                // Top centre of the window, or of the picture like the statistics.
                const float left = placement ? placement->x0 : 0, right = placement ? placement->x1 : viewW;
                const float top =
                    placement ? OverlayTop(placement->y0 + 16, placement->y1, float(messageBitmap.Height())) : 16.f;
                const int index = target.num_overlays;
                messageBitmap.DescribeAt(overlays[index],
                                         parts[index],
                                         std::max(0.f, (left + right - float(messageBitmap.Width())) / 2),
                                         top);
                squeeze(parts[index]);
                target.overlays = overlays;
                target.num_overlays = index + 1;
            }
        }
        probe.Next(RenderProbe::Analysis);
        if (settings.imageAnalysis)
        {
            const int index = target.num_overlays;
            if (imageAnalysis.Describe(overlays[index], parts[index], int(viewW), int(viewH), placement))
            {
                squeeze(parts[index]);
                target.overlays = overlays;
                target.num_overlays = index + 1;
            }
        }
        probe.Next(RenderProbe::Draw);
        // Movie first, original embedded subtitle pixels second, host subtitles
        // and diagnostics last. No decoding, OCR or CPU readback of the bar.
        pl_frame overlayTarget = target;
        if (drawSubtitleBar)
            target.num_overlays = 0;
        auto finish = [&](bool ok)
        {
            if (!ok || !drawSubtitleBar)
                return ok;
            if (!subtitleRenderer)
                subtitleRenderer = pl_renderer_create(nullptr, d3d->gpu);
            if (!subtitleRenderer)
                return false;
            pl_render_params barParams = params;
            barParams.border = PL_CLEAR_SKIP;
            barParams.peak_detect_params = nullptr;
            barParams.hooks = nullptr;
            barParams.num_hooks = 0;
            barParams.deband_params = nullptr;
            for (int index = 0; index < subtitleBarCount; ++index)
            {
                pl_frame bar = originalImage, barTarget = target;
                bar.crop = sourceBars[index];
                if (flip)
                    std::swap(bar.crop.x0, bar.crop.x1);
                bar.rotation = PL_ROTATION_0;
                bar.overlays = nullptr;
                bar.num_overlays = 0;
                barTarget.crop = destinationBars[index];
                if (!pl_render_image(subtitleRenderer, &bar, &barTarget, &barParams))
                    return false;
            }
            return !overlayTarget.num_overlays ||
                   pl_render_image(subtitleRenderer, nullptr, &overlayTarget, &barParams);
        };
        pl_frame shown = image;
        pl_frame gammaFrames[16];
        // The signal is taken as the gamma the output is encoded with: 2.2 for
        // SDR gamma processing (then adjusted), sRGB to leave SDR unchanged.
        const pl_color_transfer shownTransfer = sdrGammaCurve  ? PL_COLOR_TRC_GAMMA22
                                                : sdrUnchanged ? PL_COLOR_TRC_SRGB
                                                               : PL_COLOR_TRC_UNKNOWN;
        if (shownTransfer)
            shown.color.transfer = shownTransfer;
        // Shaders compiled during playback reach the disk within seconds,
        // not only when the player closes.
        if (const uint64_t now = GetTickCount64(); now - cacheSaveChecked >= 10000)
        {
            cacheSaveChecked = now;
            shaderCache.SaveInBackground();
        }
        if (mixing && settings.smoothMotion && !stillPicture)
        {
            const pl_frame* frames[16] = {};
            for (size_t i = 0; i < static_cast<size_t>(mixCount); i++)
            {
                gammaFrames[i] = mixFrames[i];
                if (shownTransfer)
                    gammaFrames[i].color.transfer = shownTransfer;
                frames[i] = &gammaFrames[i];
            }
            pl_frame_mix mix = {};
            mix.num_frames = mixCount;
            if (mix.num_frames == 2 && mixSignatures[0] == mixSignatures[1])
                mix.num_frames = 1;
            mix.frames = frames;
            uint64_t signatures[16];
            const uint64_t geometryGeneration = geometryUsesBars ? blackBars.generation : 0;
            for (int i = 0; i < mixCount; i++)
                signatures[i] =
                    mixSignatures[i] ^ (geometryGeneration * 0x9e3779b97f4a7c15ULL) ^
                    (uint64_t(rotation + int(flip)) * 0xd6e8feb86659fd93ULL) ^
                    (uint64_t(lens * 1e4f) * 0x9fb21c651e98df25ULL) ^
                    (uint64_t(sdrGammaCurve + (sdrUnchanged ? 1000 : 0)) * 0xbf58476d1ce4e5b9ULL) ^
                    (uint64_t(outputGamma * 1e6f) * 0x2545f4914f6cdd1dULL) ^
                    (processed.active
                         ? uint64_t(reinterpret_cast<uintptr_t>(mixFrames[i].planes[0].texture)) * 0x94d049bb133111ebULL
                         : 0);
            mix.signatures = signatures;
            mix.timestamps = mixTimes;
            mix.vsync_duration = mixDuration;
            if (!settings.scaling)
                params.frame_mixer = &pl_filter_oversample;
            // libplacebo reads the oversample threshold from its constant kernel,
            // so leave out frames below the configured share here, weighting
            // them exactly as libplacebo does: the visible part of the refresh.
            double kept[16];
            if (settings.motionThreshold > 0 && mix.num_frames > 1 && params.frame_mixer &&
                params.frame_mixer->kernel == &pl_filter_function_oversample)
            {
                int count = 0;
                for (int i = 0; i < mix.num_frames; i++)
                {
                    const double start = std::max(mixTimes[i], 0.),
                                 end = std::min(i + 1 < mix.num_frames ? mixTimes[i + 1] : INFINITY, mixDuration);
                    if (end > start && (end - start) / mixDuration < settings.motionThreshold)
                        continue;
                    frames[count] = frames[i];
                    signatures[count] = signatures[i];
                    kept[count++] = mixTimes[i];
                }
                if (count)
                {
                    mix.num_frames = count;
                    mix.timestamps = kept;
                }
            }
            const bool drawn =
                renderWithRecovery([&]() { return pl_render_image_mix(renderer, &mix, &target, &params); });
            ObserveScaling(hookIds, users);
            notePreparing();
            return finish(compiling ? DrawPlainly(shown, target, params, plainHooks, plainCount) : drawn);
        }
        const bool drawn = renderWithRecovery([&]() { return pl_render_image(renderer, &shown, &target, &params); });
        ObserveScaling(hookIds, users);
        notePreparing();
        return finish(compiling ? DrawPlainly(shown, target, params, plainHooks, plainCount) : drawn);
    }
};

PlaceboBackend::PlaceboBackend() : state(std::make_unique<State>()) {}

PlaceboBackend::~PlaceboBackend() = default;

HRESULT PlaceboBackend::SetWindow(HWND window)
{
    auto& s = *state;
    std::lock_guard guard(s.lock);
    if (s.window != window)
    {
        s.DestroySwapchain();
        if (!s.nativeHdr.Restore())
            return E_FAIL;
        s.failedNativeMonitor = nullptr;
        s.window = window;
    }
    return S_OK;
}

HRESULT PlaceboBackend::SetDevice(ID3D11Device* device, HANDLE mutex)
{
    auto& s = *state;
    std::lock_guard guard(s.lock);
    HANDLE next = nullptr;
    if (mutex &&
        !DuplicateHandle(GetCurrentProcess(), mutex, GetCurrentProcess(), &next, 0, FALSE, DUPLICATE_SAME_ACCESS))
        return HRESULT_FROM_WIN32(GetLastError());
    if (s.decoderMutex)
        CloseHandle(s.decoderMutex);
    s.decoderMutex = next;
    if (s.d3d && s.d3d->device == device)
        return S_OK;
    s.Destroy();
    pl_d3d11_params params = pl_d3d11_default_params;
    params.device = device;
    s.d3d = pl_d3d11_create(s.log, &params);
    if (!s.d3d)
        return E_FAIL;
    s.NameRenderGpu();
    return s.Ensure();
}

HRESULT PlaceboBackend::SetHostShader(const char* source, int size)
{
    if (size < 0 || size > 16 * 1024 * 1024)
        return E_INVALIDARG;
    if (size && !source)
        return E_POINTER;
    if (size && memchr(source, 0, size))
        return E_INVALIDARG;

    auto& s = *state;
    std::lock_guard guard(s.lock);
    if (!size && s.hostSource.empty())
        return S_OK;
    std::string next;
    const pl_hook* hook = nullptr;
    if (size)
    {
        try
        {
            next.assign(source, size);
        }
        catch (const std::bad_alloc&)
        {
            return E_OUTOFMEMORY;
        }
        const HRESULT hr = s.EnsureDevice();
        if (FAILED(hr))
            return hr;
        hook = pl_mpv_user_shader_parse(s.d3d->gpu, next.c_str(), next.size());
        if (!hook || !hook->stages)
        {
            pl_mpv_user_shader_destroy(&hook);
            return E_INVALIDARG;
        }
    }
    pl_mpv_user_shader_destroy(&s.hostHook);
    s.hostHook = hook;
    s.hostSource.swap(next);
    s.hostFailed = false;
    if (s.renderer && s.options && s.options->params.preserve_mixing_cache)
        pl_renderer_flush_cache(s.renderer);
    if (s.window)
        PostMessageW(s.window, WM_PAINT, 0, 0);
    return S_OK;
}

void PlaceboBackend::BypassHostShader(bool bypass)
{
    std::lock_guard guard(state->lock);
    state->hostBypassed = bypass;
    if (state->hostHook && state->renderer && state->options && state->options->params.preserve_mixing_cache)
        pl_renderer_flush_cache(state->renderer);
}

void PlaceboBackend::SetOverlayPainter(OverlayPainter painter, bool inverseAlpha)
{
    auto& s = *state;
    std::lock_guard guard(s.lock);
    s.painter = std::move(painter);
    s.inverseOverlayAlpha = inverseAlpha;
    s.ClearOverlay();
}

static void TraceStagedUpload(bool& traced);

HRESULT PlaceboBackend::CaptureUpload(const VideoFrame& frame, const uint8_t* bytes, size_t length, uint64_t& id)
{
    // Write the picture before Capture takes the lock; under it only the
    // GPU copy of the import remains.
    ComPtr<ID3D11Texture2D> staged;
    const bool ready = state->StageCpuPicture(frame, bytes, length, staged) == S_OK;
    return state->Capture(
        [&]
        {
            if (ready && SUCCEEDED(Import(frame, staged.Get(), 0)))
            {
                TraceStagedUpload(state->semiPlanarUploadTraced);
                return S_OK;
            }
            return UploadPlanes(frame, bytes, length);
        },
        id);
}

HRESULT PlaceboBackend::CaptureImport(const VideoFrame& frame, ID3D11Texture2D* texture, UINT slice, uint64_t& id)
{
    return state->Capture([&] { return Import(frame, texture, slice); }, id);
}

HRESULT PlaceboBackend::CaptureDolbyVision(const VideoFrame& frame, IDvLayerSample* sample, uint64_t& id)
{
    return state->Capture([&] { return ImportDolbyVision(frame, sample); }, id);
}

HRESULT PlaceboBackend::SelectField(uint64_t current, uint64_t previous, uint64_t next, pl_field field, pl_field first)
{
    auto& s = *state;
    std::lock_guard guard(s.lock);
    auto cur = s.history.find(current);
    if (cur == s.history.end())
        return VFW_E_WRONG_STATE;
    s.mixing = false;
    if (!previous)
        previous = current;
    if (!next)
        next = current;
    auto prev = s.history.find(previous), future = s.history.find(next);
    if (prev == s.history.end() || future == s.history.end())
        return VFW_E_WRONG_STATE;
    auto& c = *cur->second;
    auto& p = *prev->second;
    auto& n = *future->second;
    if (c.description.width != p.description.width || c.description.height != p.description.height ||
        c.description.format != p.description.format || c.description.width != n.description.width ||
        c.description.height != n.description.height || c.description.format != n.description.format)
        return E_INVALIDARG;
    s.image = c.image;
    s.description = c.description;
    s.image.field = field;
    s.image.first_field = first;
    s.rtxKey = current * 4 + static_cast<unsigned>(field);
    s.fieldCurrent = current;
    s.fieldNext = next;
    s.image.prev = &p.image;
    s.image.next = &n.image;
    s.valid = true;
    return S_OK;
}

HRESULT PlaceboBackend::SelectMix(uint64_t current,
                                  uint64_t previous,
                                  uint64_t next,
                                  pl_field field,
                                  pl_field first,
                                  pl_field following,
                                  float position,
                                  float duration,
                                  uint64_t afterNext)
{
    auto& s = *state;
    std::lock_guard guard(s.lock);
    if (!std::isfinite(position) || !std::isfinite(duration) || position < 0 || duration <= 0)
        return E_INVALIDARG;
    HRESULT hr = SelectField(current, previous, next, field, first);
    if (FAILED(hr))
        return hr;
    s.mixFrames[0] = s.mixFrames[1] = s.image;
    s.mixCount = 2;
    const bool same = field != PL_FIELD_NONE && following == pl_field_other(first);
    if (next && !same)
    {
        auto found = s.history.find(next);
        if (found == s.history.end())
            return VFW_E_WRONG_STATE;
        auto& n = *found->second;
        s.mixFrames[1] = n.image;
        s.mixFrames[1].field = following;
        s.mixFrames[1].first_field = first == PL_FIELD_NONE ? following : first;
        s.mixFrames[1].prev = &s.history.at(current)->image;
        auto later = s.history.find(afterNext);
        s.mixFrames[1].next = later != s.history.end() ? &later->second->image : &n.image;
    }
    else
        s.mixFrames[1].field = following;
    s.mixSignatures[0] = current * 4 + static_cast<unsigned>(field);
    s.mixSignatures[1] = (same || !next ? current : next) * 4 + static_cast<unsigned>(following);
    s.mixTimes[0] = -position;
    s.mixTimes[1] = 1.f - position;
    s.mixDuration = duration;
    s.mixing = true;
    return S_OK;
}

HRESULT PlaceboBackend::SelectTemporalMix(const std::vector<TemporalFrame>& frames,
                                          uint64_t current,
                                          uint64_t previous,
                                          uint64_t next,
                                          pl_field field,
                                          pl_field first,
                                          int64_t timestamp,
                                          float duration)
{
    auto& s = *state;
    std::lock_guard guard(s.lock);
    HRESULT hr = SelectField(current, previous, next, field, first);
    if (FAILED(hr))
        return hr;
    auto cur = std::find_if(frames.begin(), frames.end(), [&](const auto& f) { return f.id == current; });
    if (cur == frames.end() || cur->stop <= cur->start || !std::isfinite(duration) || duration <= 0)
        return E_INVALIDARG;
    const double unit = double(cur->stop - cur->start) / (first == PL_FIELD_NONE ? 1 : 2);
    const double radius = s.settings.motionRadius;
    s.mixCount = 0;
    for (size_t i = 0; i < frames.size(); i++)
    {
        const auto& f = frames[i];
        auto found = s.history.find(f.id);
        if (found == s.history.end())
            return VFW_E_WRONG_STATE;
        auto prev = s.history.find(i ? frames[i - 1].id : f.id),
             nextFrame = s.history.find(i + 1 < frames.size() ? frames[i + 1].id : f.id);
        if (prev == s.history.end() || nextFrame == s.history.end())
            return VFW_E_WRONG_STATE;
        const int count = f.first == PL_FIELD_NONE ? 1 : 2;
        for (int parity = 0; parity < count; parity++)
        {
            const double time = double(f.start + (f.stop - f.start) * parity / count - timestamp) / unit;
            if (std::abs(time) >= radius && f.id != current)
                continue;
            if (s.mixCount == 16)
                return E_INVALIDARG;
            auto image = found->second->image;
            image.field = count == 1 ? PL_FIELD_NONE : parity ? pl_field_other(f.first) : f.first;
            image.first_field = f.first;
            image.prev = &prev->second->image;
            image.next = &nextFrame->second->image;
            s.mixFrames[s.mixCount] = image;
            s.mixSignatures[s.mixCount] = f.id * 4 + static_cast<unsigned>(image.field);
            s.mixTimes[s.mixCount++] = time;
        }
    }
    if (!s.mixCount)
        return VFW_E_WRONG_STATE;
    s.mixDuration = duration;
    s.mixing = true;
    return S_OK;
}

void PlaceboBackend::SetProcAmp(float brightness, float contrast, float hue, float saturation)
{
    std::lock_guard guard(state->lock);
    if (brightness == 0 && contrast == 1 && hue == 0 && saturation == 1)
        state->procAmp.reset();
    else
    {
        state->procAmp = pl_color_adjustment{
            .brightness = brightness, .contrast = contrast, .saturation = saturation, .hue = hue, .gamma = 1.f};
    }
    if (state->renderer && state->options && state->options->params.preserve_mixing_cache)
        pl_renderer_flush_cache(state->renderer);
}

HRESULT PlaceboBackend::SetSettings(const RenderSettings& settings)
{
    if (!ValidTonal(settings.tonal))
        return E_INVALIDARG;
    if (!ValidUserShaders(settings.userShaders))
        return E_INVALIDARG;
    if (!ValidExtras(settings.extras))
        return E_INVALIDARG;
    if (!ValidCombinedMapping(settings))
        return E_INVALIDARG;
    if (settings.hdrMode < 1 || settings.hdrMode > 3)
        return E_INVALIDARG;
    float radius = 0;
    if (settings.scaling && !ValidScaling(*settings.scaling, &radius))
        return E_INVALIDARG;
    if (settings.presentAhead < 0 || settings.presentAhead > 4)
        return E_INVALIDARG;
    if (settings.gpuQueue < 2 || settings.gpuQueue > 16)
        return E_INVALIDARG;
    if (!ValidDisplayGamma(settings.displayGammaCurve) ||
        (settings.sdrGammaCurve != 0 && !ValidGammaCurve(settings.sdrGammaCurve)) ||
        (settings.hdrSdrGammaCurve != 0 && settings.hdrSdrGammaCurve != 1 &&
         !ValidGammaCurve(settings.hdrSdrGammaCurve)) ||
        settings.displayContrast < 0 || settings.displayContrast > 1000000 || settings.displayPrimaries < 0 ||
        settings.displayPrimaries > 5)
        return E_INVALIDARG;
    if (!(settings.motionThreshold >= 0 && settings.motionThreshold <= .5f))
        return E_INVALIDARG;
    if (!ValidHdrTuning(settings))
        return E_INVALIDARG;
    // Validate without the render lock: a host callback can synchronously need
    // the settings/UI thread while a frame is in progress.
    const auto range = [](float v, float low, float high) { return std::isfinite(v) && v >= low && v <= high; };
    if (!range(settings.peakSmoothing, 0, 1000) || !range(settings.sceneLow, 0, 100) ||
        !range(settings.sceneHigh, 0, 100) ||
        (settings.sceneLow > 0 && settings.sceneHigh > 0 && settings.sceneLow > settings.sceneHigh) ||
        !range(settings.peakPercentile, 0, 100) || !range(settings.contrastRecovery, 0, 2) ||
        !range(settings.contrastSmoothness, 1, 32) || settings.gamutMapping < 0 ||
        settings.gamutMapping >= static_cast<int>(std::size(GamutChoices)))
        return E_INVALIDARG;
    if (!range(settings.saturation, 0, 100) || !range(settings.contrast, 0, 100) ||
        !range(settings.brightness, -1, 1) || !range(settings.gamma, 0, 100) ||
        !range(settings.hue, -3.141593f, 3.141593f) || !range(settings.temperature, -1.143f, 5.286f))
        return E_INVALIDARG;
    if (!ValidBlackBars(settings.blackBars) || settings.imagePosition < 0 || settings.imagePosition > 2 ||
        !range(settings.anamorphic, 1, 2))
        return E_INVALIDARG;
    if (!range(settings.sharpenStrength, 0, 2))
        return E_INVALIDARG;
    if (settings.outputFormat < 0 || settings.outputFormat > 3)
        return E_INVALIDARG;
    if (settings.outputLevels < 0 || settings.outputLevels > 2)
        return E_INVALIDARG;
    if (settings.displayDepth != 0 && settings.displayDepth != 4 && settings.displayDepth != 5 &&
        settings.displayDepth != 6 && settings.displayDepth != 8 && settings.displayDepth != 10 &&
        settings.displayDepth != 12 && settings.displayDepth != 16)
        return E_INVALIDARG;
    if (settings.iccIntent < 0 || settings.iccIntent > 1)
        return E_INVALIDARG;
    if ((settings.hdrNits != 0 && !range(settings.hdrNits, 80, 10000)) || !range(settings.antiringing, 0, 1))
        return E_INVALIDARG;
    if (settings.debandIterations < 0 || settings.debandIterations > 16 || settings.ditherMethod < 0 ||
        settings.ditherMethod >= int(std::size(DitherChoices)) || !range(settings.debandThreshold, 0, 1000) ||
        !range(settings.debandRadius, 0, 1000) || !range(settings.debandGrain, 0, 1000))
        return E_INVALIDARG;
    for (float width : {settings.upscalerBlur, settings.downscalerBlur})
        if (width != 0 && !range(width, .5f, 2))
            return E_INVALIDARG;
    pl_options validation = pl_options_alloc(nullptr);
    if (!validation)
        return E_OUTOFMEMORY;
    bool valid = pl_options_set_str(validation, "upscaler", settings.upscaler.c_str()) &&
                 pl_options_set_str(validation, "downscaler", settings.downscaler.c_str()) &&
                 (settings.chromaUpscaler == "auto" ||
                  pl_options_set_str(validation, "plane_upscaler", settings.chromaUpscaler.c_str())) &&
                 (settings.toneMapping == "auto" ||
                  pl_options_set_str(validation, "tone_mapping", settings.toneMapping.c_str()));
    pl_options_free(&validation);
    if (!valid)
        return E_INVALIDARG;
    std::shared_ptr<ColorAssets> colors;
    HRESULT prepared = PrepareColorAssets(settings, colors);
    if (FAILED(prepared))
        return prepared;
    auto& s = *state;
    std::lock_guard guard(s.settingsLock);
    s.pendingSettings = settings;
    s.pendingSettings->motionRadius = radius;
    s.pendingColors = std::move(colors);
    return S_OK;
}

// An NV12 or P010 picture from CPU memory (copy-back decoding) becomes one
// texture, written without the backend lock and imported as a hardware
// decoder delivers it; RTX Video reads it as it is (see RtxScaling). Other
// formats, or when that fails, as planes.
static void TraceStagedUpload(bool& traced)
{
    if (!traced)
    {
        traced = true;
        Trace("NV12/P010 from CPU memory staged outside the render lock and imported as one texture");
    }
}

HRESULT PlaceboBackend::Upload(const VideoFrame& frame, const uint8_t* data, size_t bytes)
{
    auto& s = *state;
    ComPtr<ID3D11Texture2D> staged;
    if (s.StageCpuPicture(frame, data, bytes, staged) == S_OK && SUCCEEDED(Import(frame, staged.Get(), 0)))
    {
        TraceStagedUpload(s.semiPlanarUploadTraced);
        return S_OK;
    }
    return UploadPlanes(frame, data, bytes);
}

HRESULT PlaceboBackend::UploadPlanes(const VideoFrame& frame, const uint8_t* data, size_t bytes)
{
    auto& s = *state;
    std::lock_guard guard(s.lock);
    auto layout = Layout(frame.format);
    int stride = frame.stride;
    if (!data || frame.width <= 0 || frame.height <= 0 || frame.stride < MinimumStride(frame.format, frame.width) ||
        ((frame.width & 1) && layout.chromaX) || ((frame.height & 1) && layout.chromaY))
        return E_INVALIDARG;
    if (bytes < ImageBytes(frame.format, stride, frame.height))
        return E_INVALIDARG;
    HRESULT hr = s.Ensure();
    if (FAILED(hr))
        return hr;
    if (s.copy)
        s.ClearFrame();
    s.Describe(frame);
    if (frame.format == PixelFormat::Y410)
    {
        s.unpacked.resize(static_cast<size_t>(frame.width) * frame.height * 8);
        for (int y = 0; y < frame.height; y++)
            for (int x = 0; x < frame.width; x++)
            {
                uint32_t pixel;
                memcpy(&pixel, data + size_t(y) * stride + x * 4, 4);
                uint16_t components[] = {uint16_t((pixel & 1023) << 6),
                                         uint16_t(((pixel >> 10) & 1023) << 6),
                                         uint16_t(((pixel >> 20) & 1023) << 6),
                                         uint16_t((pixel >> 30) * 21845)};
                memcpy(s.unpacked.data() + (size_t(y) * frame.width + x) * 8, components, 8);
            }
        data = s.unpacked.data();
        stride = frame.width * 8;
    }
    if (layout.packing == PixelPacking::Packed422)
    {
        // Lossless byte rearrangement only; all color processing remains in libplacebo.
        const int c = layout.bytes;
        const size_t luma = static_cast<size_t>(frame.width) * frame.height * c;
        s.unpacked.resize(luma * 2);
        // Typed copies per sample instead of a memcpy call for each byte group.
        auto split = [&](auto sample)
        {
            using T = decltype(sample);
            const int y0 = layout.vu ? 1 : 0, y1 = layout.vu ? 3 : 2, u = layout.vu ? 0 : 1, v = layout.vu ? 2 : 3;
            for (int y = 0; y < frame.height; y++)
            {
                T src[4];
                const auto row = data + static_cast<size_t>(y) * stride;
                auto dstY = reinterpret_cast<T*>(s.unpacked.data() + static_cast<size_t>(y) * frame.width * c);
                auto dstUV = reinterpret_cast<T*>(s.unpacked.data() + luma + static_cast<size_t>(y) * frame.width * c);
                for (int x = 0; x < frame.width; x += 2)
                {
                    memcpy(src, row + static_cast<size_t>(x) * c * 2, sizeof(src));
                    dstY[x] = src[y0];
                    dstY[x + 1] = src[y1];
                    dstUV[x] = src[u];
                    dstUV[x + 1] = src[v];
                }
            }
        };
        if (c == 2)
            split(uint16_t());
        else
            split(uint8_t());
        data = s.unpacked.data();
        stride = frame.width * c;
        layout.packing = PixelPacking::SemiPlanar;
    }
    else if (layout.packing == PixelPacking::PackedRGB && layout.channels == 3)
    {
        const int c = layout.bytes;
        s.unpacked.resize(static_cast<size_t>(frame.width) * frame.height * 4 * c);
        // Typed copies per sample instead of a memcpy and memset call per pixel.
        auto widen = [&](auto sample)
        {
            using T = decltype(sample);
            const T opaque = T(~T(0));
            for (int y = 0; y < frame.height; y++)
            {
                const auto row = data + static_cast<size_t>(y) * stride;
                auto dst = reinterpret_cast<T*>(s.unpacked.data() + static_cast<size_t>(y) * frame.width * 4 * c);
                for (int x = 0; x < frame.width; x++)
                {
                    T src[3];
                    memcpy(src, row + static_cast<size_t>(x) * 3 * c, sizeof(src));
                    dst[4 * x] = src[0];
                    dst[4 * x + 1] = src[1];
                    dst[4 * x + 2] = src[2];
                    dst[4 * x + 3] = opaque;
                }
            }
        };
        if (c == 2)
            widen(uint16_t());
        else
            widen(uint8_t());
        data = s.unpacked.data();
        stride = frame.width * 4 * c;
        layout.channels = 4;
    }
    size_t offset = 0;
    for (int i = 0; i < layout.planes; i++)
    {
        pl_plane_data plane = {};
        plane.type = PL_FMT_UNORM;
        std::fill_n(plane.component_map, 4, -1);
        plane.width = frame.width >> (i ? layout.chromaX : 0);
        plane.height = frame.height >> (i ? layout.chromaY : 0);
        const bool semi = layout.packing == PixelPacking::SemiPlanar;
        const bool rgb = layout.packing == PixelPacking::PackedRGB;
        const bool packed444 = layout.packing == PixelPacking::Packed444;
        int components = rgb || packed444 ? layout.channels : (semi && i ? 2 : 1);
        plane.pixel_stride = layout.bytes * components;
        plane.row_stride = layout.packing == PixelPacking::Planar && i ? stride >> layout.chromaX : stride;
        plane.pixels = data + offset;
        for (int k = 0; k < components; k++)
            plane.component_size[k] = layout.bytes * 8;
        if (rgb)
        {
            plane.component_map[0] = layout.vu ? 2 : 0;
            plane.component_map[1] = 1;
            plane.component_map[2] = layout.vu ? 0 : 2;
            if (layout.alpha)
                plane.component_map[3] = 3;
        }
        else if (packed444)
        {
            plane.component_map[0] = 1;
            plane.component_map[1] = 0;
            plane.component_map[2] = 2;
            plane.component_map[3] = 3;
        }
        else if (layout.rgb)
        {
            const int map[] = {1, 2, 0};
            plane.component_map[0] = map[i];
        }
        else
        {
            plane.component_map[0] = i ? (layout.vu ? 3 - i : i) : 0;
            if (semi && i)
            {
                plane.component_map[0] = 1;
                plane.component_map[1] = 2;
            }
        }
        if (!pl_upload_plane(s.d3d->gpu, &s.image.planes[i], &s.planes[i], &plane))
        {
            s.valid = false;
            return E_FAIL;
        }
        s.image.planes[i].flipped = frame.bottomUp;
        offset += plane.row_stride * plane.height;
    }
    if (!layout.rgb && layout.planes > 1)
    {
        for (int i = 1; i < layout.planes; i++)
        {
            float x = 0, y = 0;
            pl_chroma_location_offset(frame.chroma, &x, &y);
            s.image.planes[i].shift_x = layout.chromaX ? x : 0;
            s.image.planes[i].shift_y = layout.chromaY ? y : 0;
        }
    }
    s.valid = true;
    return S_OK;
}

HRESULT PlaceboBackend::Import(const VideoFrame& frame, ID3D11Texture2D* texture, UINT slice)
{
    auto& s = *state;
    std::lock_guard guard(s.lock);
    if (!texture)
        return E_POINTER;
    HRESULT hr = s.Ensure();
    if (FAILED(hr))
        return hr;
    ComPtr<ID3D11Device> device;
    texture->GetDevice(&device);
    if (device.Get() != s.d3d->device)
        return E_INVALIDARG;
    D3D11_TEXTURE2D_DESC desc;
    texture->GetDesc(&desc);
    if (slice >= desc.ArraySize || frame.width > static_cast<int>(desc.Width) ||
        frame.height > static_cast<int>(desc.Height))
        return E_INVALIDARG;
    const auto pixel = frame.format;
    const auto type = desc.Format;
    const bool semi = (type == DXGI_FORMAT_NV12 && pixel == PixelFormat::NV12) ||
                      (type == DXGI_FORMAT_P010 && pixel == PixelFormat::P010) ||
                      (type == DXGI_FORMAT_P016 && (pixel == PixelFormat::P016 || pixel == PixelFormat::P012));
    // Semi-planar/planar media subtypes may use a packed DXGI video container.
    // The DXGI type, not the CPU byte layout, defines the native texture views.
    const bool packed = (type == DXGI_FORMAT_YUY2 && pixel == PixelFormat::YUY2) ||
                        (type == DXGI_FORMAT_Y210 && (pixel == PixelFormat::Y210 || pixel == PixelFormat::P210)) ||
                        (type == DXGI_FORMAT_Y216 && (pixel == PixelFormat::Y216 || pixel == PixelFormat::P216));
    const bool y410 = type == DXGI_FORMAT_Y410 && pixel == PixelFormat::Y410;
    const bool y416 = type == DXGI_FORMAT_Y416 && (pixel == PixelFormat::Y416 || pixel == PixelFormat::YUV444P16);
    const bool rgb8 = (type == DXGI_FORMAT_B8G8R8A8_UNORM || type == DXGI_FORMAT_B8G8R8X8_UNORM) &&
                      (pixel == PixelFormat::BGRX32 || pixel == PixelFormat::BGRA32);
    const bool rgb16 = type == DXGI_FORMAT_R16G16B16A16_UNORM &&
                       (pixel == PixelFormat::RGB48 || pixel == PixelFormat::BGR48 || pixel == PixelFormat::BGRA64);
    const auto layout = Layout(pixel);
    if (frame.width <= 0 || frame.height <= 0 || ((frame.width & 1) && layout.chromaX) ||
        ((frame.height & 1) && layout.chromaY) || desc.MipLevels != 1 || desc.SampleDesc.Count != 1)
        return E_INVALIDARG;
    if (!semi && !packed && !y410 && !y416 && !rgb8 && !rgb16)
        return VFW_E_TYPE_NOT_ACCEPTED;
    // Decoder textures are often wider or taller than the picture (3840 wide
    // for a 3832 picture); the extra columns hold no picture. Copy only the
    // picture, so filters reading neighbours (chroma scalers, KrigBilateral)
    // end at its edge instead of pulling the padding's colour in.
    const UINT visibleW = std::min<UINT>(desc.Width, UINT(frame.width) + (layout.chromaX ? UINT(frame.width) & 1 : 0));
    const UINT visibleH =
        std::min<UINT>(desc.Height, UINT(frame.height) + (layout.chromaY ? UINT(frame.height) & 1 : 0));
    D3D11_TEXTURE2D_DESC own = {};
    if (s.copy)
        s.copy->GetDesc(&own);
    if (!s.copy || own.Width != visibleW || own.Height != visibleH || own.Format != desc.Format)
    {
        s.ClearFrame();
        own = desc;
        own.Width = visibleW;
        own.Height = visibleH;
        own.ArraySize = 1;
        own.MipLevels = 1;
        own.Usage = D3D11_USAGE_DEFAULT;
        // The driver's video processor reads NV12/P010 copies directly for
        // RTX; its input views need a render target or decoder texture.
        own.BindFlags = D3D11_BIND_SHADER_RESOURCE | (semi ? D3D11_BIND_RENDER_TARGET : 0);
        own.CPUAccessFlags = 0;
        own.MiscFlags = 0;
        hr = s.d3d->device->CreateTexture2D(&own, nullptr, &s.copy);
        if (FAILED(hr))
            return hr;
    }
    bool held = false;
    if (s.decoderMutex)
    {
        DWORD wait = WaitForSingleObject(s.decoderMutex, 1000);
        if (wait != WAIT_OBJECT_0 && wait != WAIT_ABANDONED)
            return HRESULT_FROM_WIN32(ERROR_TIMEOUT);
        held = true;
    }
    const D3D11_BOX visible = {0, 0, 0, visibleW, visibleH, 1};
    s.context->CopySubresourceRegion(
        s.copy.Get(), 0, 0, 0, 0, texture, D3D11CalcSubresource(0, slice, desc.MipLevels), &visible);
    s.context->Flush();
    if (held)
        ReleaseMutex(s.decoderMutex);
    s.Describe(frame);
    if (semi || packed)
    {
        if (packed)
        {
            hr = s.unpack422.Run(s.d3d, s.context.Get(), s.copy.Get(), type, s.planes);
            if (FAILED(hr))
            {
                s.ClearFrame();
                return hr;
            }
        }
        s.image.num_planes = 2;
        for (int i = 0; i < 2; i++)
        {
            if (!s.planes[i])
            {
                pl_d3d11_wrap_params wrap = {};
                wrap.tex = s.copy.Get();
                wrap.fmt = type == DXGI_FORMAT_NV12 ? (i ? DXGI_FORMAT_R8G8_UNORM : DXGI_FORMAT_R8_UNORM)
                                                    : (i ? DXGI_FORMAT_R16G16_UNORM : DXGI_FORMAT_R16_UNORM);
                wrap.w = visibleW / (i ? 2 : 1);
                wrap.h = visibleH / (i ? 2 : 1);
                s.planes[i] = pl_d3d11_wrap(s.d3d->gpu, &wrap);
                if (!s.planes[i])
                {
                    s.ClearFrame();
                    return E_FAIL;
                }
            }
            auto& plane = s.image.planes[i];
            plane.texture = s.planes[i];
            plane.components = i ? 2 : 1;
            plane.component_mapping[0] = i ? 1 : 0;
            if (i)
                plane.component_mapping[1] = 2;
        }
        s.Chroma();
        if (packed)
            s.image.planes[1].shift_y = 0;
    }
    else
    {
        s.image.num_planes = 1;
        if (!s.planes[0])
        {
            pl_d3d11_wrap_params wrap = {};
            wrap.tex = s.copy.Get();
            if (y410 || y416)
            {
                wrap.fmt = y410 ? DXGI_FORMAT_R10G10B10A2_UNORM : DXGI_FORMAT_R16G16B16A16_UNORM;
                wrap.w = visibleW;
                wrap.h = visibleH;
            }
            s.planes[0] = pl_d3d11_wrap(s.d3d->gpu, &wrap);
            if (!s.planes[0])
            {
                s.ClearFrame();
                return E_FAIL;
            }
        }
        auto& plane = s.image.planes[0];
        plane.texture = s.planes[0];
        plane.components = layout.alpha ? 4 : 3;
        plane.component_mapping[0] = y410 || y416 ? 1 : (rgb8 || (rgb16 && pixel != PixelFormat::RGB48)) ? 2 : 0;
        plane.component_mapping[1] = y410 || y416 ? 0 : 1;
        plane.component_mapping[2] = (rgb8 || (rgb16 && pixel != PixelFormat::RGB48)) ? 0 : 2;
        plane.component_mapping[3] = layout.alpha ? 3 : -1;
        if (y410)
        {
            s.image.repr.bits.sample_depth = 10;
            s.image.repr.bits.color_depth = 10;
            s.image.repr.bits.bit_shift = 0;
        }
    }
    s.valid = true;
    return S_OK;
}

HRESULT PlaceboBackend::Present(bool holdSwap)
{
    auto& s = *state;
    std::lock_guard guard(s.lock);
    s.FinishSwap();
    s.ApplyMeasurementReset();
    const auto due = s.presentationDue;
    const bool timed = s.presentationTimed;
    const int lead = s.presentationLead;
    s.stillPicture = !timed;
    s.presentationTimed = false;
    s.presentationLead = 0;
    if (s.resizeHold)
        return S_FALSE;
    if (s.resizeResumed.exchange(false))
        s.presentation.Reset(false);
    if (!s.valid || !s.window)
        return S_FALSE;
    HRESULT applied = s.ApplySettings();
    if (FAILED(applied))
        return applied;
    const auto resumePeriod = timed ? s.resumeDisplayPeriod.exchange(0) : 0;
    if (resumePeriod > 0 && s.swapchain)
    {
        // At one frame per refresh there is no spare scanout slot to drain
        // a backed-up queue. Start the resumed stream on a fresh swapchain.
        Trace("Restarting the presentation queue after pause at %.6f Hz", 1e7 / resumePeriod);
        s.DestroySwapchain();
        s.context->Flush();
    }
    const bool motionScheduled = lead > 0 || (s.mixing && s.settings.smoothMotion);
    if (timed && motionScheduled && s.SkipForBacklog(lead))
        return S_FALSE;
    // Without Smooth Motion one picture per refresh (60 fps on 60 Hz) keeps a
    // queue that once built up (start, seek) full forever, and with it a
    // delay of several refreshes. Leave one out once the queue stayed deep.
    else if (timed && !motionScheduled && s.SkipForBacklog(0))
    {
        std::lock_guard drops(s.dropsLock);
        s.drops.Skip();
        return S_FALSE;
    }
    const auto monitor = MonitorFromWindow(s.window, MONITOR_DEFAULTTONEAREST);
    const int hdrInput = 1 | (pl_color_space_is_hdr(&s.image.color) ? 2 : 0) |
                         (s.settings.rtxHdr && s.nvidiaApp.TrueHdr() != NvidiaAppSettings::State::Off ? 4 : 0);
    if (s.displayHdrInput.exchange(hdrInput) != hdrInput && s.displayHdrListener)
        s.displayHdrListener();
    if (s.displayHdrRebuild.exchange(false) && s.swapchain)
        s.DestroySwapchain();
    // Turning Windows HDR on replaces the driver session: Windows then knows
    // about HDR and keeps the picture right under overlapping windows.
    const bool nativeWanted = s.settings.hdrMode == 1 && s.settings.hdrPassthrough && !s.settings.windowsHdrToggle &&
                              pl_color_space_is_hdr(&s.image.color);
    if (!nativeWanted || (s.nativeHdr.Monitor() && s.nativeHdr.Monitor() != monitor))
    {
        if (s.nativeHdr.Active())
            Trace("HDR leave monitor=%p next=%p wanted=%d swapchain=%d",
                  s.nativeHdr.Monitor(),
                  monitor,
                  nativeWanted,
                  s.nativeSwapchain.Active());
        if (s.nativeSwapchain.Active())
            s.DestroySwapchain();
        if (!s.nativeHdr.Restore())
            return E_FAIL;
        s.failedNativeMonitor = nullptr;
    }
    if (nativeWanted && s.failedNativeMonitor != monitor && s.nativeHdr.Select(monitor).Supported())
    {
        RECT bounds = {};
        if (!GetClientRect(s.window, &bounds) || bounds.right <= 0 || bounds.bottom <= 0)
            return S_FALSE;
        if (s.swapchain)
            s.DestroySwapchain();
        s.nativeHdr.SignalBt2020(monitor, false);
        HRESULT result = s.nativeSwapchain.Ensure(s.d3d, s.window, bounds.right, bounds.bottom, s.FramesInFlight());
        if (SUCCEEDED(result) && s.nativeHdr.Activate(monitor, s.image.color))
            return s.PresentNative(due, timed);
        s.failedNativeMonitor = monitor;
        s.nativeSwapchain.Destroy();
        s.nativeHdr.Restore();
    }
    if (!s.swapchain)
    {
        pl_d3d11_swapchain_params params = {};
        params.window = s.window;
        // Auto: libplacebo would pick a 10-bit output whenever the GPU can.
        // When the driver sends the display 8 bits in SDR, render 8-bit and
        // dither to it here, rather than let the driver cut 10 bits down.
        const auto display = DisplayBitDepth::Read(MonitorFromWindow(s.window, MONITOR_DEFAULTTONEAREST));
        s.autoEightBit = s.settings.outputFormat == 0 && !display.hdr && display.bits > 0 && display.bits < 10;
        s.displayBits = display.bits;
        params.disable_10bit_sdr = s.settings.outputFormat == 1 || s.autoEightBit;
        params.color_bits = s.settings.outputFormat == 3 ? 16 : s.settings.outputFormat == 2 ? 10 : 0;
        s.swapchain = pl_d3d11_create_swapchain(s.d3d, &params);
        if (!s.swapchain)
            return E_FAIL;
    }
    RECT client;
    GetClientRect(s.window, &client);
    int width = client.right, height = client.bottom;
    if (width <= 0 || height <= 0)
    {
        s.presentation.Unavailable();
        return S_FALSE;
    }
    if (width != s.measuredWidth || height != s.measuredHeight)
    {
        s.presentation.Reset(false);
        s.measuredWidth = width;
        s.measuredHeight = height;
    }
    if (!pl_swapchain_resize(s.swapchain, &width, &height))
        return E_FAIL;
    // RTX Video HDR outputs HDR10 for SDR sources while Windows HDR is on.
    const bool rtxHdr = s.settings.rtxHdr && s.nvidiaApp.TrueHdr() != NvidiaAppSettings::State::Off && s.HdrActive() &&
                        !pl_color_space_is_hdr(&s.image.color) && s.rtx.HdrUsable() && s.image.num_planes;
    const bool hdr = rtxHdr || (s.settings.hdrMode != 2 && s.settings.hdrPassthrough && s.HdrActive() &&
                                pl_color_space_is_hdr(&s.image.color));
    // SDR with colours beyond BT.709 keeps them on a Windows HDR output, which
    // carries BT.2020, at the brightness Windows gives SDR (issue #127). An ICC
    // profile or a 3D LUT describes the normal SDR output and leaves it as is.
    bool wideSdr = !hdr && s.HdrActive() && !pl_color_space_is_hdr(&s.image.color) &&
                   pl_color_primaries_is_wide_gamut(s.image.color.primaries) && !s.settings.iccEnabled &&
                   !(s.colors && s.colors->lut);
    // SDR mapped to a BT.2020 display gamut (see the render target below).
    s.nativeHdr.SignalBt2020(monitor,
                             !hdr && !s.HdrActive() && s.settings.displayPrimaries == 3 && !s.settings.iccEnabled);
    // The swapchain hint selects the signal format, not the tone-map peak.
    // libplacebo 7.360.1 treats SDR hints above 203 nits as HDR and may select
    // PQ on 10-bit buffers. Keep SDR signalling fixed; apply the user's peak
    // only to the render target below, after its SDR transfer is established.
    pl_color_space hint = rtxHdr ? pl_color_space_hdr10 : hdr ? s.image.color : pl_color_space_srgb;
    s.ApplyHdr10PlusPreference(hint);
    if (rtxHdr)
    {
        const float peak = s.DisplayPeak();
        hint.hdr.max_luma = peak > 0 ? peak : 1000;
    }
    const float sdrWhite = s.SdrWhite() > 0 ? s.SdrWhite() : PL_COLOR_SDR_WHITE;
    if (wideSdr && s.settings.outputFormat != 3)
    {
        hint = pl_color_space_hdr10;
        hint.hdr.max_luma = sdrWhite;
    }
    else if (!hdr)
        hint.hdr.max_luma = PL_COLOR_SDR_WHITE;
    if (hdr && s.settings.hdrMode == 3)
    {
        // HDR output with highlights rolled off to the display's peak: the
        // target peak is HDR Target Peak, else the peak Windows reports now.
        const float peak = s.settings.hdrNits > 0 ? s.settings.hdrNits : s.DisplayPeak();
        hint.hdr.max_luma = peak > 0 ? peak : 1000;
        hint.hdr.max_cll = hint.hdr.max_fall = 0;
        hint.hdr.scene_max[0] = hint.hdr.scene_max[1] = hint.hdr.scene_max[2] = hint.hdr.scene_avg = 0;
        hint.hdr.max_pq_y = hint.hdr.avg_pq_y = 0;
        hint.hdr.ootf = {};
    }
    pl_swapchain_colorspace_hint(s.swapchain, &hint);
    pl_swapchain_frame frame = {};
    if (!pl_swapchain_start_frame(s.swapchain, &frame))
        return E_FAIL;
    pl_frame target = {};
    pl_frame_from_swapchain(&target, &frame);
    // A 16-bit float swapchain is scRGB (linear BT.709, 1.0 = 80 nits). It is
    // rendered exactly as the 10-bit output would be, into a float texture:
    // sRGB for SDR, HDR10 (PQ, BT.2020) for HDR, with every display setting,
    // subtitles and statistics. The last pass converts that picture as Windows
    // converts the 10-bit output: SDR as sRGB at Windows' SDR content
    // brightness (with Windows HDR off: white 1.0), HDR10 as PQ BT.2020.
    // Wide SDR takes the same way, also into a 10-bit HDR10 output.
    pl_tex swapTexture = nullptr;
    float floatGain = 1;
    int floatDitherBits = 0;
    const bool scRgb = target.color.transfer == PL_COLOR_TRC_SCRGB;
    if (scRgb || (wideSdr && target.color.transfer == PL_COLOR_TRC_PQ))
    {
        const auto& planeTex = target.planes[0].texture->params;
        if (!s.floatStage || s.floatStage->params.w != planeTex.w || s.floatStage->params.h != planeTex.h)
        {
            pl_tex_destroy(s.d3d->gpu, &s.floatStage);
            pl_tex_params stage = {};
            stage.w = planeTex.w;
            stage.h = planeTex.h;
            stage.format = scRgb ? planeTex.format : pl_find_named_fmt(s.d3d->gpu, "rgba16f");
            stage.renderable = stage.sampleable = true;
            // libplacebo clears the black bars with a texture clear; without it
            // host subtitles there stay from frame to frame (issue #47).
            stage.blit_dst = true;
            s.floatStage = pl_tex_create(s.d3d->gpu, &stage);
        }
        if (s.floatStage)
        {
            swapTexture = target.planes[0].texture;
            target.planes[0].texture = s.floatStage;
            // The HDR peak the swapchain was given; not its scRGB (BT.709)
            // gamut, which would squeeze colours further than a 10-bit output.
            const auto hdrMetadata = target.color.hdr;
            target.color = hdr ? pl_color_space_hdr10 : pl_color_space_srgb;
            if (hdr)
            {
                target.color.hdr = hdrMetadata;
                target.color.hdr.prim = {};
            }
            if (!hdr && s.HdrActive())
                floatGain = sdrWhite / 80.f;
            // Windows rounds the float picture to what the display receives,
            // without dithering: the conversion pass dithers to that depth
            // (Dither Target Bit Depth Auto, else its setting), in the signal
            // the display gets.
            floatDitherBits = s.settings.displayDepth ? s.settings.displayDepth : s.displayBits;
            if (floatDitherBits < 4 || floatDitherBits >= 16)
                floatDitherBits = 0;
            if (!scRgb)
            {
                const int depth = planeTex.format->component_depth[0];
                floatDitherBits = s.settings.displayDepth ? std::min(s.settings.displayDepth, depth) : depth;
                target.repr.bits = {};
            }
        }
    }
    if (!hdr)
        target.color.hdr.max_luma = s.SdrTargetNits();
    // Display gamma: HDR tone mapped to SDR is encoded for how the display
    // decodes. SDR only changes with gamma processing, which converts it from
    // the desired gamma to the display gamma; otherwise its signal reaches the
    // display unchanged (sdrUnchanged), as other renderers show it.
    // Only a plain sRGB target qualifies (16-bit float renders one as well);
    // Windows HDR outputs have no display gamma to match.
    // An ICC profile describes the display itself.
    const bool sdrTarget = !hdr && target.color.transfer == PL_COLOR_TRC_SRGB && !s.settings.iccEnabled;
    const bool hdrSource = pl_color_space_is_hdr(&s.image.color);
    // A wide-gamut display shows the picture's colours correctly only when
    // they are mapped into its gamut.
    static constexpr pl_color_primaries DisplayPrimaries[] = {PL_COLOR_PRIM_UNKNOWN,
                                                              PL_COLOR_PRIM_BT_601_525,
                                                              PL_COLOR_PRIM_BT_601_625,
                                                              PL_COLOR_PRIM_BT_2020,
                                                              PL_COLOR_PRIM_DCI_P3,
                                                              PL_COLOR_PRIM_DISPLAY_P3};
    if (sdrTarget && s.settings.displayPrimaries > 0)
        target.color.primaries = DisplayPrimaries[s.settings.displayPrimaries];
    // Without a stage (no memory) the picture stays as before.
    wideSdr = wideSdr && swapTexture;
    if (wideSdr)
        target.color.primaries = PL_COLOR_PRIM_BT_2020;
    // A pure-power display gamma is encoded with the nearest of libplacebo's
    // curves (1.8 to 2.8 in steps of 0.2), then raised to the exact gamma.
    static constexpr pl_color_transfer PowerCurves[] = {PL_COLOR_TRC_GAMMA18,
                                                        PL_COLOR_TRC_GAMMA20,
                                                        PL_COLOR_TRC_GAMMA22,
                                                        PL_COLOR_TRC_GAMMA24,
                                                        PL_COLOR_TRC_GAMMA26,
                                                        PL_COLOR_TRC_GAMMA28};
    const int display = s.settings.displayGammaCurve;
    if (sdrTarget && (hdrSource || s.settings.sdrGammaCurve > 0))
    {
        // Auto: displays follow a pure 2.2, sRGB's straight part near black is
        // too dark on them (issue #129). Windows HDR decodes SDR as sRGB.
        if (display == 0 && !s.HdrActive())
            target.color.transfer = PL_COLOR_TRC_GAMMA22;
        else if (display == 1)
            target.color.transfer = PL_COLOR_TRC_BT_1886;
        else if (display >= 180)
        {
            const int nearest = std::clamp((display - 170) / 20, 0, 5);
            target.color.transfer = PowerCurves[nearest];
            s.outputGamma = float(180 + 20 * nearest) / float(display);
        }
    }
    // HDR to SDR and BT.1886 follow the display's black point. Without a
    // contrast it is an infinite-contrast display, not libplacebo's 1000:1,
    // which raises the shadows.
    if (target.color.transfer == PL_COLOR_TRC_BT_1886 || (sdrTarget && hdrSource))
        target.color.hdr.min_luma = s.settings.displayContrast > 0
                                        ? target.color.hdr.max_luma / float(s.settings.displayContrast)
                                        : PL_COLOR_HDR_BLACK;
    s.sdrGammaCurve = sdrTarget && !hdrSource ? s.settings.sdrGammaCurve : 0;
    s.sdrUnchanged = sdrTarget && !hdrSource && !s.sdrGammaCurve;
    // HDR to SDR gamma processing: the tone mapped picture looks like this
    // gamma instead of the display's own (e.g. darker shadows in a dark room).
    // Its signal is raised by the ratio after tone mapping, like SDR gamma
    // processing changes SDR against its unchanged signal.
    const int hdrSdrCurve = s.settings.hdrSdrGammaCurve == 1 ? s.settings.sdrGammaCurve : s.settings.hdrSdrGammaCurve;
    s.hdrSdrGammaCurve = sdrTarget && hdrSource && hdrSdrCurve >= 180 ? hdrSdrCurve : 0;
    if (s.hdrSdrGammaCurve)
    {
        const int displayGamma = display >= 180 ? display : display == 1 ? 240 : 220;
        s.outputGamma *= float(s.hdrSdrGammaCurve) / float(displayGamma);
    }
#ifdef PLACEBO_TEST_PRESENT_PIXELS
    if (s.presentColorProbe)
        s.presentColorProbe(target.color);
#endif
    const auto format = (swapTexture ? swapTexture : target.planes[0].texture)->params.format;
    const int textureFormat = format->component_depth[0] * (format->type == PL_FMT_FLOAT ? -1 : 1);
    LARGE_INTEGER begin = {}, end = {}, frequency = {};
    QueryPerformanceFrequency(&frequency);
    s.renderGpu.Begin(s.d3d->device, s.context.Get());
    QueryPerformanceCounter(&begin);
    s.lensShown = s.WindowLens();
    bool rendered = s.Render(target, hdr, false, true, s.lensShown);
    if (rendered && swapTexture)
    {
        rendered = s.ConvertFloatStage(swapTexture, hdr, wideSdr, floatGain, floatDitherBits);
        if (wideSdr && !scRgb)
            s.outputLevels = s.settings.outputLevels == 2 ? 2 : 1;
        // Ctrl+J: the depth the conversion dithered to.
        if (floatDitherBits && s.options && s.options->params.dither_params)
            s.outputDitherDepth = floatDitherBits;
    }
    s.sdrGammaCurve = s.hdrSdrGammaCurve = 0;
    s.sdrUnchanged = false;
    s.outputGamma = 1;
    QueryPerformanceCounter(&end);
    s.renderGpu.End(s.context.Get());
    if (rendered)
    {
        s.renderCpu.Add(GetTickCount64(), 1000. * (end.QuadPart - begin.QuadPart) / frequency.QuadPart);
        s.renderProbe.Record(GetTickCount64(), s.renderCpu.last);
        s.TraceRender(GetTickCount64());
    }
    const bool submitted = pl_swapchain_submit_frame(s.swapchain);
    if (!rendered || !submitted)
        return E_FAIL;
#ifdef PLACEBO_TEST_PRESENT_PIXELS
    s.ProbePresent();
#endif
    s.swapPending = true;
    s.pendingDue = due;
    s.pendingTimed = timed;
    s.pendingTextureFormat = textureFormat;
    if (holdSwap && timed)
    {
        // Start the GPU now; the picture waits for its moment fully rendered.
        s.context->Flush();
        return S_OK;
    }
    s.FinishSwap();
    return S_OK;
}

HRESULT PlaceboBackend::Swap()
{
    auto& s = *state;
    std::lock_guard guard(s.lock);
    if (!s.swapPending)
        return S_FALSE;
    s.FinishSwap();
    return S_OK;
}

HRESULT
PlaceboBackend::RenderOffscreen(int width,
                                int height,
                                std::vector<uint8_t>& rgba,
                                bool hdrTarget,
                                int textureDepth,
                                bool windowGeometry,
                                float lens)
{
    auto& s = *state;
    std::lock_guard guard(s.lock);
    if (!s.valid || width <= 0 || height <= 0)
        return E_INVALIDARG;
    HRESULT applied = s.ApplySettings();
    if (FAILED(applied))
        return applied;
    if (s.settings.hdrMode == 2)
        hdrTarget = false;
    if (textureDepth != 8 && textureDepth != 16)
        return E_INVALIDARG;
    pl_fmt format = pl_find_named_fmt(s.d3d->gpu, textureDepth == 16 ? "rgba16" : "rgba8");
    if (!format || !(format->caps & PL_FMT_CAP_RENDERABLE) || !(format->caps & PL_FMT_CAP_HOST_READABLE))
        return E_FAIL;
    pl_tex_params params = {};
    params.w = width;
    params.h = height;
    params.format = format;
    params.renderable = true;
    params.host_readable = true;
    params.blit_dst = true;
    pl_tex tex = pl_tex_create(s.d3d->gpu, &params);
    if (!tex)
        return E_FAIL;
    pl_frame target = {};
    target.num_planes = 1;
    target.planes[0].texture = tex;
    target.planes[0].components = 4;
    for (int i = 0; i < 4; i++)
        target.planes[0].component_mapping[i] = i;
    target.crop = {0.f, 0.f, static_cast<float>(width), static_cast<float>(height)};
    target.color = pl_color_space_srgb;
    target.repr.sys = PL_COLOR_SYSTEM_RGB;
    target.repr.levels = PL_COLOR_LEVELS_FULL;
    target.repr.alpha = PL_ALPHA_INDEPENDENT;
    target.color.hdr.max_luma = s.SdrTargetNits();
    // Shown by viewers as it is, like the window with Display Gamma Auto.
    if (!hdrTarget && pl_color_space_is_hdr(&s.image.color) && !s.settings.iccEnabled)
    {
        target.color.transfer = PL_COLOR_TRC_GAMMA22;
        target.color.hdr.min_luma = PL_COLOR_HDR_BLACK;
    }
    if (hdrTarget)
    {
        target.color = pl_color_space_hdr10;
        // As the window's swapchain, which takes over the film's black.
        target.color.hdr.min_luma = s.image.color.hdr.min_luma;
        const float display = s.settings.hdrMode == 3 ? s.DisplayPeak() : 0;
        target.color.hdr.max_luma = s.settings.hdrNits > 0 ? s.settings.hdrNits : display > 0 ? display : 1000;
    }
    bool ok;
    {
        BackgroundCompile::InPlace complete; // a saved image waits for its shaders
        // A saved image does not change what the window shows.
        const auto window = [&]
        {
            std::lock_guard guard(s.shownLock);
            return s.shown;
        }();
        ok = s.Render(target, hdrTarget, false, windowGeometry, lens);
        {
            std::lock_guard guard(s.shownLock);
            s.shown = window;
        }
    }
    rgba.resize(static_cast<size_t>(width) * height * format->texel_size);
    pl_tex_transfer_params transfer = {};
    transfer.tex = tex;
    transfer.ptr = rgba.data();
    if (ok)
        ok = pl_tex_download(s.d3d->gpu, &transfer);
    pl_tex_destroy(s.d3d->gpu, &tex);
    return ok ? S_OK : E_FAIL;
}

void PlaceboBackend::Flush(bool preserveBlackBars)
{
    auto& s = *state;
    std::lock_guard guard(s.lock);
    if (s.swapchain)
        s.MeasurePresentation(0, false);
    s.presentation.Reset(false, true);
    s.presentationTimed = false;
    s.backlog.Reset();
    s.renderCpu.Reset();
    s.renderProbe.Reset();
    s.presentCpu.Reset();
    s.renderGpu.Reset();
    s.statisticsText.clear();
    s.imageAnalysis.Reset();
    if (preserveBlackBars)
        s.blackBars.Discontinuity();
    else
        s.blackBars.Reset();
    s.ClearFrame();
    s.history.clear();
    if (s.renderer)
        pl_renderer_flush_cache(s.renderer);
    s.rtx.Reset();
}

void PlaceboBackend::HoldForResize(bool hold)
{
    auto& s = *state;
    if (s.resizeHold.exchange(hold) && !hold)
        s.resizeResumed = true;
}

HRESULT PlaceboBackend::TryPresent(bool blackWhenEmpty)
{
    auto& s = *state;
    std::unique_lock guard(s.lock, std::try_to_lock);
    // A rendered picture waits for its refresh; the next one comes anyway.
    if (!guard.owns_lock() || s.swapPending)
        return HRESULT_FROM_WIN32(ERROR_BUSY);
    s.presentationTimed = false;
    // Stopped: the desktop goes back to its own colorimetry.
    if (blackWhenEmpty && !s.valid)
        s.nativeHdr.SignalBt2020(nullptr, false);
    if (blackWhenEmpty && !s.valid && s.nativeHdr.Active())
    {
        s.DestroySwapchain();
        if (!s.nativeHdr.Restore())
            return E_FAIL;
    }
    if (!blackWhenEmpty || s.valid || !s.swapchain || !s.window)
        return Present();
    // A stopped renderer has no valid image, but still owns a DXGI surface.
    // Clear that surface through the GPU; GDI must not paint over a swapchain.
    // This is an untimed redraw, not another video frame or measurement sample.
    RECT client = {};
    if (!GetClientRect(s.window, &client))
        return HRESULT_FROM_WIN32(GetLastError());
    int width = client.right, height = client.bottom;
    if (width <= 0 || height <= 0)
        return S_FALSE;
    if (!pl_swapchain_resize(s.swapchain, &width, &height))
        return E_FAIL;
    pl_swapchain_frame frame = {};
    if (!pl_swapchain_start_frame(s.swapchain, &frame))
        return E_FAIL;
    const float black[4] = {0.f, 0.f, 0.f, 1.f};
    pl_tex_clear(s.d3d->gpu, frame.fbo, black);
    if (!pl_swapchain_submit_frame(s.swapchain))
        return E_FAIL;
#ifdef PLACEBO_TEST_PRESENT_PIXELS
    s.ProbePresent();
#endif
    pl_swapchain_swap_buffers(s.swapchain);
    return S_OK;
}
#ifdef PLACEBO_TEST_PRESENT_PIXELS
void PlaceboBackend::SetPresentProbeForTest(std::function<void(ID3D11Texture2D*)> probe)
{
    state->presentProbe = std::move(probe);
}

void PlaceboBackend::SetPresentColorProbeForTest(std::function<void(const pl_color_space&)> probe)
{
    state->presentColorProbe = std::move(probe);
}
#endif
// Before the swapchain exists, GDI owns the loading background. Once DXGI
// presents, leave its surface alone; never wait for the rendering thread here.
bool PlaceboBackend::PaintLoadingBackground(HDC dc)
{
    auto& s = *state;
    std::unique_lock guard(s.lock, std::try_to_lock);
    if (!guard.owns_lock() || s.swapchain || s.nativeSwapchain.Active() || !s.window || !dc)
        return false;
    RECT client = {};
    if (!GetClientRect(s.window, &client))
        return false;
    return FillRect(dc, &client, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH))) != 0;
}

void PlaceboBackend::SetHostWindowSize(int width, int height)
{
    auto& s = *state;
    std::lock_guard guard(s.lock);
    s.hostWindowW = width;
    s.hostWindowH = height;
    s.targetPending = false;
}

void PlaceboBackend::SetGeometry(const RECT& source, const RECT& target)
{
    auto& s = *state;
    std::lock_guard guard(s.lock);
    s.source = source;
    if (!EqualRect(&s.targetRect, &target))
    {
        s.targetChangedAt = GetTickCount64();
        s.targetPending = true;
    }
    s.targetRect = target;
    for (auto& entry : s.history)
    {
        auto& f = *entry.second;
        f.image.crop =
            IsRectEmpty(&source)
                ? pl_rect2df{0, 0, float(f.description.width), float(f.description.height)}
                : pl_rect2df{float(source.left), float(source.top), float(source.right), float(source.bottom)};
    }
    if (s.valid)
    {
        // Only the crop follows the new rectangle. Describing the held picture
        // anew from its media type undid what the import set after Describe:
        // a paused Dolby Vision picture lost its third plane and turned green
        // (issue 76). A new RTX key makes RTX scale the new crop.
        s.image.crop =
            IsRectEmpty(&source)
                ? pl_rect2df{0, 0, float(s.description.width), float(s.description.height)}
                : pl_rect2df{float(source.left), float(source.top), float(source.right), float(source.bottom)};
        s.rtxKey = (uint64_t(1) << 63) | (++s.rtxSerial << 2);
        if (s.mixing)
            for (auto& f : s.mixFrames)
                f.crop = s.image.crop;
    }
}

SIZE PlaceboBackend::ShownWindow() const
{
    std::lock_guard guard(state->shownLock);
    return {state->shown.width, state->shown.height};
}

bool PlaceboBackend::PictureAt(float x, float y, float& pictureX, float& pictureY) const
{
    std::lock_guard guard(state->shownLock);
    const auto& [source, target, width, height, rotation, flip] = state->shown;
    if (target.x1 <= target.x0 || target.y1 <= target.y0)
        return false;
    const auto point = MapToSource(source, target, x, y, rotation, flip);
    pictureX = point.first;
    pictureY = point.second;
    return true;
}

HRESULT PlaceboBackend::SetRotation(int degrees)
{
    if (degrees < 0 || degrees >= 360 || degrees % 90)
        return E_INVALIDARG;
    std::lock_guard guard(state->lock);
    state->rotation = degrees;
    return S_OK;
}

int PlaceboBackend::Rotation() const
{
    std::lock_guard guard(state->lock);
    return state->rotation;
}

void PlaceboBackend::SetFlip(bool mirror)
{
    std::lock_guard guard(state->lock);
    state->flip = mirror;
}

PlaceboBackend::DisplayHdrInput PlaceboBackend::DisplayHdr() const
{
    const int input = state->displayHdrInput.load();
    return {(input & 1) != 0, (input & 2) != 0, (input & 4) != 0};
}

void PlaceboBackend::SetDisplayHdrListener(std::function<void()> listener)
{
    state->displayHdrListener = std::move(listener);
}

void PlaceboBackend::SetDisplayHdrState(int enabled, bool rebuildOutput)
{
    state->displayHdrState = enabled;
    state->outputStale = true;
    if (rebuildOutput)
        state->displayHdrRebuild = true;
}

std::wstring PlaceboBackend::StatisticsSnapshot() const
{
    std::lock_guard guard(state->lock);
    return state->statisticsText;
}

bool PlaceboBackend::Flip() const
{
    std::lock_guard guard(state->lock);
    return state->flip;
}

ID3D11Device* PlaceboBackend::Device() const
{
    return state->d3d ? state->d3d->device : nullptr;
}

ID3D11Device* PlaceboBackend::EnsureDevice()
{
    auto& s = *state;
    std::lock_guard guard(s.lock);
    return SUCCEEDED(s.EnsureDevice()) ? s.d3d->device : nullptr;
}

bool PlaceboBackend::DrawnPlainly() const
{
    return state->drawnPlainly.load();
}

std::string PlaceboBackend::LastError() const
{
    std::lock_guard guard(state->errorLock);
    return state->error;
}

int PlaceboBackend::OutputTextureFormat() const
{
    return state->outputTextureFormat.load();
}

int PlaceboBackend::OutputLevels() const
{
    return state->outputLevels.load();
}

int PlaceboBackend::OutputDitherDepth() const
{
    return state->outputDitherDepth.load();
}

int PlaceboBackend::SharpenState() const
{
    return state->sharpenState.load();
}

void PlaceboBackend::ShowStatistics(bool enabled)
{
    state->showStatistics = enabled;
}

void PlaceboBackend::SetSourceInterlaced(bool interlaced)
{
    state->sourceInterlaced = interlaced;
}

void PlaceboBackend::SetQueueFill(int cpu, int cpuSize, int gpu, int gpuSize)
{
    state->cpuQueued = cpu;
    state->cpuQueueSize = cpuSize;
    state->gpuQueued = gpu;
    state->gpuQueueSize = gpuSize;
}

void PlaceboBackend::MeasureFieldOrder(uint64_t current, uint64_t next)
{
    auto& s = *state;
    std::lock_guard guard(s.lock);
    if (!s.d3d || s.fieldOrder.votes.decided)
        return;
    auto a = s.history.find(current), b = s.history.find(next);
    if (a == s.history.end() || b == s.history.end())
        return;
    const auto& first = a->second->description;
    const auto& second = b->second->description;
    if (first.width != second.width || first.height != second.height || first.format != second.format)
        return;
    s.fieldOrder.MeasureNow(
        s.d3d, s.context.Get(), a->second->image, b->second->image, current, next, first.width, first.height);
}

bool PlaceboBackend::MeasureFilm(uint64_t current, uint64_t previous, bool topFirst, FilmCadence::Measure& out)
{
    auto& s = *state;
    std::lock_guard guard(s.lock);
    const auto found = s.history.find(current);
    if (!s.d3d || found == s.history.end())
        return false;
    const auto& f = *found->second;
    return s.film.Measure(
        s.log, s.d3d->gpu, f.image, f.description.width, f.description.height, current, previous, topFirst, out);
}

HRESULT PlaceboBackend::WeaveFilm(uint64_t current, uint64_t previous, bool topFirst, uint64_t& id)
try
{
    auto& s = *state;
    std::lock_guard guard(s.lock);
    const auto a = s.history.find(current), b = s.history.find(previous);
    if (!s.d3d || a == s.history.end() || b == s.history.end())
        return VFW_E_WRONG_STATE;
    const auto& first = a->second->image;
    const auto& second = b->second->image;
    auto woven = std::make_unique<State::StoredFrame>();
    woven->gpu = s.d3d->gpu;
    woven->image = first;
    woven->description = a->second->description;
    if (!s.film.Weave(s.log, s.d3d->gpu, topFirst ? first : second, topFirst ? second : first, woven->planes))
        return E_FAIL;
    for (int i = 0; i < first.num_planes; i++)
        woven->image.planes[i].texture = woven->planes[i];
    id = s.nextFrame++;
    s.history.emplace(id, std::move(woven));
    return S_OK;
}
catch (const std::bad_alloc&)
{
    return E_OUTOFMEMORY;
}

void PlaceboBackend::SetFilm(bool searching, int playing)
{
    state->filmSearching = searching;
    state->filmPlaying = playing;
}

int PlaceboBackend::DetectedFieldOrder() const
{
    return state->fieldOrder.detected;
}

int PlaceboBackend::FieldOrderCorrected() const
{
    return state->fieldOrderCorrected;
}

void PlaceboBackend::SetFieldOrderCorrected(int order)
{
    if (state->fieldOrderCorrected.exchange(order) != order)
        Trace("Field order from the picture: %s",
              order == 1   ? "top field first, flags say bottom"
              : order == 2 ? "bottom field first, flags say top"
                           : "as flagged");
}

void PlaceboBackend::ShowMessage(const std::wstring& text)
{
    std::lock_guard guard(state->messageLock);
    state->message = text;
    state->messageUntil = GetTickCount64() + 2000;
}

void PlaceboBackend::RequestStatistics()
{
    const auto now = GetTickCount64();
    state->statisticsWantedUntil = now + 5000;
    // Longer: a pause between two questions must not start the measurement over.
    state->pictureWantedUntil = now + 60000;
}

bool PlaceboBackend::StatisticsVisible() const
{
    return state->showStatistics.load();
}

void PlaceboBackend::ObserveClock(int64_t qpc, int64_t clock)
{
    LARGE_INTEGER frequency = {};
    QueryPerformanceFrequency(&frequency);
    std::lock_guard guard(state->lock);
    state->clockFit.Add(double(qpc) / double(frequency.QuadPart), double(clock) / 1e7);
}

void PlaceboBackend::ResetClockMeasurement()
{
    std::lock_guard guard(state->lock);
    state->clockFit.Reset();
}

int64_t PlaceboBackend::ClockDeviationPpb() const
{
    std::lock_guard guard(state->lock);
    return state->clockFit.Span() >= ClockStatistics::MeasuringSeconds ? std::llround(state->clockFit.Deviation() * 1e9)
                                                                       : INT64_MIN;
}

uint64_t PlaceboBackend::RtxFrames() const
{
    std::lock_guard guard(state->lock);
    return state->rtx.Evaluations();
}

void PlaceboBackend::SetContentProfile(const std::wstring& label)
{
    auto& s = *state;
    std::lock_guard guard(s.lock);
    s.contentProfile = label;
}

void PlaceboBackend::SetSourceCodec(const std::string& codec)
{
    auto& s = *state;
    std::lock_guard guard(s.lock);
    if (s.sourceCodec != codec)
    {
        s.sourceCodec = codec;
        s.statisticsText.clear();
    }
}

void PlaceboBackend::SetStreamInfo(const std::wstring& audioInput,
                                   const std::wstring& audioOutput,
                                   double videoBitrate,
                                   double fileBitrate)
{
    auto& s = *state;
    std::lock_guard guard(s.lock);
    if (s.audioInput != audioInput || s.audioOutput != audioOutput || s.videoBitrate != videoBitrate ||
        s.fileBitrate != fileBitrate)
    {
        s.audioInput = audioInput;
        s.audioOutput = audioOutput;
        s.videoBitrate = videoBitrate;
        s.fileBitrate = fileBitrate;
        s.statisticsText.clear();
    }
}

void PlaceboBackend::SetStatisticsInput(double fps, double rate, bool direct, int dropped)
{
    auto& s = *state;
    std::lock_guard guard(s.lock);
    s.statisticsRate = PlaybackRate(rate);
    s.statisticsFileFps = fps;
    s.statisticsFps = fps * s.statisticsRate;
    s.statisticsDirect = direct;
    s.statisticsDropped = dropped;
    std::lock_guard dropGuard(s.dropsLock);
    s.drops.Observe(dropped);
}

void PlaceboBackend::CountSkippedFrame()
{
    auto& s = *state;
    std::lock_guard guard(s.dropsLock);
    s.drops.Skip();
}

void PlaceboBackend::RestartDropMeasurement(int rawBeforeReset)
{
    auto& s = *state;
    std::lock_guard guard(s.dropsLock);
    s.drops.Observe(rawBeforeReset);
    s.drops.RestartSource();
}

void PlaceboBackend::SetPresentationTiming(
    int64_t due, bool running, int64_t mediaTime, int refreshLead, int64_t refreshQpc)
{
    auto& s = *state;
    std::lock_guard guard(s.lock);
    s.presentationDue = due;
    s.presentationMediaTime = mediaTime;
    s.presentationRefresh = refreshLead ? refreshQpc : 0;
    s.presentationTimed = running && due > 0;
    s.presentationLead = refreshLead;
}

int PlaceboBackend::PresentAheadCeiling() const
{
    return state->presentCeiling;
}

bool PlaceboBackend::VsyncGrid(int64_t& qpc, uint32_t& refresh, double& period) const
{
    auto& s = *state;
    std::lock_guard guard(s.lock);
    LARGE_INTEGER now = {}, frequency = {};
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&frequency);
    if (s.resumeDisplayPeriod.load() > 0 || !s.lastSyncQpc || !s.stableCadence || !(s.measuredPeriod > 0) ||
        now.QuadPart - s.lastSyncQpc > frequency.QuadPart / 2)
        return false;
    qpc = s.lastSyncQpc;
    refresh = s.lastSyncRefresh;
    period = s.measuredPeriod * frequency.QuadPart / 1e7;
    return true;
}

void PlaceboBackend::ResetPresentationMeasurement(bool counters)
{
    state->measurementReset.fetch_or(counters ? 2u : 1u);
}

void PlaceboBackend::RestartPresentationAfterPause(double displayPeriod)
{
    state->resumeDisplayPeriod = displayPeriod;
}

void PlaceboBackend::ResetStatistics()
{
    state->measurementReset.fetch_or(2u | 4u);
}

MeasurementSnapshot PlaceboBackend::Measurements() const
{
    auto& s = *state;
    std::lock_guard guard(s.lock);
    s.ApplyMeasurementReset();
    MeasurementSnapshot out;
    out.feedback = s.presentation.feedback;
    out.timing = s.presentation.timing;
    out.countersAvailable = s.presentation.haveCounters;
    out.drops = s.DropTotal();
    out.skipped = s.SkipTotal();
    out.pending = s.presentation.pending;
    out.submissions = s.presentation.submissions;
    out.confirmed = s.presentation.confirmed;
    out.repeats = s.presentation.repeatedRefreshes;
    out.glitches = s.presentation.glitches;
    out.resets = s.presentation.resets;
    const auto now = GetTickCount64();
    out.renderCpuSamples = s.renderCpu.count;
    out.renderGpuSamples = s.renderGpu.duration.count;
    out.presentCpuSamples = s.presentCpu.count;
    out.renderCpuAverage = s.renderCpu.Average();
    out.renderCpuMax = s.renderCpu.Maximum(now);
    out.renderGpuAverage = s.renderGpu.duration.Average();
    out.renderGpuMax = s.renderGpu.duration.Maximum(now);
    out.presentCpuAverage = s.presentCpu.Average();
    out.presentCpuMax = s.presentCpu.Maximum(now);
    return out;
}

int PlaceboBackend::CacheLoadedObjects() const
{
    return state->shaderCache.Loaded();
}

int PlaceboBackend::CacheObjects() const
{
    return state->shaderCache.Objects();
}

BlackBarStatus PlaceboBackend::BlackBars() const
{
    auto& s = *state;
    std::lock_guard guard(s.lock);
    BlackBarStatus out;
    out.active = s.blackBars.detector.Bounds(s.description.width, s.description.height);
    out.measured = s.blackBars.detector.measured;
    out.failed = s.blackBars.failed;
    out.protectingSubtitles = s.blackBars.detector.subtitleProtection;
    out.samples = s.blackBars.detector.samples;
    return out;
}

double PlaceboBackend::PictureRatio() const
{
    std::lock_guard guard(state->lock);
    const double ratio = state->PictureRatio();
    return ratio > 0 && state->rotation % 180 ? 1 / ratio : ratio;
}

HRESULT PlaceboBackend::ImportDolbyVision(const VideoFrame& frame, IDvLayerSample* sample)
{
    if (!sample)
        return E_POINTER;
    DvFrameInfo info = {};
    HRESULT hr = sample->GetInfo(DvTransportVersion, sizeof(info), &info);
    if (FAILED(hr))
        return hr;
    if (info.version != DvTransportVersion || info.placeboApi != PL_API_VER || info.bytes != sizeof(info) ||
        !frame.dovi || info.width[0] != frame.width || info.height[0] != frame.height)
        return E_INVALIDARG;
    const int layers = frame.dovi->nlq_active ? 2 : 1;
    if (layers == 1 && (info.width[1] || info.height[1]))
        return E_INVALIDARG;
    ComPtr<ID3D11Texture2D> textures[2][3];
    ComPtr<ID3D11Device> device;
    for (int l = 0; l < layers; ++l)
    {
        if (!info.width[l] || !info.height[l])
            return E_INVALIDARG;
        for (int p = 0; p < 3; ++p)
        {
            hr = sample->GetPlane(l, p, &textures[l][p]);
            if (FAILED(hr) || !textures[l][p])
                return E_INVALIDARG;
            D3D11_TEXTURE2D_DESC desc = {};
            textures[l][p]->GetDesc(&desc);
            ComPtr<ID3D11Device> owner;
            textures[l][p]->GetDevice(&owner);
            if (!device)
                device = owner;
            if (owner.Get() != device.Get() || desc.Format != DXGI_FORMAT_R16_UNORM || desc.ArraySize != 1 ||
                desc.Width != (p ? (info.width[l] + 1) / 2 : info.width[l]) ||
                desc.Height != (p ? (info.height[l] + 1) / 2 : info.height[l]))
                return E_INVALIDARG;
        }
    }
    hr = Device() == device.Get() ? S_OK : SetDevice(device.Get());
    if (FAILED(hr))
        return hr;
    auto& s = *state;
    std::lock_guard guard(s.lock);
    hr = s.Ensure();
    if (FAILED(hr))
        return hr;
    s.ClearFrame();
    s.Describe(frame);
    s.image.num_planes = 3;
    s.image.repr.bits = {16, 10, 0};
    s.felEnhancement = {};
    s.felEnhancement.num_planes = layers == 2 ? 3 : 0;
    s.felEnhancement.color = frame.color;
    s.felEnhancement.repr.sys = PL_COLOR_SYSTEM_BT_2020_NC;
    s.felEnhancement.repr.levels = PL_COLOR_LEVELS_LIMITED;
    s.felEnhancement.repr.bits = {16, 10, 0};
    s.felEnhancement.crop = {0, 0, float(info.width[1]), float(info.height[1])};
    for (int l = 0; l < layers; ++l)
        for (int p = 0; p < 3; ++p)
        {
            pl_d3d11_wrap_params wrap = {};
            wrap.tex = textures[l][p].Get();
            auto& plane = l ? s.felEnhancement.planes[p] : s.image.planes[p];
            auto& texture = l ? s.felPlanes[p] : s.planes[p];
            texture = pl_d3d11_wrap(s.d3d->gpu, &wrap);
            if (!texture)
            {
                s.ClearFrame();
                return E_FAIL;
            }
            plane.texture = texture;
            plane.components = 1;
            plane.component_mapping[0] = p;
        }
    pl_frame_set_chroma_location(&s.image, PL_CHROMA_TOP_LEFT);
    if (layers == 2)
        pl_frame_set_chroma_location(&s.felEnhancement, PL_CHROMA_TOP_LEFT);
    s.image.enhancement_layer = layers == 2 ? &s.felEnhancement : nullptr;
    s.valid = true;
    s.mixing = false;
    return S_OK;
}
