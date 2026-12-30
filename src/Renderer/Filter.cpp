#include "DolbyVision/Transport.h"
#include "Renderer/SourceCodec.h"
#include "Renderer/StreamInfo.h"
// DirectShow pin and state management use the MPC-distributed BaseClasses.
// The D3D11 decoder interface follows MPC Source/VideoRendererInputPin.cpp.
#include "Renderer/Filter.h"
#include "Renderer/Trace.h"
#include "Renderer/LogDetails.h"
#include "Renderer/SideDataAllocator.h"
#include "Renderer/MotionTiming.h"
#include "Renderer/StatisticsKey.h"
#include "Settings/QualityPresets.h"
#include "UI/Translation.h"
#include "UI/CustomShortcuts.h"
#include "UI/OpenMenu.h"
#include "Renderer/ImageAnalysis.h"
#include "Renderer/StatisticsRasterizer.h"
#include "Renderer/VideoBackground.h"
#include "Renderer/MonitorChange.h"
#include "Renderer/NativeHdrDisplay.h"
#include "Renderer/ResizeGesture.h"
#include "Settings/SettingsJournal.h"
#include "Renderer/ControlChannel.h"
#include <wrl/client.h>
#include <process.h>
#include <dxgi1_2.h>
#include <mferror.h>
#include <numbers>
#pragma comment(lib, "mfuuid.lib")
#include <vector>
#include <cstring>
#include <algorithm>
using Microsoft::WRL::ComPtr;

namespace
{
constexpr UINT ModeCheckMessage = WM_APP + 0x4b4;
constexpr UINT ApplyPausedDisplayModeMessage = WM_APP + 0x4b5;
constexpr UINT_PTR ModeTimer = 0x46524d44;
constexpr UINT_PTR ShortcutMessageTimer = 0x4652534d;
constexpr UINT_PTR StillPictureTimer = 0x46525350;
// A repaint during playback waits this long for the next frame.
constexpr uint64_t StillPictureMs = 250;
// The statistics of a still picture during playback refresh at this interval.
constexpr UINT StillStatisticsMs = 500;
}

// Pauses the graph while the display resynchronises after a mode change and
// resumes it unless the player changed the state itself in the meantime.
struct ModePause
{
    std::atomic<bool> cancelled = false;
    std::atomic<bool> awaitingSwitch = false;
    std::atomic<DWORD> thread = 0;
    HANDLE wake = CreateEventW(nullptr, TRUE, FALSE, nullptr);

    ~ModePause()
    {
        if (wake)
            CloseHandle(wake);
    }

    void Cancel()
    {
        cancelled = true;
        if (wake)
            SetEvent(wake);
    }
};

static HRESULT DescribeDolbyVision(IDvLayerSample* sample, VideoFrame& frame)
{
    DvFrameInfo info = {};
    HRESULT hr = sample->GetInfo(DvTransportVersion, sizeof(info), &info);
    if (FAILED(hr))
        return hr;
    if (info.version != DvTransportVersion || info.placeboApi != PL_API_VER || info.bytes != sizeof(info))
        return E_INVALIDARG;
    frame.dovi = std::make_shared<pl_dovi_metadata>(info.dovi);
    frame.color = info.color;
    frame.dvLayered = info.dovi.nlq_active && info.width[1] > 0;
    return S_OK;
}

// Fills only what the decoder left out; decoder metadata always takes precedence.
static void ApplyFileMetadata(const FileMetadata& metadata, VideoFrame& frame, bool dolbyVision)
{
    if (dolbyVision && !frame.dovi && !metadata.dovi.empty())
        ApplyDoviSideData(metadata.dovi, frame);
    auto& hdr = frame.color.hdr;
    // HDR10+ also beside Dolby Vision, as a decoder delivers both; Dolby Vision's
    // own luminance values take precedence in libplacebo.
    if (!metadata.hdr10Plus.empty() && !(hdr.scene_avg > 0))
        ApplyHdr10PlusSideData(metadata.hdr10Plus, frame);
    frame.hdr10Plus |= !metadata.hdr10Plus.empty();
    if (!pl_color_transfer_is_hdr(frame.color.transfer))
        return;
    const auto& container = metadata.container;
    if (container.mastering && !(hdr.max_luma > 0))
    {
        hdr.min_luma = container.hdr.min_luma;
        hdr.max_luma = container.hdr.max_luma;
        if (container.hdr.prim.red.x > 0)
            hdr.prim = container.hdr.prim;
    }
    if (container.light && !(hdr.max_cll > 0))
    {
        hdr.max_cll = container.hdr.max_cll;
        hdr.max_fall = container.hdr.max_fall;
    }
}

static HRESULT
CaptureDib(PlaceboBackend& backend, int width, int height, bool windowGeometry, std::vector<uint8_t>& dib)
try
{
    if (width <= 0 || height <= 0)
        return VFW_E_NOT_CONNECTED;
    const uint64_t pixelBytes = uint64_t(width) * height * 4;
    if (sizeof(BITMAPINFOHEADER) + pixelBytes > LONG_MAX)
        return E_OUTOFMEMORY;
    std::vector<uint8_t> pixels;
    const HRESULT hr = backend.RenderOffscreen(width, height, pixels, false, 8, windowGeometry);
    if (FAILED(hr))
        return hr;
    if (pixels.size() != pixelBytes)
        return E_UNEXPECTED;
    BITMAPINFOHEADER header = {};
    header.biSize = sizeof(header);
    header.biWidth = width;
    header.biHeight = -height;
    header.biPlanes = 1;
    header.biBitCount = 32;
    header.biCompression = BI_RGB;
    header.biSizeImage = static_cast<DWORD>(pixelBytes);
    dib.resize(sizeof(header) + pixels.size());
    memcpy(dib.data(), &header, sizeof(header));
    auto out = dib.data() + sizeof(header);
    for (size_t i = 0; i < pixels.size(); i += 4)
    {
        out[i] = pixels[i + 2];
        out[i + 1] = pixels[i + 1];
        out[i + 2] = pixels[i];
        out[i + 3] = 255;
    }
    return S_OK;
}
catch (const std::bad_alloc&)
{
    return E_OUTOFMEMORY;
}

DecoderPin::DecoderPin(Renderer* renderer, HRESULT* hr) : CRendererInputPin(renderer, hr, L"Input"), owner(renderer) {}

STDMETHODIMP DecoderPin::GetAllocator(IMemAllocator** out)
{
    if (!out)
        return E_POINTER;
    *out = nullptr;
    CAutoLock guard(m_pLock);
    // Native decoder samples belong to the decoder's texture allocator.
    // Offering CPU samples here prevents the host from supplying GPU surfaces.
    if (nativeDecoder)
    {
        Trace("Native D3D11 decoder owns sample allocator");
        return E_NOTIMPL;
    }
    if (!m_pAllocator)
    {
        HRESULT hr = S_OK;
        auto allocator = new (std::nothrow) SideDataAllocator(&hr);
        if (!allocator)
            return E_OUTOFMEMORY;
        if (FAILED(hr))
        {
            delete allocator;
            return hr;
        }
        hr = allocator->QueryInterface(IID_IMemAllocator, reinterpret_cast<void**>(&m_pAllocator));
        if (FAILED(hr))
        {
            delete allocator;
            return hr;
        }
        ownAllocator = allocator;
        // The queued pictures, the one presented and the one being decoded.
        ownAllocator->SetMinimumBuffers(owner->cpuQueueSize.load() + 2);
        Trace("Decoder allocator provides IMediaSideData samples");
    }
    *out = m_pAllocator;
    (*out)->AddRef();
    return S_OK;
}

STDMETHODIMP DecoderPin::GetAllocatorRequirements(ALLOCATOR_PROPERTIES* properties)
{
    if (!properties)
        return E_POINTER;
    CAutoLock guard(m_pLock);
    if (!nativeDecoder)
        return CRendererInputPin::GetAllocatorRequirements(properties);
    // MPC-BE's native decoder only supplies its surface count in
    // DecideBufferSize. Its surface allocator still calls CBaseAllocator::Alloc,
    // which requires positive byte size and alignment even for GPU samples.
    *properties = {1, 1, 1, 0};
    Trace("Native decoder allocator requirements: buffers=1 bytes=1 alignment=1");
    return S_OK;
}

STDMETHODIMP DecoderPin::NonDelegatingQueryInterface(REFIID id, void** out)
{
    TraceInterface("input pin", id);
    if (id == __uuidof(ID3D11DecoderConfiguration))
    {
        // PotPlayer's DVD decoder draws the menu highlight only into pictures
        // in system memory. While connected, CompleteConnect has looked: the
        // decoder's thread must not wait for a graph that is being stopped.
        if (!IsConnected())
            owner->dvd.Detect(owner->m_pGraph);
        if (owner->dvd.Playing())
        {
            if (!(queried.fetch_or(4) & 4))
                Trace("Decoder queried public D3D11 device interface: not for a DVD");
            *out = nullptr;
            return E_NOINTERFACE;
        }
        if (!(queried.fetch_or(1) & 1))
            Trace("Decoder queried public D3D11 device interface: supported");
        return GetInterface(static_cast<ID3D11DecoderConfiguration*>(this), out);
    }
    if (id == __uuidof(ID3D11DecoderTextureConfiguration))
    {
        if (!(queried.fetch_or(2) & 2))
            Trace("Decoder queried D3D11 texture flags: supported");
        return GetInterface(static_cast<ID3D11DecoderTextureConfiguration*>(this), out);
    }
    // Copy protection can be set on the renderer's input pin as well.
    if (id == IID_IKsPropertySet)
        return GetInterface(static_cast<IKsPropertySet*>(this), out);
    return CRendererInputPin::NonDelegatingQueryInterface(id, out);
}

STDMETHODIMP DecoderPin::Set(REFGUID set, DWORD id, LPVOID instance, DWORD instanceBytes, LPVOID data, DWORD bytes)
{
    return owner->Set(set, id, instance, instanceBytes, data, bytes);
}

STDMETHODIMP
DecoderPin::Get(REFGUID set, DWORD id, LPVOID instance, DWORD instanceBytes, LPVOID data, DWORD bytes, DWORD* returned)
{
    return owner->Get(set, id, instance, instanceBytes, data, bytes, returned);
}

STDMETHODIMP DecoderPin::QuerySupported(REFGUID set, DWORD id, DWORD* support)
{
    return owner->QuerySupported(set, id, support);
}

STDMETHODIMP DecoderPin::ActivateD3D11Decoding(ID3D11Device* device, ID3D11DeviceContext* context, HANDLE mutex, UINT)
{
    if (!device || !context)
        return E_POINTER;
    ComPtr<ID3D11Device> contextDevice;
    context->GetDevice(&contextDevice);
    if (contextDevice.Get() != device)
        return E_INVALIDARG;
    HRESULT hr = owner->backend.SetDevice(device, mutex);
    if (SUCCEEDED(hr))
        hr = owner->dv.SetDevice(device, mutex);
    nativeDecoder = SUCCEEDED(hr);
    Trace("D3D11 decoder activation result=%08lX", static_cast<unsigned long>(hr));
    return hr;
}

void DecoderPin::RequestLayout(IPin* upstream)
{
    CAutoLock guard(m_pLock);
    wantLayout = false;
    CMediaType type = m_mt;
    if (!upstream || !MakePreferredLayout(type))
        return;
    const HRESULT accepted = upstream->QueryAccept(&type);
    if (TraceEnabled())
        Trace("Row layout request accepted=%08lX for %s",
              static_cast<unsigned long>(accepted),
              LogDetails::MediaType(type).c_str());
    if (accepted != S_OK)
        return;
    layoutType = type;
    wantLayout = true;
}

void DecoderPin::HandOverLayout()
{
    // Wider rows need larger buffers before the decoder writes them.
    MediaFormat format;
    if (FAILED(ParseFormat(layoutType, format)))
        return;
    const size_t bytes = ImageBytes(format.frame.format, format.frame.stride, format.frame.height);
    if (bytes > size_t(LONG_MAX) || FAILED(ownAllocator->Grow(static_cast<long>(bytes))))
    {
        Trace("Row layout request dropped: buffers could not grow to %zu bytes", bytes);
        return;
    }
    ownAllocator->SetPendingType(layoutType);
}

STDMETHODIMP DecoderPin::ReceiveConnection(IPin* connector, const AM_MEDIA_TYPE* type)
{
    if (!connector || !type)
        return E_POINTER;
    // A larger picture needs larger buffers, which the queued pictures still
    // hold: present those first. A paused renderer holds one until Run; then
    // the buffer check below decides, as before the queue existed.
    if (m_Connected && connector == m_Connected && !nativeDecoder && ownAllocator &&
        m_pAllocator == static_cast<IMemAllocator*>(ownAllocator))
    {
        CMediaType probe(*type);
        MediaFormat next;
        ALLOCATOR_PROPERTIES have = {};
        if (SUCCEEDED(ParseFormat(probe, next)) && SUCCEEDED(ownAllocator->GetProperties(&have)) &&
            size_t(have.cbBuffer) < ImageBytes(next.frame.format, next.frame.stride, next.frame.height))
            owner->inbound.WaitDrained(std::chrono::milliseconds(2000));
    }
    CMediaType changed(*type);
    MediaFormat candidate;
    HRESULT hr = S_OK;
    {
        CAutoLock guard(m_pLock);
        if (!m_Connected || connector != m_Connected)
            return CRendererInputPin::ReceiveConnection(connector, type);
        hr = ParseFormat(changed, candidate);
        if (SUCCEEDED(hr))
            hr = CheckMediaType(&changed);
        // A decoder's own allocator is its business; ours must fit the new picture.
        if (hr == S_OK && !nativeDecoder && ownAllocator && m_pAllocator == static_cast<IMemAllocator*>(ownAllocator))
        {
            const size_t bytes = ImageBytes(candidate.frame.format, candidate.frame.stride, candidate.frame.height);
            hr = bytes > size_t(LONG_MAX) ? VFW_E_TYPE_NOT_ACCEPTED : ownAllocator->Grow(static_cast<long>(bytes));
        }
        if (hr == S_OK)
            hr = CBaseInputPin::SetMediaType(&changed);
    }
    // Ask for top-down rows again with the new type. DirectVobSub refuses a
    // request with the old size (it extends 1080 to 1440 lines), then
    // reconnects with a positive height while still writing top row first
    // (issue 64).
    if (hr == S_OK)
    {
        RequestLayout(connector);
        CAutoLock guard(m_pLock);
        if (wantLayout && ownAllocator && m_pAllocator == static_cast<IMemAllocator*>(ownAllocator))
            HandOverLayout();
    }
    // The renderer takes the type with the first picture after the queued ones.
    if (hr == S_OK)
    {
        Renderer::Inbound item;
        item.kind = Renderer::Inbound::Kind::Format;
        item.type = changed;
        if (owner->IsStopped() || owner->Enqueue(std::move(item)) != S_OK)
            DeliverReconnect(changed);
    }
    if (TraceEnabled())
        Trace("Reconnect during connection %dx%d result=%08lX type %s",
              candidate.frame.width,
              candidate.frame.height,
              static_cast<unsigned long>(hr),
              LogDetails::MediaType(changed).c_str());
    return hr == S_OK || FAILED(hr) ? hr : VFW_E_TYPE_NOT_ACCEPTED;
}

void DecoderPin::DeliverReconnect(const CMediaType& type)
{
    std::lock_guard lock(reconnectLock);
    reconnected = type;
    hasReconnected = true;
}

bool DecoderPin::TakeReconnected(CMediaType& type)
{
    std::lock_guard lock(reconnectLock);
    if (!hasReconnected)
        return false;
    hasReconnected = false;
    type = reconnected;
    return true;
}

void DecoderPin::TypeArrived()
{
    // Only while our allocator is the one in use: an upstream filter may use
    // its own, and ours from an earlier connection may already be gone.
    if (ownAllocator && m_pAllocator == static_cast<IMemAllocator*>(ownAllocator))
        ownAllocator->ClearPendingType();
}

STDMETHODIMP DecoderPin::NotifyAllocator(IMemAllocator* allocator, BOOL readOnly)
{
    HRESULT hr = CRendererInputPin::NotifyAllocator(allocator, readOnly);
    if (FAILED(hr))
        return hr;
    {
        CAutoLock guard(m_pLock);
        // Only our allocator can hand the type over with a buffer.
        if (wantLayout && ownAllocator && allocator == static_cast<IMemAllocator*>(ownAllocator))
            HandOverLayout();
    }
    // A hardware decoder has handed over its device by now. For software
    // decoding, create ours here on the connecting thread: otherwise MPC-BE's
    // first SetWindowPosition creates it on its UI thread, which then hangs
    // while its grown window still shows the old picture (issue #68).
    owner->AttachSubtitleDevice();
    return hr;
}

HRESULT DecoderPin::BreakConnect()
{
    Trace("Input disconnect begin; native=%d", nativeDecoder.load());
    // Before the base class releases the allocator, which may destroy it.
    TypeArrived();
    HRESULT hr = CRendererInputPin::BreakConnect();
    if (SUCCEEDED(hr))
    {
        nativeDecoder = false;
        wantLayout = false;
        if (!m_pAllocator)
            ownAllocator = nullptr;
        std::lock_guard lock(reconnectLock);
        hasReconnected = false;
    }
    Trace("Input disconnect completed result=%08lX", static_cast<unsigned long>(hr));
    return hr;
}

UINT DecoderPin::GetD3D11TextureBindFlags()
{
    return owner->dv.Active() ? D3D11_BIND_SHADER_RESOURCE : 0;
}

UINT DecoderPin::GetD3D11AdapterIndex()
{
    auto device = owner->backend.Device();
    if (!device)
        return 0;
    ComPtr<IDXGIDevice> dxgi;
    ComPtr<IDXGIAdapter> adapter;
    ComPtr<IDXGIFactory1> factory;
    DXGI_ADAPTER_DESC own = {};
    if (FAILED(device->QueryInterface(IID_PPV_ARGS(&dxgi))) || FAILED(dxgi->GetAdapter(&adapter)) ||
        FAILED(adapter->GetDesc(&own)) || FAILED(adapter->GetParent(IID_PPV_ARGS(&factory))))
        return 0;
    for (UINT i = 0;; i++)
    {
        ComPtr<IDXGIAdapter1> candidate;
        if (FAILED(factory->EnumAdapters1(i, &candidate)))
            break;
        DXGI_ADAPTER_DESC1 desc = {};
        if (SUCCEEDED(candidate->GetDesc1(&desc)) && desc.AdapterLuid.HighPart == own.AdapterLuid.HighPart &&
            desc.AdapterLuid.LowPart == own.AdapterLuid.LowPart)
            return i;
    }
    return 0;
}

STDMETHODIMP DecoderPin::BeginFlush()
{
    // Release a Receive waiting for its presentation time before joining the
    // whole temporal-input operation. Never wait on receiveLock with the base
    // interface/render locks held: the source may need those locks to return.
    owner->dv.Cancel();
    HRESULT hr = CRendererInputPin::BeginFlush();
    if (FAILED(hr))
        return hr;
    // Pictures before the seek are not shown; a decoder waiting for room returns.
    owner->ClearInbound();
    CAutoLock receive(&owner->receiveLock);
    owner->dv.ResetTimeline();
    CAutoLock render(&owner->m_RendererLock);
    owner->ResetFields();
    return hr;
}

STDMETHODIMP DecoderPin::NewSegment(REFERENCE_TIME start, REFERENCE_TIME stop, double rate)
{
    // In stream order: the pictures queued before it keep their segment.
    if (!owner->IsStopped())
    {
        Renderer::Inbound item;
        item.kind = Renderer::Inbound::Kind::Segment;
        item.start = start;
        item.stop = stop;
        item.rate = rate;
        if (owner->Enqueue(std::move(item)) == S_OK)
            return S_OK;
    }
    return DeliverSegment(start, stop, rate);
}

HRESULT DecoderPin::DeliverSegment(REFERENCE_TIME start, REFERENCE_TIME stop, double rate)
{
    CAutoLock receive(&owner->receiveLock);
    owner->NewSegment(start, rate);
    return CRendererInputPin::NewSegment(start, stop, rate);
}

STDMETHODIMP DecoderPin::EndOfStream()
{
    if (IsFlushing())
        return S_FALSE;
    Trace("End of stream");
    // After the queued pictures.
    Renderer::Inbound item;
    item.kind = Renderer::Inbound::Kind::End;
    const HRESULT hr = owner->Enqueue(std::move(item));
    return hr == S_OK ? S_OK : DeliverEndOfStream();
}

HRESULT DecoderPin::DeliverEndOfStream()
{
    CAutoLock receive(&owner->receiveLock);
    if (IsFlushing())
        return S_FALSE;
    HRESULT hr = owner->DrainFields();
    return FAILED(hr) ? hr : CRendererInputPin::EndOfStream();
}

STDMETHODIMP DecoderPin::Receive(IMediaSample* sample)
{
    if (!sample)
        return E_POINTER;
    // Refused while stopped or flushing, as by the base pin.
    const HRESULT streaming = CheckStreaming();
    if (streaming != S_OK)
        return streaming;
    Renderer::Inbound item;
    item.sample = sample;
    return owner->Enqueue(std::move(item));
}

HRESULT DecoderPin::DeliverSample(IMediaSample* sample)
{
    return CRendererInputPin::Receive(sample);
}

VideoWindow::VideoWindow(Renderer* renderer, CCritSec* lock, IUnknown* outer, HRESULT* hr)
    : CBaseControlWindow(renderer, lock, NAME("FrankyRenderer video window"), outer, hr), owner(renderer)
{
}

LPTSTR VideoWindow::GetClassWindowStyles(DWORD* cls, DWORD* style, DWORD* extra)
{
    *cls = CS_HREDRAW | CS_VREDRAW;
    *style = WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN;
    *extra = 0;
    return const_cast<LPTSTR>(TEXT("PlaceboRendererVideoWindow"));
}

VideoWindow::~VideoWindow()
{
    DoneWithWindow();
}

