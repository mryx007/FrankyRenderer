#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "Renderer/FilmCadence.h"
#include <windows.h>
#include <d3d11.h>
#include <libplacebo/colorspace.h>
#include <libplacebo/shaders/deinterlacing.h>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include <functional>
#include "Renderer/PixelLayout.h"
#include "Settings/ScalingSettings.h"
#include "Settings/ColorMappingSettings.h"
#include "Renderer/RendererExtras.h"
#include "Settings/BlackBarSettings.h"
#include "Settings/ShaderCatalog.h"
#include "Settings/TonalSettings.h"
#include "DolbyVision/DolbyVisionStatus.h"
#include <optional>

// Pure-power gammas x100 offered for the display and SDR gamma processing:
// 1.80 to 2.80 in steps of 0.05.
inline bool ValidGammaCurve(int value)
{
    return value >= 180 && value <= 280 && value % 5 == 0;
}

// Display Gamma: 0=auto, 1=BT.1886, 2=sRGB, or a pure power.
inline bool ValidDisplayGamma(int value)
{
    return (value >= 0 && value <= 2) || ValidGammaCurve(value);
}

struct VideoFrame
{
    int width = 0, height = 0, stride = 0;
    int aspectX = 0, aspectY = 0;
    PixelFormat format = PixelFormat::NV12;
    pl_color_space color = {};
    std::shared_ptr<const pl_dovi_metadata> dovi;
    DolbyVisionSource dvSource;
    bool dvLayered = false;
    // The picture carries HDR10+, also where Dolby Vision's values replaced it.
    bool hdr10Plus = false;
    pl_color_system matrix = PL_COLOR_SYSTEM_BT_709;
    pl_color_levels levels = PL_COLOR_LEVELS_LIMITED;
    pl_chroma_location chroma = PL_CHROMA_LEFT;
    bool bottomUp = false;
};

struct TemporalFrame
{
    uint64_t id = 0;
    int64_t start = 0, stop = 0;
    pl_field first = PL_FIELD_NONE;
};

struct RenderSettings
{
    TonalSettings tonal;
    UserShaderSettings userShaders;
    BlackBarSettings blackBars;
    int imagePosition = 0; // 0=center, 1=bottom, 2=top
    float anamorphic = 1;  // how much a projector lens widens the picture; 1=no lens
    RendererExtras extras;
    ColorMappingSettings colorMapping;
    float saturation = 1.f, contrast = 1.f, brightness = 0.f, gamma = 1.f;
    float hue = 0, temperature = 0;
    bool colorAdjustment = true;
    float sdrNits = 203.f;
    float hdrNits = 0, antiringing = 0, upscalerBlur = 0, downscalerBlur = 0;
    std::string toneMapping = "auto";
    int debandIterations = 1, ditherMethod = 0;
    float debandThreshold = 3, debandRadius = 16, debandGrain = 4;
    bool ditherTemporal = false;
    bool deband = false, hdrPassthrough = false, autoHdr = false;
    bool clippingProtection = false; // no longer used
    int deinterlacing = 1;           // 0=off, 1=Bwdif, 2=Yadif
    std::string upscaler = "ewa_lanczos", downscaler = "mitchell";
    std::string chromaUpscaler = "auto";
    int outputFormat = 0;
    int outputLevels = 0, displayDepth = 0; // levels: auto/full/limited; depth: 0=auto
    int hdrMode = 2;
    int windowsHdrToggle = 0; // WindowsHdr::Toggle
    bool peakDetect = true, allowDelayedPeak = false;
    bool shaderAutoOrder = true;
    float peakSmoothing = 20, sceneLow = 1, sceneHigh = 3, peakPercentile = 100;
    float contrastRecovery = 0, contrastSmoothness = 3.5f;
    int gamutMapping = 0;
    float kneeAdaptation = .4f, splineContrast = .5f, kneeMinimum = .1f, kneeMaximum = .8f;
    float blackCutoff = 1, perceptualStrength = .8f, softclipKnee = .7f;
    bool showClipping = false;
    int presentAhead = 0;
    int gpuQueue = 8;          // pictures Smooth Motion holds ahead, kept in the history
    int displayGammaCurve = 0; // 0=auto, 1=BT.1886, 2=sRGB, 180-280=pure power x100
    int displayContrast = 0;   // for HDR to SDR and BT.1886, 0 = infinite
    int displayPrimaries = 0;  // 0=auto (BT.709), 1=SMPTE C, 2=EBU/PAL, 3=BT.2020, 4=DCI-P3, 5=Display P3
    int sdrGammaCurve = 0;     // 0=off, 180-280=pure power x100
    int hdrSdrGammaCurve = 0;  // HDR tone mapped to SDR: 0=off, 1=like SDR, 180-280=pure power x100
    float motionThreshold = 0;
    bool adaptiveSharpen = false;
    float sharpenStrength = .5f;
    bool smoothMotion = false;
    bool rtxSuperResolution = false, rtxHdr = false;
    bool useDolbyVision = true; // statistics: Dolby Vision left out by the setting
    bool useHdr10Plus = true;
    bool imageAnalysis = false;
    bool statisticsOverTopBar = false;   // Ctrl+J may start in the black bar above the picture
    bool statisticsOverBottomBar = true; // Ctrl+J may reach over the black bar below the picture
    std::optional<ScalingSettings> scaling;
    bool linearDownscaling = true; // off: the image downscaler works in gamma light
    float motionRadius = 0;
    bool iccEnabled = false, lutEnabled = false, hdrLutEnabled = false;
    int iccIntent = 0;
    std::wstring iccPath, lutPath, hdrLutPath;
};

