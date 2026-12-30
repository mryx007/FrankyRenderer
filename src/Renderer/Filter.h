#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "DirectShow/external/BaseClasses/streams.h"
#include <d3d11.h>
#include <d3d9.h>
#include <evr9.h>
#include "DirectShow/Include/ID3DVideoMemoryConfiguration.h"
#include "DirectShow/Include/ISubRender11.h"
#include "Renderer/XySubConsumer.h"
#include "DirectShow/Include/FilterInterfaces.h"
#include "DirectShow/Include/FilterInterfacesImpl.h"
#include "Renderer/MediaFormat.h"
#include "Renderer/MotionTiming.h"
#include "Settings/Settings.h"
#include "Settings/ContentProfiles.h"
#include "Settings/FolderLut.h"
#include "Renderer/FieldSample.h"
#include "Renderer/Diagnostics.h"
#include "DolbyVision/Processor.h"
#include "Renderer/DisplayModes.h"
#include "Renderer/WindowsHdrSwitch.h"
#include "Settings/CustomShaders.h"
#include "Renderer/InboundQueue.h"
#include "Renderer/DvdMenu.h"
#include <wrl/client.h>
#include <atomic>
#include <map>
#include <mutex>
#include <thread>

class Renderer;
struct ModePause;

class DecoderPin final : public CRendererInputPin,
                         public ID3D11DecoderConfiguration,
                         public ID3D11DecoderTextureConfiguration,
                         public IKsPropertySet
{
    Renderer* owner;
    std::atomic<unsigned> queried = 0;
    std::atomic<bool> nativeDecoder = false;
    // Our allocator, and the top-down RGB type the upstream filter accepted.
    class SideDataAllocator* ownAllocator = nullptr;
    CMediaType layoutType;
    bool wantLayout = false;
    // The type of a reconnect during playback, for the next picture.
    std::mutex reconnectLock;
    CMediaType reconnected;
    bool hasReconnected = false;

  public:
    DecoderPin(Renderer*, HRESULT*);
    // Bottom-up RGB: ask the upstream filter to write top-down instead, as MPC
    // Video Renderer does. Filters such as DirectVobSub otherwise disagree
    // with the renderer about the row order and the picture turns upside down.
    void RequestLayout(IPin* upstream);
    // Gives our allocator's buffers the requested type (caller holds m_pLock).
    void HandOverLayout();
    // Filters such as VapourSynth Filter reconnect while connected, for example
    // after loading a new script, and give up playback if that is refused.
    STDMETHODIMP ReceiveConnection(IPin*, const AM_MEDIA_TYPE*) override;
    bool TakeReconnected(CMediaType& type);
    // A picture brought its type: stop handing the top-down request out.
    void TypeArrived();
    STDMETHODIMP NotifyAllocator(IMemAllocator*, BOOL) override;
    DECLARE_IUNKNOWN
    STDMETHODIMP NonDelegatingQueryInterface(REFIID, void**) override;
    STDMETHODIMP GetAllocator(IMemAllocator**) override;
    STDMETHODIMP GetAllocatorRequirements(ALLOCATOR_PROPERTIES*) override;
    HRESULT BreakConnect() override;
    STDMETHODIMP ActivateD3D11Decoding(ID3D11Device*, ID3D11DeviceContext*, HANDLE, UINT) override;
    UINT STDMETHODCALLTYPE GetD3D11AdapterIndex() override;
    // IKsPropertySet: the renderer's properties (copy protection, frame step).
    STDMETHODIMP Set(REFGUID, DWORD, LPVOID, DWORD, LPVOID, DWORD) override;
    STDMETHODIMP Get(REFGUID, DWORD, LPVOID, DWORD, LPVOID, DWORD, DWORD*) override;
    STDMETHODIMP QuerySupported(REFGUID, DWORD, DWORD*) override;

    UINT STDMETHODCALLTYPE GetD3D11TextureBindFlags() override;

    UINT STDMETHODCALLTYPE GetD3D11TextureMiscFlags() override
    {
        return 0;
    }

    STDMETHODIMP BeginFlush() override;
    STDMETHODIMP NewSegment(REFERENCE_TIME, REFERENCE_TIME, double) override;
    STDMETHODIMP EndOfStream() override;
    // The decoder's pictures go to the CPU Queue; the presentation thread
    // delivers them (Renderer::PresentInbound).
    STDMETHODIMP Receive(IMediaSample*) override;
    // Run on the presentation thread, in stream order.
    HRESULT DeliverSample(IMediaSample*);
    HRESULT DeliverSegment(REFERENCE_TIME, REFERENCE_TIME, double);
    HRESULT DeliverEndOfStream();
    void DeliverReconnect(const CMediaType&);
};