DWORD WINAPI VideoWindow::WindowThread(void* context)
{
    auto& self = *static_cast<VideoWindow*>(context);
    // A new thread can inherit its creator's wait cursor. Initialize its own
    // queue from the currently displayed cursor before attaching to the host.
    CURSORINFO cursor = {sizeof(cursor)};
    if (GetCursorInfo(&cursor))
        SetCursor((cursor.flags & CURSOR_SHOWING) ? cursor.hCursor : nullptr);
    self.prepared = self.PrepareOnThread();
    SetEvent(self.ready);
    if (SUCCEEDED(self.prepared))
    {
        MSG message;
        while (GetMessageW(&message, nullptr, 0, 0) > 0)
        {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    self.CBaseWindow::DoneWithWindow();
    return 0;
}

HRESULT VideoWindow::PrepareWindow()
{
    if (!m_hwndOwner || !IsWindow(m_hwndOwner))
        return VFW_E_WRONG_STATE;
    if (WindowExists())
        return S_OK;
    DoneWithWindow();
    ready = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!ready)
        return HRESULT_FROM_WIN32(GetLastError());
    thread = CreateThread(nullptr, 0, WindowThread, this, 0, &threadId);
    if (!thread)
    {
        const auto error = GetLastError();
        CloseHandle(ready);
        ready = nullptr;
        return HRESULT_FROM_WIN32(error);
    }
    const DWORD waited = WaitDispatchingMessages(ready, INFINITE);
    CloseHandle(ready);
    ready = nullptr;
    if (waited != WAIT_OBJECT_0)
        return E_FAIL;
    const HRESULT result = prepared;
    if (FAILED(result))
        DoneWithWindow();
    return result;
}

HRESULT VideoWindow::PrepareOnThread()
{
    // A player can destroy its parent before releasing this COM instance.
    // Clear the dead HWND/DC state before creating a new child for a new owner.
    if (GetWindowHWND() && !WindowExists())
        CBaseWindow::DoneWithWindow();
    const bool creating = !WindowExists();
    HRESULT hr = CBaseWindow::PrepareWindow(m_hwndOwner);
    if (FAILED(hr) || !creating)
        return hr;
    // Pause may show the child before the player supplies its first placement.
    // Replace the base class's 320x240 default while the child is still hidden.
    RECT client = {};
    if (!GetClientRect(m_hwndOwner, &client) ||
        !SetWindowPos(GetWindowHWND(), nullptr, 0, 0, client.right, client.bottom, SWP_NOACTIVATE | SWP_NOZORDER))
        return HRESULT_FROM_WIN32(GetLastError());
    return S_OK;
}

HRESULT VideoWindow::DoneWithWindow()
{
    if (!thread)
        return CBaseWindow::DoneWithWindow();
    if (GetCurrentThreadId() == threadId)
    {
        const auto result = CBaseWindow::DoneWithWindow();
        PostQuitMessage(0);
        return result;
    }
    PostThreadMessageW(threadId, WM_QUIT, 0, 0);
    const DWORD waited = WaitDispatchingMessages(thread, INFINITE);
    CloseHandle(thread);
    thread = nullptr;
    threadId = 0;
    return waited == WAIT_OBJECT_0 ? S_OK : E_FAIL;
}

HRESULT VideoWindow::UninitialiseWindow()
{
    const HWND video = GetWindowHWND();
    if (GetParent(video))
    {
        // Destroying an attached cross-thread child restores the input queues'
        // old cursor. Detach the hidden child first; never give it popup styles.
        ShowWindow(video, SW_HIDE);
        SetParent(video, nullptr);
    }
    return CBaseWindow::UninitialiseWindow();
}

BOOL VideoWindow::OnSize(LONG width, LONG height)
{
    CBaseWindow::OnSize(width, height);
    if (ResizeGesture::Resizing(GetWindowHWND()))
    {
        owner->backend.HoldForResize(true);
        SetTimer(GetWindowHWND(), ResizeGesture::Timer, ResizeGesture::QuietMilliseconds, nullptr);
    }
    if (GetWindowLongPtrW(GetWindowHWND(), GWL_STYLE) & WS_CHILD)
        VideoBackground::Resize(GetParent(GetWindowHWND()));
    owner->RequestModeCheck();
    owner->Repaint("window size");
    return TRUE;
}

HRESULT VideoWindow::SetHiddenStyle(long style, int index)
{
    // The legacy base implementation moves hidden windows offscreen, briefly
    // shows them, then hides them again. Frame changes need no visibility or
    // position change on our D3D11 child window.
    HWND hwnd = GetWindowHWND();
    if (index == GWL_STYLE)
        style &= ~WS_VISIBLE;
    if (static_cast<DWORD>(GetWindowLongPtrW(hwnd, index)) == static_cast<DWORD>(style))
        return S_OK;
    SetLastError(ERROR_SUCCESS);
    auto previous = SetWindowLongPtrW(hwnd, index, static_cast<LONG_PTR>(static_cast<DWORD>(style)));
    const DWORD error = GetLastError();
    if (!previous && error != ERROR_SUCCESS &&
        static_cast<DWORD>(GetWindowLongPtrW(hwnd, index)) != static_cast<DWORD>(style))
        return HRESULT_FROM_WIN32(error);
    if (!SetWindowPos(
            hwnd, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOMOVE | SWP_NOSIZE))
        return HRESULT_FROM_WIN32(GetLastError());
    return S_OK;
}

STDMETHODIMP VideoWindow::put_WindowStyle(long style)
{
    Trace("Host WindowStyle %08lX", static_cast<unsigned long>(style));
    if (!m_pPin || !m_pPin->IsConnected())
        return VFW_E_NOT_CONNECTED;
    style = (style | WS_CHILD) & ~WS_POPUP;
    if ((style & (WS_DISABLED | WS_ICONIC | WS_MAXIMIZE | WS_MINIMIZE | WS_HSCROLL | WS_VSCROLL)) ||
        IsWindowVisible(GetWindowHWND()))
        return CBaseControlWindow::put_WindowStyle(style);
    return SetHiddenStyle(style, GWL_STYLE);
}

STDMETHODIMP VideoWindow::put_WindowStyleEx(long style)
{
    Trace("Host WindowStyleEx %08lX", static_cast<unsigned long>(style));
    if (!m_pPin || !m_pPin->IsConnected())
        return VFW_E_NOT_CONNECTED;
    if (IsWindowVisible(GetWindowHWND()))
        return CBaseControlWindow::put_WindowStyleEx(style);
    return SetHiddenStyle(style, GWL_EXSTYLE);
}

STDMETHODIMP VideoWindow::put_Visible(long visible)
{
    Trace("Host Visible %d", visible ? 1 : 0);
    return CBaseControlWindow::put_Visible(visible);
}

STDMETHODIMP VideoWindow::put_WindowState(long state)
{
    Trace("Host WindowState %ld", state);
    return CBaseControlWindow::put_WindowState(state);
}

STDMETHODIMP VideoWindow::SetWindowPosition(long left, long top, long width, long height)
{
    if (!m_pPin || !m_pPin->IsConnected())
        return VFW_E_NOT_CONNECTED;
    // Prepare newly exposed parent space before the GPU child grows over it.
    if (GetOwnerWindow())
        VideoBackground::Resize(GetOwnerWindow());
    Trace("Host SetWindowPosition state=%d %ld,%ld %ldx%ld", int(owner->windowState.load()), left, top, width, height);
    owner->backend.SetHostWindowSize(width, height);
    // MPC-BE applies this size to its subtitle buffer right after this call.
    owner->AttachSubtitleDevice();
    return CBaseControlWindow::SetWindowPosition(left, top, width, height);
}

STDMETHODIMP VideoWindow::put_Owner(OAHWND next)
{
    if (!m_pPin)
        return E_UNEXPECTED;
    const HWND parent = reinterpret_cast<HWND>(next);
    Trace("Host Owner %s", parent ? "window" : "none");
    if (parent && !IsWindow(parent))
        return HRESULT_FROM_WIN32(ERROR_INVALID_WINDOW_HANDLE);
    VideoBackground::Ensure(parent);
    if (!WindowExists())
    {
        // Both supported players normally provide the parent before connection.
        // A later assignment uses exactly the same child-window creation path.
        m_hwndOwner = parent;
        if (!parent || !m_pPin->IsConnected())
            return S_OK;
        const auto hr = owner->PrepareWindow();
        return FAILED(hr) ? hr : owner->UpdateDisplayProfile();
    }
    if (parent == m_hwndOwner)
        return S_OK;
    owner->backend.HoldForResize(false);
    const HWND video = GetWindowHWND();
    const bool visible = IsWindowVisible(video);
    DoShowWindow(SW_HIDE);
    if (!parent)
    {
        // Release the output before destroying its child. Never turn it into
        // an unowned popup, including during player shutdown or graph changes.
        const auto hr = owner->backend.SetWindow(nullptr);
        if (FAILED(hr))
        {
            if (visible)
                DoShowWindow(SW_SHOWNOACTIVATE);
            return hr;
        }
        StatisticsKey::Detach(video);
        const HWND previousOwner = m_hwndOwner;
        const auto result = DoneWithWindow();
        if (SUCCEEDED(result))
        {
            VideoBackground::Release(previousOwner);
            m_hwndOwner = nullptr;
        }
        return result;
    }
    SetLastError(ERROR_SUCCESS);
    const HWND previous = SetParent(video, parent);
    const DWORD error = GetLastError();
    const HRESULT hr = !previous && error != ERROR_SUCCESS ? HRESULT_FROM_WIN32(error) : S_OK;
    if (SUCCEEDED(hr))
    {
        m_hwndOwner = parent;
        StatisticsKey::Attach(video);
        PaintWindow(TRUE);
    }
    if (visible)
        DoShowWindow(SW_SHOWNOACTIVATE);
    return FAILED(hr) ? hr : owner->UpdateDisplayProfile();
}

// Answered by the video window with a reference to its renderer.
static constexpr UINT RendererMessage = WM_APP + 0x4be;

INT_PTR VideoWindow::OnReceiveMessage(HWND hwnd, UINT msg, WPARAM w, LPARAM l)
{
    constexpr UINT_PTR repaintTimer = 0x46525950;
    if (msg == WM_TIMER && w == ResizeGesture::Timer)
    {
        // A queued timer can predate the most recent size change. Check the
        // deadline before resuming, even while the mouse button remains down.
        const UINT remaining = ResizeGesture::Remaining(hwnd);
        if (remaining)
            SetTimer(hwnd, ResizeGesture::Timer, remaining, nullptr);
        else
        {
            KillTimer(hwnd, ResizeGesture::Timer);
            owner->backend.HoldForResize(false);
            owner->Repaint("resize timer");
        }
        return 0;
    }
    if (msg == WM_TIMER && w == repaintTimer)
    {
        KillTimer(hwnd, repaintTimer);
        owner->Repaint("retry timer");
        return 0;
    }
    if (msg == WM_TIMER && w == StillPictureTimer)
    {
        KillTimer(hwnd, StillPictureTimer);
        // A frame presented since then already shows the change.
        if (owner->lastTimedPresent.load() == owner->stillDeferredAt.load())
            owner->Repaint("still picture");
        return 0;
    }
    if (msg == ModeCheckMessage)
    {
        // Fullscreen transitions resize several times; check once they settle.
        SetTimer(hwnd, ModeTimer, static_cast<UINT>(w), nullptr);
        return 0;
    }
    if (msg == ApplyPausedDisplayModeMessage)
        return owner->CheckDisplayMode(reinterpret_cast<ModePause*>(w));
    if (msg == WM_TIMER && w == ModeTimer)
    {
        KillTimer(hwnd, ModeTimer);
        owner->CheckDisplayMode();
        return 0;
    }
    if (msg == WM_DESTROY && owner->modeSwitcher.Active())
    {
        Trace("Display mode restored on window close");
        owner->modeSwitcher.Restore();
    }
    if (msg == WM_DESTROY && owner->hdrSwitcher.Active())
    {
        Trace("Windows HDR restored on window close");
        owner->hdrSwitcher.Restore();
        owner->backend.SetDisplayHdrState(-1, false);
    }
    if (msg == WM_CREATE)
    {
        MonitorChange::Attach(hwnd);
        ResizeGesture::Attach(hwnd);
    }
    if (msg == WM_NCDESTROY)
    {
        StatisticsKey::Detach(hwnd);
        MonitorChange::Detach(hwnd);
        ResizeGesture::Detach(hwnd);
        owner->backend.HoldForResize(false);
    }
    if (msg == ResizeGesture::EndMessage)
    {
        KillTimer(hwnd, ResizeGesture::Timer);
        owner->backend.HoldForResize(false);
        owner->Repaint("resize end");
        return 0;
    }
    if (msg == MonitorChange::Message)
    {
        Trace("Monitor-change repaint received monitor=%p", MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST));
        owner->refreshDirty = true;
        owner->RequestModeCheck();
        owner->Repaint("monitor change");
        return 0;
    }
    if (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN)
    {
        const int action = StatisticsKey::ActionFor(
            msg, w, GetKeyState(VK_CONTROL) & 0x8000, GetKeyState(VK_MENU) & 0x8000, GetKeyState(VK_SHIFT) & 0x8000);
        if (action >= 0)
        {
            if (!(l & (1LL << 30)))
                owner->RunShortcut(action);
            return 0;
        }
    }
    if (msg == WM_TIMER && w == ShortcutMessageTimer)
    {
        KillTimer(hwnd, ShortcutMessageTimer);
        // Clear the shortcut message; during playback Repaint leaves this to
        // the next frame unless that is far away.
        owner->Repaint("shortcut message");
        return 0;
    }
    if (msg == WM_TIMER && w == ImageAnalysis::Timer)
    {
        KillTimer(hwnd, ImageAnalysis::Timer);
        const auto state = owner->windowState.load();
        if (state == State_Paused && owner->settings.imageAnalysis)
            owner->Repaint();
        return 0;
    }
    if (msg == RendererMessage)
    {
        IUnknown* self = nullptr;
        owner->QueryInterface(IID_PPV_ARGS(&self));
        return reinterpret_cast<INT_PTR>(self);
    }
    if (msg == StatisticsKey::ActionMessage)
    {
        owner->RunShortcut(int(w));
        return 0;
    }
    if (msg == StatisticsRasterizer::ReadyMessage || msg == ImageAnalysis::ReadyMessage)
    {
        const auto state = owner->windowState.load();
        // Running playback consumes the bitmap on its next scheduled frame;
        // Repaint redraws it only when that frame is far away.
        if (state == State_Paused && (owner->backend.StatisticsVisible() || owner->settings.imageAnalysis))
            owner->Repaint();
        else if (state == State_Running && msg == StatisticsRasterizer::ReadyMessage &&
                 owner->backend.StatisticsVisible())
            owner->Repaint("statistics");
        return 0;
    }
    if (msg == WM_ERASEBKGND)
    {
        owner->backend.PaintLoadingBackground(reinterpret_cast<HDC>(w));
        return TRUE;
    }
    if (msg == WM_PAINT)
    {
        PAINTSTRUCT ps;
        BeginPaint(hwnd, &ps);
        owner->backend.PaintLoadingBackground(ps.hdc);
        EndPaint(hwnd, &ps);
        owner->Repaint("WM_PAINT");
        return 0;
    }
    if (msg == WM_DISPLAYCHANGE)
    {
        owner->UpdateDisplayProfile(true);
        owner->refreshDirty = true;
        owner->Repaint("display change");
        return 0;
    }
    return CBaseControlWindow::OnReceiveMessage(hwnd, msg, w, l);
}

VideoControl::VideoControl(Renderer* renderer, CCritSec* lock, IUnknown* outer, HRESULT* hr)
    : CBaseControlVideo(renderer, lock, NAME("FrankyRenderer video control"), outer, hr), owner(renderer)
{
}

HRESULT VideoControl::IsDefaultTargetRect()
{
    return IsRectEmpty(&owner->target) ? S_OK : S_FALSE;
}

HRESULT VideoControl::SetDefaultTargetRect()
{
    Trace("Host destination default");
    owner->target = {};
    owner->backend.SetGeometry(owner->source, owner->target);
    return S_OK;
}

HRESULT VideoControl::SetTargetRect(RECT* r)
{
    if (!r)
        return E_POINTER;
    owner->target = *r;
    Trace("Host destination %ld,%ld,%ld,%ld", r->left, r->top, r->right, r->bottom);
    owner->backend.SetGeometry(owner->source, owner->target);
    return S_OK;
}

HRESULT VideoControl::GetTargetRect(RECT* r)
{
    if (!r)
        return E_POINTER;
    *r = owner->target;
    if (IsRectEmpty(r) && owner->window)
        GetClientRect(owner->window->GetWindowHWND(), r);
    return S_OK;
}

HRESULT VideoControl::IsDefaultSourceRect()
{
    return EqualRect(&owner->source, &owner->format.source) ? S_OK : S_FALSE;
}

HRESULT VideoControl::SetDefaultSourceRect()
{
    Trace("Host source default");
    owner->source = owner->format.source;
    owner->backend.SetGeometry(owner->source, owner->target);
    return S_OK;
}

// A part of a picture of this size, after turning the picture clockwise.
static RECT TurnRect(const RECT& r, const SIZE& size, int degrees)
{
    switch (degrees)
    {
    case 90:
        return {size.cy - r.bottom, r.left, size.cy - r.top, r.right};
    case 180:
        return {size.cx - r.right, size.cy - r.bottom, size.cx - r.left, size.cy - r.top};
    case 270:
        return {r.top, size.cx - r.right, r.bottom, size.cx - r.left};
    default:
        return r;
    }
}

HRESULT VideoControl::SetSourceRect(RECT* r)
{
    if (!r)
        return E_POINTER;
    // In the decoded picture's own pixels, not turned.
    owner->source = TurnRect(*r, ReportedSize(), (360 - owner->backend.Rotation()) % 360);
    Trace("Host source %ld,%ld,%ld,%ld", r->left, r->top, r->right, r->bottom);
    owner->backend.SetGeometry(owner->source, owner->target);
    return S_OK;
}

HRESULT VideoControl::GetSourceRect(RECT* r)
{
    if (!r)
        return E_POINTER;
    const SIZE size = ReportedSize();
    const int rotation = owner->backend.Rotation();
    *r = TurnRect(owner->source, rotation % 180 ? SIZE{size.cy, size.cx} : size, rotation);
    return S_OK;
}

// Turned by 90 or 270 degrees width and height swap: MPC-HC takes Normal Size
// from it (issue 113).
SIZE VideoControl::ReportedSize() const
{
    const RECT& picture = owner->format.source;
    SIZE size = {picture.right - picture.left, picture.bottom - picture.top};
    if (owner->backend.Rotation() % 180)
        std::swap(size.cx, size.cy);
    return size;
}

VIDEOINFOHEADER* VideoControl::GetVideoFormat()
{
    // MPC-HC sizes the video frame from IBasicVideo::GetVideoSize. A negative
    // height (top-down RGB such as screen recordings) made it skip every
    // destination rectangle after the first one (issue 54).
    // The size is the visible picture: decoders with wider rows (our 64-byte
    // row request, issue #70) put it in rcSource, like EVR reports it.
    reported = owner->format.basic;
    const SIZE size = ReportedSize();
    reported.bmiHeader.biWidth = size.cx;
    reported.bmiHeader.biHeight = size.cy;
    reported.rcSource = {0, 0, reported.bmiHeader.biWidth, reported.bmiHeader.biHeight};
    return &reported;
}

STDMETHODIMP VideoControl::GetPreferredAspectRatio(long* width, long* height)
{
    if (!width || !height)
        return E_POINTER;
    CAutoLock guard(m_pInterfaceLock);
    if (!m_pPin || !m_pPin->IsConnected())
        return VFW_E_NOT_CONNECTED;
    // ParseFormat preserves the display aspect ratio, including anamorphic
    // input, and supplies the visible source dimensions when it is absent.
    *width = owner->format.frame.aspectX;
    *height = owner->format.frame.aspectY;
    // Turned by 90 or 270 degrees, as MPC Video Renderer answers: MPC-HC
    // sizes the video frame from this and the original size.
    if (owner->backend.Rotation() % 180)
        std::swap(*width, *height);
    return *width > 0 && *height > 0 ? S_OK : E_UNEXPECTED;
}

STDMETHODIMP VideoControl::GetCurrentImage(long* size, long* image)
{
    if (!size)
        return E_POINTER;
    CAutoLock guard(m_pInterfaceLock);
    if (!m_pPin || !m_pPin->IsConnected())
        return VFW_E_NOT_CONNECTED;
    // Both calls describe our converted BGRA DIB, not the decoder's YUV
    // format. MPC-HC also requests images without pausing playback first.
    if (image)
        Trace("Host GetCurrentImage");
    return GetStaticImage(size, image);
}

HRESULT VideoControl::GetStaticImage(long* size, long* image)
{
    if (!size)
        return E_POINTER;
    // Only the visible picture, without the padding of wider decoder rows.
    const RECT& picture = owner->format.source;
    const int width = picture.right - picture.left, height = picture.bottom - picture.top;
    if (width <= 0 || height <= 0)
        return VFW_E_NOT_CONNECTED;
    const uint64_t bytes = sizeof(BITMAPINFOHEADER) + uint64_t(width) * height * 4;
    if (bytes > LONG_MAX)
        return E_OUTOFMEMORY;
    const long required = static_cast<long>(bytes);
    if (!image)
    {
        *size = required;
        return S_OK;
    }
    if (*size < required)
    {
        *size = required;
        return E_OUTOFMEMORY;
    }
    std::vector<uint8_t> dib;
    HRESULT hr = CaptureDib(owner->backend, width, height, false, dib);
    if (FAILED(hr))
        return hr;
    memcpy(image, dib.data(), dib.size());
    *size = required;
    return S_OK;
}

// Restore settings a crashed player left in uncommitted live preview first.
static PlaceboSettings InitialSettings()
{
    SettingsJournal::Recover();
    DisplayModes::RecoverAbandoned();
    WindowsHdr::RecoverAbandoned();
    NativeHdrDisplay::RecoverAbandoned();
    CustomShaders::Refresh();
    return LoadSettings();
}

// Every renderer of this process. A player may open the settings through a
// separate renderer without a video; its changes go on to the playing one.
namespace LiveRenderers
{
// Recursive: a forwarded call reaches the playing renderer, which checks again.
std::recursive_mutex lock;
std::vector<Renderer*> all;
} // namespace LiveRenderers

// Commands of the control channel (Renderer/ControlChannel.h), on its thread
// with LiveRenderers::lock held, which keeps the renderer alive.
struct ControlTarget
{
    // Like the menu's OK/Cancel: set applies and saves at once, commit keeps
    // it, revert or the player closing puts back the opening state. The
    // settings journal restores it after a crash.
    struct Session
    {
        bool open = false;
        std::map<std::wstring, PlaceboSettings> openings;
        SettingsStore::Node profiles;
    };

    static Session& Edits()
    {
        static Session session;
        return session;
    }

    static std::wstring Wide(const std::string& text)
    {
        const int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), int(text.size()), nullptr, 0);
        std::wstring out(size_t(std::max(count, 0)), L'\0');
        if (count)
            MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), int(text.size()), out.data(), count);
        return out;
    }

    static std::string Trim(const std::string& text)
    {
        const auto first = text.find_first_not_of(" \t");
        return first == std::string::npos ? std::string()
                                          : text.substr(first, text.find_last_not_of(" \t") - first + 1);
    }

    // What the video uses: the display's settings with the profile on top.
    static void Current(Renderer& r, PlaceboSettings& base, ContentProfiles::Profile& profile)
    {
        r.UpdateDisplayProfile();
        CAutoLock guard(&r.m_InterfaceLock);
        base = r.settings;
        profile = r.contentProfile;
    }

    static std::string Get(Renderer& r, const std::string& name)
    {
        PlaceboSettings base;
        ContentProfiles::Profile profile;
        Current(r, base, profile);
        std::string out;
        for (const auto& [key, value] : ContentProfiles::Snapshot(ContentProfiles::Apply(base, profile)))
            if (name.empty() || key.first + "." + key.second == name)
                out += key.first + "." + key.second + "=" + value + "\n";
        return out.empty() ? "error unknown setting" : out;
    }

    static void Begin(const PlaceboSettings& opening)
    {
        auto& edits = Edits();
        if (!edits.open)
        {
            edits.open = true;
            edits.profiles = ContentProfiles::Capture();
            SettingsJournal::Begin();
        }
        edits.openings.emplace(opening.displayProfile, opening);
    }

    static void Commit()
    {
        auto& edits = Edits();
        if (edits.open)
            SettingsJournal::End();
        edits = Session{};
    }

    static void Revert(Renderer* r)
    {
        auto& edits = Edits();
        if (edits.open)
        {
            // Profiles first: restoring the settings makes the renderer read them.
            ContentProfiles::Restore(edits.profiles);
            for (const auto& [display, opening] : edits.openings)
                if (!r || FAILED(r->SetSettings(&opening)))
                    SaveSettings(opening);
            SettingsJournal::End();
        }
        edits = Session{};
    }

    // As a shortcut does: into the profile that applies, otherwise into the
    // display's settings.
    static std::string Set(Renderer& r, const std::string& name, const std::string& value)
    {
        std::string section, key;
        if (!ControlChannel::SplitName(name, section, key))
            return "error unknown setting";
        PlaceboSettings base;
        ContentProfiles::Profile profile;
        Current(r, base, profile);
        auto edit = ContentProfiles::Apply(base, profile);
        bool found = false;
        try
        {
            SettingsIni::Visit(edit,
                               [&](const std::string& s, const std::string& k, auto& field)
                               {
                                   if (s == section && k == key)
                                   {
                                       SettingsIni::Decode(value, field);
                                       found = true;
                                   }
                               });
        }
        catch (const std::exception&)
        {
            return "error invalid value";
        }
        if (!found)
            return "error unknown setting";
        // The same checks as loading Settings.ini.
        PlaceboSettings checked;
        try
        {
            checked = SettingsIni::Parse(SettingsIni::Serialize(edit));
        }
        catch (const std::exception&)
        {
            return "error value out of range";
        }
        wcscpy_s(checked.displayProfile, base.displayProfile);
        Begin(base);
        if (!profile.name.empty())
        {
            profile.overrides = ContentProfiles::Differences(base, checked);
            if (!ContentProfiles::Save(profile))
                return "error profile not saved";
            checked = base;
        }
        return SUCCEEDED(r.SetSettings(&checked)) ? "ok" : "error not applied";
    }

    // For the playing file, like the profile shortcuts; empty = automatic.
    static std::string Profile(Renderer& r, const std::string& name)
    {
        if (!r.Playing())
            return "error no video";
        std::wstring chosen;
        if (!name.empty())
        {
            const auto wide = Wide(name);
            const auto profiles = ContentProfiles::Load();
            if (!_wcsicmp(wide.c_str(), ContentProfiles::DefaultName))
                chosen = ContentProfiles::DefaultName;
            else if (const auto* found = ContentProfiles::Find(profiles, wide))
                chosen = found->name;
            else
                return "error unknown profile";
        }
        PlaceboSettings current;
        {
            CAutoLock guard(&r.m_InterfaceLock);
            r.forcedProfile = chosen;
            current = r.settings;
        }
        return SUCCEEDED(r.SetSettings(&current)) ? "ok" : "error not applied";
    }

    static std::string Status(Renderer& r)
    {
        r.backend.RequestStatistics();
        const auto state = r.windowState.load();
        std::wstring path, profile;
        bool chosen = false;
        {
            CAutoLock guard(&r.m_InterfaceLock);
            path = r.contentPath;
            profile = r.contentProfile.name.empty() ? ContentProfiles::DefaultName : r.contentProfile.name;
            chosen = !r.forcedProfile.empty();
        }
        std::string out = "[Control]\nversion=1\n";
        out += std::string("playing=") + (r.Playing() ? "1" : "0") + "\n";
        out += std::string("state=") +
               (state == State_Running  ? "running"
                : state == State_Paused ? "paused"
                                        : "stopped") +
               "\n";
        out += "file=" + SettingsIni::Utf8(path.c_str()) + "\n";
        out += "profile=" + SettingsIni::Utf8(profile.c_str()) + "\n";
        out += std::string("profileChoice=") + (chosen ? "chosen" : "automatic") + "\n";
        out += std::string("editing=") + (Edits().open ? "1" : "0") + "\n";
        // The movie picture without black bars; empty until it is measured.
        char ratio[16] = "";
        if (const double measured = r.Playing() ? r.backend.PictureRatio() : 0; measured > 0)
            snprintf(ratio, sizeof(ratio), "%.2f", measured);
        out += std::string("ratio=") + ratio + "\n";
        // Seconds in the file; empty while unknown.
        const auto seconds = [](REFERENCE_TIME time)
        { return std::to_string(std::max<REFERENCE_TIME>(time, 0) / 10'000'000); };
        const auto position = r.filePosition.load(), length = r.fileLength.load();
        out += "position=" + (r.Playing() && position >= 0 ? seconds(position) : "") + "\n";
        out += "duration=" + (r.Playing() && length > 0 ? seconds(length) : "") + "\n";
        // Hidden Ctrl+J is filled in with the next pictures.
        auto text = r.backend.StatisticsSnapshot();
        for (int i = 0; text.empty() && r.Playing() && state == State_Running && i < 20; ++i)
        {
            Sleep(20);
            text = r.backend.StatisticsSnapshot();
        }
        return out + ControlChannel::StatisticsLines(text, SettingsIni::Utf8);
    }

    static std::string Profiles()
    {
        std::string out = "profile=" + SettingsIni::Utf8(ContentProfiles::DefaultName) + "\n";
        for (const auto& profile : ContentProfiles::Load())
            out += "profile=" + SettingsIni::Utf8(profile.name.c_str()) + "\n";
        return out;
    }

    // The fixed keyboard shortcut actions, by their registry name.
    static std::string Shortcut(Renderer& r, const std::string& name)
    {
        if (name.empty())
        {
            std::string out;
            for (const auto& action : Shortcuts::Actions)
                out += "shortcut=" + SettingsIni::Utf8(action.id) + "\n";
            return out;
        }
        const auto wide = Wide(name);
        for (int i = 0; i < Shortcuts::Count; ++i)
            if (!_wcsicmp(wide.c_str(), Shortcuts::Actions[i].id))
            {
                if (!r.Playing() || !r.window || !r.window->WindowExists())
                    return "error no video";
                PostMessageW(r.window->GetWindowHWND(), StatisticsKey::ActionMessage, WPARAM(i), 0);
                return "ok";
            }
        return "error unknown shortcut";
    }

    static std::string Encoded(PlaceboSettings& settings, const std::string& section, const std::string& key)
    {
        std::string out;
        SettingsIni::Visit(settings,
                           [&](const std::string& s, const std::string& k, auto& field)
                           {
                               if (s == section && k == key)
                                   out = SettingsIni::Encode(field);
                           });
        return out;
    }

    // What a setting accepts, read from the menu control that changes it: the
    // one that changes it with the fewest other settings. Values in INI form.
    static std::string Choices(Renderer& r, const std::string& name)
    {
        std::string section, key;
        if (!ControlChannel::SplitName(name, section, key))
            return "error unknown setting";
        PlaceboSettings base;
        ContentProfiles::Profile profile;
        Current(r, base, profile);
        const auto original = ContentProfiles::Apply(base, profile);
        auto edit = original;
        const auto current = Encoded(edit, section, key);
        if (current.empty())
            return "error unknown setting";
        auto pages = BuildD2DPages(edit);
        // The value the setting gets from the control set to v.
        auto probe = [&](const D2DControl& control, float v)
        {
            edit = original;
            control.set(v);
            auto result = Encoded(edit, section, key);
            edit = original;
            return result;
        };
        auto items = [](const D2DControl& control)
        { return control.refreshChoices ? control.refreshChoices() : control.choices; };
        const D2DControl* best = nullptr;
        size_t fewest = SIZE_MAX;
        const auto before = ContentProfiles::Snapshot(original);
        for (const auto& page : pages)
            for (const auto& card : page.cards)
                for (const auto& control : card.controls)
                {
                    const bool choice = control.kind == ControlKind::Choice || control.kind == ControlKind::Tabs;
                    if (!control.set ||
                        (!choice && control.kind != ControlKind::Toggle && control.kind != ControlKind::SliderInt &&
                         control.kind != ControlKind::SliderFloat))
                        continue;
                    std::vector<float> tries{control.minVal, control.maxVal};
                    if (choice)
                    {
                        tries.clear();
                        for (const auto& item : items(control))
                            tries.push_back(float(item.value));
                    }
                    else if (control.kind == ControlKind::Toggle)
                        tries = {0, 1};
                    for (const float v : tries)
                    {
                        edit = original;
                        control.set(v);
                        if (Encoded(edit, section, key) == current)
                            continue;
                        size_t changed = 0;
                        for (const auto& [entry, value] : ContentProfiles::Snapshot(edit))
                            changed += before.at(entry) != value;
                        if (changed < fewest)
                            fewest = changed, best = &control;
                        break;
                    }
                    edit = original;
                }
        std::string out = name + "=" + current + "\n";
        if (!best)
        {
            const bool text = current.front() == '"';
            return out + (text ? "type=text\n" : "type=number\n");
        }
        out += "label=" + SettingsIni::Utf8(best->id.empty() ? best->name.c_str() : best->id.c_str()) + "\n";
        if (best->kind == ControlKind::Toggle)
            return out + "type=switch\noption=" + probe(*best, 0) + "\tOff\noption=" + probe(*best, 1) + "\tOn\n";
        if (best->kind == ControlKind::Choice || best->kind == ControlKind::Tabs)
        {
            out += "type=choice\n";
            std::vector<std::string> seen;
            for (const auto& item : items(*best))
            {
                const auto value = probe(*best, float(item.value));
                if (std::find(seen.begin(), seen.end(), value) != seen.end())
                    continue;
                seen.push_back(value);
                out += "option=" + value + "\t" + SettingsIni::Utf8(item.label.c_str()) + "\n";
            }
            return out;
        }
        const auto low = probe(*best, best->minVal), high = probe(*best, best->maxVal);
        const auto next = probe(*best, std::min(best->maxVal, best->minVal + best->stepVal));
        double step = 0;
        try
        {
            step = std::abs(std::stod(next) - std::stod(low));
        }
        catch (const std::exception&)
        {
        }
        char text[32];
        snprintf(text, sizeof(text), "%g", step);
        return out + "type=number\nminimum=" + low + "\nmaximum=" + high + "\nstep=" + text + "\n";
    }

    static std::string Handle(const std::string& request)
    {
        const auto space = request.find_first_of(" \t");
        auto verb = request.substr(0, space);
        std::transform(verb.begin(), verb.end(), verb.begin(), [](char c) { return char(tolower((unsigned char)c)); });
        const auto argument = space == std::string::npos ? std::string() : Trim(request.substr(space));
        std::lock_guard live(LiveRenderers::lock);
        Renderer* target = nullptr;
        for (auto* renderer : LiveRenderers::all)
            if (renderer->Playing())
            {
                target = renderer;
                break;
            }
        if (!target && !LiveRenderers::all.empty())
            target = LiveRenderers::all.front();
        Trace("Control request: %.40s", verb.c_str());
        if (verb == "commit")
        {
            Commit();
            return "ok";
        }
        if (verb == "revert")
        {
            Revert(target);
            return "ok";
        }
        if (!target)
            return "error no renderer";
        if (verb == "get")
            return Get(*target, argument);
        if (verb == "set")
        {
            const auto equals = argument.find('=');
            if (equals == std::string::npos)
                return "error expected Section.key=value";
            return Set(*target, Trim(argument.substr(0, equals)), Trim(argument.substr(equals + 1)));
        }
        if (verb == "profile")
            return Profile(*target, argument);
        if (verb == "status")
            return Status(*target);
        if (verb == "profiles")
            return Profiles();
        if (verb == "choices")
            return Choices(*target, argument);
        if (verb == "shortcut")
            return Shortcut(*target, argument);
        return "error unknown command";
    }
};

