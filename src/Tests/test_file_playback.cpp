// Plays a real video file through LAV Splitter and LAV Video into the renderer,
// without a player, and reports at several places in the file what Ctrl+J
// shows and what the picture looks like. LAV Filters comes from
// src/deps/lavfilters (Tools/fetch_test_filters.py), loaded without
// registration, so it works whether LAV Filters is installed or not.
//
// Run it through Tests/run_tests.py --play FILE, which gives it disposable
// settings; on its own it refuses to start, as it would use the real ones.
//
//   test_file_playback FILE [--at 10,50,90] [--seconds 3] [--hw d3d11|dxva2|none]
//                      [--dll FrankyRenderer.ax] [--lav DIR]
#include <windows.h>
#include <dshow.h>
#include <wrl/client.h>
#include "DirectShow/Include/FilterInterfaces.h"
#include "Renderer/Diagnostics.h"
#include <initguid.h>
#include "deps/lavfilters/include/LAVSplitterSettings.h"
#include "deps/lavfilters/include/LAVVideoSettings.h"
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <string>
#include <vector>
#pragma comment(lib, "strmiids.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "user32.lib")

using Microsoft::WRL::ComPtr;

static constexpr CLSID CLSID_FrankyRenderer = {
    0xb864e92a, 0x1bdf, 0x4da1, {0x90, 0x04, 0xcb, 0xf4, 0x67, 0xdf, 0x23, 0x9a}};
static constexpr CLSID CLSID_LAVSplitterSource = {
    0xb98d13e7, 0x55db, 0x4385, {0xa3, 0x3d, 0x09, 0xfd, 0x1b, 0xa2, 0x63, 0x38}};
static constexpr CLSID CLSID_LAVVideo = {0xee30215d, 0x164f, 0x4a92, {0xa4, 0xeb, 0x9d, 0x4c, 0x13, 0x39, 0x0f, 0x9f}};

static void Fail(const char* what, HRESULT hr = E_FAIL)
{
    printf("FAIL %s (%08lX)\n", what, static_cast<unsigned long>(hr));
    exit(1);
}

static void Check(HRESULT hr, const char* what)
{
    if (FAILED(hr))
        Fail(what, hr);
}

static std::wstring Folder(const std::wstring& path)
{
    return path.substr(0, path.find_last_of(L"\\/") + 1);
}

// UTF-8 for the output: printf's %ls stops at the first character outside
// the C locale, such as the arrows and dots in the statistics.
static std::string Utf8(const std::wstring& text)
{
    std::string out(WideCharToMultiByte(CP_UTF8, 0, text.c_str(), int(text.size()), nullptr, 0, nullptr, nullptr), 0);
    WideCharToMultiByte(CP_UTF8, 0, text.c_str(), int(text.size()), out.data(), int(out.size()), nullptr, nullptr);
    return out;
}

static std::wstring FullPath(const std::wstring& path)
{
    wchar_t full[MAX_PATH];
    const DWORD size = GetFullPathNameW(path.c_str(), MAX_PATH, full, nullptr);
    return size && size < MAX_PATH ? full : path;
}

// A filter from a DLL that is not registered: its class factory directly.
static ComPtr<IBaseFilter> Create(const std::wstring& dll, const CLSID& id, const char* name)
{
    // LAV loads its own FFmpeg next to it; players load LAV before the
    // renderer, so the renderer uses those as well, as here.
    HMODULE module = LoadLibraryExW(FullPath(dll).c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!module)
    {
        printf("FAIL load %s from %s (%lu)\n", name, Utf8(dll).c_str(), GetLastError());
        exit(1);
    }
    using Getter = HRESULT(WINAPI*)(REFCLSID, REFIID, void**);
    const auto getter = reinterpret_cast<Getter>(GetProcAddress(module, "DllGetClassObject"));
    if (!getter)
        Fail(name);
    ComPtr<IClassFactory> factory;
    Check(getter(id, IID_PPV_ARGS(&factory)), name);
    ComPtr<IBaseFilter> filter;
    Check(factory->CreateInstance(nullptr, IID_PPV_ARGS(&filter)), name);
    return filter;
}