class VideoWindow final : public CBaseControlWindow
{
    Renderer* owner;
    HRESULT SetHiddenStyle(long, int);
    HANDLE thread = nullptr, ready = nullptr;
    DWORD threadId = 0;
    HRESULT prepared = E_UNEXPECTED;
    static DWORD WINAPI WindowThread(void*);
    HRESULT PrepareOnThread();

  public:
    VideoWindow(Renderer*, CCritSec*, IUnknown*, HRESULT*);
    ~VideoWindow();
    HRESULT PrepareWindow() override;
    HRESULT DoneWithWindow() override;
    HRESULT UninitialiseWindow() override;
    LPTSTR GetClassWindowStyles(DWORD*, DWORD*, DWORD*) override;
    STDMETHODIMP put_Owner(OAHWND) override;
    STDMETHODIMP put_WindowStyle(long) override;
    STDMETHODIMP put_WindowStyleEx(long) override;
    STDMETHODIMP put_Visible(long) override;
    STDMETHODIMP put_WindowState(long) override;
    STDMETHODIMP SetWindowPosition(long, long, long, long) override;
    BOOL OnSize(LONG, LONG) override;
    INT_PTR OnReceiveMessage(HWND, UINT, WPARAM, LPARAM) override;
};

class VideoControl final : public CBaseControlVideo
{
    Renderer* owner;
    // The format as IBasicVideo reports it: a positive height also for
    // top-down RGB, whose connection format stores a negative one.
    VIDEOINFOHEADER reported = {};
    SIZE ReportedSize() const;

  public:
    VideoControl(Renderer*, CCritSec*, IUnknown*, HRESULT*);
    HRESULT IsDefaultTargetRect() override;
    HRESULT SetDefaultTargetRect() override;
    HRESULT SetTargetRect(RECT*) override;
    HRESULT GetTargetRect(RECT*) override;
    HRESULT IsDefaultSourceRect() override;
    HRESULT SetDefaultSourceRect() override;
    HRESULT SetSourceRect(RECT*) override;
    HRESULT GetSourceRect(RECT*) override;
    STDMETHODIMP GetCurrentImage(long*, long*) override;
    HRESULT GetStaticImage(long*, long*) override;
    VIDEOINFOHEADER* GetVideoFormat() override;
    STDMETHODIMP GetPreferredAspectRatio(long*, long*) override;
};

// What the DVD Navigator asks to find the menu button under the mouse: with
// both interfaces it does not compute the picture's place itself. Players that
// find them too still place the video through IBasicVideo and IVideoWindow.
class DvdPicture final : public IMFVideoPositionMapper, public IMFVideoDisplayControl
{
    Renderer* owner;
    std::atomic<DWORD> aspectMode = MFVideoARMode_PreservePicture;
    std::atomic<HWND> host = nullptr;

  public:
    explicit DvdPicture(Renderer* renderer) : owner(renderer) {}