bool Renderer::Playing()
{
    return m_pGraph && m_pInputPin && m_pInputPin->IsConnected();
}

Renderer* Renderer::PlayingPeer()
{
    if (Playing())
        return nullptr;
    for (auto* other : LiveRenderers::all)
        if (other != this && other->Playing())
            return other;
    return nullptr;
}

Renderer::Renderer(IUnknown* outer, HRESULT* hr)
    : CBaseVideoRenderer(CLSID_RegisteredRenderer, NAME("FrankyRenderer"), outer, hr), settings(InitialSettings())
{
    {
        std::lock_guard guard(LiveRenderers::lock);
        LiveRenderers::all.push_back(this);
    }
    ControlChannel::Retain(ControlTarget::Handle);
    UpdateMotionSettings();
    Trace("Renderer created; public DirectShow/libplacebo implementation");
    *hr = backend.SetSettings(BackendSettings(settings));
    if (FAILED(*hr) && (settings.iccEnabled || settings.lutEnabled || settings.hdrLutEnabled))
    {
        Trace("Color files unavailable at startup: %08lX; using uncalibrated output", static_cast<unsigned long>(*hr));
        settings.iccEnabled = settings.lutEnabled = settings.hdrLutEnabled = FALSE;
        *hr = backend.SetSettings(BackendSettings(settings));
    }
    if (FAILED(*hr))
        return;
    PublishDisplayModes();
    backend.SetDisplayHdrListener([this] { RequestModeCheck(); });
    Diagnostics::SetLive([this]
                         { return L"Filters in graph: " + GraphFilters() + L"\n" + backend.StatisticsSnapshot(); });
    window = std::make_unique<VideoWindow>(this, &m_InterfaceLock, GetOwner(), hr);
    if (FAILED(*hr))
        return;
    control = std::make_unique<VideoControl>(this, &m_InterfaceLock, GetOwner(), hr);
    if (FAILED(*hr))
        return;
    CBasePin* pin = GetPin(0);
    if (!pin)
    {
        *hr = E_OUTOFMEMORY;
        return;
    }
    window->SetControlWindowPin(pin);
    control->SetControlVideoPin(pin);
}

Renderer::~Renderer()
{
    inbound.Close();
    if (presenter.joinable())
        presenter.join();
    Diagnostics::SetLive(nullptr);
    {
        std::lock_guard guard(LiveRenderers::lock);
        LiveRenderers::all.erase(std::remove(LiveRenderers::all.begin(), LiveRenderers::all.end(), this),
                                 LiveRenderers::all.end());
        // Remote edits not committed when the player closes are cancelled.
        if (LiveRenderers::all.empty())
            ControlTarget::Revert(nullptr);
    }
    ControlChannel::Release();
    {
        std::lock_guard lock(modeLock);
        if (modePause)
            modePause->Cancel();
    }
    SetPreviewed(nullptr);
    if (refreshTimer)
        CloseHandle(refreshTimer);
    Trace("Renderer destruction begin; rendered=%llu hardware=%llu last=%08lX",
          status.rendered,
          status.hardwareFrames,
          static_cast<unsigned long>(status.lastResult));
    // A subtitle renderer must drop its consumer before this object goes away.
    if (auto provider = xySub->Disconnect())
    {
        provider->Disconnect();
        Trace("Subtitle renderer disconnected");
    }
    {
        std::lock_guard guard(overlayLock);
        hostSubtitles = {};
    }
    backend.SetOverlayPainter({});
    Trace("Renderer subtitle bridge released");
    const HWND video = window ? window->GetWindowHWND() : nullptr;
    const HWND videoParent = video ? GetParent(video) : nullptr;
    if (video)
        StatisticsKey::Detach(video);
    // Do not release the swapchain while its visible child can still expose
    // the host's GDI backing contents. Hide first, then restore the background.
    if (video)
        ShowWindow(video, SW_HIDE);
    VideoBackground::Repaint(videoParent);
    backend.SetWindow(nullptr);
    if (window)
        window->DoneWithWindow();
    VideoBackground::Release(videoParent);
    Trace("Renderer window released; owner background painted and hidden");
}

CBasePin* Renderer::GetPin(int index)
{
    if (index != 0)
        return nullptr;
    CAutoLock guard(&m_InterfaceLock);
    if (!m_pInputPin)
    {
        HRESULT hr = S_OK;
        m_pInputPin = new (std::nothrow) DecoderPin(this, &hr);
        if (FAILED(hr))
        {
            delete m_pInputPin;
            m_pInputPin = nullptr;
        }
    }
    return m_pInputPin;
}

STDMETHODIMP DvdPicture::QueryInterface(REFIID id, void** out)
{
    if (!out)
        return E_POINTER;
    if (id == __uuidof(IMFVideoPositionMapper))
        return GetInterface(static_cast<IMFVideoPositionMapper*>(this), out);
    if (id == __uuidof(IMFVideoDisplayControl))
        return GetInterface(static_cast<IMFVideoDisplayControl*>(this), out);
    return owner->GetOwner()->QueryInterface(id, out);
}

STDMETHODIMP_(ULONG) DvdPicture::AddRef()
{
    return owner->GetOwner()->AddRef();
}

STDMETHODIMP_(ULONG) DvdPicture::Release()
{
    return owner->GetOwner()->Release();
}

// Both points as parts of 1: of the window, and of the decoded picture.
STDMETHODIMP DvdPicture::MapOutputCoordinateToInputStream(float x, float y, DWORD, DWORD, float* inputX, float* inputY)
{
    if (!inputX || !inputY)
        return E_POINTER;
    CAutoLock guard(&owner->m_InterfaceLock);
    const RECT& picture = owner->format.source;
    const SIZE window = owner->backend.ShownWindow();
    float across = 0, down = 0;
    if (IsRectEmpty(&picture) || !owner->backend.PictureAt(x * window.cx, y * window.cy, across, down))
        return MF_E_NOT_INITIALIZED;
    across = (across - picture.left) / float(picture.right - picture.left);
    down = (down - picture.top) / float(picture.bottom - picture.top);
    if (across < 0 || across > 1 || down < 0 || down > 1)
        return E_INVALIDARG;
    *inputX = across;
    *inputY = down;
    return S_OK;
}

STDMETHODIMP DvdPicture::GetNativeVideoSize(SIZE* video, SIZE* aspect)
{
    if (!video && !aspect)
        return E_POINTER;
    SIZE size = {}, ratio = {};
    HRESULT hr = owner->control->GetVideoSize(&size.cx, &size.cy);
    if (SUCCEEDED(hr))
        hr = owner->control->GetPreferredAspectRatio(&ratio.cx, &ratio.cy);
    if (FAILED(hr))
        return hr;
    if (video)
        *video = size;
    if (aspect)
        *aspect = ratio;
    return S_OK;
}

STDMETHODIMP DvdPicture::GetIdealVideoSize(SIZE*, SIZE*)
{
    return E_NOTIMPL;
}

// MPC-HC passes its whole window here and the picture's rectangle through
// IBasicVideo, which decides.
STDMETHODIMP DvdPicture::SetVideoPosition(const MFVideoNormalizedRect* source, const LPRECT target)
{
    return source || target ? S_OK : E_POINTER;
}

// The window: the mapper above knows where the picture lies in it.
STDMETHODIMP DvdPicture::GetVideoPosition(MFVideoNormalizedRect* source, LPRECT target)
{
    if (!source || !target)
        return E_POINTER;
    const SIZE window = owner->backend.ShownWindow();
    if (window.cx <= 0 || window.cy <= 0)
        return MF_E_NOT_INITIALIZED;
    *source = {0, 0, 1, 1};
    *target = {0, 0, window.cx, window.cy};
    return S_OK;
}

STDMETHODIMP DvdPicture::SetAspectRatioMode(DWORD mode)
{
    if (mode & ~DWORD(MFVideoARMode_Mask))
        return E_INVALIDARG;
    aspectMode = mode;
    return S_OK;
}

STDMETHODIMP DvdPicture::GetAspectRatioMode(DWORD* mode)
{
    if (!mode)
        return E_POINTER;
    *mode = aspectMode;
    return S_OK;
}

STDMETHODIMP DvdPicture::SetVideoWindow(HWND window)
{
    if (!IsWindow(window))
        return E_INVALIDARG;
    host = window;
    return S_OK;
}

STDMETHODIMP DvdPicture::GetVideoWindow(HWND* window)
{
    if (!window)
        return E_POINTER;
    *window = host;
    return S_OK;
}

STDMETHODIMP DvdPicture::RepaintVideo()
{
    owner->Repaint("player");
    return S_OK;
}

STDMETHODIMP DvdPicture::GetCurrentImage(BITMAPINFOHEADER* header, BYTE** pixels, DWORD* size, LONGLONG*)
{
    if (!header || !pixels || !size)
        return E_POINTER;
    *pixels = nullptr;
    *size = 0;
    long bytes = 0;
    HRESULT hr = owner->control->GetCurrentImage(&bytes, nullptr);
    if (FAILED(hr))
        return hr;
    std::vector<uint8_t> image(bytes);
    hr = owner->control->GetCurrentImage(&bytes, reinterpret_cast<long*>(image.data()));
    if (FAILED(hr))
        return hr;
    const DWORD length = DWORD(bytes) - DWORD(sizeof(*header));
    *pixels = static_cast<BYTE*>(CoTaskMemAlloc(length));
    if (!*pixels)
        return E_OUTOFMEMORY;
    memcpy(header, image.data(), sizeof(*header));
    memcpy(*pixels, image.data() + sizeof(*header), length);
    *size = length;
    return S_OK;
}

STDMETHODIMP DvdPicture::SetBorderColor(COLORREF)
{
    return E_NOTIMPL;
}

STDMETHODIMP DvdPicture::GetBorderColor(COLORREF*)
{
    return E_NOTIMPL;
}

STDMETHODIMP DvdPicture::SetRenderingPrefs(DWORD)
{
    return E_NOTIMPL;
}

STDMETHODIMP DvdPicture::GetRenderingPrefs(DWORD*)
{
    return E_NOTIMPL;
}

STDMETHODIMP DvdPicture::SetFullscreen(BOOL)
{
    return E_NOTIMPL;
}

STDMETHODIMP DvdPicture::GetFullscreen(BOOL*)
{
    return E_NOTIMPL;
}

STDMETHODIMP Renderer::NonDelegatingQueryInterface(REFIID id, void** out)
{
    TraceInterface("renderer", id);
    if (id == IID_IAMFilterMiscFlags)
        return GetInterface(static_cast<IAMFilterMiscFlags*>(this), out);
    if (!out)
        return E_POINTER;
    *out = nullptr;
    if (id == IID_IVideoWindow && window)
        return GetInterface(static_cast<IVideoWindow*>(window.get()), out);
    if (id == IID_IBasicVideo && control)
        return GetInterface(static_cast<IBasicVideo*>(control.get()), out);
    if (id == IID_IBasicVideo2 && control)
        return GetInterface(static_cast<IBasicVideo2*>(control.get()), out);
    if (id == __uuidof(IMFGetService))
        return GetInterface(static_cast<IMFGetService*>(this), out);
    if (id == __uuidof(IMFVideoProcessor))
        return GetInterface(static_cast<IMFVideoProcessor*>(this), out);
    if (id == IID_ISpecifyPropertyPages)
        return GetInterface(static_cast<ISpecifyPropertyPages*>(this), out);
    if (id == __uuidof(ISubRender11))
        return GetInterface(static_cast<ISubRender11*>(this), out);
    if (id == __uuidof(ISubRenderConsumer2) || id == __uuidof(ISubRenderConsumer) || id == __uuidof(ISubRenderOptions))
        return GetInterface(static_cast<ISubRenderConsumer2*>(this), out);
    if (id == __uuidof(IPlaceboSettings))
        return GetInterface(static_cast<IPlaceboSettings*>(this), out);
    if (id == __uuidof(IPlaceboDiagnostics))
        return GetInterface(static_cast<IPlaceboDiagnostics*>(this), out);
    if (id == __uuidof(IExFilterConfig))
        return GetInterface(static_cast<IExFilterConfig*>(this), out);
    // The graph's IVideoFrameStep asks the renderer through this (frame stepping).
    if (id == IID_IKsPropertySet)
        return GetInterface(static_cast<IKsPropertySet*>(this), out);
    // Some hosts negotiate against the filter object instead of its input pin.
    // Both return the same decoder configuration and share its device lifetime.
    if (id == __uuidof(ID3D11DecoderConfiguration) || id == __uuidof(ID3D11DecoderTextureConfiguration))
    {
        Trace("Decoder interface requested on filter object");
        auto pin = GetPin(0);
        return pin ? pin->QueryInterface(id, out) : E_OUTOFMEMORY;
    }
    return CBaseVideoRenderer::NonDelegatingQueryInterface(id, out);
}

STDMETHODIMP Renderer::GetService(REFGUID service, REFIID id, void** out)
{
    if (!out)
        return E_POINTER;
    *out = nullptr;
    if (service == MR_VIDEO_RENDER_SERVICE && DvdMenu::Find(m_pGraph))
    {
        Trace("DVD picture position requested");
        return id == __uuidof(IMFVideoPositionMapper) || id == __uuidof(IMFVideoDisplayControl)
                   ? dvdPicture.QueryInterface(id, out)
                   : E_NOINTERFACE;
    }
    if (service != MR_VIDEO_MIXER_SERVICE)
        return MF_E_UNSUPPORTED_SERVICE;
    return id == __uuidof(IMFVideoProcessor) ? QueryInterface(id, out) : E_NOINTERFACE;
}

static constexpr struct
{
    DWORD flag;
    DXVA2_Fixed32 DXVA2_ProcAmpValues::* member;
    float min, max, neutral, step;
} procAmpControls[] = {
    {DXVA2_ProcAmp_Brightness, &DXVA2_ProcAmpValues::Brightness, -100, 100, 0, 1},
    {DXVA2_ProcAmp_Contrast, &DXVA2_ProcAmpValues::Contrast, 0, 2, 1, .01f},
    {DXVA2_ProcAmp_Hue, &DXVA2_ProcAmpValues::Hue, -180, 180, 0, 1},
    {DXVA2_ProcAmp_Saturation, &DXVA2_ProcAmpValues::Saturation, 0, 2, 1, .01f},
};

STDMETHODIMP Renderer::GetProcAmpRange(DWORD property, DXVA2_ValueRange* range)
{
    if (!range)
        return E_POINTER;
    for (const auto& c : procAmpControls)
        if (property == c.flag)
        {
            *range = {DXVA2FloatToFixed(c.min),
                      DXVA2FloatToFixed(c.max),
                      DXVA2FloatToFixed(c.neutral),
                      DXVA2FloatToFixed(c.step)};
            return S_OK;
        }
    return E_INVALIDARG;
}

STDMETHODIMP Renderer::GetProcAmpValues(DWORD flags, DXVA2_ProcAmpValues* values)
{
    if (!values)
        return E_POINTER;
    if (!flags || (flags & ~DXVA2_ProcAmp_Mask))
        return E_INVALIDARG;
    CAutoLock guard(&m_InterfaceLock);
    for (const auto& c : procAmpControls)
        if (flags & c.flag)
            values->*c.member = procAmp.*c.member;
    return S_OK;
}

STDMETHODIMP Renderer::SetProcAmpValues(DWORD flags, DXVA2_ProcAmpValues* values)
{
    if (!values)
        return E_POINTER;
    if (!flags || (flags & ~DXVA2_ProcAmp_Mask))
        return E_INVALIDARG;
    Trace("Host ProcAmp flags=%lu brightness=%.3f contrast=%.3f hue=%.3f saturation=%.3f",
          static_cast<unsigned long>(flags),
          DXVA2FixedToFloat(values->Brightness),
          DXVA2FixedToFloat(values->Contrast),
          DXVA2FixedToFloat(values->Hue),
          DXVA2FixedToFloat(values->Saturation));
    CAutoLock guard(&m_InterfaceLock);
    auto next = procAmp;
    for (const auto& c : procAmpControls)
        if (flags & c.flag)
        {
            const auto value = values->*c.member;
            if (value.ll < DXVA2FloatToFixed(c.min).ll || value.ll > DXVA2FloatToFixed(c.max).ll)
                return E_INVALIDARG;
            next.*c.member = value;
        }
    if (!memcmp(&next, &procAmp, sizeof(next)))
        return S_OK;
    procAmp = next;
    backend.SetProcAmp(DXVA2FixedToFloat(next.Brightness) / 100.f,
                       DXVA2FixedToFloat(next.Contrast),
                       DXVA2FixedToFloat(next.Hue) * (std::numbers::pi_v<float> / 180.f),
                       DXVA2FixedToFloat(next.Saturation));
    return Flt_SetBool("cmd_redraw", true);
}

HRESULT Renderer::CheckMediaType(const CMediaType* mt)
{
    if (!mt)
        return E_POINTER;
    MediaFormat candidate;
    auto hr = ParseFormat(*mt, candidate);
    if (FAILED(hr))
        return hr;
    ComPtr<IPin> peer;
    if (m_pInputPin)
        m_pInputPin->ConnectedTo(&peer);
    return dv.CheckFormat(m_pGraph, peer.Get(), candidate);
}

HRESULT Renderer::SetMediaType(const CMediaType* mt)
{
    if (!mt)
        return E_POINTER;
    MediaFormat candidate;
    HRESULT hr = ParseFormat(*mt, candidate);
    if (FAILED(hr))
        return hr;
    CAutoLock guard(&m_RendererLock);
    ResetFields();
    format = candidate;
    frameDuration = format.basic.AvgTimePerFrame;
    contentDuration = format.averageDuration;
    RequestModeCheck();
    source = format.source;
    backend.SetGeometry(source, target);
    {
        std::lock_guard stats(statusLock);
        status.width = format.frame.width;
        status.height = format.frame.height;
        status.hdrSource = pl_color_space_is_hdr(&format.frame.color);
    }
    Trace("Input %s %dx%d stride=%d primaries=%d transfer=%d matrix=%d range=%d interlaced=%d",
          Layout(format.frame.format).name,
          format.frame.width,
          format.frame.height,
          format.frame.stride,
          format.frame.color.primaries,
          format.frame.color.transfer,
          format.frame.matrix,
          format.frame.levels,
          format.interlaced);
    if (TraceEnabled())
        Trace("Input type %s", LogDetails::MediaType(*mt).c_str());
    return CBaseVideoRenderer::SetMediaType(mt);
}

HRESULT Renderer::PrepareWindow()
{
    if (!window)
        return E_UNEXPECTED;
    HRESULT hr = S_OK;
    if (!window->WindowExists())
        hr = window->PrepareWindow();
    if (FAILED(hr))
        return hr;
    StatisticsKey::Attach(window->GetWindowHWND());
    return backend.SetWindow(window->GetWindowHWND());
}

HRESULT Renderer::CompleteConnect(IPin* pin)
{
    HRESULT hr = CBaseVideoRenderer::CompleteConnect(pin);
    if (FAILED(hr))
        return hr;
    dvd.Detect(m_pGraph);
    PIN_INFO info = {};
    if (SUCCEEDED(pin->QueryPinInfo(&info)) && info.pFilter)
    {
        FILTER_INFO filterInfo = {};
        CLSID clsid = {};
        info.pFilter->GetClassID(&clsid);
        if (SUCCEEDED(info.pFilter->QueryFilterInfo(&filterInfo)))
        {
            Trace("Connected upstream filter=%ls pin=%ls CLSID=%08lX-%04X-%04X module=%ls",
                  filterInfo.achName,
                  info.achName,
                  clsid.Data1,
                  clsid.Data2,
                  clsid.Data3,
                  TraceEnabled() ? LogDetails::ObjectModule(info.pFilter).c_str() : L"");
            if (filterInfo.pGraph)
                filterInfo.pGraph->Release();
        }
        info.pFilter->Release();
    }
    // Hosts may supply the video owner before or after connection. AutoShow
    // belongs to Pause/Run; the video child starts hidden inside the player.
    backend.SetSourceCodec(SourceCodecFromOutput(pin));
    static_cast<DecoderPin*>(m_pInputPin)->RequestLayout(pin);
    // Connection alone must not create a desktop window. If the player has
    // not supplied a parent yet, put_Owner creates the child when it arrives.
    if (!window->GetOwnerWindow())
        return S_OK;
    hr = PrepareWindow();
    return FAILED(hr) ? hr : UpdateDisplayProfile();
}

void Renderer::ResetFields(bool preserveBlackBars, bool preserveVideo)
{
    vsyncReanchor = true;
    pending = {};
    previous = {};
    followingQueued = {};
    motionQueue.clear();
    motionPast.clear();
    bufferedLookahead = motionLookahead;
    buffering = false;
    smoothBuffering = false;
    deinterlacingActive = false;
    filmCadence.Reset();
    filmFrame = filmCount = 0;
    // A live mode change needs new temporal samples, but the last displayed
    // image must remain valid while buffering them (including an immediate pause).
    if (!preserveVideo)
    {
        backend.Flush(preserveBlackBars);
        std::lock_guard stats(statusLock);
        diagnostics = {};
    }
}

HRESULT Renderer::BreakConnect()
{
    ClearInbound();
    dv.Cancel();
    dv.Disconnect();
    profileDecided = false;
    ContentProfiles::ForgetBluray(contentBluray.id);
    {
        std::lock_guard first(firstPictureLock);
        firstPictureSeen = false;
    }
    SetPreviewed(nullptr);
    ClearFileMetadata();
    backend.SetSourceCodec({});
    ResetFields(false);
    ForgetFilm();
    // Disconnect, unlike a temporary graph Stop, really retires this image
    // and releases native HDR output before another stream takes its place.
    const auto redraw = backend.TryPresent(true);
    if (FAILED(redraw))
        Trace("Disconnected background redraw failed result=%08lX", static_cast<unsigned long>(redraw));
    return CBaseVideoRenderer::BreakConnect();
}

