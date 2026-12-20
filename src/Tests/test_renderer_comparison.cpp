// Plays a file with one renderer through the same player steps and writes what
// the player gets: the renderer's answers and the picture in the window. Only
// via Tests/compare_renderers.py, which runs it once per renderer and compares.
//   test_renderer_comparison FILE franky|mpcvr|evr OUT [--hw d3d11] [--slot N]
//     [--settle MS] [--dll FrankyRenderer.ax]
#include <windows.h>
#include <dshow.h>
#include <dvdmedia.h>
#include <d3d9.h>
#include <evr.h>
#include <mfidl.h>
#include <wrl/client.h>
#include <initguid.h>
#include "deps/lavfilters/include/LAVSplitterSettings.h"
#include "deps/lavfilters/include/LAVVideoSettings.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#pragma comment(lib, "strmiids.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "advapi32.lib")

using Microsoft::WRL::ComPtr;

static constexpr CLSID FrankyId = {0xb864e92a, 0x1bdf, 0x4da1, {0x90, 0x04, 0xcb, 0xf4, 0x67, 0xdf, 0x23, 0x9a}};
static constexpr CLSID MpcVrId = {0x71f080aa, 0x8661, 0x4093, {0xb1, 0x5e, 0x4f, 0x69, 0x03, 0xe7, 0x7d, 0x0a}};
static constexpr CLSID EvrId = {0xfa10746c, 0x9b63, 0x4b6c, {0xbc, 0x49, 0xfc, 0x30, 0x0e, 0xa5, 0xf2, 0x56}};
static constexpr CLSID SplitterId = {0xb98d13e7, 0x55db, 0x4385, {0xa3, 0x3d, 0x09, 0xfd, 0x1b, 0xa2, 0x63, 0x38}};
static constexpr CLSID DecoderId = {0xee30215d, 0x164f, 0x4a92, {0xa4, 0xeb, 0x9d, 0x4c, 0x13, 0x39, 0x0f, 0x9f}};
static constexpr GUID VideoRenderService = {
    0x1092a86c, 0xab1a, 0x459a, {0xa3, 0x36, 0x83, 0x1f, 0xbc, 0x4d, 0x11, 0xff}};

static FILE* report = nullptr;

static void Check(HRESULT hr, const char* what)
{
    if (SUCCEEDED(hr))
        return;
    printf("FAIL %s (%08lX)\n", what, static_cast<unsigned long>(hr));
    fflush(nullptr);
    ExitProcess(1);
}