    STDMETHODIMP QueryInterface(REFIID, void**) override;
    STDMETHODIMP_(ULONG) AddRef() override;
    STDMETHODIMP_(ULONG) Release() override;
    STDMETHODIMP MapOutputCoordinateToInputStream(float, float, DWORD, DWORD, float*, float*) override;
    STDMETHODIMP GetNativeVideoSize(SIZE*, SIZE*) override;
    STDMETHODIMP GetIdealVideoSize(SIZE*, SIZE*) override;
    STDMETHODIMP SetVideoPosition(const MFVideoNormalizedRect*, const LPRECT) override;
    STDMETHODIMP GetVideoPosition(MFVideoNormalizedRect*, LPRECT) override;
    STDMETHODIMP SetAspectRatioMode(DWORD) override;
    STDMETHODIMP GetAspectRatioMode(DWORD*) override;
    STDMETHODIMP SetVideoWindow(HWND) override;
    STDMETHODIMP GetVideoWindow(HWND*) override;
    STDMETHODIMP RepaintVideo() override;
    STDMETHODIMP GetCurrentImage(BITMAPINFOHEADER*, BYTE**, DWORD*, LONGLONG*) override;
    STDMETHODIMP SetBorderColor(COLORREF) override;
    STDMETHODIMP GetBorderColor(COLORREF*) override;
    STDMETHODIMP SetRenderingPrefs(DWORD) override;
    STDMETHODIMP GetRenderingPrefs(DWORD*) override;
    STDMETHODIMP SetFullscreen(BOOL) override;
    STDMETHODIMP GetFullscreen(BOOL*) override;
};

// HDR metadata read from the local file for one sample (see Renderer::fileMetadata).
struct FileMetadata
{
    std::vector<BYTE> dovi, hdr10Plus;
    StaticHdr container;
};