HRESULT Renderer::DeliverFields(const QueuedVideoFrame& frame, uint64_t past, uint64_t future)
{
    if (smoothEnabled)
        return DeliverMotion(frame, past, future);
    if (frame.first == PL_FIELD_NONE)
    {
        ComPtr<IMediaSample> picture;
        auto* film = new (std::nothrow)
            FieldSample(frame, past, future, PL_FIELD_NONE, PL_FIELD_NONE, frame.start, frame.stop, 0, 1);
        if (!film)
            return E_OUTOFMEMORY;
        film->motion = false;
        picture.Attach(film);
        return CBaseVideoRenderer::Receive(picture.Get());
    }
    for (int parity = 0; parity < 2; parity++)
    {
        ComPtr<IMediaSample> field;
        field.Attach(new (std::nothrow) FieldSample(frame, past, future, parity));
        if (!field)
            return E_OUTOFMEMORY;
        HRESULT hr = CBaseVideoRenderer::Receive(field.Get());
        if (FAILED(hr))
            return hr;
    }
    return S_OK;
}

HRESULT Renderer::DeliverMotion(const QueuedVideoFrame& frame,
                                uint64_t past,
                                uint64_t future,
                                uint64_t afterNext,
                                std::shared_ptr<const std::vector<TemporalFrame>> temporal)
{
    HWND hwnd = window ? window->GetWindowHWND() : nullptr;
    auto monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    if (refreshDirty.exchange(false) || monitor != motionMonitor)
    {
        motionMonitor = monitor;
        motionPeriod = MonitorPeriod(hwnd);
        Trace("Smooth Motion display cadence %.6f Hz", motionPeriod > 0 ? 1e7 / motionPeriod.load() : 0);
    }
    const bool fields = frame.first != PL_FIELD_NONE;
    const int count = fields ? 2 : 1;
    // The next picture's first field: film and fields can follow each other.
    auto nextFirst = frame.first;
    if (temporal)
        for (const auto& f : *temporal)
            if (f.id == future)
                nextFirst = f.first;
    for (int parity = 0; parity < count; parity++)
    {
        const auto middle = frame.start + (frame.stop - frame.start) / 2;
        auto start = parity ? middle : frame.start, stop = fields && !parity ? middle : frame.stop;
        const auto which = fields ? (parity ? pl_field_other(frame.first) : frame.first) : PL_FIELD_NONE;
        const auto after = parity == count - 1 ? nextFirst : pl_field_other(frame.first);
        const double period = motionPeriod.load() * clockPlaybackRate.load();
        const bool scheduled =
            MotionCadenceSupported(frame.nominalDuration / count, period) && MotionIntervalValid(start, stop, period);
        const bool original = MotionUsesOriginalFrame(frame.nominalDuration / count, start, stop, period);
        std::vector<MotionTick> ticks;
        if (original)
            ticks.push_back({start, stop, 0, 1});
        else if (scheduled)
            ticks = MotionTicks(start, stop, period);
        if (!scheduled)
        {
            // Unknown cadence, faster source, or invalid timestamps: ordinary delivery.
            ComPtr<IMediaSample> output;
            if (fields)
                output.Attach(new (std::nothrow) FieldSample(frame, past, future, parity));
            else
            {
                auto* fallback = new (std::nothrow) FieldSample(frame, past, future, which, after, start, stop, 0, 1);
                if (fallback)
                    fallback->motion = false;
                output.Attach(fallback);
            }
            if (!output)
                return E_OUTOFMEMORY;
            HRESULT hr = CBaseVideoRenderer::Receive(output.Get());
            if (FAILED(hr))
                return hr;
        }
        else
            for (const auto& tick : ticks)
            {
                ComPtr<IMediaSample> output;
                output.Attach(new (std::nothrow) FieldSample(
                    frame, past, future, which, after, tick.start, tick.stop, tick.position, tick.duration, afterNext));
                if (!output)
                    return E_OUTOFMEMORY;
                auto* motion = static_cast<FieldSample*>(output.Get());
                motion->mixFrames = !original;
                motion->temporal = temporal;
                HRESULT hr = CBaseVideoRenderer::Receive(output.Get());
                if (FAILED(hr))
                    return hr;
            }
    }
    return S_OK;
}
HRESULT Renderer::DeliverQueuedMotion()
try
{
    QueuedVideoFrame frame;
    uint64_t past = 0, future = 0, later = 0;
    auto temporal = std::make_shared<std::vector<TemporalFrame>>();
    {
        CAutoLock lock(&m_RendererLock);
        if (motionQueue.empty())
            return S_OK;
        frame = motionQueue.front();
        past = motionPast.empty() ? 0 : motionPast.back().id;
        future = motionQueue.size() > 1 ? motionQueue[1].id : 0;
        later = motionQueue.size() > 2 ? motionQueue[2].id : 0;
        if (motionQueue.size() > 1)
            frame.stop = MotionIntervalEnd(frame.start, frame.stop, motionQueue[1].start, frame.nominalDuration);
        for (const auto& f : motionPast)
            temporal->push_back({f.id, f.start, f.stop, f.first});
        for (const auto& f : motionQueue)
            temporal->push_back({f.id, f.start, f.stop, f.first});
        for (size_t i = 0; i + 1 < temporal->size(); i++)
        {
            auto& f = (*temporal)[i];
            f.stop = MotionIntervalEnd(f.start, f.stop, (*temporal)[i + 1].start, frame.nominalDuration);
        }
    }
    HRESULT hr = DeliverMotion(frame, past, future, later, temporal);
    if (SUCCEEDED(hr))
    {
        CAutoLock lock(&m_RendererLock);
        if (motionQueue.empty() || motionQueue.front().id != frame.id)
            return S_FALSE;
        motionQueue.erase(motionQueue.begin());
        motionPast.push_back(frame);
        while (motionPast.size() > static_cast<size_t>(bufferedLookahead))
            motionPast.erase(motionPast.begin());
        previous = frame;
    }
    return hr;
}
catch (const std::bad_alloc&)
{
    return E_OUTOFMEMORY;
}

HRESULT Renderer::DrainFields()
{
    for (;;)
    {
        {
            CAutoLock lock(&m_RendererLock);
            if (motionQueue.empty())
                break;
        }
        HRESULT hr = DeliverQueuedMotion();
        if (FAILED(hr))
            return hr;
    }
    QueuedVideoFrame frame, last;
    uint64_t past = 0;
    {
        CAutoLock lock(&m_RendererLock);
        frame = pending;
        last = followingQueued;
        past = previous.id;
        pending = {};
        followingQueued = {};
    }
    HRESULT hr = S_OK;
    if (frame.id)
        hr = DeliverFields(frame, past, last.id);
    if (SUCCEEDED(hr) && last.id)
        hr = DeliverFields(last, frame.id, 0);
    return hr;
}

int Renderer::CpuQueue() const
{
    return dvd.Open() ? std::min(cpuQueueSize.load(), 2) : cpuQueueSize.load();
}

int Renderer::GpuQueue() const
{
    return std::max(bufferedLookahead, dvd.Open() ? 2 : gpuQueueSize.load());
}

HRESULT Renderer::Enqueue(Inbound&& item)
{
    try
    {
        std::call_once(presenterStarted, [this] { presenter = std::thread([this] { PresentInbound(); }); });
    }
    catch (const std::system_error&)
    {
        return E_OUTOFMEMORY;
    }
    const HRESULT failed = inboundError.load();
    if (FAILED(failed))
        return failed;
    // Stream events never wait behind a full queue of pictures.
    const int limit = CpuQueue() + (item.kind == Inbound::Kind::Sample ? 0 : 1);
    return inbound.Push(std::move(item), limit) ? S_OK : S_FALSE;
}

bool Renderer::PresentFromGpuQueue()
{
    CAutoLock receive(&receiveLock);
    {
        CAutoLock render(&m_RendererLock);
        // Smooth Motion keeps the pictures it mixes with; the rest may be shown.
        if (!smoothBuffering || m_State != State_Running || m_pInputPin->IsFlushing() ||
            motionQueue.size() <= static_cast<size_t>(bufferedLookahead))
            return false;
    }
    const HRESULT hr = DeliverQueuedMotion();
    return SUCCEEDED(hr) && hr != S_FALSE;
}

int Renderer::HeldPictureWait()
{
    CAutoLock render(&m_RendererLock);
    const auto* held = !motionQueue.empty() ? &motionQueue.back()
                       : followingQueued.id ? &followingQueued
                       : pending.id         ? &pending
                                            : nullptr;
    if (!held)
        return 0;
    // Longer than a decoder's hiccup and than the pause between the pictures
    // of a slow video.
    return int(std::clamp<REFERENCE_TIME>(3 * held->nominalDuration / 10000, 500, 5000));
}

HRESULT Renderer::ShowHeldPictures()
{
    CAutoLock receive(&receiveLock);
    {
        CAutoLock render(&m_RendererLock);
        // Also while paused: the graph waits for its first picture.
        if (m_State == State_Stopped || m_pInputPin->IsFlushing() ||
            (motionQueue.empty() && !followingQueued.id && !pending.id))
            return S_OK;
    }
    Trace("No following picture: showing the held ones");
    const HRESULT hr = DrainFields();
    if (FAILED(hr))
        return hr;
    // The next picture starts over, as after a gap in the timeline.
    CAutoLock render(&m_RendererLock);
    ResetFields(true, true);
    return hr;
}

void Renderer::ClearInbound()
{
    inbound.Clear();
    inboundError = S_OK;
}

void Renderer::PresentInbound()
{
    const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    SetThreadDescription(GetCurrentThread(), L"FrankyRenderer presentation");
    // It waits for refreshes most of the time; when a picture is due, it must
    // not wait for the decoder's threads.
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    auto* pin = static_cast<DecoderPin*>(m_pInputPin);
    Inbound item;
    uint64_t generation = 0;
    for (;;)
    {
        if (!inbound.TryPop(item, generation))
        {
            if (PresentFromGpuQueue())
                continue;
            if (const int wait = HeldPictureWait(); wait && inbound.Idle(std::chrono::milliseconds(wait)))
            {
                ShowHeldPictures();
                continue;
            }
            if (!inbound.Pop(item, generation))
                break;
        }
        HRESULT hr = S_OK;
        if (inbound.Current(generation))
            switch (item.kind)
            {
            case Inbound::Kind::Sample:
                hr = pin->DeliverSample(item.sample.Get());
                break;
            case Inbound::Kind::Segment:
                hr = pin->DeliverSegment(item.start, item.stop, item.rate);
                break;
            case Inbound::Kind::End:
                hr = pin->DeliverEndOfStream();
                break;
            case Inbound::Kind::Format:
                pin->DeliverReconnect(item.type);
                break;
            }
        // Its buffer goes back to the decoder before the queue counts it as done.
        item = {};
        {
            int gpu = 0, gpuSize = 0;
            {
                CAutoLock render(&m_RendererLock);
                if (smoothBuffering)
                {
                    gpuSize = GpuQueue();
                    // The real fill: the backend keeps the history for it.
                    gpu = int(motionQueue.size());
                }
            }
            backend.SetQueueFill(inbound.Size(), CpuQueue(), gpu, gpuSize);
        }
        // An error ends the stream as on the decoder's thread: the decoder
        // gets it with its next picture. Stopping and flushing are no errors.
        if (FAILED(hr) && inbound.Current(generation) && !IsStopped() && !pin->IsFlushing())
        {
            HRESULT none = S_OK;
            if (inboundError.compare_exchange_strong(none, hr))
                Trace("Presentation of a queued picture failed result=%08lX", static_cast<unsigned long>(hr));
        }
        inbound.Done();
    }
    if (SUCCEEDED(com))
        CoUninitialize();
}

// The decoder marks the last picture of a sequence, such as a still DVD menu,
// and sends it again when the highlighted button changes.
static bool EndOfSequence(IMediaSample* sample)
{
    ComPtr<IMediaSideData> side;
    const BYTE* data = nullptr;
    size_t bytes = 0;
    return SUCCEEDED(sample->QueryInterface(IID_PPV_ARGS(&side))) &&
           SUCCEEDED(side->GetSideData(IID_MediaSideDataControlFlags, &data, &bytes)) && data &&
           bytes >= sizeof(DWORD) && *reinterpret_cast<const DWORD*>(data) & MediaSideDataControlFlags_EndOfSequence;
}

HRESULT Renderer::Receive(IMediaSample* sample)
{
    if (!sample)
        return E_POINTER;
    CAutoLock receive(&receiveLock);
    const bool last = EndOfSequence(sample);
    REFERENCE_TIME start = 0, stop = 0, now = 0;
    if (last && m_State == State_Running && m_pClock && sample->GetTime(&start, &stop) == S_OK &&
        SUCCEEDED(m_pClock->GetTime(&now)) && start < now - m_tStart)
    {
        // Sent again, it still has its first time and would count as late.
        stop += now - m_tStart - start;
        start = now - m_tStart;
        sample->SetTime(&start, &stop);
    }
    const HRESULT hr = ReceivePicture(sample);
    return last && SUCCEEDED(hr) ? ShowHeldPictures() : hr;
}

HRESULT Renderer::ReceivePicture(IMediaSample* sample)
{
    const auto profileResult = UpdateDisplayProfile();
    if (FAILED(profileResult))
        return profileResult;
    AM_MEDIA_TYPE* changed = nullptr;
    // The type of a reconnect applies from this picture on, unless the sample
    // brings its own.
    CMediaType reconnected;
    const bool hasReconnected = static_cast<DecoderPin*>(m_pInputPin)->TakeReconnected(reconnected);
    if (sample->GetMediaType(&changed) == S_OK && changed)
    {
        static_cast<DecoderPin*>(m_pInputPin)->TypeArrived();
        if (TraceEnabled())
            Trace("Picture brings type %s", LogDetails::MediaType(*changed).c_str());
        CMediaType type(*changed);
        DeleteMediaType(changed);
        HRESULT hr = SetMediaType(&type);
        if (FAILED(hr))
            return hr;
    }
    else if (hasReconnected)
    {
        HRESULT hr = SetMediaType(&reconnected);
        if (FAILED(hr))
            return hr;
    }
    MediaFormat current;
    int algorithm, fieldOverride;
    bool ivtc = false;
    {
        CAutoLock state(&m_InterfaceLock);
        if (m_State == State_Stopped || m_pInputPin->IsFlushing())
            return VFW_E_WRONG_STATE;
        algorithm = settings.deinterlacing;
        fieldOverride = settings.fieldOverride;
        ivtc = settings.ivtc;
        CAutoLock render(&m_RendererLock);
        current = format;
    }
    ComPtr<IMediaSample> reconstructed;
    // Dolby Vision left out: no enhancement layer either, only the base layer.
    if (dv.ShouldProcess() && KeepDolbyVision(current.frame))
    {
        ComPtr<IPin> upstream;
        m_pInputPin->ConnectedTo(&upstream);
        const auto supplemented = dv.Prepare(
            m_pGraph, upstream.Get(), sample, current, segment, playbackRate, backend.Device(), reconstructed);
        if (FAILED(supplemented))
            return supplemented;
        if (supplemented == S_OK && !reconstructed)
            return S_OK;
        if (reconstructed)
            sample = reconstructed.Get();
    }
    bool interlaced = !reconstructed && current.interlaced;
    bool top = current.topFieldFirst;
    DWORD fieldFlags = 0xffffffff;
    ComPtr<IMediaSample2> propsSample;
    if (interlaced && SUCCEEDED(sample->QueryInterface(IID_PPV_ARGS(&propsSample))))
    {
        AM_SAMPLE2_PROPERTIES props = {};
        if (SUCCEEDED(propsSample->GetProperties(sizeof(props), reinterpret_cast<BYTE*>(&props))))
        {
            fieldFlags = props.dwTypeSpecificFlags;
            interlaced = (fieldFlags & AM_VIDEO_FLAG_WEAVE) == 0;
            top = (fieldFlags & AM_VIDEO_FLAG_FIELD1FIRST) != 0;
        }
    }
    REFERENCE_TIME start = 0, stop = 0;
    const bool timed = SUCCEEDED(sample->GetTime(&start, &stop)) && stop > start;
    if (timed)
    {
        std::lock_guard first(firstPictureLock);
        if (!firstPictureSeen)
        {
            firstPictureSeen = true;
            firstPictureStart = start;
            firstPictureHdr10Plus = HasHdr10PlusSideData(sample);
        }
    }
    if (!reconstructed && current.interlaced && fieldOverride)
    {
        interlaced = true;
        top = fieldOverride == 1;
    }
    // Some broadcast streams mark every picture with the wrong field order
    // (GitHub issue 53); with Field Order on Auto the picture decides once
    // the renderer has measured it.
    int corrected = 0;
    if (!reconstructed && interlaced && !fieldOverride)
        if (const int detected = backend.DetectedFieldOrder())
        {
            if ((detected == 1) != top)
                corrected = detected;
            top = detected == 1;
        }
    backend.SetFieldOrderCorrected(corrected);
    if (!fieldDecisionLogged)
    {
        fieldDecisionLogged = true;
        Trace("Deinterlacing input decision: algorithm=%d media_interlaced=%d sample_flags=%08lX interlaced=%d top=%d "
              "timed=%d start=%lld stop=%lld",
              algorithm,
              current.interlaced,
              fieldFlags,
              interlaced,
              top,
              timed,
              start,
              stop);
    }
    backend.SetSourceInterlaced(interlaced);
    const bool fields = algorithm && interlaced && timed;
    const bool smooth = smoothEnabled && timed && sample->IsPreroll() != S_OK;
    if (buffering && (smoothBuffering != smooth || bufferedLookahead != motionLookahead))
    {
        HRESULT hr = DrainFields();
        if (FAILED(hr))
            return hr;
        CAutoLock render(&m_RendererLock);
        ResetFields(true, true);
    }
    if (!fields && !smooth)
    {
        HRESULT hr = DrainFields();
        if (FAILED(hr))
            return hr;
        {
            CAutoLock render(&m_RendererLock);
            if (buffering || previous.id)
                ResetFields(true, true);
        }
        // Read file metadata now, ahead of the presentation time, not in DoRenderSample.
        FileMetadata fromFile;
        if (!reconstructed && timed && LookupFileMetadata(sample, current.frame, fromFile))
        {
            std::lock_guard guard(fileMetadataLock);
            fileMetadata[start] = std::move(fromFile);
            while (fileMetadata.size() > 1 &&
                   (fileMetadata.begin()->first < start - 10000000 || fileMetadata.size() > 64))
                fileMetadata.erase(fileMetadata.begin());
        }
        return CBaseVideoRenderer::Receive(sample);
    }
    // Broadcast TV can switch between field and woven pictures, or its field
    // order, from one picture to the next. Show the buffered pictures before
    // starting over: discarding them on every switch never fills the queue,
    // and the video stops (GitHub issue 24).
    bool structureChanged = false;
    {
        CAutoLock render(&m_RendererLock);
        const auto bufferedFirst = !motionQueue.empty() ? motionQueue.back().first : pending.first;
        structureChanged =
            buffering && (bool(deinterlacingActive) != fields ||
                          (fields && (!motionQueue.empty() || pending.id) && bufferedFirst != PL_FIELD_NONE &&
                           bufferedFirst != (top ? PL_FIELD_TOP : PL_FIELD_BOTTOM)));
    }
    // A gap forward in the timeline (screen recordings leave unchanged
    // pictures out, GitHub issue 54) also shows the buffered pictures first.
    // Discarding them never showed a picture at all: MPC-BE waited paused
    // for its first one and stayed black. A seek (discontinuity or a step
    // back) still starts over without them.
    if (!structureChanged && sample->IsDiscontinuity() != S_OK)
    {
        CAutoLock render(&m_RendererLock);
        const bool buffered = !motionQueue.empty() || followingQueued.id || pending.id;
        if (buffered)
        {
            const auto expected = !motionQueue.empty() ? motionQueue.back().stop
                                  : followingQueued.id ? followingQueued.stop
                                                       : pending.stop;
            const auto previousStart = !motionQueue.empty() ? motionQueue.back().start
                                       : followingQueued.id ? followingQueued.start
                                                            : pending.start;
            structureChanged = start > previousStart &&
                               !MotionTimelineContinuous(previousStart, expected, start, current.averageDuration);
        }
    }
    if (structureChanged)
    {
        HRESULT hr = DrainFields();
        if (FAILED(hr))
            return hr;
        CAutoLock render(&m_RendererLock);
        ResetFields(true, true);
    }
    QueuedVideoFrame output, input, past;
    uint64_t future = 0;
    {
        CAutoLock render(&m_RendererLock);
        const auto expected = !motionQueue.empty() ? motionQueue.back().stop
                              : followingQueued.id ? followingQueued.stop
                                                   : pending.stop;
        const auto bufferedFirst = !motionQueue.empty() ? motionQueue.back().first : pending.first;
        const bool buffered = !motionQueue.empty() || followingQueued.id || pending.id;
        const auto previousStart = !motionQueue.empty() ? motionQueue.back().start
                                   : followingQueued.id ? followingQueued.start
                                                        : pending.start;
        // Smooth Motion keeps its queue across irregular timestamps; emptying
        // it means rendering several frames at once, a visible stutter.
        // Deinterlacing alone follows the start times too: a stream with one
        // sample per field (an MP4 copied from broadcast TV) gives each frame
        // the duration of one field, so its end never meets the next start.
        // Starting over on that gap stopped the picture (GitHub issue 53).
        const bool timelineReset =
            sample->IsDiscontinuity() == S_OK ||
            (buffered && !MotionTimelineContinuous(previousStart, expected, start, current.averageDuration));
        if (timelineReset || !buffering || bool(deinterlacingActive) != fields ||
            (fields && (!motionQueue.empty() || pending.id) && bufferedFirst != PL_FIELD_NONE &&
             bufferedFirst != (top ? PL_FIELD_TOP : PL_FIELD_BOTTOM)))
            ResetFields(true, !timelineReset);
        input.frame = current.frame;
        ComPtr<IDvLayerSample> layered;
        sample->QueryInterface(IID_PPV_ARGS(&layered));
        if (layered)
        {
            HRESULT hr = DescribeDolbyVision(layered.Get(), input.frame);
            if (FAILED(hr))
                return hr;
        }
        else
        {
            const bool dolbyVision = KeepDolbyVision(input.frame);
            ReadHdrSideData(sample, input.frame, dolbyVision);
            FileMetadata fromFile;
            if (LookupFileMetadata(sample, input.frame, fromFile))
                ApplyFileMetadata(fromFile, input.frame, dolbyVision);
        }
        DropHdrMetadataOfSdr(input.frame);
        const auto source = dv.SourceInfo();
        if (source.present)
            input.frame.dvSource = source;
        input.start = start;
        input.stop = stop;
        // Smooth Motion decides from the cadence that reaches the display.
        input.nominalDuration = PlayedDuration(current.averageDuration, playbackRate.load());
        input.first = fields ? (top ? PL_FIELD_TOP : PL_FIELD_BOTTOM) : PL_FIELD_NONE;
        HRESULT hr;
        ComPtr<IMediaSampleD3D11> gpu;
        if (layered)
        {
            hr = backend.CaptureDolbyVision(input.frame, layered.Get(), input.id);
            input.hardware = SUCCEEDED(hr);
        }
        else if (SUCCEEDED(sample->QueryInterface(IID_PPV_ARGS(&gpu))))
        {
            ComPtr<ID3D11Texture2D> texture;
            UINT slice = 0;
            hr = gpu->GetD3D11Texture(0, &texture, &slice);
            if (SUCCEEDED(hr))
                hr = backend.CaptureImport(input.frame, texture.Get(), slice, input.id);
            input.hardware = SUCCEEDED(hr);
        }
        else
        {
            BYTE* bytes = nullptr;
            hr = sample->GetPointer(&bytes);
            if (SUCCEEDED(hr))
                hr = backend.CaptureUpload(input.frame,
                                           bytes,
                                           sample->GetActualDataLength() > 0 ? sample->GetActualDataLength()
                                                                             : sample->GetSize(),
                                           input.id);
        }
        if (FAILED(hr))
            return hr;
        // While the field order is unknown, this frame is measured against the
        // one before it at once, so a wrong order is put right before the
        // first frames are shown; frames still waiting take it too.
        if (fields && !fieldOverride && !backend.DetectedFieldOrder())
        {
            const uint64_t before = !motionQueue.empty() ? motionQueue.back().id : pending.id;
            if (before)
                backend.MeasureFieldOrder(before, input.id);
            if (const int detected = backend.DetectedFieldOrder())
            {
                const auto first = detected == 1 ? PL_FIELD_TOP : PL_FIELD_BOTTOM;
                for (auto& queued : motionQueue)
                    if (queued.first != PL_FIELD_NONE)
                        queued.first = first;
                for (auto* queued : {&pending, &followingQueued})
                    if (queued->id && queued->first != PL_FIELD_NONE)
                        queued->first = first;
                input.first = first;
                corrected = (detected == 1) != top ? detected : 0;
                backend.SetFieldOrderCorrected(corrected);
            }
        }
        buffering = true;
        smoothBuffering = smooth;
        if (deinterlacingActive.exchange(fields) != fields)
            RequestModeCheck(); // deinterlaced video presents twice the frame rate
        backend.SetFilm(fields && ivtc, !fields || !ivtc || !filmActive ? 0 : filmWhole ? 2 : 1);
        if (fields && ivtc)
        {
            bool repeat = false;
            hr = TakeFilm(input, input.first == PL_FIELD_TOP, repeat);
            if (FAILED(hr))
                return hr;
            if (repeat)
                return S_OK;
        }
        else if (!ivtc)
            ForgetFilm();
        if (smooth)
        {
            try
            {
                motionQueue.push_back(input);
            }
            catch (const std::bad_alloc&)
            {
                return E_OUTOFMEMORY;
            }
            // While running it also fills the GPU Queue; a paused picture
            // (after a seek) shows as soon as Smooth Motion has its frames.
            const int fill = m_State == State_Running ? GpuQueue() : bufferedLookahead;
            if (motionQueue.size() <= static_cast<size_t>(fill))
                return S_OK;
        }
        else
        {
            output = pending;
            // Its fields share the time up to this frame: a frame that claims
            // only one field's duration would show its second field early.
            if (output.id)
                output.stop = MotionIntervalEnd(output.start, output.stop, input.start, output.nominalDuration);
            past = previous;
            previous = pending;
            pending = input;
            future = input.id;
        }
    }
    if (smooth)
    {
        HRESULT hr = DeliverQueuedMotion();
        // A GPU Queue made smaller while playing still holds the pictures of
        // the larger one: show one queued picture more per new one (each at
        // its time) until it has the new size.
        if (hr == S_OK)
        {
            bool over = false;
            {
                CAutoLock lock(&m_RendererLock);
                over = m_State == State_Running && !m_pInputPin->IsFlushing() &&
                       motionQueue.size() > static_cast<size_t>(GpuQueue());
            }
            if (over)
                hr = DeliverQueuedMotion();
        }
        return hr;
    }
    return output.id ? DeliverFields(output, past.id, future) : S_OK;
}