static ComPtr<IPin> FindPin(IBaseFilter* filter, PIN_DIRECTION direction, const GUID* major)
{
    ComPtr<IEnumPins> pins;
    Check(filter->EnumPins(&pins), "pins");
    ComPtr<IPin> pin;
    while (pins->Next(1, &pin, nullptr) == S_OK)
    {
        PIN_DIRECTION found;
        pin->QueryDirection(&found);
        if (found == direction)
        {
            if (!major)
                return pin;
            ComPtr<IEnumMediaTypes> types;
            if (SUCCEEDED(pin->EnumMediaTypes(&types)))
            {
                AM_MEDIA_TYPE* type = nullptr;
                while (types->Next(1, &type, nullptr) == S_OK)
                {
                    const bool match = type->majortype == *major;
                    if (type->cbFormat)
                        CoTaskMemFree(type->pbFormat);
                    if (type->pUnk)
                        type->pUnk->Release();
                    CoTaskMemFree(type);
                    if (match)
                        return pin;
                }
            }
        }
        pin.Reset();
    }
    return nullptr;
}

static void Pump(DWORD milliseconds, IMediaEventEx* events)
{
    const DWORD start = GetTickCount();
    while (GetTickCount() - start < milliseconds)
    {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        long code;
        LONG_PTR a, b;
        while (events && events->GetEvent(&code, &a, &b, 0) == S_OK)
        {
            if (code == EC_ERRORABORT || code == EC_ERRORABORTEX)
                printf("FAIL graph aborted (%08lX)\n", static_cast<unsigned long>(a));
            events->FreeEventParams(code, a, b);
            if (code == EC_ERRORABORT || code == EC_ERRORABORTEX)
                exit(1);
        }
        Sleep(10);
    }
}

// What the picture looks like: average colour and how much of it is black.
struct Picture
{
    int width = 0, height = 0;
    double red = 0, green = 0, blue = 0, black = 0;
};

static Picture Look(IBasicVideo* video)
{
    Picture result;
    long size = 0;
    if (FAILED(video->GetCurrentImage(&size, nullptr)) || size <= long(sizeof(BITMAPINFOHEADER)))
        return result;
    std::vector<long> image((size + sizeof(long) - 1) / sizeof(long));
    if (FAILED(video->GetCurrentImage(&size, image.data())))
        return result;
    const auto* header = reinterpret_cast<const BITMAPINFOHEADER*>(image.data());
    const auto* pixels = reinterpret_cast<const BYTE*>(image.data()) + header->biSize;
    result.width = header->biWidth;
    result.height = abs(header->biHeight);
    const size_t count = size_t(result.width) * result.height;
    if (header->biBitCount != 32 || !count)
        return result;
    double black = 0;
    for (size_t i = 0; i < count; ++i)
    {
        const BYTE b = pixels[i * 4], g = pixels[i * 4 + 1], r = pixels[i * 4 + 2];
        result.red += r;
        result.green += g;
        result.blue += b;
        black += r < 16 && g < 16 && b < 16;
    }
    result.red /= count;
    result.green /= count;
    result.blue /= count;
    result.black = black / count;
    return result;
}

static std::wstring StatisticsText(IExFilterConfig* config)
{
    void* data = nullptr;
    unsigned size = 0;
    if (FAILED(config->Flt_GetBin("statsText", &data, &size)) || !data)
        return L"(no statistics)";
    std::wstring text(static_cast<const wchar_t*>(data), size / sizeof(wchar_t));
    LocalFree(data);
    while (!text.empty() && !text.back())
        text.pop_back();
    // A stray NUL inside would cut the printed text short; make it visible.
    for (auto& c : text)
        if (!c)
            c = L'\x2400';
    return text;
}