struct MeasurementSnapshot
{
    bool feedback = false, timing = false, countersAvailable = false;
    uint32_t pending = 0;
    uint64_t drops = 0, skipped = 0; // drops: real ones; skipped: video faster than the display
    uint64_t submissions = 0, confirmed = 0, repeats = 0, glitches = 0, resets = 0;
    uint64_t renderCpuSamples = 0, renderGpuSamples = 0, presentCpuSamples = 0;
    double renderCpuAverage = 0, renderCpuMax = 0, renderGpuAverage = 0, renderGpuMax = 0, presentCpuAverage = 0,
           presentCpuMax = 0;
};

struct IDvLayerSample;

class PlaceboBackend
{
    struct State;
    std::unique_ptr<State> state;
    // CPU memory planes uploaded while the backend is locked (formats other
    // than NV12/P010, and the fallback when staging is not possible).
    HRESULT UploadPlanes(const VideoFrame& frame, const uint8_t* data, size_t bytes);

  public:
    PlaceboBackend();
    ~PlaceboBackend();
    HRESULT SetWindow(HWND window);
    HRESULT SetHostShader(const char* source, int size);
    void BypassHostShader(bool bypass);
    HRESULT SetDevice(ID3D11Device* device, HANDLE decoderMutex = nullptr);
    HRESULT SetSettings(const RenderSettings& settings);
    using OverlayPainter = std::function<HRESULT(ID3D11Device*, ID3D11DeviceContext*, int, int, const RECT&)>;
    void SetOverlayPainter(OverlayPainter painter, bool inverseAlpha = false);
    HRESULT Upload(const VideoFrame& frame, const uint8_t* data, size_t bytes);
    HRESULT Import(const VideoFrame& frame, ID3D11Texture2D* texture, UINT slice);
    HRESULT ImportDolbyVision(const VideoFrame& frame, IDvLayerSample* sample);
    HRESULT CaptureUpload(const VideoFrame&, const uint8_t*, size_t, uint64_t&);
    HRESULT CaptureImport(const VideoFrame&, ID3D11Texture2D*, UINT, uint64_t&);
    HRESULT CaptureDolbyVision(const VideoFrame&, IDvLayerSample*, uint64_t&);
    HRESULT SelectField(uint64_t current, uint64_t previous, uint64_t next, pl_field field, pl_field first);
    HRESULT SelectMix(uint64_t current,
                      uint64_t previous,
                      uint64_t next,
                      pl_field field,
                      pl_field first,
                      pl_field following,
                      float position,
                      float duration,
                      uint64_t afterNext = 0);
    HRESULT SelectTemporalMix(const std::vector<TemporalFrame>& frames,
                              uint64_t current,
                              uint64_t previous,
                              uint64_t next,
                              pl_field field,
                              pl_field first,
                              int64_t timestamp,
                              float duration);
    // holdSwap: render and start the GPU, but hand the picture to DXGI only
    // at Swap (without Smooth Motion a frame renders ahead of its refresh).
    HRESULT Present(bool holdSwap = false);
    HRESULT Swap();
    void HoldForResize(bool hold);
    // The last picture was drawn plainly while its shaders compile in the
    // background; a paused picture is drawn again once they are ready.
    bool DrawnPlainly() const;
    HRESULT TryPresent(bool blackWhenEmpty = false);
#ifdef PLACEBO_TEST_PRESENT_PIXELS
    void SetPresentProbeForTest(std::function<void(ID3D11Texture2D*)>);
    void SetPresentColorProbeForTest(std::function<void(const pl_color_space&)>);
#endif
    bool PaintLoadingBackground(HDC dc);
    void SetGeometry(const RECT& source, const RECT& target);
    // The video window size the player set (IVideoWindow::SetWindowPosition).
    void SetHostWindowSize(int width, int height);
    void SetProcAmp(float brightness, float contrast, float hue, float saturation);
    HRESULT SetRotation(int degrees);
    int Rotation() const;
    void SetFlip(bool mirror);
    // The window size of the last picture, and the point of the decoded
    // picture that it shows at a place in the window; false without a picture.
    SIZE ShownWindow() const;
    bool PictureAt(float x, float y, float& pictureX, float& pictureY) const;
    bool Flip() const;
    HRESULT RenderOffscreen(int width,
                            int height,
                            std::vector<uint8_t>& rgba,
                            bool hdrTarget = false,
                            int textureDepth = 8,
                            bool windowGeometry = false,
                            float lens = 1.f);
    void Flush(bool preserveBlackBars = true);
    ID3D11Device* Device() const;
    // Creates the render device when no frame has done so yet.
    ID3D11Device* EnsureDevice();
    std::string LastError() const;
    int OutputTextureFormat() const; // positive=integer depth, negative=float depth
    int SharpenState() const;
    int CacheLoadedObjects() const;
    int CacheObjects() const;
    void ShowStatistics(bool enabled);
    // The decoder marks the video as interlaced, whether or not it is deinterlaced.
    void SetSourceInterlaced(bool interlaced);
    // Ctrl+J: pictures waiting in the CPU Queue and, with Smooth Motion, the
    // GPU Queue (gpuSize 0 = not in use).
    void SetQueueFill(int cpu, int cpuSize, int gpu, int gpuSize);
    // Field order measured from the picture while deinterlacing: 0 unknown,
    // 1 top field first, 2 bottom field first (FieldOrderAnalysis.h).
    int DetectedFieldOrder() const;
    // Measures two captured frames now (while the order is unknown), before
    // they are shown.
    void MeasureFieldOrder(uint64_t current, uint64_t next);
    // Film stored as 60 fields: how a captured frame's fields fit the frame
    // before it; false when there is nothing to compare.
    bool MeasureFilm(uint64_t current, uint64_t previous, bool topFirst, FilmCadence::Measure& out);
    // One picture from the first field of `current` and the second of `previous`.
    HRESULT WeaveFilm(uint64_t current, uint64_t previous, bool topFirst, uint64_t& id);
    // Keep more captured frames while film is looked for; shown in Ctrl+J.
    // playing: 0 no, 1 film, 2 whole pictures.
    void SetFilm(bool searching, int playing);
    // The statistics show a field order taken from the picture against the flags.
    void SetFieldOrderCorrected(int order);
    int FieldOrderCorrected() const;
    // Short text in the picture for about two seconds, e.g. after a shortcut.
    void ShowMessage(const std::wstring& text);
    bool StatisticsVisible() const;
    // Latest Ctrl+J text with its on-screen markup; empty while Ctrl+J is off.
    std::wstring StatisticsSnapshot() const;
    // Keeps the Ctrl+J text current for a few seconds while hidden, for the
    // control channel's status.
    void RequestStatistics();