void Renderer::ForgetFilm()
{
    // Switched on again later, neither the pattern nor its times fit any more.
    filmCadence.Reset();
    filmFrame = filmCount = 0;
    filmDisplayRate = {};
    filmActive = filmWhole = false;
    if (filmDisplay.exchange(false))
        RequestModeCheck();
}

// Turns a captured frame of 60 fields into a film picture where the pattern
// is certain; otherwise it stays as it is and is deinterlaced.
HRESULT Renderer::TakeFilm(QueuedVideoFrame& input, bool topFirst, bool& repeat)
{
    const uint64_t before = std::exchange(filmFrame, input.id);
    const auto fiveAgo = filmTimes[filmCount % filmTimes.size()];
    filmTimes[filmCount++ % filmTimes.size()] = input.start;
    FilmCadence::Measure measure;
    if (!backend.MeasureFilm(input.id, before, topFirst, measure))
    {
        filmCadence.Reset();
        return S_OK;
    }
    const bool locked = filmCadence.Locked();
    auto decision = filmCadence.Next(measure);
    if (locked != filmCadence.Locked())
        Trace("Film pattern %s at %.3f s (comb %d/%d, change %.1f/%.1f)",
              locked ? "ended" : "found",
              input.start / 1e7,
              measure.current,
              measure.previous,
              measure.first,
              measure.second);
    if (decision.kind == FilmCadence::Kind::Video || decision.whole)
    {
        // Film pictures are spread evenly and can reach into this frame.
        auto* last = !motionQueue.empty() ? &motionQueue.back() : pending.id ? &pending : nullptr;
        if (last && last->first == PL_FIELD_NONE && last->stop > input.start)
            last->stop = std::max(last->start + 1, input.start);
    }
    const bool display = filmDisplayRate.Next(decision);
    if (filmDisplay.exchange(display) != display)
        RequestModeCheck();
    if (decision.kind == FilmCadence::Kind::Video)
    {
        // Film pictures still waiting to be shown keep their statistics.
        if (++filmQuiet > 300)
            filmActive = false;
        return S_OK;
    }
    filmQuiet = 0;
    filmActive = true;
    filmWhole = decision.whole;
    if (decision.kind == FilmCadence::Kind::Repeat)
    {
        repeat = true;
        return S_OK;
    }
    if (decision.index == 0 && !decision.whole)
    {
        filmStart = input.start;
        filmPeriod = filmCount > filmTimes.size() ? double(input.start - fiveAgo) / 5 : double(input.nominalDuration);
    }
    if (decision.weavePrevious)
    {
        uint64_t woven = 0;
        if (FAILED(backend.WeaveFilm(input.id, before, topFirst, woven)))
        {
            // Not possible with this format: deinterlaced as before.
            filmCadence.Reset();
            return S_OK;
        }
        input.id = woven;
    }
    input.first = PL_FIELD_NONE;
    if (decision.whole)
        return S_OK;
    input.start = filmStart + std::llround(1.25 * filmPeriod * decision.index);
    input.stop = filmStart + std::llround(1.25 * filmPeriod * (decision.index + 1));
    input.nominalDuration = input.nominalDuration * 5 / 4;
    return S_OK;
}

BOOL Renderer::ScheduleSample(IMediaSample* sample)
{
    const int skipsBefore = displaySkips;
    const BOOL scheduled = CBaseVideoRenderer::ScheduleSample(sample);
    if (!scheduled && sample && displaySkips == skipsBefore && TraceEnabled())
    {
        REFERENCE_TIME start = 0, stop = 0, now = 0;
        if (SUCCEEDED(sample->GetTime(&start, &stop)) && m_pClock && SUCCEEDED(m_pClock->GetTime(&now)))
            Trace("Frame not scheduled: tick=%llu stream=%.3f ms late=%.3f ms duration=%.3f ms render estimate=%.3f ms",
                  static_cast<unsigned long long>(GetTickCount64()),
                  start / 10000.0,
                  (now - m_tStart - start) / 10000.0,
                  (stop - start) / 10000.0,
                  m_trRenderAvg / 10000.0);
    }
    return scheduled;
}

HRESULT Renderer::ShouldDrawSampleNow(IMediaSample* sample, REFERENCE_TIME* start, REFERENCE_TIME* stop)
{
    // The base class counts the DXGI queue wait as render cost and drops
    // samples half a duration late, which clock jitter reaches with Smooth
    // Motion; drop only when clearly behind. Frames a faster-than-display
    // video leaves out count as skipped, not as late drops.

    // A step is complete and the graph is about to pause: the next picture
    // waits; Pause cancels its wait and Run schedules it again.
    if (stepHeld && m_State == State_Running)
    {
        *start += 10000000;
        *stop = std::max(*stop, *start + 1);
        return S_FALSE;
    }
    ComPtr<IMediaSample> fieldInterface;
    sample->QueryInterface(IID_InternalFieldSample, reinterpret_cast<void**>(fieldInterface.GetAddressOf()));
    const auto field = fieldInterface ? static_cast<FieldSample*>(fieldInterface.Get()) : nullptr;
    if (!(field && field->motion) && SkipForDisplay(sample))
        return E_FAIL;
    const HRESULT hr = CBaseVideoRenderer::ShouldDrawSampleNow(sample, start, stop);
    REFERENCE_TIME now = 0;
    if (hr != E_FAIL || !m_pClock || FAILED(m_pClock->GetTime(&now)))
        return ScheduleOnRefresh(sample, start, stop, hr);
    const REFERENCE_TIME late = now - m_tStart - *start;
    // A chosen frame stands for a whole refresh.
    const REFERENCE_TIME shown = displayDue >= 0 ? std::llround(displayRefresh) : *stop - *start;
    const REFERENCE_TIME limit = std::max<REFERENCE_TIME>(2 * std::max(*stop - *start, shown), 250000);
    if (late > limit)
        return ScheduleOnRefresh(sample, start, stop, hr);
    // The base class marked a drop; keep its next decision on the normal path.
    m_nNormal = 0;
    return ScheduleOnRefresh(sample, start, stop, S_OK);
}

bool Renderer::WaitForQpc(int64_t until, int64_t deadline)
{
    LARGE_INTEGER now = {}, frequency = {};
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&now);
    if (now.QuadPart >= deadline)
        return false;
    // Bounded: a stale target must never hold up the stream.
    if (until <= now.QuadPart || until - now.QuadPart > frequency.QuadPart / 20)
        return true;
    if (!refreshTimer)
        refreshTimer =
            CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    const int64_t margin = frequency.QuadPart / 2000;
    if (refreshTimer && until - now.QuadPart > margin)
    {
        LARGE_INTEGER due = {};
        due.QuadPart = -static_cast<LONGLONG>(double(until - margin - now.QuadPart) * 1e7 / frequency.QuadPart);
        if (SetWaitableTimer(refreshTimer, &due, 0, nullptr, nullptr, FALSE))
            WaitForSingleObject(refreshTimer, 100);
    }
    do
    {
        YieldProcessor();
        QueryPerformanceCounter(&now);
    } while (now.QuadPart < until);
    return true;
}

// A video faster than the display (120 fps on 60 Hz) can show one frame per
// refresh. Choose them by time stamp, one refresh apart, so every refresh gets
// a new frame. Left to lateness, the scheduler would sometimes drop two in a
// row (a refresh repeats) and sometimes none (the queue backs up).
bool Renderer::SkipForDisplay(IMediaSample* sample)
{
    REFERENCE_TIME begin = 0, end = 0;
    int64_t syncQpc = 0;
    uint32_t syncRefresh = 0;
    double period = 0;
    if (m_State != State_Running || FAILED(sample->GetTime(&begin, &end)) || end <= begin ||
        !backend.VsyncGrid(syncQpc, syncRefresh, period))
    {
        displayDue = -1;
        return false;
    }
    LARGE_INTEGER frequency = {};
    QueryPerformanceFrequency(&frequency);
    const double refresh = period * 1e7 * clockPlaybackRate.load() / frequency.QuadPart;
    const double duration = double(end - begin), at = double(begin);
    displayRefresh = refresh;
    if (duration > refresh * 0.95)
    {
        displayDue = -1;
        return false;
    }
    // Start over after a seek, a restart or a gap in the stream.
    if (displayDue < 0 || at < displayDue - 4 * refresh || at > displayDue + 4 * refresh)
        displayDue = at;
    if (at + duration / 2 < displayDue)
    {
        ++displaySkips;
        backend.CountSkippedFrame();
        return true;
    }
    displayDue = std::max(displayDue + refresh, at + refresh - duration / 2);
    return false;
}

HRESULT Renderer::ScheduleOnRefresh(IMediaSample* sample, REFERENCE_TIME* start, REFERENCE_TIME* stop, HRESULT decided)
{
    ComPtr<IMediaSample> fieldInterface;
    sample->QueryInterface(IID_InternalFieldSample, reinterpret_cast<void**>(fieldInterface.GetAddressOf()));
    auto field = fieldInterface ? static_cast<FieldSample*>(fieldInterface.Get()) : nullptr;
    if (vsyncReanchor.exchange(false))
    {
        vsyncSlots.Reset();
        frameSlots.Reset();
        takenSlot = 0;
        presentLead.Restart(GetTickCount64());
    }
    REFERENCE_TIME wanted = 0, until = 0, clock = 0;
    int64_t syncQpc = 0;
    uint32_t syncRefresh = 0;
    double period = 0;
    if (!field || !field->motion)
        return ScheduleFrameOnRefresh(sample, field, start, stop, decided);
    // Without feedback (a repaint can interrupt DXGI statistics briefly) the
    // tick follows the reference clock; the slots continue once it returns.
    if (decided == E_FAIL || !field || !field->motion || m_State != State_Running ||
        FAILED(sample->GetTime(&wanted, &until)) || !backend.VsyncGrid(syncQpc, syncRefresh, period))
        return decided;
    LARGE_INTEGER before = {}, after = {}, frequency = {};
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&before);
    if (FAILED(m_pClock->GetTime(&clock)))
        return decided;
    QueryPerformanceCounter(&after);
    const double qpcNow = (double(before.QuadPart) + double(after.QuadPart)) / 2;
    const double streamNow = double(clock - m_tStart);
    const double perUnit = frequency.QuadPart / (1e7 * clockPlaybackRate.load());
    // The refresh this tick belongs on, from its own time stamp.
    const double dueQpc = qpcNow + (double(wanted) - streamNow) * perUnit;
    LONGLONG slot = 0;
    const double position = syncRefresh + (dueQpc - double(syncQpc)) / period;
    if (!vsyncSlots.Assign(position, slot))
    {
        field->surplus = true;
        ++surplusTicks;
        Trace("Smooth Motion tick surplus at stream %lld ms: reference clock ahead of the display (total %llu)",
              static_cast<long long>(wanted / 10000),
              static_cast<unsigned long long>(surplusTicks));
        return S_OK;
    }
    if (TraceEnabled())
    {
        // Opt-in: the reading behind each repeated refresh and phase extremes.
        const double offset = position - double(slot);
        tracePhaseLow = std::min(tracePhaseLow, vsyncSlots.Phase());
        tracePhaseHigh = std::max(tracePhaseHigh, vsyncSlots.Phase());
        traceOffsetLow = std::min(traceOffsetLow, offset);
        traceOffsetHigh = std::max(traceOffsetHigh, offset);
        if (traceSlot && slot > traceSlot + 1)
            Trace("Smooth Motion refresh repeated at stream %lld ms: reference clock behind the display",
                  static_cast<long long>(wanted / 10000));
        traceSlot = slot;
        const auto now = GetTickCount64();
        if (now - tracePhaseAt >= 10000)
        {
            Trace("Smooth Motion phase %.2f..%.2f, single readings %.2f..%.2f refreshes, %u ticks after their "
                  "planned present (least %.1f ms before their refresh)",
                  tracePhaseLow,
                  tracePhaseHigh,
                  traceOffsetLow,
                  traceOffsetHigh,
                  traceTight,
                  traceTight ? traceMargin : 0.);
            traceTight = 0;
            traceMargin = 1e9;
            tracePhaseAt = now;
            tracePhaseLow = traceOffsetLow = 1e9;
            tracePhaseHigh = traceOffsetHigh = -1e9;
        }
    }
    // Present the configured number of refreshes ahead of the tick's refresh.
    const auto tickNow = GetTickCount64();
    presentLead.Configure(presentAheadSetting, backend.PresentAheadCeiling());
    const int lead = presentLead.Current();
    if (lead != traceLead)
    {
        Trace("Smooth Motion presents %d refresh(es) in advance", lead);
        traceLead = lead;
    }
    const double refreshQpc = double(syncQpc) + double(slot - LONGLONG(syncRefresh)) * period;
    double presentQpc = refreshQpc - lead * period;
    // A tick arriving after its refresh has passed would queue behind the
    // next ones and leave every later tick a refresh behind. Leave it out,
    // unless ticks keep arriving late: then show them rather than freeze.
    if (refreshQpc < qpcNow && ++lateTicks <= 12)
    {
        field->surplus = true;
        ++leftOutTicks;
        presentLead.Tight(tickNow);
        Trace("Smooth Motion tick left out at stream %lld ms: arrived %.1f ms after its refresh",
              static_cast<long long>(wanted / 10000),
              (qpcNow - refreshQpc) / frequency.QuadPart * 1e3);
        return S_OK;
    }
    lateTicks = 0;
    // Only ticks that miss their refresh (left out above or after the wait)
    // raise the lead. Arriving after the planned present is routine: the
    // first tick of each new picture follows its upload and still has
    // milliseconds to spare before its refresh.
    presentLead.OnTime(tickNow);
    if (presentQpc < qpcNow)
    {
        ++traceTight;
        traceMargin = (std::min)(traceMargin, (refreshQpc - qpcNow) / frequency.QuadPart * 1e3);
    }
    field->refreshLocked = true;
    field->lead = lead;
    field->presentQpc = static_cast<int64_t>(presentQpc);
    field->deadlineQpc = static_cast<int64_t>(refreshQpc);
    // The reference clock wakes this thread with up to a refresh of jitter;
    // wake early and meet the refresh on the performance counter instead.
    presentQpc -= 1.5 * period;
    const auto target = static_cast<REFERENCE_TIME>(std::llround(streamNow + (presentQpc - qpcNow) / perUnit));
    *start = target;
    *stop = target + static_cast<REFERENCE_TIME>(std::llround(period / perUnit));
    return target > streamNow ? S_FALSE : S_OK;
}

// Without Smooth Motion a frame used to render when its time came and reach
// the screen whenever the GPU finished: a frame due near a refresh boundary
// landed on either side of it by the GPU time of the moment. Now each frame
// gets its refresh first, renders a whole frame duration ahead (right after
// the previous one) and is handed to DXGI just after the refresh before it.
// Nothing is estimated: only a render longer than a frame can still be late.
HRESULT Renderer::ScheduleFrameOnRefresh(
    IMediaSample* sample, FieldSample* field, REFERENCE_TIME* start, REFERENCE_TIME* stop, HRESULT decided)
{
    lockedStart = -1;
    REFERENCE_TIME wanted = 0, until = 0, clock = 0;
    int64_t syncQpc = 0;
    uint32_t syncRefresh = 0;
    double period = 0;
    if (decided == E_FAIL || m_State != State_Running || !m_pClock || FAILED(sample->GetTime(&wanted, &until)) ||
        until <= wanted || !backend.VsyncGrid(syncQpc, syncRefresh, period) || period <= 0)
    {
        frameSlots.Reset();
        return decided;
    }
    LARGE_INTEGER before = {}, after = {}, frequency = {};
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&before);
    if (FAILED(m_pClock->GetTime(&clock)))
        return decided;
    QueryPerformanceCounter(&after);
    const double qpcNow = (double(before.QuadPart) + double(after.QuadPart)) / 2;
    const double streamNow = double(clock - m_tStart);
    const double perUnit = frequency.QuadPart / (1e7 * clockPlaybackRate.load());
    // A video faster than the display has chosen one frame per refresh
    // already (SkipForDisplay); each chosen frame stands for one refresh.
    const double duration = double(until - wanted) * perUnit;
    const double refreshes = (std::max)(duration / period, 1.0);
    const double dueQpc = qpcNow + (double(wanted) - streamNow) * perUnit;
    const double position = double(syncRefresh) + (dueQpc - double(syncQpc)) / period;
    const LONGLONG slot = frameSlots.Assign(position, refreshes);
    // Its refresh is taken: the clock delivers more frames than the display
    // shows. Leave this one out instead of queueing it behind the others.
    if (takenSlot && slot <= takenSlot && slot > takenSlot - 4)
    {
        ++displaySkips;
        backend.CountSkippedFrame();
        return E_FAIL;
    }
    // Hand it over just after the previous refresh: in a window the desktop
    // compositor takes pictures some milliseconds before its refresh, so the
    // earliest safe moment leaves it the most time.
    const double presentQpc = double(syncQpc) + double(slot - 1 - LONGLONG(syncRefresh)) * period +
                              (std::min)(frequency.QuadPart * 0.0015, period / 4);
    // Already too late for its refresh. A frame of a video faster than the
    // display competes with the next one for the same refresh: leave it out
    // rather than queue it. Any other frame is shown as soon as possible.
    if (presentQpc < qpcNow)
    {
        frameSlots.Reset();
        if (duration < period * 0.95)
        {
            ++displaySkips;
            backend.CountSkippedFrame();
            return E_FAIL;
        }
        return decided;
    }
    takenSlot = slot;
    if (field)
    {
        field->ahead = true;
        field->presentQpc = static_cast<int64_t>(presentQpc);
    }
    else
    {
        lockedStart = wanted;
        lockedPresentQpc = static_cast<int64_t>(presentQpc);
    }
    // Render one frame duration, at least one refresh and at most 100 ms,
    // ahead of the present.
    const double ahead = (std::min)((std::max)(duration, period), 0.1 * frequency.QuadPart);
    const auto target = static_cast<REFERENCE_TIME>(std::llround(streamNow + (presentQpc - ahead - qpcNow) / perUnit));
    *start = target;
    *stop = (std::max)(target + 1, static_cast<REFERENCE_TIME>(until));
    return target > streamNow ? S_FALSE : S_OK;
}

void Renderer::ExcludeWait(int64_t begin)
{
    LARGE_INTEGER end = {}, frequency = {};
    QueryPerformanceCounter(&end);
    QueryPerformanceFrequency(&frequency);
    // OnRenderEnd takes timeGetTime() - m_tRenderStart as the render time.
    m_tRenderStart += WholeMilliseconds(begin, end.QuadPart, frequency.QuadPart);
}

// Waits until a QPC moment; false when Stop or a flush releases the
// streaming thread (the base class's thread signal) before it.
// The base renderer holds its interface and sample locks around
// DoRenderSample. A wait inside it gives both up: the host's window and video
// calls (IVideoWindow, IBasicVideo) take the interface lock, and MPC-HC's
// window thread waited up to a frame for it while showing its full screen
// controls, which stayed black meanwhile (issue #82). Stop and flush wake the
// wait; the locks are taken back in the base renderer's order.
struct BaseLocksReleased
{
    CCritSec& interfaceLock;
    CCritSec& rendererLock;

    BaseLocksReleased(CCritSec& interfaceLock, CCritSec& rendererLock)
        : interfaceLock(interfaceLock), rendererLock(rendererLock)
    {
        rendererLock.Unlock();
        interfaceLock.Unlock();
    }

    ~BaseLocksReleased()
    {
        interfaceLock.Lock();
        rendererLock.Lock();
    }

    BaseLocksReleased(const BaseLocksReleased&) = delete;
    BaseLocksReleased& operator=(const BaseLocksReleased&) = delete;
};

bool Renderer::WaitForPresent(int64_t until)
{
    LARGE_INTEGER now = {}, frequency = {};
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&now);
    if (until <= now.QuadPart || until - now.QuadPart > frequency.QuadPart / 5)
        return true;
    if (!refreshTimer)
        refreshTimer =
            CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    // A high-resolution timer is exact enough: the moment lies 1.5 ms after
    // one refresh and several milliseconds before the next. No busy wait.
    LARGE_INTEGER due = {};
    due.QuadPart = -static_cast<LONGLONG>(double(until - now.QuadPart) * 1e7 / frequency.QuadPart);
    if (!refreshTimer || !SetWaitableTimer(refreshTimer, &due, 0, nullptr, nullptr, FALSE))
        return true;
    HANDLE events[] = {m_ThreadSignal, refreshTimer};
    return WaitForMultipleObjects(2, events, FALSE, 250) != WAIT_OBJECT_0;
}

void Renderer::OnReceiveFirstSample(IMediaSample* sample)
{
    // The base renderer holds a paused sample until Run or the next flush.
    // Present its preview before that wait, including after a paused seek.
    SetPreviewed(nullptr);
    // After a frame step the stepped frame stays; this one shows on Run.
    if (stepHeld)
        return;
    const HRESULT hr = DoRenderSample(sample);
    if (FAILED(hr))
        Trace("Paused preview failed result=%08lX", static_cast<unsigned long>(hr));
    else
        SetPreviewed(sample);
}

void Renderer::SetPreviewed(IMediaSample* sample)
{
    std::lock_guard guard(previewLock);
    if (sample)
        sample->AddRef();
    if (previewed)
        previewed->Release();
    previewed = sample;
}

bool Renderer::LookupFileMetadata(IMediaSample* sample, const VideoFrame& frame, FileMetadata& out)
{
    const bool hdr = pl_color_transfer_is_hdr(frame.color.transfer);
    // Only for decoders that pass pictures without their HDR metadata.
    REFERENCE_TIME start = 0, stop = 0;
    if (FAILED(sample->GetTime(&start, &stop)))
        return false;
    ComPtr<IPin> upstream;
    m_pInputPin->ConnectedTo(&upstream);
    REFERENCE_TIME base = 0;
    bool deep = false;
    {
        CAutoLock render(&m_RendererLock);
        base = segment;
        deep = Layout(format.frame.format).depth > 8;
    }
    // 8-bit SDR pictures carry neither Dolby Vision nor HDR: leave the file alone.
    if (!deep && !hdr)
        return false;
    // Dolby Vision only where it is used; HDR10+ also beside it, read in the
    // same pass, so switching Dolby Vision off finds it at once.
    // Behind SVP a Profile 7 picture may still carry its own RPU, which needs
    // the enhancement layer; the file's converted one replaces it.
    const bool dovi = (!HasDoviSideData(sample) || dv.SourceInfo().baseOnly) && KeepDolbyVision(frame);
    const bool hdr10Plus = hdr && !HasHdr10PlusSideData(sample);
    if (dovi || hdr10Plus)
        dv.FileMetadata(m_pGraph,
                        upstream.Get(),
                        FileTime(start, base, playbackRate),
                        dovi ? &out.dovi : nullptr,
                        hdr10Plus ? &out.hdr10Plus : nullptr);
    if (hdr)
        out.container = dv.StaticHdrInfo();
    return !out.dovi.empty() || !out.hdr10Plus.empty() || out.container.mastering || out.container.light;
}

void Renderer::ClearFileMetadata()
{
    std::lock_guard guard(fileMetadataLock);
    fileMetadata.clear();
}

bool Renderer::TakePreviewed(IMediaSample* sample)
{
    std::lock_guard guard(previewLock);
    // Any later render ends the preview: allocators recycle sample objects,
    // so only the very next render of the held sample is the duplicate.
    const bool same = previewed && previewed == sample;
    if (previewed)
        previewed->Release();
    previewed = nullptr;
    return same;
}