int wmain(int argc, wchar_t** argv)
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    wchar_t root[8];
    if (!GetEnvironmentVariableW(L"PLACEBO_RENDERER_TEST_ROOT", root, 8))
    {
        puts("FAIL run through Tests/run_tests.py --play FILE: on its own it would use the real settings");
        return 2;
    }
    wchar_t executable[MAX_PATH];
    GetModuleFileNameW(nullptr, executable, MAX_PATH);
    std::wstring file, renderer = Folder(executable) + L"FrankyRenderer.ax",
                       lav = Folder(executable) + L"..\\..\\deps\\lavfilters\\";
    std::vector<double> places = {10, 50, 90};
    double seconds = 3;
    bool pauseRedraw = false;
    LAVHWAccel accel = HWAccel_D3D11;
    for (int i = 1; i < argc; ++i)
    {
        const std::wstring a = argv[i];
        const bool more = i + 1 < argc;
        if (a == L"--dll" && more)
            renderer = argv[++i];
        else if (a == L"--lav" && more)
            lav = std::wstring(argv[++i]) + L"\\";
        else if (a == L"--pause-redraw")
            pauseRedraw = true;
        else if (a == L"--seconds" && more)
            seconds = _wtof(argv[++i]);
        else if (a == L"--hw" && more)
        {
            const std::wstring mode = argv[++i];
            accel = mode == L"none" ? HWAccel_None : mode == L"dxva2" ? HWAccel_DXVA2CopyBack : HWAccel_D3D11;
        }
        else if (a == L"--at" && more)
        {
            places.clear();
            for (wchar_t* next = argv[++i]; *next;)
            {
                places.push_back(wcstod(next, &next));
                next += *next == L',';
            }
        }
        else
            file = a;
    }
    if (file.empty() || GetFileAttributesW(file.c_str()) == INVALID_FILE_ATTRIBUTES)
    {
        printf("FAIL no such file: %s\n", Utf8(file).c_str());
        return 2;
    }
    Check(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED), "COM");

    auto source = Create(lav + L"LAVSplitter.ax", CLSID_LAVSplitterSource, "LAV Splitter Source");
    auto video = Create(lav + L"LAVVideo.ax", CLSID_LAVVideo, "LAV Video");
    auto franky = Create(renderer, CLSID_FrankyRenderer, "FrankyRenderer");
    // Runtime settings only: the user's LAV settings stay as they are.
    ComPtr<ILAVFSettings> splitterSettings;
    if (SUCCEEDED(source.As(&splitterSettings)))
        splitterSettings->SetRuntimeConfig(TRUE);
    ComPtr<ILAVVideoSettings> videoSettings;
    Check(video.As(&videoSettings), "LAV Video settings");
    videoSettings->SetRuntimeConfig(TRUE);
    videoSettings->SetHWAccel(accel);

    ComPtr<IGraphBuilder> graph;
    Check(CoCreateInstance(CLSID_FilterGraph, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&graph)), "graph");
    Check(graph->AddFilter(source.Get(), L"LAV Splitter Source"), "add source");
    ComPtr<IFileSourceFilter> load;
    Check(source.As(&load), "file source");
    Check(load->Load(file.c_str(), nullptr), "open file");
    Check(graph->AddFilter(video.Get(), L"LAV Video Decoder"), "add decoder");
    Check(graph->AddFilter(franky.Get(), L"FrankyRenderer"), "add renderer");
    const auto stream = FindPin(source.Get(), PINDIR_OUTPUT, &MEDIATYPE_Video);
    if (!stream)
        Fail("no video stream");
    Check(graph->ConnectDirect(stream.Get(), FindPin(video.Get(), PINDIR_INPUT, nullptr).Get(), nullptr),
          "connect decoder");
    Check(graph->ConnectDirect(FindPin(video.Get(), PINDIR_OUTPUT, nullptr).Get(),
                               FindPin(franky.Get(), PINDIR_INPUT, nullptr).Get(),
                               nullptr),
          "connect renderer");

    WNDCLASSW cls = {};
    cls.lpfnWndProc = DefWindowProcW;
    cls.hInstance = GetModuleHandleW(nullptr);
    cls.lpszClassName = L"FrankyFilePlayback";
    cls.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    RegisterClassW(&cls);
    HWND host = CreateWindowExW(0,
                                cls.lpszClassName,
                                L"FrankyRenderer file playback check",
                                WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                40,
                                40,
                                1280,
                                720,
                                nullptr,
                                nullptr,
                                cls.hInstance,
                                nullptr);
    RECT client;
    GetClientRect(host, &client);
    ComPtr<IVideoWindow> window;
    Check(graph.As(&window), "video window");
    Check(window->put_Owner(reinterpret_cast<OAHWND>(host)), "owner");
    Check(window->put_WindowStyle(WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN), "style");
    Check(window->SetWindowPosition(0, 0, client.right, client.bottom), "position");

    ComPtr<IExFilterConfig> config;
    Check(franky.As(&config), "renderer host interface");
    Check(config->Flt_SetBool("statsEnable", true), "Ctrl+J");
    ComPtr<IPlaceboDiagnostics> diagnostics;
    Check(franky.As(&diagnostics), "renderer diagnostics");
    ComPtr<IBasicVideo2> picture;
    Check(franky.As(&picture), "renderer picture");
    ComPtr<IMediaControl> control;
    ComPtr<IMediaSeeking> seeking;
    ComPtr<IMediaEventEx> events;
    Check(graph.As(&control), "control");
    Check(graph.As(&seeking), "seeking");
    Check(graph.As(&events), "events");
    LONGLONG duration = 0;
    seeking->GetDuration(&duration);
    printf("File %s, %.1f s, LAV hardware decoding %s\n",
           Utf8(file).c_str(),
           duration / 1e7,
           accel == HWAccel_None    ? "off"
           : accel == HWAccel_D3D11 ? "D3D11"
                                    : "DXVA2 copy-back");

    bool failed = false;
    for (double place : places)
    {
        LONGLONG position = static_cast<LONGLONG>(duration * place / 100);
        Check(seeking->SetPositions(&position, AM_SEEKING_AbsolutePositioning, nullptr, AM_SEEKING_NoPositioning),
              "seek");
        PlaceboDiagnostics before;
        diagnostics->GetDiagnostics(&before);
        Check(control->Run(), "play");
        Pump(static_cast<DWORD>(seconds * 1000), events.Get());
        PlaceboDiagnostics after;
        diagnostics->GetDiagnostics(&after);
        // Ctrl+J first: the still image is drawn off screen, and the
        // statistics would then briefly describe that drawing.
        if (pauseRedraw)
        {
            // Issue 76: pause, then the player shows its controls and asks for
            // redraws with the same window position (MPC-HC fullscreen).
            const auto playing = Look(picture.Get());
            printf("Playing: average R %.0f G %.0f B %.0f, black %.0f%%\n",
                   playing.red,
                   playing.green,
                   playing.blue,
                   playing.black * 100);
            Check(control->Pause(), "pause");
            Pump(400, events.Get());
            for (int i = 0; i < 6; ++i)
            {
                window->SetWindowPosition(0, 0, client.right, client.bottom);
                // MPC-HC sends a new video rectangle when its fullscreen
                // controls appear (issue 76: the held picture lost a plane).
                const long inset = i % 2 ? 40 : 0;
                picture->SetDestinationPosition(inset, 0, client.right - 2 * inset, client.bottom);
                config->Flt_SetBool("cmd_redraw", true);
                Pump(250, events.Get());
                const auto paused = Look(picture.Get());
                printf("Paused redraw %d: average R %.0f G %.0f B %.0f, black %.0f%%\n",
                       i,
                       paused.red,
                       paused.green,
                       paused.blue,
                       paused.black * 100);
                if ((playing.black < .9 && paused.black > .98) || std::abs(paused.red - playing.red) +
                                                                          std::abs(paused.green - playing.green) +
                                                                          std::abs(paused.blue - playing.blue) >
                                                                      30)
                {
                    printf("FAIL paused redraw %d lost the picture\n", i);
                    failed = true;
                }
            }
            picture->SetDefaultDestinationPosition();
            Check(control->Run(), "resume");
            Pump(1000, events.Get());
        }
        const auto text = StatisticsText(config.Get());
        const auto look = Look(picture.Get());
        printf("\n== at %.0f%% (%.1f s): %llu new frames, result %08lX\n",
               place,
               position / 1e7,
               static_cast<unsigned long long>(after.frames - before.frames),
               static_cast<unsigned long>(after.result));
        printf("Picture %dx%d: average R %.0f G %.0f B %.0f, black %.0f%%\n",
               look.width,
               look.height,
               look.red,
               look.green,
               look.blue,
               look.black * 100);
        printf("%s\n", Utf8(text).c_str());
        if (after.frames <= before.frames || FAILED(after.result))
        {
            printf("FAIL no playback at %.0f%%\n", place);
            failed = true;
        }
        // Player, still image and Ctrl+J must agree on the visible size
        // (decoder rows wider than the picture, issue #70).
        long width = 0, height = 0;
        picture->GetVideoSize(&width, &height);
        const std::wstring size = L"Size: " + std::to_wstring(width) + L"×" + std::to_wstring(height) + L" ";
        if (width != look.width || height != look.height || text.find(size) == std::wstring::npos)
        {
            printf("FAIL sizes differ: player %ldx%ld, still image %dx%d\n", width, height, look.width, look.height);
            failed = true;
        }
        // The drawn picture keeps the file's shape, also with cropped black
        // bars and wider decoder rows: expected = aspect x crop share.
        long aspectX = 0, aspectY = 0;
        int sourceW = 0, sourceH = 0, drawnW = 0, drawnH = 0, x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        const auto sizeRow = text.find(L"Size: "), cropRow = text.find(L"Crop: ");
        if (FAILED(picture->GetPreferredAspectRatio(&aspectX, &aspectY)) || sizeRow == std::wstring::npos ||
            cropRow == std::wstring::npos ||
            swscanf_s(text.c_str() + sizeRow, L"Size: %d×%d → %d×%d", &sourceW, &sourceH, &drawnW, &drawnH) != 4 ||
            swscanf_s(text.c_str() + cropRow, L"Crop: %d,%d,%d,%d", &x0, &y0, &x1, &y1) != 4 || aspectY <= 0 ||
            sourceW <= 0 || sourceH <= 0 || drawnH <= 0 || y1 <= y0)
        {
            printf("FAIL aspect ratio not readable\n");
            failed = true;
        }
        else
        {
            const double expected =
                double(aspectX) / aspectY * (double(x1 - x0) / sourceW) / (double(y1 - y0) / sourceH);
            const double drawn = double(drawnW) / drawnH;
            printf("Aspect: drawn %.4f, expected %.4f (file %ld:%ld)\n", drawn, expected, aspectX, aspectY);
            if (std::abs(drawn / expected - 1) > .005)
            {
                printf("FAIL picture %.1f %% too %s\n",
                       std::abs(drawn / expected - 1) * 100,
                       drawn < expected ? "narrow" : "wide");
                failed = true;
            }
        }
    }
    control->Stop();
    window->put_Visible(OAFALSE);
    window->put_Owner(0);
    DestroyWindow(host);
    if (failed)
        return 1;
    printf("\nPASS file playback: %zu place(s), frames and statistics\n", places.size());
    return 0;
}