    // What the window thread needs for the Windows HDR switch. The listener
    // runs on the render thread when it changes.
    struct DisplayHdrInput
    {
        bool known = false, hdrSource = false, rtxHdr = false;
    };

    DisplayHdrInput DisplayHdr() const;
    void SetDisplayHdrListener(std::function<void()> listener);
    // Windows HDR state found by the switch, as DXGI can report the old state
    // after a switch; -1 asks DXGI. rebuildOutput recreates the swapchain.
    void SetDisplayHdrState(int enabled, bool rebuildOutput);
    uint64_t RtxFrames() const;
    // The reference clock against real time (QPC), for the statistics; the
    // deviation in parts per billion, INT64_MIN while still measuring.
    void ObserveClock(int64_t qpc, int64_t clock);
    void ResetClockMeasurement();
    int64_t ClockDeviationPpb() const;
    void SetSourceCodec(const std::string& codec);
    // Ctrl+J audio rows (empty: no audio renderer) and bitrates in bit/s (0: unknown).
    void SetStreamInfo(const std::wstring& audioInput,
                       const std::wstring& audioOutput,
                       double videoBitrate,
                       double fileBitrate);
    // Statistics line for content profiles, e.g. "Anime" or "none (no file path)".
    void SetContentProfile(const std::wstring& label);
    // fps: the file's frame rate; rate: the player's playback rate.
    void SetStatisticsInput(double fps, double rate, bool directGpu, int dropped = -1);
    // refreshLead: Smooth Motion scheduled this present on its own display
    // refresh, this many refreshes ahead, so it cannot drift ahead of scanout.
    // refreshQpc: the refresh a tick presented refreshLead ahead belongs on.
    void SetPresentationTiming(
        int64_t dueQpc, bool running, int64_t mediaTime = -1, int refreshLead = 0, int64_t refreshQpc = 0);
    void ResetPresentationMeasurement(bool counters = false);
    void RestartPresentationAfterPause(double displayPeriod);
    // Ctrl+J from zero: lost pictures, DXGI counters, averages and peaks.
    void ResetStatistics();
    // Last observed vsync (QPC, absolute refresh count) and refresh period in
    // QPC units; false while DXGI feedback is missing, stale or irregular.
    bool VsyncGrid(int64_t& qpc, uint32_t& refresh, double& period) const;
    // Highest number of refreshes Smooth Motion may present ahead without the
    // frame latency limit blocking Present.
    int PresentAheadCeiling() const;
    void RestartDropMeasurement(int rawBeforeReset);
    // A frame left out because the video is faster than the display.
    void CountSkippedFrame();
    MeasurementSnapshot Measurements() const;
    BlackBarStatus BlackBars() const;
    // Width to height of the movie picture without its black bars, as shown;
    // 0 while it is not measured. RequestStatistics starts the measurement.
    double PictureRatio() const;
    int OutputLevels() const;
    int OutputDitherDepth() const;
};