HRESULT Renderer::DoRenderSample(IMediaSample* sample)
{
    if (!sample)
        return E_POINTER;
    // Run delivers the held paused sample again; its preview is still on screen.
    if (TakePreviewed(sample))
        return S_OK;
    HRESULT hr = PrepareWindow();
    if (FAILED(hr))
        return hr;
    ComPtr<IMediaSample> fieldInterface;
    sample->QueryInterface(IID_InternalFieldSample, reinterpret_cast<void**>(fieldInterface.GetAddressOf()));
    auto field = fieldInterface ? static_cast<FieldSample*>(fieldInterface.Get()) : nullptr;
    // Its display refresh already holds the previous tick.
    if (field && field->surplus)
        return S_OK;
    VideoFrame frame = field ? field->frame.frame : format.frame;
    ComPtr<IDvLayerSample> layered;
    if (SUCCEEDED(sample->QueryInterface(IID_PPV_ARGS(&layered))))
    {
        hr = DescribeDolbyVision(layered.Get(), frame);
        if (FAILED(hr))
            return hr;
    }

    const bool dolbyVision = KeepDolbyVision(frame);
    auto side = (field || layered) ? HdrSideDataStatus{} : ReadHdrSideData(sample, frame, dolbyVision);
    if (!field && !layered)
    {
        REFERENCE_TIME at = 0, until = 0;
        if (SUCCEEDED(sample->GetTime(&at, &until)))
        {
            std::lock_guard guard(fileMetadataLock);
            const auto found = fileMetadata.find(at);
            if (found != fileMetadata.end())
                ApplyFileMetadata(found->second, frame, dolbyVision);
        }
    }
    if (!field)
    {
        const auto source = dv.SourceInfo();
        if (source.present)
            frame.dvSource = source;
    }
    if (!field && (!(sideDataLogged & 32) || (side.dovi && !(sideDataLogged & 64))))
    {
        sideDataLogged |= 32 | (side.dovi ? 64 : 0);
        Trace("Dolby Vision side data: result=%08lX bytes=%zu accepted=%d source_max=%.2f Level1_max_pq=%.6f "
              "Level1_avg_pq=%.6f",
              static_cast<unsigned long>(side.doviResult),
              side.doviBytes,
              side.dovi,
              frame.color.hdr.max_luma,
              frame.color.hdr.max_pq_y,
              frame.color.hdr.avg_pq_y);
    }
    if (!field && (!(sideDataLogged & 8) || side.dynamic && !(sideDataLogged & 16)))
    {
        sideDataLogged |= 8 | (side.dynamic ? 16 : 0);
        Trace("HDR10+ side data: result=%08lX bytes=%zu available=%d used=%d scene_max=%.2f/%.2f/%.2f scene_avg=%.2f "
              "target=%.2f",
              static_cast<unsigned long>(side.dynamicResult),
              side.dynamicBytes,
              side.dynamic,
              side.dynamic && !frame.dovi,
              frame.color.hdr.scene_max[0],
              frame.color.hdr.scene_max[1],
              frame.color.hdr.scene_max[2],
              frame.color.hdr.scene_avg,
              frame.color.hdr.ootf.target_luma);
    }
    unsigned observed = 1 | (side.mastering ? 2 : 0) | (side.light ? 4 : 0);
    if (observed & ~sideDataLogged)
    {
        sideDataLogged |= observed;
        Trace("HDR side data: interface=%08lX mastering=%08lX bytes=%zu light=%08lX bytes=%zu max_nits=%.4f "
              "min_nits=%.6f MaxCLL=%.1f MaxFALL=%.1f",
              static_cast<unsigned long>(side.interfaceResult),
              static_cast<unsigned long>(side.masteringResult),
              side.masteringBytes,
              static_cast<unsigned long>(side.lightResult),
              side.lightBytes,
              frame.color.hdr.max_luma,
              frame.color.hdr.min_luma,
              frame.color.hdr.max_cll,
              frame.color.hdr.max_fall);
    }
    DropHdrMetadataOfSdr(frame);
    REFERENCE_TIME start = 0, stop = 0;
    if (SUCCEEDED(sample->GetTime(&start, &stop)))
    {
        frameStart = start + segment;
        frameStop = stop + segment;
        frameDuration = stop - start;
        filePosition = FileTime(start, segment, playbackRate);
        // Shows whether the player shortens the time stamps at its rate.
        if (rateTraceFrames > 0 && rateTraceFrames-- > 0)
            Trace("Playback rate %.3f: sample start=%lld duration=%lld, file duration=%lld",
                  playbackRate.load(),
                  static_cast<long long>(start),
                  static_cast<long long>(stop - start),
                  static_cast<long long>(contentDuration.load()));
    }
    ComPtr<IMediaSampleD3D11> gpuSample;
    bool hardware = false;
    if (field)
    {
        const bool mix = field->motion && field->mixFrames;
        hr = mix ? backend.SelectMix(field->frame.id,
                                     field->previous,
                                     field->next,
                                     field->field,
                                     field->frame.first,
                                     field->following,
                                     field->position,
                                     field->duration,
                                     field->afterNext)
                 : backend.SelectField(field->frame.id, field->previous, field->next, field->field, field->frame.first);
        if (SUCCEEDED(hr) && mix && field->temporal && motionRadius > 0)
            hr = backend.SelectTemporalMix(*field->temporal,
                                           field->frame.id,
                                           field->previous,
                                           field->next,
                                           field->field,
                                           field->frame.first,
                                           start,
                                           field->duration);
        hardware = field->frame.hardware;
    }
    else if (layered)
    {
        hr = backend.ImportDolbyVision(frame, layered.Get());
        hardware = SUCCEEDED(hr);
    }
    else if (SUCCEEDED(sample->QueryInterface(IID_PPV_ARGS(&gpuSample))))
    {
        ComPtr<ID3D11Texture2D> texture;
        UINT slice = 0;
        hr = gpuSample->GetD3D11Texture(0, &texture, &slice);
        if (SUCCEEDED(hr))
            hr = backend.Import(frame, texture.Get(), slice);
        hardware = SUCCEEDED(hr);
    }
    else
    {
        BYTE* bytes = nullptr;
        hr = sample->GetPointer(&bytes);
        const long actual = sample->GetActualDataLength();
        if (SUCCEEDED(hr))
            hr = backend.Upload(frame, bytes, actual > 0 ? actual : sample->GetSize());
    }
    int64_t dueQpc = 0;
    double clockRate = clockPlaybackRate.load();
    if (m_State == State_Running && m_pClock && stop > start)
    {
        REFERENCE_TIME clock = 0;
        LARGE_INTEGER before = {}, after = {}, frequency = {};
        QueryPerformanceCounter(&before);
        if (SUCCEEDED(m_pClock->GetTime(&clock)))
        {
            QueryPerformanceCounter(&after);
            QueryPerformanceFrequency(&frequency);
            // A slow clock call (the audio renderer busy) gives an inexact pair.
            const auto readingAt = (before.QuadPart + after.QuadPart) / 2;
            if (after.QuadPart - before.QuadPart < frequency.QuadPart / 2000)
            {
                if (resetClockRateDetector.exchange(false))
                    clockRateDetector.Reset();
                const double measured = clockRateDetector.Observe(double(readingAt) / frequency.QuadPart, clock / 1e7);
                if (measured > 0 && std::abs(measured - clockRate) >= .005)
                {
                    clockRate = measured;
                    clockPlaybackRate = measured;
                    displayDue = -1;
                    vsyncReanchor = true;
                    backend.ResetPresentationMeasurement();
                    backend.ResetClockMeasurement();
                    Trace("Playback clock rate %.4fx (NewSegment %.4fx)", measured, playbackRate.load());
                    // Like NewSegment: stepping through rates switches the mode once.
                    RequestModeCheck(2000);
                }
                backend.ObserveClock(readingAt, std::llround(double(clock) / clockRate));
            }
            const auto delta = static_cast<REFERENCE_TIME>(m_tStart) + start - clock;
            if (std::abs(static_cast<double>(delta)) < 60e7)
                dueQpc = readingAt + static_cast<int64_t>(double(delta) * frequency.QuadPart / (1e7 * clockRate));
        }
    }
    if (sample->IsDiscontinuity() == S_OK)
    {
        backend.ResetPresentationMeasurement();
        backend.ResetClockMeasurement();
    }
    backend.SetPresentationTiming(dueQpc,
                                  m_State == State_Running,
                                  std::llround(double(start) / clockRate),
                                  field && field->refreshLocked ? field->lead : 0,
                                  field && field->refreshLocked ? field->deadlineQpc : 0);
    int dropped = 0;
    get_FramesDroppedInRenderer(&dropped);
    dropped = std::max(0, dropped - displaySkips); // skipped frames are counted apart
    const bool film = field && field->field == PL_FIELD_NONE && deinterlacingActive;
    backend.SetStatisticsInput((format.averageDuration > 0 ? 1e7 / format.averageDuration : 0) *
                                   (film && !filmWhole ? 0.8 : 1),
                               playbackRate.load() * clockRate,
                               hardware,
                               dropped);
    // A refresh-locked tick that woke after its refresh would queue behind
    // the next ones; its refresh shows the previous picture anyway.
    bool tickOnTime = true;
    if (SUCCEEDED(hr) && field && field->refreshLocked)
    {
        LARGE_INTEGER waitBegin = {};
        QueryPerformanceCounter(&waitBegin);
        {
            BaseLocksReleased released(m_InterfaceLock, m_RendererLock);
            tickOnTime = WaitForQpc(field->presentQpc, field->deadlineQpc);
        }
        ExcludeWait(waitBegin.QuadPart);
    }
    if (!tickOnTime)
    {
        presentLead.Tight(GetTickCount64());
        Trace("Smooth Motion tick left out at stream %lld ms: woke after its refresh",
              static_cast<long long>(start / 10000));
        return S_OK;
    }
    const bool frameLocked =
        m_State == State_Running && (field ? field->ahead : lockedStart >= 0 && lockedStart == start);
    const int64_t presentAt = field ? field->presentQpc : lockedPresentQpc;
    lockedStart = -1;
    if (SUCCEEDED(hr) && frameLocked)
    {
        // Rendered ahead; handed over at its moment. Stop or a flush hands it
        // over at once: the next picture must never find it waiting.
        hr = backend.Present(true);
        if (SUCCEEDED(hr))
        {
            BaseLocksReleased released(m_InterfaceLock, m_RendererLock);
            LARGE_INTEGER waitBegin = {};
            QueryPerformanceCounter(&waitBegin);
            WaitForPresent(presentAt);
            ExcludeWait(waitBegin.QuadPart);
            backend.Swap();
        }
    }
    else if (SUCCEEDED(hr))
        hr = backend.Present();
    if (hr == S_OK && m_State == State_Running)
        lastTimedPresent = GetTickCount64();
    if (hr == S_OK)
        CountStep(field, m_State == State_Running);
    if (TraceEnabled())
    {
        // Opt-in diagnostics: name the moment a drop, repeat or glitch appears.
        const auto measured = backend.Measurements();
        const uint64_t drops = measured.drops, repeats = measured.repeats, glitches = measured.glitches;
        if (drops != traceDrops || repeats != traceRepeats || glitches != traceGlitches)
            Trace("Counters drop %llu->%llu rep %llu->%llu glitch %llu->%llu at stream %lld ms",
                  static_cast<unsigned long long>(traceDrops),
                  static_cast<unsigned long long>(drops),
                  static_cast<unsigned long long>(traceRepeats),
                  static_cast<unsigned long long>(repeats),
                  static_cast<unsigned long long>(traceGlitches),
                  static_cast<unsigned long long>(glitches),
                  static_cast<long long>(start / 10000));
        traceDrops = drops;
        traceRepeats = repeats;
        traceGlitches = glitches;
    }
    PlaceboStatus snapshot;
    HRESULT previousResult;
    {
        std::lock_guard stats(statusLock);
        previousResult = status.lastResult;
        if (hardware)
            status.hardwareFrames++;
        if (hr == S_OK)
        {
            status.rendered++;
            if (field && field->field != PL_FIELD_NONE)
                status.deinterlacedFields++;
            if (field && field->motion && smoothEnabled)
                status.mixedFrames++;
        }
        status.hdrSource = pl_color_space_is_hdr(&frame.color);
        status.lastResult = hr;
        status.masteringMaxNits = frame.color.hdr.max_luma;
        status.masteringMinNits = frame.color.hdr.min_luma;
        status.maxCLL = frame.color.hdr.max_cll;
        status.maxFALL = frame.color.hdr.max_fall;
        snapshot = status;
    }
    if (hr == S_OK && snapshot.rendered == 1)
        Trace("First video frame presented; hardware=%llu HDR=%d mastering_max=%.1f MaxCLL=%.1f SmoothMotion=%d "
              "displayHz=%.6f",
              snapshot.hardwareFrames,
              pl_color_space_is_hdr(&frame.color),
              frame.color.hdr.max_luma,
              frame.color.hdr.max_cll,
              field && field->motion && smoothEnabled,
              motionPeriod > 0 ? 1e7 / motionPeriod.load() : 0);
    {
        std::lock_guard stats(statusLock);
        diagnostics.result = hr;
        if (hr == S_OK)
        {
            diagnostics.haveVideo = TRUE;
            diagnostics.outputTextureFormat = backend.OutputTextureFormat();
            diagnostics.outputLevels = backend.OutputLevels();
            diagnostics.ditherDepth = backend.OutputDitherDepth();
            diagnostics.sharpenState = backend.SharpenState();
            diagnostics.directGpu = hardware;
            diagnostics.width = frame.width;
            diagnostics.height = frame.height;
            diagnostics.bitDepth = Layout(frame.format).depth;
            strcpy_s(diagnostics.pixelFormat, Layout(frame.format).name);
            diagnostics.signal = frame.dovi ? SourceSignal::DolbyVision
                                 : pl_hdr_metadata_contains(&frame.color.hdr, PL_HDR_METADATA_HDR10PLUS)
                                     ? SourceSignal::HDR10Plus
                                 : frame.color.transfer == PL_COLOR_TRC_HLG ? SourceSignal::HLG
                                 : pl_color_space_is_hdr(&frame.color)      ? SourceSignal::HDR10
                                                                            : SourceSignal::SDR;
            diagnostics.smoothMotion = field && field->motion && smoothEnabled;
            diagnostics.displayHz = motionPeriod > 0 ? static_cast<float>(1e7 / motionPeriod.load()) : 0;
            diagnostics.deinterlacing = field && field->field != PL_FIELD_NONE ? settings.deinterlacing : 0;
            diagnostics.sourcePeak = frame.color.hdr.max_luma;
            diagnostics.scenePeak =
                frame.dovi && frame.color.hdr.max_pq_y > 0
                    ? pl_hdr_rescale(PL_HDR_PQ, PL_HDR_NITS, frame.color.hdr.max_pq_y)
                    : std::max(
                          {frame.color.hdr.scene_max[0], frame.color.hdr.scene_max[1], frame.color.hdr.scene_max[2]});
            diagnostics.frames = snapshot.rendered;
        }
    }
    if (hr == S_OK && snapshot.deinterlacedFields == 120 && field)
        Trace("Deinterlacing verified: 120 field outputs; source=%dx%d first=%s algorithm=%s",
              frame.width,
              frame.height,
              field->frame.first == PL_FIELD_TOP ? "TFF" : "BFF",
              settings.deinterlacing == 2 ? "Yadif" : "Bwdif");
    if (hr == S_OK && snapshot.rendered == 120)
        Trace("Playback verified at 120 presented frames; hardware=%llu CPU=%llu HDR=%d DolbyVision=%d "
              "SmoothMotion=%llu Sharpen=%d",
              snapshot.hardwareFrames,
              snapshot.rendered - snapshot.hardwareFrames,
              pl_color_space_is_hdr(&frame.color),
              !!frame.dovi,
              snapshot.mixedFrames,
              backend.SharpenState());
    if (FAILED(hr) && hr != previousResult)
        Trace(
            "Video frame failed result=%08lX details=%s", static_cast<unsigned long>(hr), backend.LastError().c_str());
    return hr;
}

void Renderer::ToggleStatistics()
{
    backend.ShowStatistics(!backend.StatisticsVisible());
    // Running playback shows or hides the overlay with its next scheduled
    // frame (Repaint redraws only when that frame is far away). An extra
    // untimed present would delay the next frame and count as repeats.
    if (window && window->WindowExists())
        PostMessageW(window->GetWindowHWND(), WM_PAINT, 0, 0);
}

void Renderer::OpenSettings(HWND video)
{
    if (ShowOpenMenu())
        return;
    Microsoft::WRL::ComPtr<IUnknown> renderer;
    renderer.Attach(reinterpret_cast<IUnknown*>(SendMessageW(video, RendererMessage, 0, 0)));
    if (!renderer)
        return;
    // The same window the player opens from its filter list.
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    IUnknown* object = renderer.Get();
    CLSID page = CLSID_FrankyDirect2DPage;
    const HRESULT hr = OleCreatePropertyFrame(
        GetAncestor(video, GA_ROOT), 0, 0, L"FrankyRenderer", 1, &object, 1, &page, GetUserDefaultLCID(), 0, nullptr);
    if (FAILED(hr))
        Trace("Settings window from the shortcut failed result=%08lX", static_cast<unsigned long>(hr));
    renderer.Reset();
    if (SUCCEEDED(com))
        CoUninitialize();
}

void Renderer::RunShortcut(int index)
{
    using Shortcuts::Action;
    if (index < 0)
        return;
    // Custom entries follow the fixed actions; profile keys come last.
    const bool profileKey = index >= Shortcuts::ProfileBase;
    const bool custom = index >= Shortcuts::Count && !profileKey;
    Shortcuts::Custom entry;
    if (custom)
    {
        const auto list = Shortcuts::LoadCustom();
        if (size_t(index - Shortcuts::Count) >= list.size())
            return;
        entry = list[size_t(index - Shortcuts::Count)];
    }
    const auto action = Action(index);
    if (action == Action::Statistics)
    {
        ToggleStatistics();
        return;
    }
    if (action == Action::OpenSettings)
    {
        StatisticsKey::openSettings = &Renderer::OpenSettings;
        StatisticsKey::RequestSettings(window->GetWindowHWND());
        return;
    }
    // Only the settings menu loads the language otherwise; it may not have been open yet.
    LoadMenuLanguage();
    std::wstring message;
    if (action == Action::Shaders)
    {
        PlaceboSettings current;
        {
            CAutoLock guard(&m_InterfaceLock);
            shadersBypassed = !shadersBypassed;
            backend.BypassHostShader(shadersBypassed);
            current = settings;
        }
        backend.SetSettings(BackendSettings(Effective(current)));
        message = Tr(L"Shaders") + L": " + Tr(shadersBypassed ? L"Off" : L"On");
    }
    else if (action == Action::ResetStatistics)
    {
        backend.ResetStatistics();
        message = Tr(L"Statistics") + L": " + Tr(L"Reset");
    }
    else if (action == Action::Profile || action == Action::MainProfile || profileKey)
    {
        // Next Profile: by folder -> Main -> each profile -> by folder. A
        // profile's own key (Main's too): that profile, pressed again by
        // folder. For this file only.
        const auto profiles = ContentProfiles::Load();
        std::vector<std::wstring> order{L"", ContentProfiles::DefaultName};
        for (const auto& profile : profiles)
            order.push_back(profile.name);
        std::wstring chosen = ContentProfiles::DefaultName;
        if (profileKey)
        {
            const auto* profile = ContentProfiles::Find(profiles, Shortcuts::ProfileName(index));
            if (!profile)
                return;
            chosen = profile->name;
        }
        PlaceboSettings current;
        {
            CAutoLock guard(&m_InterfaceLock);
            const auto at = std::find(order.begin(), order.end(), forcedProfile);
            if (action != Action::Profile)
                forcedProfile = forcedProfile == chosen ? std::wstring() : chosen;
            else
                forcedProfile = order[at == order.end() ? 0 : (at - order.begin() + 1) % order.size()];
            SelectContentProfile(settings.displayProfile);
            current = settings;
        }
        backend.SetSettings(BackendSettings(Effective(current)));
        const auto shown = contentProfile.name.empty() ? Tr(L"Main") : contentProfile.name;
        message = Tr(L"Profile") + L": " + (forcedProfile.empty() ? Tr(L"Automatic") + L" (" + shown + L")" : shown);
    }
    else
    {
        // Change what the video shows: the active profile when one applies,
        // otherwise the display's normal settings, as the menu would.
        PlaceboSettings base, edit;
        ContentProfiles::Profile profile;
        {
            CAutoLock guard(&m_InterfaceLock);
            base = settings;
            profile = contentProfile;
        }
        edit = ContentProfiles::Apply(base, profile);
        if (custom)
        {
            // Any menu setting, through the same controls the menu shows.
            auto pages = BuildD2DPages(edit);
            const auto* control = CustomShortcuts::Apply(pages, entry);
            if (!control)
                return;
            // Shader settings name their shader: "AMD CAS: On".
            const auto value = Tr(CustomShortcuts::ValueText(*control, control->Value()));
            message = entry.name == L"On/Off"    ? Tr(entry.card) + L": " + value
                      : entry.page == L"Shaders" ? Tr(entry.card) + L" › " + Tr(control->name) + L": " + value
                                                 : Tr(control->name) + L": " + value;
        }
        else if (action == Action::Quality)
        {
            const std::wstring key =
                profile.name.empty() ? std::wstring(base.displayProfile) : L"profile-" + profile.name;
            const int current = MatchQualityPreset(edit);
            if (current < 0)
                SaveCustomQuality(key, edit); // keep your own values for "Custom"
            PlaceboSettings custom;
            int next = current < 0 ? 0 : current + 1;
            if (next == int(std::size(QualityPresets)) && LoadCustomQuality(key, custom))
            {
                CopyQualitySettings(custom, edit);
                message = Tr(L"Quality") + L": " + Tr(L"Custom");
            }
            else
            {
                next %= int(std::size(QualityPresets));
                ApplyQualityPreset(edit, next);
                message = Tr(L"Quality") + L": " + Tr(QualityPresetNames[next]);
            }
        }
        else if (action == Action::PictureReset)
        {
            Shortcuts::ResetPicture(edit);
            message = Tr(L"Picture Controls") + L": " + Tr(L"Reset");
        }
        if (message.empty())
            return;
        if (!profile.name.empty())
        {
            profile.overrides = ContentProfiles::Differences(base, edit);
            if (!ContentProfiles::Save(profile))
                return;
            {
                CAutoLock guard(&m_InterfaceLock);
                SelectContentProfile(settings.displayProfile);
            }
            backend.SetSettings(BackendSettings(Effective(base)));
            UpdateMotionSettings();
        }
        else
        {
            wcscpy_s(edit.displayProfile, base.displayProfile);
            if (FAILED(SetSettings(&edit)))
                return;
        }
    }
    backend.ShowMessage(message);
    if (window && window->WindowExists())
    {
        SetTimer(window->GetWindowHWND(), ShortcutMessageTimer, 2100, nullptr);
        Repaint("shortcut");
    }
}

void Renderer::Repaint(const char* source)
{
    // During playback the next scheduled frame follows within one display
    // period and already renders at the new size, monitor and settings. An
    // extra untimed present here repeats the current frame, takes a vsync from
    // the schedule and makes the following frames late (repeats and drops).
    // After the end of the stream nothing follows, so keep repainting there.
    // Sources that leave unchanged pictures out (screen recordings) can also
    // go seconds without a frame: the timer then redraws the current one.
    const bool running = windowState.load() == State_Running;
    if (running)
    {
        const auto now = GetTickCount64(), last = lastTimedPresent.load();
        const auto since = now - std::max(last, lastStillRepaint.load());
        if (since < StillPictureMs)
        {
            if (strcmp(source, "statistics"))
                Trace("Repaint during playback left to the next frame: %s", source);
            stillDeferredAt = last;
            if (window && window->WindowExists())
                SetTimer(window->GetWindowHWND(), StillPictureTimer, UINT(StillPictureMs - since) + 16, nullptr);
            return;
        }
    }
    // The host can synchronously resize the video while holding this lock.
    // Never block its window thread behind that call; retry the repaint later.
    if (!m_InterfaceLock.TryLock())
    {
        if (window && window->WindowExists())
            SetTimer(window->GetWindowHWND(), 0x46525950, 16, nullptr);
        return;
    }

    struct Unlock
    {
        CCritSec& lock;

        ~Unlock()
        {
            lock.Unlock();
        }
    } unlock{m_InterfaceLock};

    if (FAILED(UpdateDisplayProfile()))
        return;
    const auto result = backend.TryPresent();
    // A resize can race the scheduled GPU presentation. Keep the redraw
    // pending even while paused, when no new video sample will repaint it.
    if (result == HRESULT_FROM_WIN32(ERROR_BUSY) && window && window->WindowExists())
        SetTimer(window->GetWindowHWND(), 0x46525950, 16, nullptr);
    // A picture drawn plainly while its shaders compile in the background:
    // draw it again shortly, as no new video sample may follow (paused).
    if (result == S_OK && !running && backend.DrawnPlainly() && window && window->WindowExists())
        SetTimer(window->GetWindowHWND(), 0x46525950, 100, nullptr);
    if (result != S_OK)
        Trace("Repaint not presented result=%08lX", static_cast<unsigned long>(result));
    else if (running)
    {
        // A still picture during playback: keep its statistics current
        // until the next frame arrives.
        lastStillRepaint = GetTickCount64();
        if (backend.StatisticsVisible() && window && window->WindowExists())
        {
            stillDeferredAt = lastTimedPresent.load();
            SetTimer(window->GetWindowHWND(), StillPictureTimer, StillStatisticsMs, nullptr);
        }
    }
}

void Renderer::NewSegment(REFERENCE_TIME start, double rate)
{
    dv.ResetTimeline();
    dv.Resume();
    resetClockRateDetector = true;
    const double played = PlaybackRate(rate), earlier = playbackRate.exchange(played);
    Trace("NewSegment start=%lld rate=%.3f", static_cast<long long>(start), rate);
    if (played != earlier)
    {
        // Wait until the player settles: stepping 1.1, 1.2, 1.3 must not
        // switch the display mode three times.
        rateTraceFrames = 3;
        RequestModeCheck(2000);
    }
    CAutoLock guard(&m_RendererLock);
    segment = start;
    ResetFields();
}

HRESULT Renderer::BeginFlush()
{
    stepHeld = false;
    SetPreviewed(nullptr);
    ClearFileMetadata();
    return CBaseVideoRenderer::BeginFlush();
}

HRESULT Renderer::EndFlush()
{
    // Whatever arrived while flushing belongs before the seek.
    ClearInbound();
    dv.Resume();
    ResetFields();
    return CBaseVideoRenderer::EndFlush();
}

STDMETHODIMP Renderer::Stop()
{
    Trace("Renderer stop begin");
    dvd.Stop();
    {
        std::lock_guard first(firstPictureLock);
        firstPictureSeen = false;
    }
    if (ExternalStateChange())
        modeHoldUntil = 0;
    dv.Cancel();
    stepRemaining = 0;
    stepHeld = false;
    SetPreviewed(nullptr);
    ClearFileMetadata();
    // Release a decoder waiting for room; what it delivers until the state
    // changes is dropped below.
    ClearInbound();
    HRESULT hr = CBaseVideoRenderer::Stop();
    ClearInbound();
    if (SUCCEEDED(hr))
    {
        windowState = State_Stopped;
        filePosition = -1;
        lastTimedPresent = 0;
        clockPlaybackRate = 1.;
        resetClockRateDetector = true;
        backend.RestartPresentationAfterPause(0);
    }
    {
        CAutoLock receive(&receiveLock);
        dv.ResetTimeline();
        CAutoLock lock(&m_RendererLock);
        ResetFields();
    }
    // The presentation thread may still be handling a picture, and as a paused
    // preview keep it after the release above; a reconnect right after Stop
    // must find all buffers back with the decoder.
    inbound.WaitDrained(std::chrono::milliseconds(500));
    SetPreviewed(nullptr);
    // Stop also occurs during an audio-track rebuild. It ends scheduling,
    // not the video connection: discard temporal inputs but leave the last
    // presented swapchain surface alone until a new picture arrives.
    // The display mode, too, survives that rebuild: restore it only if the
    // graph is still stopped a moment later.
    RequestModeCheck(1500);
    Trace("Renderer stop completed result=%08lX", static_cast<unsigned long>(hr));
    return hr;
}