class Renderer final : public CBaseVideoRenderer,
                       public IAMFilterMiscFlags,
                       public ISpecifyPropertyPages,
                       public ISubRender11,
                       public ISubRenderConsumer2,
                       public IPlaceboSettings,
                       public IPlaceboDiagnostics,
                       public IMFGetService,
                       public IMFVideoProcessor,
                       public IKsPropertySet,
                       public CExFilterConfigImpl
{
#ifdef PLACEBO_TEST_PRESENT_PIXELS
    friend class RendererRestartTest;
#endif
    friend class DecoderPin;
    friend class VideoWindow;
    friend class VideoControl;
    friend class DvdPicture;
    friend struct ControlTarget;
    PlaceboBackend backend;
    DXVA2_ProcAmpValues procAmp = {{0, 0}, {0, 1}, {0, 0}, {0, 1}};
    DvProcessor dv;
    MediaFormat format;
    PlaceboSettings settings;
    PlaceboStatus status;
    PlaceboDiagnostics diagnostics;
    std::mutex statusLock;
    // Covers preprocessing and temporal delivery outside CBaseRenderer::Receive.
    // Flush/Stop must wake the base scheduler before waiting on this lock.
    CCritSec receiveLock;

    // The CPU Queue between the decoder and the presentation thread, which
    // does everything the decoder's thread did before: preprocessing,
    // scheduling and presenting. The decoder only waits while it is full.
    struct Inbound
    {
        enum class Kind
        {
            Sample,
            Segment,
            End,
            Format
        } kind = Kind::Sample;
        Microsoft::WRL::ComPtr<IMediaSample> sample;
        CMediaType type; // Format: a reconnect, for the pictures after it
        REFERENCE_TIME start = 0, stop = 0;
        double rate = 1;
    };

    InboundQueue<Inbound> inbound;
    std::thread presenter;
    std::once_flag presenterStarted;
    std::atomic<int> cpuQueueSize = 16;
    // The first error of the presentation thread, returned to the decoder.
    std::atomic<HRESULT> inboundError = S_OK;
    DvdMenu dvd;
    // The queues in use: short in a DVD menu, so that the highlight follows
    // the mouse at once.
    int CpuQueue() const;
    int GpuQueue() const;
    HRESULT Enqueue(Inbound&&);
    void PresentInbound();
    // While the decoder delivers nothing, Smooth Motion shows the pictures of
    // its GPU Queue. True when it presented one.
    bool PresentFromGpuQueue();
    // Pictures wait for the following one (Smooth Motion, deinterlacing). How
    // long to wait for it in milliseconds; 0 when none is held.
    int HeldPictureWait();
    // Shows the held pictures when no other follows, e.g. a still DVD menu.
    HRESULT ShowHeldPictures();
    HRESULT ReceivePicture(IMediaSample*);
    std::atomic<uint64_t> leftOutTicks = 0; // Smooth Motion ticks after their refresh
    // Drops the queued pictures (flush, stop) and releases a waiting decoder.
    void ClearInbound();
    std::unique_ptr<VideoWindow> window;
    std::unique_ptr<VideoControl> control;
    DvdPicture dvdPicture{this};
    RECT source = {}, target = {};
    REFERENCE_TIME segment = 0;
    std::atomic<REFERENCE_TIME> frameStart = 0, frameStop = 0, frameDuration = 0;
    // Player subtitles (ISubRender11) and a subtitle renderer such as
    // XySubFilter (ISubRenderConsumer) share the overlay; both may be active.
    std::mutex overlayLock;
    PlaceboBackend::OverlayPainter hostSubtitles;
    // Hands the render device to the player's subtitle callback.
    std::function<void(ID3D11Device*)> hostSubtitleDevice;
    std::shared_ptr<XySubBridge> xySub = std::make_shared<XySubBridge>();
    bool xySubInstalled = false;
    void InstallSubtitleOverlay();
    // MPC-BE builds its subtitle buffer when it gets the device and sizes it
    // only when the window size changes. Giving it the device before it
    // applies the first size keeps text subtitles undistorted (issue 28).
    void AttachSubtitleDevice();
    unsigned sideDataLogged = 0;
    bool fieldDecisionLogged = false;
    std::atomic<FILTER_STATE> windowState = State_Stopped;
    // The paused sample already presented as preview. Run renders that same
    // held sample again; skip it so each picture is presented and counted once.
    std::mutex previewLock;
    IMediaSample* previewed = nullptr;
    // HDR metadata read from the local file for samples whose decoder attached
    // none (Dolby Vision Profile 5/8, HDR10+, static HDR10), keyed by sample
    // start until DoRenderSample applies it.
    std::mutex fileMetadataLock;
    std::map<REFERENCE_TIME, FileMetadata> fileMetadata;
    bool LookupFileMetadata(IMediaSample*, const VideoFrame&, FileMetadata&);
    void ClearFileMetadata();
    void SetPreviewed(IMediaSample*);
    bool TakePreviewed(IMediaSample*);
    QueuedVideoFrame pending, previous;
    // Film stored in interlaced video (Film Detection).
    FilmCadence filmCadence;
    uint64_t filmFrame = 0;                    // the captured frame before this one
    std::array<REFERENCE_TIME, 5> filmTimes{}; // when the last five frames started
    uint64_t filmCount = 0;
    REFERENCE_TIME filmStart = 0; // start of the current five frames
    double filmPeriod = 0;        // one frame of 60 fields
    uint64_t filmQuiet = 0;       // frames since the last film picture
    FilmDisplayRate filmDisplayRate;
    std::atomic<bool> filmDisplay = false; // the display mode follows the film
    std::atomic<bool> filmActive = false;
    std::atomic<bool> filmWhole = false; // 25 or 30 pictures, none left out
    HRESULT TakeFilm(QueuedVideoFrame& input, bool topFirst, bool& repeat);
    void ForgetFilm();
    std::atomic<bool> deinterlacingActive = false;
    bool buffering = false, smoothBuffering = false;
    QueuedVideoFrame followingQueued;
    std::atomic<bool> smoothEnabled = false;
    // Use Dolby Vision on Profile 7 and 8 (Profile 5 always does).
    std::atomic<bool> dolbyVisionPreferred = true;
    bool KeepDolbyVision(const VideoFrame& base) const;
    std::atomic<double> motionPeriod = 0;
    std::atomic<bool> refreshDirty = true;
    // Display-synchronous Smooth Motion; the streaming thread owns the slots,
    // state changes only request a fresh anchor.
    VsyncSlots vsyncSlots;
    // Without Smooth Motion: the refresh of each frame, and the moment the
    // sample DoRenderSample receives next is handed to DXGI.
    FrameSlots frameSlots;
    REFERENCE_TIME lockedStart = -1;
    int64_t lockedPresentQpc = 0;
    LONGLONG takenSlot = 0; // the refresh the last scheduled frame occupies
    std::atomic<bool> vsyncReanchor = true;
    // Without Smooth Motion, a video faster than the display shows one frame
    // per refresh: the stream time the next shown frame is due (-1: none yet).
    double displayDue = -1, displayRefresh = 0; // 100 ns units
    int displaySkips = 0;                       // in the current drop counter epoch
    // Frame stepping (the graph's IVideoFrameStep, Ctrl+Right in MPC-HC/BE):
    // source frames still to show. After the last one the renderer reports
    // EC_STEP_COMPLETE and holds the next picture until Run, Stop or a flush,
    // so the pause that follows keeps the stepped frame on screen.
    std::atomic<long> stepRemaining = 0;
    std::atomic<bool> stepHeld = false;
    uint64_t stepFrame = 0; // the source frame last presented (fields and ticks share it)
    void CountStep(const FieldSample* field, bool running);
    uint64_t surplusTicks = 0;
    unsigned lateTicks = 0;
    HANDLE refreshTimer = nullptr;
    PresentLead presentLead;
    std::atomic<int> presentAheadSetting = 0;
    int traceLead = 0;
    unsigned traceTight = 0;
    double traceMargin = 1e9;
    LONGLONG traceSlot = 0;
    uint64_t tracePhaseAt = 0;
    double tracePhaseLow = 1e9, tracePhaseHigh = -1e9, traceOffsetLow = 1e9, traceOffsetHigh = -1e9;
    HMONITOR motionMonitor = nullptr;
    std::vector<QueuedVideoFrame> motionQueue, motionPast;
    std::atomic<float> motionRadius = 0;
    std::atomic<int> motionLookahead = 2;
    // GPU Queue: pictures Smooth Motion uploads before showing the first.
    std::atomic<int> gpuQueueSize = 8;
    int bufferedLookahead = 2;
    HRESULT DeliverQueuedMotion();
    HRESULT DeliverMotion(const QueuedVideoFrame&,
                          uint64_t,
                          uint64_t,
                          uint64_t afterNext = 0,
                          std::shared_ptr<const std::vector<TemporalFrame>> temporal = {});
    void ResetFields(bool preserveBlackBars = true, bool preserveVideo = false);
    HRESULT DeliverFields(const QueuedVideoFrame&, uint64_t, uint64_t);
    HRESULT PrepareWindow();
    std::atomic<HMONITOR> profileMonitor = nullptr;
    HRESULT UpdateDisplayProfile(bool refresh = false);
    // Content profile for the playing file (by folder, or previewed by the menu);
    // `settings` stays the normal settings, the backend and Smooth Motion use
    // Effective(settings).
    ContentProfiles::Profile contentProfile;

    PlaceboSettings Effective(const PlaceboSettings& base) const
    {
        auto result = ContentProfiles::Apply(base, contentProfile);
        // A LUT next to the video replaces the configured one, also when that is off.
        if (result.lutFromFolder && !folderLut.path.empty() && folderLut.path.size() < std::size(result.lutPath))
        {
            wcscpy_s(result.lutPath, folderLut.path.c_str());
            result.lutEnabled = TRUE;
        }
        // Shortcut comparison: all shaders off for this playback, never saved.
        if (shadersBypassed)
            for (auto& shader : result.userShaders.shaders)
                shader.enabled = 0;
        return result;
    }

    bool shadersBypassed = false;
    // Profile chosen with the "Next Profile" shortcut for the playing file:
    // empty = by folder, otherwise a profile name or ContentProfiles::DefaultName.
    std::wstring forcedProfile;

    std::wstring contentPath;
    BlurayDisc::Disc contentBluray; // empty unless a Blu-ray plays
    // The LUT found next to contentPath (Settings/FolderLut.h); its path is
    // cleared when the renderer could not use the file.
    FolderLut::Found folderLut;
    std::wstring folderLutFailed;
    // Shows which LUT the folder gave, once per video.
    void AnnounceFolderLut(bool unreadable);
    void UpdateMotionSettings();
    void UpdateContentProfile(IPin* peer);
    // decide: playback starts, so the profile the file gets is fixed until
    // another file plays; before that it follows the conditions.
    bool SelectContentProfile(const wchar_t* display, bool decide = false);
    // The video's resolution, frame rate and dynamic range; readFile looks for
    // HDR10+ in the file when a profile needs it.
    ContentProfiles::Video ContentVideo(const std::vector<ContentProfiles::Profile>&, bool readFile);
    // The profile chosen automatically at the start of the file (empty = Main),
    // so it never changes by itself during playback.
    bool profileDecided = false;
    std::wstring decidedProfile;
    ContentProfiles::Video decidedVideo;
    // The first picture since the start or a stop: its time, to read HDR10+
    // from the file, and whether the decoder attached HDR10+ itself.
    std::mutex firstPictureLock;
    bool firstPictureSeen = false, firstPictureHdr10Plus = false;
    REFERENCE_TIME firstPictureStart = 0;

    // Display mode switching in fullscreen. The window thread owns the switcher;
    // other threads publish the active profile's list and request a check.
    struct ModeConfig
    {
        bool enabled = false;
        std::vector<DisplayModes::Mode> modes;
        float delay = 0;
        int windowsHdrToggle = 0;
        bool hdrPassthrough = false;
    };

    std::mutex modeLock;
    ModeConfig modeConfig;
    std::shared_ptr<ModePause> modePause; // guarded by modeLock
    DisplayModes::Switcher modeSwitcher;
    WindowsHdr::Switcher hdrSwitcher;
    RECT modeWindow = {};          // fullscreen window rectangle when the mode was switched
    DisplayModes::Mode failedMode; // refused by the display, until fullscreen ends
    std::atomic<uint64_t> modeHoldUntil = 0;
    // The source's frame duration. frameDuration follows the presented samples,
    // which Smooth Motion delivers at the display rate.
    std::atomic<REFERENCE_TIME> contentDuration = 0;
    // For the control channel: the place in the file of the last picture (-1
    // before the first one) and the file's length (0 when unknown).
    std::atomic<REFERENCE_TIME> filePosition = -1, fileLength = 0;
    // Playback rate from the last NewSegment; a changed rate re-checks the
    // display mode and logs the next sample durations.
    std::atomic<double> playbackRate = 1.;
    PlaybackClockRate clockRateDetector;
    std::atomic<bool> resetClockRateDetector = true;
    std::atomic<double> clockPlaybackRate = 1.;
    std::atomic<int> rateTraceFrames = 0;
    void PublishDisplayModes();
    void RequestModeCheck(UINT delay = 250);
    bool CheckDisplayMode(ModePause* paused = nullptr);
    std::wstring GraphFilters();
    void CheckWindowsHdr(const ModeConfig& config, const wchar_t* device, bool fullscreen);
    void HoldForDisplayChange(float delay);
    void PausePlayback(DWORD milliseconds, HWND switchWindow = nullptr);
    bool ExternalStateChange();

  public:
    Renderer(IUnknown*, HRESULT*);
    ~Renderer();

    ULONG STDMETHODCALLTYPE GetMiscFlags() override
    {
        return AM_FILTER_MISC_FLAGS_IS_RENDERER;
    }

    DECLARE_IUNKNOWN
    STDMETHODIMP NonDelegatingQueryInterface(REFIID, void**) override;
    CBasePin* GetPin(int) override;
    HRESULT CheckMediaType(const CMediaType*) override;
    HRESULT SetMediaType(const CMediaType*) override;
    HRESULT DoRenderSample(IMediaSample*) override;
    void OnReceiveFirstSample(IMediaSample*) override;
    HRESULT Receive(IMediaSample*) override;
    HRESULT BeginFlush() override;
    HRESULT DrainFields();
    HRESULT CompleteConnect(IPin*) override;
    HRESULT BreakConnect() override;
    HRESULT EndFlush() override;
    // The source names the trigger in the opt-in diagnostic log.
    void Repaint(const char* source = "other");
    uint64_t traceDrops = 0, traceRepeats = 0, traceGlitches = 0;
    // Tick of the last scheduled frame presented while running. A repaint
    // during active playback is left to the next scheduled frame.
    std::atomic<uint64_t> lastTimedPresent = 0;
    // Some sources leave unchanged pictures out, so the next frame can be
    // seconds away (screen recordings). A deferred repaint then redraws the
    // current frame itself, at most every StillPictureMs.
    std::atomic<uint64_t> stillDeferredAt = 0, lastStillRepaint = 0;
    BOOL ScheduleSample(IMediaSample*) override;
    HRESULT ShouldDrawSampleNow(IMediaSample*, REFERENCE_TIME*, REFERENCE_TIME*) override;
    HRESULT ScheduleOnRefresh(IMediaSample*, REFERENCE_TIME*, REFERENCE_TIME*, HRESULT decided);
    HRESULT ScheduleFrameOnRefresh(IMediaSample*, FieldSample*, REFERENCE_TIME*, REFERENCE_TIME*, HRESULT decided);
    bool WaitForPresent(int64_t until);
    // Takes a deliberate wait that began at this performance counter reading
    // out of the render time the base class measures for its drop and quality
    // decisions. Upload, rendering and the handover stay in it.
    void ExcludeWait(int64_t begin);
    bool WaitForQpc(int64_t until, int64_t deadline);
    bool SkipForDisplay(IMediaSample* sample);
    void NewSegment(REFERENCE_TIME, double rate);
    void ToggleStatistics();
    // Runs a keyboard shortcut (Shortcuts::Action) on the window thread.
    void RunShortcut(int action);
    // Opens the settings window over the player, or shows the open one. Runs on
    // the player's thread, with the window's modal loop until it closes.
    static void OpenSettings(HWND video);
    // The settings change itself; SetSettings adds forwarding to the playing
    // renderer when this one only serves a settings window.
    HRESULT ApplySettings(const PlaceboSettings* next);
    // Whether this renderer plays a video (connected in a graph).
    bool Playing();
    // Another renderer of this process that plays a video while this one has
    // none, e.g. PotPlayer's Preferences > Video renderer settings. Called
    // with LiveRenderers::lock held, which keeps that renderer alive.
    Renderer* PlayingPeer();
    STDMETHODIMP Stop() override;
    STDMETHODIMP Run(REFERENCE_TIME) override;
    STDMETHODIMP Pause() override;
    HRESULT OnStartStreaming() override;
    STDMETHODIMP GetPages(CAUUID*) override;
    STDMETHODIMP GetService(REFGUID, REFIID, void**) override;
    STDMETHODIMP GetProcAmpRange(DWORD, DXVA2_ValueRange*) override;
    STDMETHODIMP GetProcAmpValues(DWORD, DXVA2_ProcAmpValues*) override;
    STDMETHODIMP SetProcAmpValues(DWORD, DXVA2_ProcAmpValues*) override;

    STDMETHODIMP GetAvailableVideoProcessorModes(UINT* count, GUID** modes) override
    {
        if (count)
            *count = 0;
        if (modes)
            *modes = nullptr;
        return E_NOTIMPL;
    }

    STDMETHODIMP GetVideoProcessorCaps(GUID*, DXVA2_VideoProcessorCaps*) override
    {
        return E_NOTIMPL;
    }

    STDMETHODIMP GetVideoProcessorMode(GUID*) override
    {
        return E_NOTIMPL;
    }

    STDMETHODIMP SetVideoProcessorMode(GUID*) override
    {
        return E_NOTIMPL;
    }

    STDMETHODIMP GetFilteringRange(DWORD, DXVA2_ValueRange*) override
    {
        return E_NOTIMPL;
    }

    STDMETHODIMP GetFilteringValue(DWORD, DXVA2_Fixed32*) override
    {
        return E_NOTIMPL;
    }

    STDMETHODIMP SetFilteringValue(DWORD, DXVA2_Fixed32*) override
    {
        return E_NOTIMPL;
    }

    STDMETHODIMP GetBackgroundColor(COLORREF*) override
    {
        return E_NOTIMPL;
    }

    STDMETHODIMP SetBackgroundColor(COLORREF) override
    {
        return E_NOTIMPL;
    }

    // IKsPropertySet: AM_KSPROPSETID_FrameStep and copy protection.
    STDMETHODIMP Set(REFGUID, DWORD, LPVOID, DWORD, LPVOID, DWORD) override;
    STDMETHODIMP Get(REFGUID, DWORD, LPVOID, DWORD, LPVOID, DWORD, DWORD*) override;
    STDMETHODIMP QuerySupported(REFGUID, DWORD, DWORD*) override;
    STDMETHODIMP SetCallback11(ISubRender11Callback*) override;
    // ISubRenderConsumer2 (SubRenderIntf.h)
    STDMETHODIMP GetBool(LPCSTR, bool*) override;
    STDMETHODIMP GetInt(LPCSTR, int*) override;
    STDMETHODIMP GetSize(LPCSTR, SIZE*) override;
    STDMETHODIMP GetRect(LPCSTR, RECT*) override;
    STDMETHODIMP GetUlonglong(LPCSTR, ULONGLONG*) override;
    STDMETHODIMP GetDouble(LPCSTR, double*) override;
    STDMETHODIMP GetString(LPCSTR, LPWSTR*, int*) override;
    STDMETHODIMP GetBin(LPCSTR, LPVOID*, int*) override;
    STDMETHODIMP SetBool(LPCSTR, bool) override;
    STDMETHODIMP SetInt(LPCSTR, int) override;
    STDMETHODIMP SetSize(LPCSTR, SIZE) override;
    STDMETHODIMP SetRect(LPCSTR, RECT) override;
    STDMETHODIMP SetUlonglong(LPCSTR, ULONGLONG) override;
    STDMETHODIMP SetDouble(LPCSTR, double) override;
    STDMETHODIMP SetString(LPCSTR, LPWSTR, int) override;
    STDMETHODIMP SetBin(LPCSTR, LPVOID, int) override;
    STDMETHODIMP GetMerit(ULONG*) override;
    STDMETHODIMP Connect(ISubRenderProvider*) override;
    STDMETHODIMP Disconnect() override;
    STDMETHODIMP DeliverFrame(REFERENCE_TIME, REFERENCE_TIME, LPVOID, ISubRenderFrame*) override;
    STDMETHODIMP Clear(REFERENCE_TIME) override;
    STDMETHODIMP GetSettings(PlaceboSettings*) override;
    STDMETHODIMP SetSettings(const PlaceboSettings*) override;
    STDMETHODIMP GetStatus(PlaceboStatus*) override;
    STDMETHODIMP GetDiagnostics(PlaceboDiagnostics*) override;
    STDMETHODIMP ReadPixels(int, int, BYTE*, SIZE_T) override;
    STDMETHODIMP Flt_GetBool(LPCSTR, bool*) override;
    STDMETHODIMP Flt_GetInt(LPCSTR, int*) override;
    STDMETHODIMP Flt_GetInt64(LPCSTR, __int64*) override;
    STDMETHODIMP Flt_GetDouble(LPCSTR, double*) override;
    STDMETHODIMP Flt_GetBin(LPCSTR, LPVOID*, unsigned*) override;
    STDMETHODIMP Flt_SetBool(LPCSTR, bool) override;
    STDMETHODIMP Flt_SetInt(LPCSTR, int) override;
    STDMETHODIMP Flt_SetBin(LPCSTR, LPVOID, int) override;
};