static ComPtr<IBaseFilter> Create(const std::wstring& dll, const CLSID& id, const char* name)
{
    wchar_t path[MAX_PATH] = {};
    GetFullPathNameW(dll.c_str(), MAX_PATH, path, nullptr);
    const HMODULE module = LoadLibraryExW(path, nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    using Getter = HRESULT(WINAPI*)(REFCLSID, REFIID, void**);
    const auto getter = module ? reinterpret_cast<Getter>(GetProcAddress(module, "DllGetClassObject")) : nullptr;
    Check(getter ? S_OK : HRESULT_FROM_WIN32(GetLastError()), name);
    ComPtr<IClassFactory> factory;
    ComPtr<IBaseFilter> filter;
    Check(getter(id, IID_PPV_ARGS(&factory)), name);
    Check(factory->CreateInstance(nullptr, IID_PPV_ARGS(&filter)), name);
    return filter;
}

static void Free(AM_MEDIA_TYPE& type)
{
    CoTaskMemFree(type.pbFormat);
    if (type.pUnk)
        type.pUnk->Release();
    type = {};
}

// The first pin in this direction; an output pin must offer video.
static ComPtr<IPin> FindPin(IBaseFilter* filter, PIN_DIRECTION direction, bool videoOnly = false)
{
    ComPtr<IEnumPins> pins;
    Check(filter->EnumPins(&pins), "pins");
    for (ComPtr<IPin> pin; pins->Next(1, &pin, nullptr) == S_OK; pin.Reset())
    {
        PIN_DIRECTION found;
        pin->QueryDirection(&found);
        if (found != direction)
            continue;
        if (!videoOnly)
            return pin;
        ComPtr<IEnumMediaTypes> types;
        AM_MEDIA_TYPE* type = nullptr;
        if (SUCCEEDED(pin->EnumMediaTypes(&types)) && types->Next(1, &type, nullptr) == S_OK)
        {
            const bool video = type->majortype == MEDIATYPE_Video;
            Free(*type);
            CoTaskMemFree(type);
            if (video)
                return pin;
        }
    }
    return nullptr;
}

static void Pump(DWORD milliseconds)
{
    const DWORD start = GetTickCount();
    do
    {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        Sleep(5);
    } while (GetTickCount() - start < milliseconds);
}

struct Shot
{
    int width = 0, height = 0;
    std::vector<DWORD> pixels; // BGRA, top row first
};

// The window as the desktop composes it, also behind other windows.
static Shot Capture(HWND window)
{
    RECT client;
    GetClientRect(window, &client);
    Shot shot{int(client.right), int(client.bottom), std::vector<DWORD>(size_t(client.right) * client.bottom)};
    BITMAPINFO info = {};
    info.bmiHeader = {sizeof(BITMAPINFOHEADER), client.right, -client.bottom, 1, 32, BI_RGB};
    const HDC screen = GetDC(nullptr), memory = CreateCompatibleDC(screen);
    void* bits = nullptr;
    const HBITMAP bitmap = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    const auto old = SelectObject(memory, bitmap);
    PrintWindow(window, memory, PW_CLIENTONLY | PW_RENDERFULLCONTENT);
    GdiFlush();
    memcpy(shot.pixels.data(), bits, shot.pixels.size() * 4);
    SelectObject(memory, old);
    DeleteObject(bitmap);
    DeleteDC(memory);
    ReleaseDC(nullptr, screen);
    return shot;
}

// EVR draws into a window of the player, which has to ask it for repaints.
static IMFVideoDisplayControl* repaint = nullptr;
static RECT repaintTarget = {};

// It only draws the picture itself: the area around it is the player's.
static void ClearAround(HWND window)
{
    const HDC dc = GetDC(window);
    RECT client;
    GetClientRect(window, &client);
    ExcludeClipRect(dc, repaintTarget.left, repaintTarget.top, repaintTarget.right, repaintTarget.bottom);
    FillRect(dc, &client, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
    ReleaseDC(window, dc);
}

static LRESULT CALLBACK SurfaceProcedure(HWND window, UINT message, WPARAM w, LPARAM l)
{
    if (message == WM_ERASEBKGND)
        return 1;
    if (message == WM_PAINT && repaint)
    {
        PAINTSTRUCT paint;
        BeginPaint(window, &paint);
        EndPaint(window, &paint);
        ClearAround(window);
        repaint->RepaintVideo();
        return 0;
    }
    return DefWindowProcW(window, message, w, l);
}

static bool Blank(const Shot& shot)
{
    return std::all_of(shot.pixels.begin(), shot.pixels.end(), [](DWORD pixel) { return !(pixel & 0xf0f0f0); });
}

static void Save(const std::wstring& path, int width, int height, const void* pixels)
{
    FILE* file = nullptr;
    if (_wfopen_s(&file, path.c_str(), L"wb") || !file)
        Check(E_FAIL, "write picture");
    const int size[] = {width, height};
    fwrite(size, sizeof(size), 1, file);
    fwrite(pixels, 4, size_t(width) * height, file);
    fclose(file);
}

// One answer of the renderer: its name, result and values.
static void Answer(const char* when, const char* name, HRESULT hr, std::initializer_list<double> values = {})
{
    fprintf(report, "answer\t%s\t%s\t%08lX\t", when, name, static_cast<unsigned long>(hr));
    if (SUCCEEDED(hr))
        for (const double value : values)
            fprintf(report, "%.10g ", value);
    fputc('\n', report);
}

static void Answers(const char* when, IBasicVideo2* video, IVideoWindow* window, IMFVideoDisplayControl* display)
{
    if (display)
    {
        SIZE size = {}, aspect = {};
        const HRESULT hr = display->GetNativeVideoSize(&size, &aspect);
        Answer(when, "GetVideoSize", hr, {double(size.cx), double(size.cy)});
        Answer(when, "GetPreferredAspectRatio", hr, {double(aspect.cx), double(aspect.cy)});
        return;
    }
    long a = 0, b = 0, c = 0, d = 0;
    HRESULT hr = video->GetVideoSize(&a, &b);
    Answer(when, "GetVideoSize", hr, {double(a), double(b)});
    hr = video->GetPreferredAspectRatio(&a, &b);
    Answer(when, "GetPreferredAspectRatio", hr, {double(a), double(b)});
    hr = video->GetSourcePosition(&a, &b, &c, &d);
    Answer(when, "GetSourcePosition", hr, {double(a), double(b), double(c), double(d)});
    hr = video->GetDestinationPosition(&a, &b, &c, &d);
    Answer(when, "GetDestinationPosition", hr, {double(a), double(b), double(c), double(d)});
    Answer(when, "IsUsingDefaultSource", video->IsUsingDefaultSource());
    Answer(when, "IsUsingDefaultDestination", video->IsUsingDefaultDestination());
    REFTIME frame = 0;
    hr = video->get_AvgTimePerFrame(&frame);
    Answer(when, "AvgTimePerFrame", hr, {std::round(frame * 1e6) / 1e6});
    const auto number = [&](const char* name, HRESULT (STDMETHODCALLTYPE IBasicVideo::*get)(long*))
    {
        long value = 0;
        const HRESULT result = (video->*get)(&value);
        Answer(when, name, result, {double(value)});
    };
    number("VideoWidth", &IBasicVideo::get_VideoWidth);
    number("VideoHeight", &IBasicVideo::get_VideoHeight);
    number("SourceWidth", &IBasicVideo::get_SourceWidth);
    number("SourceHeight", &IBasicVideo::get_SourceHeight);
    number("DestinationLeft", &IBasicVideo::get_DestinationLeft);
    number("DestinationTop", &IBasicVideo::get_DestinationTop);
    number("DestinationWidth", &IBasicVideo::get_DestinationWidth);
    number("DestinationHeight", &IBasicVideo::get_DestinationHeight);
    hr = window->GetWindowPosition(&a, &b, &c, &d);
    Answer(when, "GetWindowPosition", hr, {double(a), double(b), double(c), double(d)});
    hr = window->GetMinIdealImageSize(&a, &b);
    Answer(when, "GetMinIdealImageSize", hr, {double(a), double(b)});
    hr = window->GetMaxIdealImageSize(&a, &b);
    Answer(when, "GetMaxIdealImageSize", hr, {double(a), double(b)});
    hr = window->get_Visible(&a);
    Answer(when, "Visible", hr, {double(a)});
    hr = window->get_AutoShow(&a);
    Answer(when, "AutoShow", hr, {double(a)});
    hr = window->get_WindowStyle(&a);
    Answer(when, "WindowStyle", hr, {double(a)});
    hr = window->get_FullScreenMode(&a);
    Answer(when, "FullScreenMode", hr, {double(a)});
}

// The still image a player saves.
static void StillImage(const std::wstring& out, IBasicVideo* video)
{
    long bytes = 0;
    HRESULT hr = video->GetCurrentImage(&bytes, nullptr);
    std::vector<long> image(size_t(std::max(bytes, 0L)) / sizeof(long) + 1);
    if (SUCCEEDED(hr))
        hr = video->GetCurrentImage(&bytes, image.data());
    const auto* header = reinterpret_cast<const BITMAPINFOHEADER*>(image.data());
    if (FAILED(hr) || bytes < long(sizeof(*header)) || header->biBitCount != 32)
    {
        Answer("still", "GetCurrentImage", FAILED(hr) ? hr : S_FALSE);
        return;
    }
    const int width = header->biWidth, height = abs(header->biHeight);
    Answer("still", "GetCurrentImage", hr, {double(width), double(height), double(header->biBitCount)});
    const auto* rows = reinterpret_cast<const DWORD*>(reinterpret_cast<const BYTE*>(header) + header->biSize);
    std::vector<DWORD> upright(size_t(width) * height);
    for (int y = 0; y < height; ++y)
        memcpy(
            &upright[size_t(y) * width], rows + size_t(header->biHeight > 0 ? height - 1 - y : y) * width, width * 4);
    Save(out + L"\\still.bin", width, height, upright.data());
}

int wmain(int argc, wchar_t** argv)
{
    if (argc < 4 || !GetEnvironmentVariableW(L"PLACEBO_RENDERER_TEST_ROOT", nullptr, 0))
    {
        puts("FAIL run through Tests/compare_renderers.py: on its own it would use the real settings");
        return 2;
    }
    const std::wstring file = argv[1], kind = argv[2], out = argv[3];
    std::wstring dll = L"build\\bin\\FrankyRenderer.ax";
    LAVHWAccel accel = HWAccel_None;
    int slot = 0;
    DWORD settle = 400;
    for (int i = 4; i + 1 < argc; i += 2)
    {
        const std::wstring option = argv[i];
        if (option == L"--hw")
            accel = !wcscmp(argv[i + 1], L"d3d11") ? HWAccel_D3D11 : HWAccel_None;
        else if (option == L"--slot")
            slot = _wtoi(argv[i + 1]);
        else if (option == L"--settle")
            settle = DWORD(_wtoi(argv[i + 1]));
        else if (option == L"--dll")
            dll = argv[i + 1];
    }
    const bool franky = kind == L"franky", evr = kind == L"evr";
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    Check(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED), "COM");
    if (!franky)
    {
        // The reference uses its defaults, never the user's settings for it.
        wchar_t root[128] = {};
        GetEnvironmentVariableW(L"PLACEBO_RENDERER_TEST_ROOT", root, 128);
        HKEY key = nullptr;
        Check(HRESULT_FROM_WIN32(
                  RegCreateKeyExW(HKEY_CURRENT_USER, root, 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &key, nullptr)),
              "test settings");
        Check(HRESULT_FROM_WIN32(RegOverridePredefKey(HKEY_CURRENT_USER, key)), "test settings");
    }
    if (_wfopen_s(&report, (out + L"\\report.txt").c_str(), L"w") || !report)
        Check(E_FAIL, "write report");

    const std::wstring lav = L"deps\\lavfilters\\";
    const auto source = Create(lav + L"LAVSplitter.ax", SplitterId, "LAV Splitter Source");
    const auto decoder = Create(lav + L"LAVVideo.ax", DecoderId, "LAV Video");
    ComPtr<IBaseFilter> renderer;
    if (evr)
        Check(CoCreateInstance(EvrId, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&renderer)), "EVR");
    else
        renderer = franky ? Create(dll, FrankyId, "FrankyRenderer")
                          : Create(L"deps\\mpcvr\\MpcVideoRenderer64.ax", MpcVrId, "MPC Video Renderer");
    ComPtr<ILAVFSettings> splitterSettings;
    Check(source.As(&splitterSettings), "LAV Splitter settings");
    splitterSettings->SetRuntimeConfig(TRUE);
    ComPtr<ILAVVideoSettings> decoderSettings;
    Check(decoder.As(&decoderSettings), "LAV Video settings");
    decoderSettings->SetRuntimeConfig(TRUE);
    decoderSettings->SetHWAccel(accel);

    ComPtr<IGraphBuilder> graph;
    Check(CoCreateInstance(CLSID_FilterGraph, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&graph)), "graph");
    Check(graph->AddFilter(source.Get(), L"LAV Splitter Source"), "add source");
    ComPtr<IFileSourceFilter> load;
    Check(source.As(&load), "file source");
    Check(load->Load(file.c_str(), nullptr), "open file");
    Check(graph->AddFilter(decoder.Get(), L"LAV Video Decoder"), "add decoder");
    Check(graph->AddFilter(renderer.Get(), L"Renderer"), "add renderer");

    // A quarter of the screen for each run, so no window covers another.
    RECT work;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    const int cellW = (work.right - work.left) / 2, cellH = (work.bottom - work.top) / 2;
    const int baseW = std::min(960, cellW - 40) & ~1, baseH = std::min(540, cellH - 60) & ~1;
    WNDCLASSW cls = {};
    cls.lpfnWndProc = DefWindowProcW;
    cls.hInstance = GetModuleHandleW(nullptr);
    cls.lpszClassName = L"RendererComparison";
    cls.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    RegisterClassW(&cls);
    const HWND host = CreateWindowExW(WS_EX_NOACTIVATE,
                                      cls.lpszClassName,
                                      (L"Renderer comparison: " + kind).c_str(),
                                      WS_POPUP | WS_CLIPCHILDREN,
                                      work.left + slot % 2 * cellW + 10,
                                      work.top + slot / 2 % 2 * cellH + 10,
                                      baseW,
                                      baseH,
                                      nullptr,
                                      nullptr,
                                      cls.hInstance,
                                      nullptr);
    ShowWindow(host, SW_SHOWNOACTIVATE);

    HWND surface = nullptr;
    ComPtr<IMFVideoDisplayControl> display;
    ComPtr<IBasicVideo2> video;
    ComPtr<IVideoWindow> window;
    if (evr)
    {
        ComPtr<IMFGetService> service;
        Check(renderer.As(&service), "EVR service");
        Check(service->GetService(VideoRenderService, IID_PPV_ARGS(&display)), "EVR display control");
        cls.lpfnWndProc = SurfaceProcedure;
        cls.lpszClassName = L"RendererComparisonSurface";
        cls.hbrBackground = nullptr;
        RegisterClassW(&cls);
        surface = CreateWindowExW(0,
                                  cls.lpszClassName,
                                  nullptr,
                                  WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
                                  0,
                                  0,
                                  baseW,
                                  baseH,
                                  host,
                                  nullptr,
                                  cls.hInstance,
                                  nullptr);
        Check(display->SetVideoWindow(surface), "EVR window");
        repaint = display.Get();
        display->SetAspectRatioMode(MFVideoARMode_None);
    }
    else
    {
        Check(renderer.As(&video), "IBasicVideo2");
        Check(renderer.As(&window), "IVideoWindow");
        Answers("not connected", video.Get(), window.Get(), nullptr);
    }
    const auto stream = FindPin(source.Get(), PINDIR_OUTPUT, true);
    Check(stream ? S_OK : E_FAIL, "video stream");
    Check(graph->ConnectDirect(stream.Get(), FindPin(decoder.Get(), PINDIR_INPUT).Get(), nullptr), "connect decoder");
    const auto input = FindPin(renderer.Get(), PINDIR_INPUT);
    Check(graph->ConnectDirect(FindPin(decoder.Get(), PINDIR_OUTPUT).Get(), input.Get(), nullptr), "connect renderer");
    if (window)
    {
        Check(window->put_Owner(reinterpret_cast<OAHWND>(host)), "owner");
        // MPC Video Renderer sets its style itself and refuses.
        window->put_WindowStyle(WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN);
        window->put_MessageDrain(reinterpret_cast<OAHWND>(host));
        Answers("connected", video.Get(), window.Get(), nullptr);
    }

    ComPtr<IMediaControl> control;
    ComPtr<IMediaSeeking> seeking;
    Check(graph.As(&control), "control");
    Check(graph.As(&seeking), "seeking");
    LONGLONG duration = 0;
    seeking->GetDuration(&duration);

    // The window and the picture in it, placed as MPC-HC does: from the size
    // and the aspect ratio the renderer reports.
    int clientW = baseW, clientH = baseH;
    double zoom = 1;
    const auto place = [&]
    {
        SetWindowPos(host, nullptr, 0, 0, clientW, clientH, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        long w = 0, h = 0, x = 0, y = 0;
        if (display)
        {
            SIZE size = {}, aspect = {};
            display->GetNativeVideoSize(&size, &aspect);
            w = size.cx, h = size.cy, x = aspect.cx, y = aspect.cy;
        }
        else
        {
            video->GetVideoSize(&w, &h);
            video->GetPreferredAspectRatio(&x, &y);
        }
        if (w <= 0 || h <= 0)
            return;
        const double aspect = x > 0 && y > 0 ? double(x) / y : double(w) / h;
        double height = clientH, width = height * aspect;
        if (width > clientW)
            width = clientW, height = width / aspect;
        width *= zoom, height *= zoom;
        const long left = std::lround((clientW - width) / 2), top = std::lround((clientH - height) / 2);
        RECT target = {left, top, left + std::lround(width), top + std::lround(height)};
        if (display)
        {
            MoveWindow(surface, 0, 0, clientW, clientH, FALSE);
            display->SetVideoPosition(nullptr, &target);
            repaintTarget = target;
            ClearAround(surface);
            display->RepaintVideo();
        }
        else
        {
            window->SetWindowPosition(0, 0, clientW, clientH);
            video->SetDefaultSourcePosition();
            video->SetDestinationPosition(
                target.left, target.top, target.right - target.left, target.bottom - target.top);
        }
    };
    const auto seek = [&](int percent)
    {
        LONGLONG position = duration * percent / 100;
        seeking->SetPositions(&position, AM_SEEKING_AbsolutePositioning, nullptr, AM_SEEKING_NoPositioning);
    };
    int index = 0;
    // A black picture can be the film's: only the first one gets long to appear.
    DWORD patience = 6000;
    // The picture once it no longer changes; how long that took.
    const auto picture = [&](const char* name)
    {
        OAFilterState state = State_Stopped;
        const DWORD start = GetTickCount();
        while (control->GetState(0, &state) == VFW_S_STATE_INTERMEDIATE && GetTickCount() - start < 10000)
            Pump(10);
        place();
        const DWORD ready = GetTickCount();
        DWORD changed = ready;
        Shot last = Capture(host);
        while (GetTickCount() - ready < settle + patience)
        {
            Pump(60);
            Shot next = Capture(host);
            if (next.pixels != last.pixels)
                changed = GetTickCount();
            last = std::move(next);
            if (GetTickCount() - changed > settle && !Blank(last))
                break;
        }
        patience = 1500;
        Save(out + L"\\" + std::to_wstring(index) + L".bin", last.width, last.height, last.pixels.data());
        fprintf(report, "picture\t%d\t%s\t%lu\n", index++, name, changed - start);
        fflush(report);
    };

    AM_MEDIA_TYPE type = {};
    const auto format = [&]
    {
        if (FAILED(input->ConnectionMediaType(&type)) || !type.pbFormat)
            return;
        const bool second = type.formattype == FORMAT_VideoInfo2;
        const auto* info2 = reinterpret_cast<const VIDEOINFOHEADER2*>(type.pbFormat);
        const auto& header =
            second ? info2->bmiHeader : reinterpret_cast<const VIDEOINFOHEADER*>(type.pbFormat)->bmiHeader;
        char code[5] = {};
        memcpy(code, &type.subtype.Data1, 4);
        const bool text = std::all_of(code, code + 4, [](char c) { return c >= 32 && c < 127; });
        // 15 is PQ and 16 HLG (MFVideoTransferFunction).
        const unsigned transfer = second && info2->dwControlFlags & 2 ? info2->dwControlFlags >> 27 : 0;
        fprintf(report,
                "format\t%s\t%ldx%ld\t%u\t%d\n",
                text ? code : "RGB",
                header.biWidth,
                header.biHeight,
                transfer,
                second && info2->dwInterlaceFlags & 1);
        Free(type);
    };

    seek(10);
    place();
    Check(control->Pause(), "pause");
    picture("first picture");
    format();
    Answers("paused", video.Get(), window.Get(), display.Get());
    if (video)
        StillImage(out, video.Get());
    clientW = baseW, clientH = baseH * 3 / 4;
    picture("wide window");
    clientW = baseW / 2, clientH = baseH;
    picture("tall window");
    clientW = baseW - 1, clientH = baseH - 1;
    picture("odd window size");
    clientW = baseW, clientH = baseH, zoom = 1.3;
    picture("zoomed 130 %");
    zoom = .6;
    picture("smaller than the window");
    zoom = 1;
    if (video)
    {
        // A part of the picture over the whole area.
        place();
        long w = 0, h = 0;
        video->GetVideoSize(&w, &h);
        Answer("source", "SetSourcePosition part", video->SetSourcePosition(w / 4, h / 4, w / 2, h / 2));
        Answer("source", "SetSourcePosition too large", video->SetSourcePosition(0, 0, w * 2, h));
        Answer("source", "SetDestinationPosition empty", video->SetDestinationPosition(0, 0, 0, 0));
        Answers("source", video.Get(), window.Get(), nullptr);
        Answer("source", "SetDefaultSourcePosition", video->SetDefaultSourcePosition());
        Answer("source", "SetDefaultDestinationPosition", video->SetDefaultDestinationPosition());
        Answers("default", video.Get(), window.Get(), nullptr);
    }
    seek(50);
    picture("seek while paused");
    Check(control->Run(), "run");
    Pump(700);
    Check(control->Pause(), "pause again");
    seek(30);
    picture("seek after playing");
    Check(control->Run(), "run");
    seek(60);
    Pump(500);
    Check(control->Stop(), "stop");
    seek(20);
    Check(control->Pause(), "pause after stop");
    picture("pause after stop");
    Answers("after stop", video.Get(), window.Get(), display.Get());

    control->Stop();
    if (window)
    {
        window->put_Visible(OAFALSE);
        window->put_Owner(0);
    }
    fputs("done\n", report);
    fclose(report);
    puts("PASS pictures and answers written");
    fflush(stdout);
    // Reference renderers may hang in their teardown without a message loop.
    TerminateProcess(GetCurrentProcess(), 0);
}