STDMETHODIMP Renderer::Run(REFERENCE_TIME start)
{
    Trace("Renderer run begin start=%lld", start);
    const bool external = ExternalStateChange();
    backend.ResetPresentationMeasurement();
    vsyncReanchor = true;
    resetClockRateDetector = true;
    if (windowState.load() == State_Paused && lastTimedPresent.load() && window && window->WindowExists())
    {
        auto duration = PlayedDuration(contentDuration.load(), playbackRate.load() * clockPlaybackRate.load());
        if (deinterlacingActive)
            duration /= 2;
        if (duration >= 1e7 / 30)
        {
            // Resume may follow the automatic fullscreen mode change. The
            // swapchain's last measurement can still describe the old mode.
            const double period = MonitorPeriod(window->GetWindowHWND());
            if (period >= 1e7 / 30 && std::abs(double(duration) / period - 1) < 0.02)
                backend.RestartPresentationAfterPause(period);
        }
    }
    // The picture held after a frame step is due now (playing or the next step).
    stepHeld = false;
    HRESULT hr = CBaseVideoRenderer::Run(start);
    Trace("Renderer base run returned result=%08lX", static_cast<unsigned long>(hr));
    if (SUCCEEDED(hr))
        windowState = State_Running;
    if (TraceEnabled())
        Trace("Filters in graph: %ls", GraphFilters().c_str());
    if (SUCCEEDED(hr) && window && window->WindowExists() && window->IsAutoShowEnabled())
        window->DoShowWindow(SW_SHOWNOACTIVATE);
    // Playback started while the display still resynchronises after a mode
    // change made while paused: hold it for the rest of the configured time.
    const auto now = GetTickCount64(), until = modeHoldUntil.exchange(0);
    if (SUCCEEDED(hr) && external && until > now)
        PausePlayback(static_cast<DWORD>(until - now));
    RequestModeCheck();
    return hr;
}

STDMETHODIMP Renderer::Pause()
{
    Trace("Renderer pause begin");
    ExternalStateChange();
    backend.ResetPresentationMeasurement();
    vsyncReanchor = true;
    // Stop and disconnect cancel waiting DV work. A new streaming run starts
    // here, not at Run: the decoder already delivers the preroll while paused,
    // and a still-cancelled processor would silently swallow those samples.
    {
        CAutoLock state(&m_InterfaceLock);
        if (m_State == State_Stopped)
            dv.Resume();
    }
    HRESULT hr = CBaseVideoRenderer::Pause();
    // The presentation thread may have handed over a playing picture between
    // the reset above and the state change: start over once more.
    backend.ResetPresentationMeasurement();
    Trace("Renderer base pause returned result=%08lX", static_cast<unsigned long>(hr));
    if (SUCCEEDED(hr))
        windowState = State_Paused;
    if (SUCCEEDED(hr) && window && window->WindowExists() && window->IsAutoShowEnabled())
        window->DoShowWindow(SW_SHOWNOACTIVATE);
    RequestModeCheck();
    return hr;
}

// A picture was presented. While stepping, each new source frame shown while
// running counts once: both fields of a frame and all its Smooth Motion ticks
// share one frame.
void Renderer::CountStep(const FieldSample* field, bool running)
{
    const bool newFrame = !field || field->frame.id != stepFrame;
    if (field)
        stepFrame = field->frame.id;
    if (!running || !newFrame || stepRemaining.load() <= 0)
        return;
    if (--stepRemaining == 0)
    {
        stepHeld = true;
        Trace("Frame step complete");
        NotifyEvent(EC_STEP_COMPLETE, FALSE, 0);
    }
}

// The DVD Navigator sets the disc's Macrovision level and digital copy
// protection on the renderer and reports "Macrovision Error" when the renderer
// refuses. Both only concern analogue and protected outputs, so the renderer
// accepts them without acting on them, as madVR and MPC Video Renderer do.
static bool IsCopyProtection(REFGUID set, DWORD id)
{
    return set == AM_KSPROPSETID_CopyProt && (id == AM_PROPERTY_COPY_MACROVISION || id == AM_PROPERTY_COPY_DIGITAL_CP);
}

STDMETHODIMP Renderer::Set(REFGUID set, DWORD id, LPVOID, DWORD, LPVOID data, DWORD bytes)
{
    if (IsCopyProtection(set, id))
    {
        Trace("Copy protection property %lu accepted", static_cast<unsigned long>(id));
        return S_OK;
    }
    if (set == AM_KSPROPSETID_CopyProt)
        return E_PROP_ID_UNSUPPORTED;
    if (set != AM_KSPROPSETID_FrameStep)
        return E_PROP_SET_UNSUPPORTED;
    switch (id)
    {
    case AM_PROPERTY_FRAMESTEP_STEP:
    {
        if (!data || bytes < sizeof(AM_FRAMESTEP_STEP))
            return E_INVALIDARG;
        const auto frames = static_cast<const AM_FRAMESTEP_STEP*>(data)->dwFramesToStep;
        if (!frames || frames > 0x7fffffff)
            return E_INVALIDARG;
        Trace("Frame step requested: %lu", static_cast<unsigned long>(frames));
        stepRemaining = static_cast<long>(frames);
        return S_OK;
    }
    case AM_PROPERTY_FRAMESTEP_CANCEL:
        stepRemaining = 0;
        return S_OK;
    case AM_PROPERTY_FRAMESTEP_CANSTEP:
    case AM_PROPERTY_FRAMESTEP_CANSTEPMULTIPLE:
        return S_OK;
    }
    return E_PROP_ID_UNSUPPORTED;
}

STDMETHODIMP Renderer::Get(REFGUID set, DWORD, LPVOID, DWORD, LPVOID, DWORD, DWORD*)
{
    return set == AM_KSPROPSETID_FrameStep || set == AM_KSPROPSETID_CopyProt ? E_PROP_ID_UNSUPPORTED
                                                                             : E_PROP_SET_UNSUPPORTED;
}

STDMETHODIMP Renderer::QuerySupported(REFGUID set, DWORD id, DWORD* support)
{
    if (!support)
        return E_POINTER;
    if (IsCopyProtection(set, id))
    {
        *support = KSPROPERTY_SUPPORT_SET;
        return S_OK;
    }
    if (set == AM_KSPROPSETID_CopyProt)
        return E_PROP_ID_UNSUPPORTED;
    if (set != AM_KSPROPSETID_FrameStep)
        return E_PROP_SET_UNSUPPORTED;
    if (id < AM_PROPERTY_FRAMESTEP_STEP || id > AM_PROPERTY_FRAMESTEP_CANSTEPMULTIPLE)
        return E_PROP_ID_UNSUPPORTED;
    *support = KSPROPERTY_SUPPORT_SET;
    return S_OK;
}

HRESULT Renderer::OnStartStreaming()
{
    ComPtr<IPin> peer;
    auto input = GetPin(0);
    if (input && SUCCEEDED(input->ConnectedTo(&peer)))
        backend.SetSourceCodec(SourceCodecFromOutput(peer.Get()));
    dvd.Start(m_pGraph);
    dv.RefreshSource(m_pGraph, peer.Get());
    UpdateContentProfile(peer.Get());
    // Ctrl+J audio and bitrate rows. A track change in the player seeks, which
    // starts streaming again and reads them anew.
    {
        fileLength = StreamInfo::FileDuration(peer.Get());
        const auto audio = StreamInfo::ReadAudio(m_pGraph);
        backend.SetStreamInfo(audio.input,
                              audio.output,
                              StreamInfo::ReadVideoBitrate(peer.Get()),
                              StreamInfo::FileBitrate(contentPath, peer.Get()));
    }
    dv.Resume();
    int rawDrops = 0;
    get_FramesDroppedInRenderer(&rawDrops);
    backend.RestartDropMeasurement(std::max(0, rawDrops - displaySkips));
    backend.ResetClockMeasurement();
    displaySkips = 0;
    displayDue = -1;
    return CBaseVideoRenderer::OnStartStreaming();
}

STDMETHODIMP Renderer::GetPages(CAUUID* pages)
{
    if (!pages)
        return E_POINTER;
    pages->cElems = 0;
    pages->pElems = static_cast<GUID*>(CoTaskMemAlloc(sizeof(GUID)));
    if (!pages->pElems)
        return E_OUTOFMEMORY;
    pages->pElems[0] = CLSID_FrankyDirect2DPage;
    pages->cElems = 1;
    return S_OK;
}

STDMETHODIMP Renderer::SetCallback11(ISubRender11Callback* next)
{
    Trace("Subtitle callback %s", next ? "attached" : "detached");

    struct Bridge
    {
        ISubRender11Callback* callback = nullptr;
        ComPtr<ISubRender11Callback> retained;
        ComPtr<ID3D11Device> device;
        std::mutex lock;

        HRESULT Attach(ID3D11Device* next)
        {
            std::lock_guard guard(lock);
            if (device.Get() == next)
                return S_OK;
            if (device)
            {
                callback->SetDevice11(nullptr);
                device.Reset();
            }
            HRESULT hr = callback->SetDevice11(next);
            if (SUCCEEDED(hr))
                device = next;
            return hr;
        }

        ~Bridge()
        {
            Trace("Subtitle bridge destruction begin; device=%d", !!device);
            if (device)
            {
                callback->SetDevice11(nullptr);
                Trace("Subtitle device detached");
            }
            retained.Reset();
            Trace("Subtitle callback reference released");
        }
    };

    if (!next)
    {
        {
            std::lock_guard guard(overlayLock);
            hostSubtitles = {};
            hostSubtitleDevice = {};
        }
        InstallSubtitleOverlay();
        return S_OK;
    }
    ComPtr<IUnknown> callbackIdentity, ownerIdentity;
    HRESULT hr = next->QueryInterface(IID_PPV_ARGS(&callbackIdentity));
    if (FAILED(hr))
        return hr;
    hr = GetOwner()->QueryInterface(IID_PPV_ARGS(&ownerIdentity));
    if (FAILED(hr))
        return hr;
    auto bridge = std::make_shared<Bridge>();
    bridge->callback = next;
    // An aggregate's controlling unknown already owns the renderer. Retaining
    // that same object as our callback would keep both alive after file change.
    // Independent callback objects still need their own lifetime reference.
    if (callbackIdentity.Get() != ownerIdentity.Get())
        bridge->retained = next;
    Trace("Subtitle callback ownership: aggregate=%d", !bridge->retained);
    PlaceboBackend::OverlayPainter painter =
        [this, bridge](ID3D11Device* device, ID3D11DeviceContext*, int width, int height, const RECT& video) -> HRESULT
    {
        HRESULT hr = bridge->Attach(device);
        if (FAILED(hr))
            return hr;
        const RECT viewport = {0, 0, width, height};
        // MPC-HC shows 1e7 / this duration as the frame rate in its status
        // bar: the file's frame duration, not the single picture's, which
        // millisecond time stamps make alternate (41/42 ms, issue #83).
        const REFERENCE_TIME nominal = contentDuration.load();
        hr = bridge->callback->Render11(frameStart.load(),
                                        frameStop.load(),
                                        nominal > 0 ? nominal : frameDuration.load(),
                                        video,
                                        video,
                                        viewport,
                                        1.,
                                        0,
                                        0);
        // MPC-BE uses E_FAIL for an empty subtitle queue. The overlay was
        // cleared before the callback; keep the video and its empty overlay.
        // Device initialization failures above remain actual errors.
        return hr == E_FAIL ? S_FALSE : hr;
    };
    {
        std::lock_guard guard(overlayLock);
        hostSubtitles = std::move(painter);
        hostSubtitleDevice = [bridge](ID3D11Device* device) { bridge->Attach(device); };
    }
    InstallSubtitleOverlay();
    return S_OK;
}

void Renderer::AttachSubtitleDevice()
{
    std::function<void(ID3D11Device*)> attach;
    {
        std::lock_guard guard(overlayLock);
        attach = hostSubtitleDevice;
    }
    if (!attach)
        return;
    if (auto device = backend.EnsureDevice())
        attach(device);
}

void Renderer::InstallSubtitleOverlay()
{
    PlaceboBackend::OverlayPainter host;
    bool subtitleRenderer = false;
    {
        std::lock_guard guard(overlayLock);
        host = hostSubtitles;
        subtitleRenderer = xySubInstalled;
    }
    if (!subtitleRenderer)
    {
        backend.SetOverlayPainter(host, true);
        return;
    }
    auto bridge = xySub;
    auto paint =
        [this, bridge](
            ID3D11Device* device, ID3D11DeviceContext* context, int width, int height, const RECT& video, bool inverted)
    {
        const auto frame = format.frame;
        XySubBridge::Info info;
        info.original = {frame.width, frame.height};
        info.arAdjusted = info.original;
        if (frame.aspectX > 0 && frame.aspectY > 0)
            info.arAdjusted.cx = LONG(std::lround(double(frame.height) * frame.aspectX / frame.aspectY));
        info.frameDuration = contentDuration.load() > 0 ? contentDuration.load() : frameDuration.load();
        info.video = video;
        info.display = {width, height};
        bridge->Update(info);
        const HRESULT hr =
            bridge->Paint(device, context, width, height, video, frameStart.load(), frameStop.load(), inverted);
        // A subtitle failure must never cost the video picture.
        if (FAILED(hr))
            Trace("Subtitle renderer frame failed: %08lX", static_cast<unsigned long>(hr));
        return S_OK;
    };
    if (!host)
    {
        backend.SetOverlayPainter(
            [paint](ID3D11Device* device, ID3D11DeviceContext* context, int width, int height, const RECT& video)
            { return paint(device, context, width, height, video, false); });
        return;
    }
    // The host draws first into its inverted-alpha target; subtitle renderer
    // bitmaps are then blended over it before the renderer restores alpha.
    backend.SetOverlayPainter(
        [host, paint](ID3D11Device* device, ID3D11DeviceContext* context, int width, int height, const RECT& video)
        {
            Microsoft::WRL::ComPtr<ID3D11RenderTargetView> target;
            context->OMGetRenderTargets(1, &target, nullptr);
            D3D11_VIEWPORT viewport = {};
            UINT viewports = 1;
            context->RSGetViewports(&viewports, &viewport);
            const HRESULT hr = host(device, context, width, height, video);
            if (FAILED(hr))
                return hr;
            auto view = target.Get();
            context->OMSetRenderTargets(1, &view, nullptr);
            context->RSSetViewports(1, &viewport);
            paint(device, context, width, height, video, true);
            return S_OK;
        },
        true);
}

STDMETHODIMP Renderer::GetBool(LPCSTR field, bool* value)
{
    return !field || !value ? E_POINTER : E_INVALIDARG;
}

STDMETHODIMP Renderer::GetInt(LPCSTR field, int* value)
{
    return XySubBridge::Get(field, value);
}

STDMETHODIMP Renderer::GetSize(LPCSTR field, SIZE* value)
{
    return xySub->Get(field, value);
}

STDMETHODIMP Renderer::GetRect(LPCSTR field, RECT* value)
{
    return xySub->Get(field, value);
}

STDMETHODIMP Renderer::GetUlonglong(LPCSTR field, ULONGLONG* value)
{
    return xySub->Get(field, value);
}

STDMETHODIMP Renderer::GetDouble(LPCSTR field, double* value)
{
    return xySub->Get(field, value);
}

STDMETHODIMP Renderer::GetString(LPCSTR field, LPWSTR* value, int* chars)
{
    return XySubBridge::Get(field, value, chars);
}

STDMETHODIMP Renderer::GetBin(LPCSTR field, LPVOID* value, int*)
{
    return !field || !value ? E_POINTER : E_INVALIDARG;
}

// Consumer fields are read-only for the subtitle renderer.
STDMETHODIMP Renderer::SetBool(LPCSTR, bool)
{
    return E_NOTIMPL;
}

STDMETHODIMP Renderer::SetInt(LPCSTR, int)
{
    return E_NOTIMPL;
}

STDMETHODIMP Renderer::SetSize(LPCSTR, SIZE)
{
    return E_NOTIMPL;
}

STDMETHODIMP Renderer::SetRect(LPCSTR, RECT)
{
    return E_NOTIMPL;
}

STDMETHODIMP Renderer::SetUlonglong(LPCSTR, ULONGLONG)
{
    return E_NOTIMPL;
}

STDMETHODIMP Renderer::SetDouble(LPCSTR, double)
{
    return E_NOTIMPL;
}

STDMETHODIMP Renderer::SetString(LPCSTR, LPWSTR, int)
{
    return E_NOTIMPL;
}

STDMETHODIMP Renderer::SetBin(LPCSTR, LPVOID, int)
{
    return E_NOTIMPL;
}

STDMETHODIMP Renderer::GetMerit(ULONG* merit)
{
    if (!merit)
        return E_POINTER;
    *merit = 0x00040000; // recommended merit for video renderers
    return S_OK;
}

STDMETHODIMP Renderer::Connect(ISubRenderProvider* provider)
{
    if (!provider)
        return E_POINTER;
    Trace("Subtitle renderer connected");
    xySub->Connect(provider);
    bool install = false;
    {
        std::lock_guard guard(overlayLock);
        install = !xySubInstalled;
        xySubInstalled = true;
    }
    // Installed once and kept: Disconnect may arrive from inside a frame request.
    if (install)
        InstallSubtitleOverlay();
    return S_OK;
}

STDMETHODIMP Renderer::Disconnect()
{
    Trace("Subtitle renderer disconnect request");
    auto provider = xySub->Disconnect();
    provider.Reset();
    return S_OK;
}

STDMETHODIMP Renderer::DeliverFrame(REFERENCE_TIME start, REFERENCE_TIME, LPVOID context, ISubRenderFrame* frame)
{
    xySub->Deliver(start, context, frame);
    return S_OK;
}

STDMETHODIMP Renderer::Clear(REFERENCE_TIME)
{
    xySub->Clear();
    return S_OK;
}

STDMETHODIMP Renderer::GetSettings(PlaceboSettings* out)
{
    if (!out)
        return E_POINTER;
    {
        // A settings window opened without a video shows what plays.
        std::lock_guard live(LiveRenderers::lock);
        if (auto* peer = PlayingPeer())
            return peer->GetSettings(out);
    }
    const auto profileResult = UpdateDisplayProfile();
    if (FAILED(profileResult))
        return profileResult;
    CAutoLock guard(&m_InterfaceLock);
    *out = settings;
    return S_OK;
}

STDMETHODIMP Renderer::SetSettings(const PlaceboSettings* next)
{
    HRESULT hr = ApplySettings(next);
    if (FAILED(hr))
        return hr;
    // PotPlayer opens its Preferences > Video renderer settings through a
    // separate renderer: let the playing video show each change at once.
    std::lock_guard live(LiveRenderers::lock);
    if (auto* peer = PlayingPeer())
    {
        Trace("Settings forwarded to the playing renderer");
        hr = peer->ApplySettings(next);
    }
    return hr;
}

HRESULT Renderer::ApplySettings(const PlaceboSettings* next)
{
    if (!next)
        return E_POINTER;
    HRESULT hr = ValidateSettings(*next);
    if (FAILED(hr))
        return hr;
    CAutoLock guard(&m_InterfaceLock);
    PlaceboSettings selected = *next;
    if (!selected.displayProfile[0])
        wcscpy_s(selected.displayProfile, settings.displayProfile);
    next = &selected;
    Trace("Profile edit selected=%ls active=%ls HDRMode=%d brightness=%.4f monitor=%p",
          next->displayProfile,
          settings.displayProfile,
          next->hdrMode,
          next->brightness,
          profileMonitor.load());
    // Editing another device must not change the currently playing display.
    if (wcscmp(next->displayProfile, settings.displayProfile))
        return SaveSettings(*next);
    Trace("Settings requested: HDR=%d AutoHDR=%d", next->hdrPassthrough, next->autoHdr);
    SelectContentProfile(next->displayProfile);
    hr = backend.SetSettings(BackendSettings(Effective(*next)));
    if (FAILED(hr) && Effective(*next).lutFromFolder && !folderLut.path.empty())
    {
        // The LUT next to the video is not usable; the settings still are.
        Trace("LUT from the video folder rejected: %ls", folderLut.path.c_str());
        folderLutFailed = folderLut.path;
        folderLut.path.clear();
        hr = backend.SetSettings(BackendSettings(Effective(*next)));
        if (SUCCEEDED(hr))
        {
            backend.ShowMessage(Tr(L"LUT in the video folder unreadable"));
            if (window && window->WindowExists())
                SetTimer(window->GetWindowHWND(), ShortcutMessageTimer, 2100, nullptr);
        }
    }
    if (FAILED(hr))
        return hr;
    hr = SaveSettings(*next);
    if (FAILED(hr))
    {
        backend.SetSettings(BackendSettings(Effective(settings)));
        return hr;
    }
    settings = *next;
    PublishDisplayModes();
    UpdateMotionSettings();
    // Never render or change the display mode synchronously from the page.
    if (window && window->WindowExists())
        PostMessageW(window->GetWindowHWND(), WM_PAINT, 0, 0);
    Trace("Settings queued without waiting for renderer");
    return S_OK;
}

void Renderer::PublishDisplayModes()
{
    // A content profile may set display modes for the active display.
    const auto effective = Effective(settings);
    ModeConfig next;
    next.enabled = !!effective.displayModeSwitch;
    DisplayModes::Parse(effective.displayModes, next.modes);
    next.delay = effective.displayModeDelay;
    next.windowsHdrToggle = effective.windowsHdrToggle;
    next.hdrPassthrough = effective.hdrMode != 2;
    {
        std::lock_guard lock(modeLock);
        modeConfig = std::move(next);
    }
    RequestModeCheck();
}

void Renderer::RequestModeCheck(UINT delay)
{
    if (window && window->WindowExists())
        PostMessageW(window->GetWindowHWND(), ModeCheckMessage, delay, 0);
}

std::wstring Renderer::GraphFilters()
{
    std::wstring names;
    ComPtr<IEnumFilters> filters;
    if (!m_pGraph || FAILED(m_pGraph->EnumFilters(&filters)))
        return names;
    ComPtr<IBaseFilter> filter;
    while (filters->Next(1, filter.ReleaseAndGetAddressOf(), nullptr) == S_OK)
    {
        FILTER_INFO info = {};
        if (FAILED(filter->QueryFilterInfo(&info)))
            continue;
        if (info.pGraph)
            info.pGraph->Release();
        names += (names.empty() ? L"" : L", ") + std::wstring(info.achName);
        // Which file it really is: one name can stand for several builds.
        if (const auto module = LogDetails::ObjectModule(filter.Get()); !module.empty())
            names += L" [" + module + L"]";
    }
    return names;
}

// Runs on the window thread without renderer locks: a mode change notifies
// every top-level window synchronously, including the player's.
bool Renderer::CheckDisplayMode(ModePause* paused)
{
    if (!window || !window->WindowExists())
        return false;
    ModeConfig config;
    {
        std::lock_guard lock(modeLock);
        if (paused)
        {
            if (modePause.get() != paused || paused->cancelled || windowState.load() != State_Paused)
                return false;
        }
        else if (modePause && modePause->awaitingSwitch && !modePause->cancelled)
            return false;
        config = modeConfig;
    }
    const HWND video = window->GetWindowHWND(), root = GetAncestor(video, GA_ROOT);
    MONITORINFOEXW monitor = {};
    monitor.cbSize = sizeof(monitor);
    if (!GetMonitorInfoW(MonitorFromWindow(video, MONITOR_DEFAULTTONEAREST), &monitor))
        return false;
    RECT bounds = {};
    const bool visible = root && IsWindowVisible(video) && !IsIconic(root) && GetWindowRect(root, &bounds);
    const bool covers = visible && bounds.left <= monitor.rcMonitor.left && bounds.top <= monitor.rcMonitor.top &&
                        bounds.right >= monitor.rcMonitor.right && bounds.bottom >= monitor.rcMonitor.bottom;
    const bool sameDisplay = modeSwitcher.Active() && modeSwitcher.Device() == monitor.szDevice;
    // After a resolution change the player may keep its fullscreen window at
    // the previous size; that window is still fullscreen.
    const bool fullscreen = covers || (visible && sameDisplay && EqualRect(&bounds, &modeWindow));
    if (!paused)
        CheckWindowsHdr(config, monitor.szDevice, fullscreen);
    const auto state = windowState.load();
    // The rate the display receives: the file's frame rate at the playback rate.
    const auto duration = PlayedDuration(contentDuration.load(), playbackRate.load() * clockPlaybackRate.load());
    double rate = duration > 0 ? 1e7 / double(duration) : 0;
    if (deinterlacingActive)
        rate *= filmDisplay ? 0.8 : 2;
    if (!fullscreen)
        failedMode = {};
    int chosen = -1;
    if (config.enabled && fullscreen && state != State_Stopped)
    {
        // Pausing for a mode the display lacks or refuses would repeat: the
        // resumed playback asks for the next check.
        const int wanted = DisplayModes::Choose(config.modes, rate);
        const auto name = wanted < 0 ? std::wstring() : DisplayModes::Name(config.modes[wanted]);
        config.modes = DisplayModes::Offered(config.modes, monitor.szDevice);
        if (failedMode.code)
            std::erase(config.modes, failedMode);
        chosen = DisplayModes::Choose(config.modes, rate);
        if (wanted >= 0 && chosen < 0)
            Trace("Display mode %ls not available on %ls", name.c_str(), monitor.szDevice);
    }
    const auto delay = static_cast<DWORD>(config.delay * 1000 + .5f);
    const bool pauseFirst = config.enabled && fullscreen && state == State_Running && delay;
    if (chosen < 0)
    {
        if (!modeSwitcher.Active())
            return false;
        if (pauseFirst)
        {
            PausePlayback(delay, video);
            return false;
        }
        Trace("Display mode restored: enabled=%d fullscreen=%d state=%d rate=%.3f",
              config.enabled,
              fullscreen,
              int(state),
              rate);
        modeSwitcher.Restore();
        refreshDirty = true;
        return true;
    }
    const auto& mode = config.modes[chosen];
    if (sameDisplay && modeSwitcher.Current() == mode)
        return false;
    if (!modeSwitcher.Active() && DisplayModes::Switcher::Matches(monitor.szDevice, mode))
        return false;
    if (pauseFirst)
    {
        PausePlayback(delay, video);
        return false;
    }
    if (!modeSwitcher.Switch(monitor.szDevice, mode))
    {
        Trace("Display mode %ls refused by %ls", DisplayModes::Name(mode).c_str(), monitor.szDevice);
        failedMode = mode;
        return false;
    }
    modeWindow = bounds;
    refreshDirty = true;
    Trace("Display mode %ls on %ls for %.3f fps", DisplayModes::Name(mode).c_str(), monitor.szDevice, rate);
    if (!paused)
        HoldForDisplayChange(config.delay);
    return true;
}

void Renderer::CheckWindowsHdr(const ModeConfig& config, const wchar_t* device, bool fullscreen)
{
    if (!config.windowsHdrToggle)
    {
        const bool restore = hdrSwitcher.Active();
        hdrSwitcher.Restore();
        backend.SetDisplayHdrState(-1, restore);
        return;
    }
    const auto input = backend.DisplayHdr();
    const auto result = hdrSwitcher.Update(device,
                                           config.windowsHdrToggle,
                                           input.known && windowState.load() != State_Stopped,
                                           input.hdrSource && config.hdrPassthrough,
                                           input.rtxHdr,
                                           fullscreen);
    if (!result.known)
    {
        backend.SetDisplayHdrState(-1, false);
        return;
    }
    backend.SetDisplayHdrState(result.enabled, result.switched);
    if (!result.switched)
        return;
    refreshDirty = true;
    HoldForDisplayChange(config.delay);
}

// The display needs a moment to show a picture again after a change.
void Renderer::HoldForDisplayChange(float delay)
{
    const auto milliseconds = static_cast<DWORD>(delay * 1000 + .5f);
    if (!milliseconds)
        return;
    if (windowState.load() == State_Running)
        PausePlayback(milliseconds);
    else
        modeHoldUntil = GetTickCount64() + milliseconds;
}

// The pause runs on its own thread: the graph manager may be waiting on the
// window thread (window placement) while holding the lock this call needs.
void Renderer::PausePlayback(DWORD milliseconds, HWND switchWindow)
{
    ComPtr<IMediaControl> graphControl;
    if (!m_pGraph || FAILED(m_pGraph->QueryInterface(IID_PPV_ARGS(&graphControl))))
        return;
    auto pause = std::make_shared<ModePause>();
    if (!pause->wake)
        return;
    pause->awaitingSwitch = switchWindow != nullptr;

    struct Work
    {
        std::shared_ptr<ModePause> pause;
        ComPtr<IMediaControl> control;
        DWORD milliseconds;
        HMODULE module;
        HWND switchWindow;
    };

    HMODULE module = nullptr;
    // Keep this DLL loaded until the thread has returned.
    if (!GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&ModeCheckMessage), &module))
        return;
    auto* work = new (std::nothrow) Work{pause, graphControl, milliseconds, module, switchWindow};
    if (!work)
    {
        FreeLibrary(module);
        return;
    }
    {
        std::lock_guard lock(modeLock);
        if (modePause)
            modePause->Cancel();
        modePause = pause;
    }
    const auto run = [](void* parameter) -> unsigned
    {
        std::unique_ptr<Work> work(static_cast<Work*>(parameter));
        const HMODULE module = work->module;
        const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        work->pause->thread = GetCurrentThreadId();
        if (!work->pause->cancelled)
        {
            if (work->switchWindow)
                Trace("Pausing playback before the display mode change");
            else
                Trace("Playback paused for %lu ms after the display mode change", work->milliseconds);
            if (SUCCEEDED(work->control->Pause()) && !work->pause->cancelled)
            {
                // The window thread rechecks the requested mode and applies it
                // while the graph is paused. Start the settling delay after that.
                const bool changed = !work->switchWindow || SendMessageW(work->switchWindow,
                                                                         ApplyPausedDisplayModeMessage,
                                                                         reinterpret_cast<WPARAM>(work->pause.get()),
                                                                         0) != 0;
                if (work->switchWindow && changed)
                    Trace("Display mode applied while paused; waiting %lu ms before resuming", work->milliseconds);
                if ((!changed || WaitForSingleObject(work->pause->wake, work->milliseconds) == WAIT_TIMEOUT) &&
                    !work->pause->cancelled)
                {
                    work->pause->awaitingSwitch = false;
                    work->control->Run();
                }
            }
        }
        work->pause->awaitingSwitch = false;
        work->pause->thread = 0;
        work.reset();
        if (SUCCEEDED(com))
            CoUninitialize();
        FreeLibraryAndExitThread(module, 0);
    };
    const auto thread = _beginthreadex(nullptr, 0, run, work, 0, nullptr);
    if (!thread)
    {
        pause->Cancel();
        delete work;
        FreeLibrary(module);
        return;
    }
    CloseHandle(reinterpret_cast<HANDLE>(thread));
}

// True for state changes by the player. Those cancel a pending resume after
// a display mode change; the pause thread's own Pause and Run do not.
bool Renderer::ExternalStateChange()
{
    std::lock_guard lock(modeLock);
    if (modePause && modePause->thread == GetCurrentThreadId())
        return false;
    if (modePause)
        modePause->Cancel();
    modePause.reset();
    return true;
}

HRESULT Renderer::UpdateDisplayProfile(bool refresh)
{
    if (!window || !window->WindowExists())
        return S_OK;
    const auto monitor = MonitorFromWindow(window->GetWindowHWND(), MONITOR_DEFAULTTONEAREST);
    if (!refresh && monitor == profileMonitor.load())
        return S_OK;
    CAutoLock guard(&m_InterfaceLock);
    if (!refresh && monitor == profileMonitor)
        return S_OK;
    const auto devices = DisplayProfiles::Connected();
    const auto persisted = EnsureDisplayProfiles(devices, LoadSettings());
    if (FAILED(persisted))
        return persisted;
    const auto found =
        std::find_if(devices.begin(), devices.end(), [&](const auto& d) { return d.monitor == monitor; });
    if (found == devices.end())
        return S_OK;
    if (found->id == settings.displayProfile)
    {
        profileMonitor = monitor;
        return S_OK;
    }
    auto selected = LoadSettings(found->id);
    // A profile may apply on some displays only.
    SelectContentProfile(selected.displayProfile);
    auto hr = backend.SetSettings(BackendSettings(Effective(selected)));
    if (FAILED(hr) && (selected.iccEnabled || selected.lutEnabled || selected.hdrLutEnabled))
    {
        selected.iccEnabled = selected.lutEnabled = selected.hdrLutEnabled = FALSE;
        hr = backend.SetSettings(BackendSettings(Effective(selected)));
    }
    if (FAILED(hr))
        return hr;
    settings = selected;
    PublishDisplayModes();
    Trace("Profile activated id=%ls monitor=%p HDRMode=%d brightness=%.4f",
          settings.displayProfile,
          monitor,
          settings.hdrMode,
          settings.brightness);
    profileMonitor = monitor;
    UpdateMotionSettings();
    refreshDirty = true;
    return S_OK;
}

bool Renderer::KeepDolbyVision(const VideoFrame& base) const
{
    return KeepsDolbyVision(base, dolbyVisionPreferred, dv.SourceInfo().profile);
}

void Renderer::UpdateMotionSettings()
{
    const auto effective = Effective(settings);
    // Switching Dolby Vision starts its timeline over (enhancement layer).
    if (dolbyVisionPreferred.exchange(!!effective.useDolbyVision) != !!effective.useDolbyVision)
        dv.ResetTimeline();
    // Switching Smooth Motion restarts the clock statistics.
    if (smoothEnabled.exchange(!!effective.smoothMotion) != !!effective.smoothMotion)
        backend.ResetClockMeasurement();
    presentAheadSetting = effective.presentAhead;
    cpuQueueSize = effective.cpuQueue;
    gpuQueueSize = effective.gpuQueue;
    motionRadius = BackendSettings(effective).motionRadius;
    motionLookahead = std::max(2, static_cast<int>(std::ceil(motionRadius.load())) + 1);
}

ContentProfiles::Video Renderer::ContentVideo(const std::vector<ContentProfiles::Profile>& profiles, bool readFile)
{
    ContentProfiles::Video video;
    MediaFormat current;
    REFERENCE_TIME base = 0;
    {
        CAutoLock render(&m_RendererLock);
        current = format;
        base = segment;
    }
    const auto& r = current.source;
    const int width = r.right > r.left ? int(r.right - r.left) : current.frame.width;
    const int height = r.bottom > r.top ? int(r.bottom - r.top) : std::abs(current.frame.height);
    video.lines = ContentProfiles::LineClass(width, height);
    video.fps = ContentProfiles::FrameRateClass(current.averageDuration);
    if (!video.lines)
        return video;
    // Dolby Vision may sit on a base layer of its own (Profile 7/8: HDR10,
    // HDR10+, SDR or HLG), which counts as well. The range shown comes first.
    const auto dvSource = dv.SourceInfo();
    const auto transfer = current.frame.color.transfer;
    std::wstring baseRange;
    if (dvSource.present && !dvSource.hdr10Base && dvSource.compatibility == 2)
        baseRange = L"SDR";
    else if (dvSource.present && !dvSource.hdr10Base && dvSource.compatibility == 4)
        baseRange = L"HLG";
    else if (dvSource.present && !dvSource.hdr10Base)
    {
        // Profile 5: no picture without Dolby Vision.
    }
    else if (transfer == PL_COLOR_TRC_HLG)
        baseRange = L"HLG";
    else if (dvSource.present || transfer == PL_COLOR_TRC_PQ ||
             (!pl_color_transfer_is_hdr(transfer) && dv.StaticHdrInfo().mastering))
    {
        baseRange = L"HDR10";
        // HDR10+ travels with the pictures: read the first one from the file,
        // only when a profile tells HDR10 and HDR10+ apart.
        if (readFile && ContentProfiles::SeparatesHdr10Plus(profiles))
        {
            bool seen, attached;
            REFERENCE_TIME first;
            {
                std::lock_guard guard(firstPictureLock);
                seen = firstPictureSeen;
                attached = firstPictureHdr10Plus;
                first = firstPictureStart;
            }
            std::vector<BYTE> plus;
            if (!attached)
            {
                ComPtr<IPin> upstream;
                m_pInputPin->ConnectedTo(&upstream);
                dv.FileMetadata(
                    m_pGraph, upstream.Get(), FileTime(seen ? first : 0, base, playbackRate), nullptr, &plus);
            }
            if (attached || !plus.empty())
                baseRange = L"HDR10+";
        }
    }
    else
        baseRange = L"SDR";
    if (dvSource.present && KeepDolbyVision(current.frame))
        video.ranges.push_back(L"DV");
    if (!baseRange.empty())
        video.ranges.push_back(baseRange);
    if (dvSource.present && (video.ranges.empty() || video.ranges.front() != L"DV"))
        video.ranges.push_back(L"DV");
    return video;
}

// Reads the profiles from disk and picks the one for the playing file on the
// display: the profile the open menu previews, else the one the file got at
// its start. Returns whether it changed; the caller applies it.
bool Renderer::SelectContentProfile(const wchar_t* display, bool decide)
{
    const auto profiles = ContentProfiles::Load();
    const ContentProfiles::Profile* automatic = nullptr;
    if (profileDecided)
    {
        automatic = decidedProfile.empty() ? nullptr : ContentProfiles::Find(profiles, decidedProfile);
        // Renamed or removed in the menu: decide again with what the start saw.
        if (!decidedProfile.empty() && !automatic)
        {
            automatic = ContentProfiles::Match(profiles, contentPath, display, decidedVideo);
            decidedProfile = automatic ? automatic->name : L"";
        }
    }
    else
    {
        const auto video = ContentVideo(profiles, decide);
        automatic = ContentProfiles::Match(profiles, contentPath, display, video);
        if (decide)
        {
            profileDecided = true;
            decidedProfile = automatic ? automatic->name : L"";
            decidedVideo = video;
            Trace("Content profile decided: %ls (%dp, %d fps, %ls)",
                  automatic ? automatic->name.c_str() : L"Main",
                  video.lines,
                  video.fps,
                  video.ranges.empty() ? L"unknown" : ContentProfiles::JoinList(video.ranges).c_str());
        }
    }
    // Not part of the decision: a file or ISO added in the menu applies at once.
    if (const auto* owner = contentBluray.id.empty() ? ContentProfiles::FileOwner(profiles, contentPath) : nullptr;
        owner && ContentProfiles::AllowsDisplay(*owner, display))
        automatic = owner;
    if (const auto* owner = ContentProfiles::BlurayOwner(profiles, contentBluray.id);
        owner && ContentProfiles::AllowsDisplay(*owner, display))
        automatic = owner;
    // The menu shows the profile of the playing video and may preview another
    // one on it. A renderer the player creates only for the menu has no video
    // and stays out of both.
    std::wstring preview;
    if (m_pGraph)
    {
        ContentProfiles::PublishPlaying(contentPath, automatic ? automatic->name : L"", contentBluray);
        preview = ContentProfiles::Preview(contentPath);
    }
    // A profile chosen with the shortcut, unless the menu previews one.
    const bool forced = preview.empty() && !forcedProfile.empty();
    if (forced)
        preview = forcedProfile;
    const auto* match = ContentProfiles::Resolve(profiles, preview, automatic);
    auto next = match ? *match : ContentProfiles::Profile{};
    backend.SetContentProfile(!preview.empty() ? (match ? next.name : std::wstring(L"Main")) +
                                                     (forced ? L" (shortcut)" : L" (menu preview)")
                              : match          ? next.name + L" (auto)"
                              : !profiles.empty() && contentPath.empty() ? L"Main (file path unknown)"
                                                                         : L"Main");
    if (next.name == contentProfile.name && next.overrides == contentProfile.overrides)
        return false;
    contentProfile = std::move(next);
    return true;
}

// Profiles are read again when playback starts and with every settings change,
// so edits in the Profiles page apply to the playing video right away.
void Renderer::UpdateContentProfile(IPin* peer)
{
    // Some players' built-in splitters keep the path to themselves along the
    // video chain; then accept the graph's only file source.
    auto path = SourcePath(m_pGraph, peer);
    if (path.empty())
        path = SourcePath(m_pGraph, nullptr);
    // A profile chosen by shortcut belongs to the file it was chosen for.
    // Another ISO mounted on the same drive can have the same path.
    auto bluray = BlurayDisc::Identify(path);
    if (!bluray.id.empty())
        Trace("Blu-ray recognised: id %.12ls", bluray.id.c_str());
    const bool newFile = path != contentPath || bluray.id != contentBluray.id;
    contentBluray = std::move(bluray);
    if (newFile)
    {
        forcedProfile.clear();
        folderLutFailed.clear();
        profileDecided = false;
    }
    contentPath = path;
    // The folder is looked at again each time, so a LUT copied there applies
    // on the next start. One the renderer could not read stays unused.
    auto lut = FolderLut::Find(path);
    if (!lut.path.empty() && lut.path == folderLutFailed)
        lut.path.clear();
    const bool lutChanged = lut.result != folderLut.result || lut.path != folderLut.path;
    folderLut = std::move(lut);
    if (path.empty() && TraceEnabled() && m_pGraph)
    {
        ComPtr<IEnumFilters> filters;
        ComPtr<IBaseFilter> filter;
        if (SUCCEEDED(m_pGraph->EnumFilters(&filters)))
            while (filters->Next(1, &filter, nullptr) == S_OK)
            {
                FILTER_INFO info = {};
                if (SUCCEEDED(filter->QueryFilterInfo(&info)) && info.pGraph)
                    info.pGraph->Release();
                ComPtr<IFileSourceFilter> source;
                Trace("Content profile: no file path; graph filter %ls file source=%d",
                      info.achName,
                      SUCCEEDED(filter.As(&source)));
                filter.Reset();
            }
    }
    const bool profileChanged = SelectContentProfile(settings.displayProfile, true);
    if (!profileChanged && !lutChanged)
    {
        if (newFile)
            AnnounceFolderLut(false);
        return;
    }
    bool unreadable = false;
    HRESULT applied = backend.SetSettings(BackendSettings(Effective(settings)));
    if (FAILED(applied) && Effective(settings).lutFromFolder && !folderLut.path.empty())
    {
        // Not a usable .cube file: keep the configured LUT for this video.
        Trace("LUT from the video folder rejected: %ls", folderLut.path.c_str());
        folderLutFailed = folderLut.path;
        folderLut.path.clear();
        unreadable = true;
        applied = backend.SetSettings(BackendSettings(Effective(settings)));
    }
    if (FAILED(applied))
    {
        Trace("Content profile %ls rejected by the renderer", contentProfile.name.c_str());
        contentProfile = {};
        backend.SetSettings(BackendSettings(settings));
    }
    else
        Trace("Content profile %ls (%zu settings), LUT from folder: %ls",
              contentProfile.name.empty() ? L"none" : contentProfile.name.c_str(),
              contentProfile.overrides.size(),
              folderLut.path.empty() ? L"none" : folderLut.path.c_str());
    if (newFile || unreadable)
        AnnounceFolderLut(unreadable);
    UpdateMotionSettings();
    PublishDisplayModes();
    refreshDirty = true;
}

void Renderer::AnnounceFolderLut(bool unreadable)
{
    if (!Effective(settings).lutFromFolder || folderLut.result == FolderLut::Result::NoPath)
        return;
    std::wstring message;
    if (unreadable)
        message = Tr(L"LUT in the video folder unreadable");
    else if (!folderLut.path.empty())
        message = Tr(L"LUT") + L": " + std::filesystem::path(folderLut.path).filename().wstring();
    else if (folderLut.result == FolderLut::Result::Several)
        message = Tr(L"Several LUTs in the video folder");
    else
        message = Tr(L"No LUT in the video folder");
    backend.ShowMessage(message);
    if (window && window->WindowExists())
        SetTimer(window->GetWindowHWND(), ShortcutMessageTimer, 2100, nullptr);
}

STDMETHODIMP Renderer::GetStatus(PlaceboStatus* out)
{
    if (!out)
        return E_POINTER;
    std::lock_guard stats(statusLock);
    *out = status;
    return S_OK;
}

STDMETHODIMP Renderer::GetDiagnostics(PlaceboDiagnostics* out)
{
    if (!out)
        return E_POINTER;
    if (out->size != sizeof(PlaceboDiagnostics))
        return E_INVALIDARG;
    std::lock_guard stats(statusLock);
    *out = diagnostics;
    return S_OK;
}

STDMETHODIMP Renderer::ReadPixels(int width, int height, BYTE* rgba, SIZE_T bytes)
{
    if (!rgba || width <= 0 || height <= 0 || static_cast<uint64_t>(width) * height * 4 > bytes)
        return E_INVALIDARG;
    std::vector<uint8_t> pixels;
    HRESULT hr = backend.RenderOffscreen(width, height, pixels);
    if (SUCCEEDED(hr))
    {
        if (pixels.size() > bytes)
            return E_OUTOFMEMORY;
        memcpy(rgba, pixels.data(), pixels.size());
    }
    return hr;
}

STDMETHODIMP Renderer::Flt_GetBin(LPCSTR field, LPVOID* value, unsigned* size)
{
    if (!field || !value || !size)
        return E_POINTER;
    *value = nullptr;
    *size = 0;
    if (!strcmp(field, "statsText"))
    {
        // The Ctrl+J text as plain UTF-16 (statsEnable switches it on), e.g.
        // for Tests/test_file_playback.cpp. Released with LocalFree.
        const auto text = Diagnostics::PlainStatistics(backend.StatisticsSnapshot());
        const size_t bytes = (text.size() + 1) * sizeof(wchar_t);
        const auto result = LocalAlloc(LMEM_FIXED, bytes);
        if (!result)
            return E_OUTOFMEMORY;
        memcpy(result, text.c_str(), bytes);
        *value = result;
        *size = static_cast<unsigned>(bytes);
        return S_OK;
    }
    if (strcmp(field, "displayedImage"))
        return E_INVALIDARG;
    CAutoLock guard(&m_InterfaceLock);
    RECT viewport = {};
    if (!window || !window->WindowExists() || !GetClientRect(window->GetWindowHWND(), &viewport))
        return VFW_E_NOT_CONNECTED;
    std::vector<uint8_t> dib;
    const HRESULT hr = CaptureDib(backend, viewport.right, viewport.bottom, true, dib);
    if (FAILED(hr))
        return hr;
    // MPC-BE's allocator presenter releases this DIB with LocalFree.
    const auto result = LocalAlloc(LMEM_FIXED, dib.size());
    if (!result)
        return E_OUTOFMEMORY;
    memcpy(result, dib.data(), dib.size());
    *value = result;
    *size = static_cast<unsigned>(dib.size());
    return S_OK;
}

STDMETHODIMP Renderer::Flt_GetBool(LPCSTR field, bool* value)
{
    if (!field || !value)
        return E_POINTER;
    Trace("Host Flt_GetBool %s", field);
    if (!strcmp(field, "doubleRate"))
    {
        *value = deinterlacingActive;
        return S_OK;
    }
    if (!strcmp(field, "statsEnable"))
    {
        *value = backend.StatisticsVisible();
        return S_OK;
    }
    if (!strcmp(field, "flip"))
    {
        *value = backend.Flip();
        return S_OK;
    }
    return E_INVALIDARG;
}

STDMETHODIMP Renderer::Flt_GetInt(LPCSTR field, int* value)
{
    if (!field || !value)
        return E_POINTER;
    Trace("Host Flt_GetInt %s", field);
    if (!strcmp(field, "renderType"))
    {
        *value = 11;
        return S_OK;
    }
    if (!strcmp(field, "rotation"))
    {
        *value = backend.Rotation();
        return S_OK;
    }
    if (!strcmp(field, "playbackState"))
    {
        *value = m_State;
        return S_OK;
    }
    return E_INVALIDARG;
}

STDMETHODIMP Renderer::Flt_GetInt64(LPCSTR field, __int64* value)
{
    if (!field || !value)
        return E_POINTER;
    if (!strcmp(field, "placeboStatsRtxFrames"))
    {
        *value = backend.RtxFrames();
        return S_OK;
    }
    if (!strcmp(field, "placeboStatsClockDeviationPpb"))
    {
        *value = backend.ClockDeviationPpb();
        return S_OK;
    }
    if (!strcmp(field, "placeboShaderCacheLoaded"))
    {
        *value = backend.CacheLoadedObjects();
        return S_OK;
    }
    if (!strcmp(field, "placeboShaderCacheObjects"))
    {
        *value = backend.CacheObjects();
        return S_OK;
    }
    // Stream start of the picture on screen (tests of frame stepping).
    if (!strcmp(field, "placeboFrameStart"))
    {
        *value = frameStart.load();
        return S_OK;
    }
    // Field order measured from the picture and whether it overrode the flags
    // (tests of GitHub issue 53): 0 none, 1 top field first, 2 bottom field first.
    if (!strcmp(field, "placeboFieldOrderDetected"))
    {
        *value = backend.DetectedFieldOrder();
        return S_OK;
    }
    if (!strcmp(field, "placeboFieldOrderCorrected"))
    {
        *value = backend.FieldOrderCorrected();
        return S_OK;
    }
    Trace("Host Flt_GetInt64 %s", field);
    if (!strncmp(field, "placeboStats", 12))
    {
        const auto stats = backend.Measurements();
        if (!strcmp(field, "placeboStatsSubmissions"))
            *value = stats.submissions;
        else if (!strcmp(field, "placeboStatsConfirmed"))
            *value = stats.confirmed;
        else if (!strcmp(field, "placeboStatsRepeats"))
        {
            if (!stats.countersAvailable)
                return E_ABORT;
            *value = stats.repeats;
        }
        else if (!strcmp(field, "placeboStatsGlitches"))
        {
            if (!stats.countersAvailable)
                return E_ABORT;
            *value = stats.glitches;
        }
        else if (!strcmp(field, "placeboStatsDrops"))
            *value = stats.drops;
        else if (!strcmp(field, "placeboStatsLeftOutTicks"))
            *value = static_cast<__int64>(leftOutTicks.load());
        else if (!strcmp(field, "placeboStatsGpuQueued"))
        {
            CAutoLock render(&m_RendererLock);
            *value = smoothBuffering ? static_cast<__int64>(motionQueue.size()) : 0;
        }
        else if (!strcmp(field, "placeboStatsTimingActive"))
            *value = stats.timing;
        else if (!strcmp(field, "placeboStatsPending"))
        {
            if (!stats.feedback)
                return E_ABORT;
            *value = stats.pending;
        }
        else if (!strcmp(field, "placeboStatsRenderGpuSamples"))
            *value = stats.renderGpuSamples;
        else
            return E_INVALIDARG;
        return S_OK;
    }
    if (!strcmp(field, "originalVideoSize"))
    {
        PlaceboStatus current;
        GetStatus(&current);
        SIZE dimensions = {current.width, current.height};
        if (backend.Rotation() % 180)
            std::swap(dimensions.cx, dimensions.cy);
        memcpy(value, &dimensions, sizeof(dimensions));
        return S_OK;
    }
    // Do not claim the version/features of the original MPC implementation.
    return E_INVALIDARG;
}

STDMETHODIMP Renderer::Flt_GetDouble(LPCSTR field, double* value)
{
    if (!field || !value)
        return E_POINTER;
    if (strncmp(field, "placeboStats", 12))
        return E_INVALIDARG;
    const auto stats = backend.Measurements();
    if (!strcmp(field, "placeboStatsRenderCpuMs"))
    {
        if (!stats.renderCpuSamples)
            return E_ABORT;
        *value = stats.renderCpuAverage;
    }
    else if (!strcmp(field, "placeboStatsRenderGpuMs"))
    {
        if (!stats.renderGpuSamples)
            return E_ABORT;
        *value = stats.renderGpuAverage;
    }
    else if (!strcmp(field, "placeboStatsPresentCpuMs"))
    {
        if (!stats.presentCpuSamples)
            return E_ABORT;
        *value = stats.presentCpuAverage;
    }
    else
        return E_INVALIDARG;
    return S_OK;
}

STDMETHODIMP Renderer::Flt_SetBool(LPCSTR field, bool value)
{
    if (!field)
        return E_POINTER;
    Trace("Host Flt_SetBool %s=%d", field, value);
    if (!strcmp(field, "flip"))
    {
        backend.SetFlip(value);
        if (window && window->WindowExists())
            PostMessageW(window->GetWindowHWND(), WM_PAINT, 0, 0);
        return S_OK;
    }
    if (!strcmp(field, "statsEnable"))
    {
        backend.ShowStatistics(value);
        // As with Ctrl+J: running playback picks up the change on its next frame.
        if (window && window->WindowExists())
            PostMessageW(window->GetWindowHWND(), WM_PAINT, 0, 0);
        return S_OK;
    }
    if (!strcmp(field, "cmd_redraw"))
    {
        if (value && window && window->WindowExists())
            PostMessageW(window->GetWindowHWND(), WM_PAINT, 0, 0);
        return S_OK;
    }
    return E_INVALIDARG;
}

STDMETHODIMP Renderer::Flt_SetBin(LPCSTR field, LPVOID value, int size)
{
    Trace("Host Flt_SetBin %s size=%d", field ? field : "(none)", size);
    if (!field || strcmp(field, "cmd_setHostGlsl"))
        return E_NOTIMPL;
    return backend.SetHostShader(static_cast<const char*>(value), size);
}

STDMETHODIMP Renderer::Flt_SetInt(LPCSTR field, int value)
{
    if (!field)
        return E_POINTER;
    Trace("Host Flt_SetInt %s=%d", field, value);
    if (strcmp(field, "rotation"))
        return E_INVALIDARG;
    const HRESULT hr = backend.SetRotation(value);
    if (SUCCEEDED(hr) && window && window->WindowExists())
        PostMessageW(window->GetWindowHWND(), WM_PAINT, 0, 0);
    return hr;
}
