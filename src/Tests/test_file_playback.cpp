// Plays a file through unregistered LAV Filters (src/deps/lavfilters) into the
// renderer and reports Ctrl+J and the picture at several places. Only via
// Tests/run_tests.py --play FILE, which gives it disposable settings.
//   test_file_playback FILE [--at 10,50,90] [--seconds 3] [--hw d3d11|dxva2|none]
//     [--dll FrankyRenderer.ax] [--lav DIR] [--pause-redraw] [--frame-modes] [--scenarios | --script STEPS]
// --scenarios checks the picture after fixed player steps; --script replays
// the steps run_tests.py --replay takes from a reporter's log.
#include <windows.h>
#include <dshow.h>
#include <dvdmedia.h>
#include <dxgi1_4.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <d3d9.h>
#include <dxva2api.h>
#include <evr9.h>
#include <wrl/client.h>
#include "DirectShow/Include/FilterInterfaces.h"
#include "Renderer/Diagnostics.h"
#include <initguid.h>
#include "deps/lavfilters/include/LAVSplitterSettings.h"
#include "deps/lavfilters/include/LAVVideoSettings.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <fstream>
#include <functional>
#include <sstream>
#include <atomic>
#include <string>
#include <thread>
#include <vector>
#pragma comment(lib, "strmiids.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "psapi.lib")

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
// Subtitle streams of LAV Splitter (MEDIATYPE_Subtitle of the MPC sources).
static constexpr GUID MEDIATYPE_SubtitleStream = {
    0xe487eb08, 0x6b26, 0x4be9, {0x9d, 0xd3, 0x99, 0x34, 0x34, 0xd3, 0x13, 0xfd}};
// Filters a player puts between decoder and renderer, as diagnostic logs name
// them: auto-loading DirectVobSub first (VSFilter, VSFilterMod, xy-VSFilter),
// then the plain DirectVobSub and XySubFilter.
static constexpr CLSID BetweenFilters[] = {
    {0x9852a670, 0xf845, 0x491b, {0x9b, 0xe6, 0xeb, 0xd8, 0x41, 0xb8, 0xa6, 0x13}},
    {0x93a22e7a, 0x5091, 0x45ef, {0xba, 0x61, 0x6d, 0xa2, 0x61, 0x56, 0xa5, 0xd0}},
    {0x2dfcb782, 0xec20, 0x4a7c, {0xb5, 0x30, 0x45, 0x77, 0xad, 0xb3, 0x3f, 0x21}},
};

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

// The next input pin of a filter that nothing is connected to yet.
static ComPtr<IPin> FreeInput(IBaseFilter* filter)
{
    ComPtr<IEnumPins> pins;
    Check(filter->EnumPins(&pins), "pins");
    for (ComPtr<IPin> pin; pins->Next(1, &pin, nullptr) == S_OK; pin.Reset())
    {
        PIN_DIRECTION direction;
        ComPtr<IPin> peer;
        pin->QueryDirection(&direction);
        if (direction == PINDIR_INPUT && pin->ConnectedTo(&peer) == VFW_E_NOT_CONNECTED)
            return pin;
    }
    return nullptr;
}

// The next filter from DLL that implements one of BetweenFilters, from
// BetweenFilters[next] on; nullptr when there is none left.
static ComPtr<IBaseFilter> CreateBetween(const std::wstring& dll, size_t& next)
{
    HMODULE module = LoadLibraryExW(FullPath(dll).c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    using Getter = HRESULT(WINAPI*)(REFCLSID, REFIID, void**);
    const auto getter = module ? reinterpret_cast<Getter>(GetProcAddress(module, "DllGetClassObject")) : nullptr;
    if (!getter)
    {
        printf("FAIL load %s (%lu)\n", Utf8(dll).c_str(), GetLastError());
        exit(1);
    }
    for (; next < std::size(BetweenFilters); ++next)
    {
        const auto& id = BetweenFilters[next];
        ComPtr<IClassFactory> factory;
        ComPtr<IBaseFilter> filter;
        if (SUCCEEDED(getter(id, IID_PPV_ARGS(&factory))) &&
            SUCCEEDED(factory->CreateInstance(nullptr, IID_PPV_ARGS(&filter))))
        {
            wchar_t text[64];
            StringFromGUID2(id, text, 64);
            printf("Filter between decoder and renderer: %s %s\n", Utf8(dll).c_str(), Utf8(text).c_str());
            ++next;
            return filter;
        }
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

static HWND SettingsWindow()
{
    HWND found = nullptr;
    EnumWindows(
        [](HWND window, LPARAM result) -> BOOL
        {
            DWORD process = 0;
            GetWindowThreadProcessId(window, &process);
            if (process != GetCurrentProcessId() || !IsWindowVisible(window) || !GetDlgItem(window, IDOK) ||
                !GetDlgItem(window, IDCANCEL))
                return TRUE;
            *reinterpret_cast<HWND*>(result) = window;
            return FALSE;
        },
        LPARAM(&found));
    return found;
}

// The Open Settings key while playing: the window opens over the player and
// stays open, with its unsaved changes, when the key is pressed again in the
// player or (key) in the window itself.
// Windows takes the page from the installed renderer: install this build first.
static bool SettingsKey(HWND host, UINT key, IMediaEventEx* events)
{
    constexpr UINT ActionMessage = WM_APP + 0x4b1;
    constexpr WPARAM OpenSettings = 6;
    const HWND video = GetWindow(host, GW_CHILD);
    if (!video)
        Fail("settings key: video window");
    std::atomic<int> opened = 0, over = 0, usable = 0, kept = 0, closed = 0;
    std::atomic<bool> done = false;
    // The window runs its own loop on this thread; another one presses the keys.
    std::thread user(
        [&]
        {
            const auto until = [](auto ready)
            {
                for (int i = 0; i < 100; ++i, Sleep(50))
                    if (ready())
                        return true;
                return false;
            };
            for (int round = 0; round < 3; ++round)
            {
                // The second press arrives before the window is ready.
                PostMessageW(video, ActionMessage, OpenSettings, 0);
                if (round == 1)
                    PostMessageW(video, ActionMessage, OpenSettings, 0);
                HWND menu = nullptr;
                if (!until([&] { return (menu = SettingsWindow()) != nullptr; }))
                    break;
                ++opened;
                Sleep(700);
                over += GetWindow(menu, GW_OWNER) == host;
                usable += IsWindowEnabled(host) != FALSE;
                if (key && round == 2)
                {
                    GUITHREADINFO focus = {sizeof(focus)};
                    GetGUIThreadInfo(GetWindowThreadProcessId(menu, nullptr), &focus);
                    const bool inside = focus.hwndFocus && GetAncestor(focus.hwndFocus, GA_ROOT) == menu;
                    PostMessageW(inside ? focus.hwndFocus : menu, WM_KEYDOWN, key, 1);
                }
                else
                    PostMessageW(video, ActionMessage, OpenSettings, 0);
                Sleep(700);
                kept += SettingsWindow() == menu;
                PostMessageW(menu, WM_CLOSE, 0, 0);
                if (!until([] { return !SettingsWindow(); }))
                {
                    PostMessageW(menu, WM_CLOSE, 0, 0);
                    break;
                }
                ++closed;
            }
            done = true;
        });
    while (!done)
        Pump(50, events);
    user.join();
    printf("  settings key: opened %d, over the player %d, player usable %d, kept open %d, closed %d\n",
           opened.load(),
           over.load(),
           usable.load(),
           kept.load(),
           closed.load());
    if (opened == 3 && over == 3 && usable == 3 && kept == 3 && closed == 3)
        return true;
    puts("FAIL the Open Settings key does not open and keep the settings window");
    return false;
}

// What the picture looks like: average colour and how much of it is black.
struct Picture
{
    int width = 0, height = 0;
    double red = 0, green = 0, blue = 0, black = 0;
    // Spread of the brightness: near 0 for a flat picture (issue 76: one
    // colour where the paused picture lost a plane).
    double spread = 0;
    // Average colour of 32x18 blocks, to tell a held picture from a changed one.
    static constexpr int GridW = 32, GridH = 18;
    std::vector<float> grid;
};

// The blocks of a picture turned upside down.
static Picture Mirrored(Picture picture)
{
    auto& grid = picture.grid;
    const size_t row = Picture::GridW * 3;
    for (int y = 0; y < Picture::GridH / 2 && grid.size() == row * Picture::GridH; ++y)
        std::swap_ranges(grid.begin() + y * row, grid.begin() + (y + 1) * row, grid.end() - (y + 1) * row);
    return picture;
}

// Average difference of two pictures' blocks, 0..255.
static double Difference(const Picture& a, const Picture& b)
{
    if (a.grid.size() != b.grid.size() || a.grid.empty())
        return 255;
    double sum = 0;
    for (size_t i = 0; i < a.grid.size(); ++i)
        sum += std::abs(a.grid[i] - b.grid[i]);
    return sum / a.grid.size();
}

// trimBars: the blocks cover only the rows between black bars, so pictures
// with added bars (VSFilter "Extend to 4:3") compare with the plain one.
static Picture Look(IBasicVideo* video, bool trimBars = false)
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
    int top = 0, bottom = result.height - 1;
    if (trimBars)
    {
        // A bar row is dark on average; subtitles in a bar stay sparse.
        const auto content = [&](int row)
        {
            double sum = 0;
            const BYTE* line = pixels + size_t(row) * result.width * 4;
            for (int x = 0; x < result.width; x += 4)
                sum += std::max({line[x * 4], line[x * 4 + 1], line[x * 4 + 2]});
            return sum / ((result.width + 3) / 4) > 10;
        };
        while (top < bottom && !content(top))
            ++top;
        while (bottom > top && !content(bottom))
            --bottom;
        if (bottom - top < result.height / 4)
            top = 0, bottom = result.height - 1;
    }
    const int rows = bottom - top + 1;
    double black = 0, luma = 0, squares = 0;
    std::vector<double> cells(Picture::GridW * Picture::GridH * 3);
    std::vector<int> filled(Picture::GridW * Picture::GridH);
    for (size_t i = 0; i < count; ++i)
    {
        const BYTE b = pixels[i * 4], g = pixels[i * 4 + 1], r = pixels[i * 4 + 2];
        const int column = int(i % result.width), row = int(i / result.width);
        if (row >= top && row <= bottom)
        {
            const int cell =
                (row - top) * Picture::GridH / rows * Picture::GridW + column * Picture::GridW / result.width;
            cells[cell * 3] += r;
            cells[cell * 3 + 1] += g;
            cells[cell * 3 + 2] += b;
            ++filled[cell];
        }
        result.red += r;
        result.green += g;
        result.blue += b;
        black += r < 16 && g < 16 && b < 16;
        const double y = .2126 * r + .7152 * g + .0722 * b;
        luma += y;
        squares += y * y;
    }
    result.red /= count;
    result.green /= count;
    result.blue /= count;
    result.black = black / count;
    luma /= count;
    result.spread = std::sqrt(std::max(0.0, squares / count - luma * luma));
    result.grid.resize(cells.size());
    for (size_t i = 0; i < cells.size(); ++i)
        result.grid[i] = float(cells[i] / std::max(1, filled[i / 3]));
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

// One player call of a scenario or of a reporter's log, in the player's order:
//   wait MS | run | pause | stop | step | seek SECONDS | seekby SECONDS | rate R
//   window LEFT TOP WIDTH HEIGHT | dest LEFT TOP RIGHT BOTTOM | dest default
//   source LEFT TOP RIGHT BOTTOM | source default | bool NAME 0|1 | int NAME N
//   visible 0|1 | windowstate SW_N | procamp FLAGS BRIGHTNESS CONTRAST HUE SATURATION
//   screenshot (every step ends with one)
struct Step
{
    std::string what, name;
    std::vector<double> values;
    std::string line;
};

static std::vector<Step> ParseSteps(std::istream& in)
{
    std::vector<Step> steps;
    std::string line;
    while (std::getline(in, line))
    {
        // A comment ends the step (the replay notes the log line there).
        line = line.substr(0, line.find('#'));
        std::istringstream words(line);
        Step step;
        if (!(words >> step.what))
            continue;
        if (step.what == "bool" || step.what == "int" || step.what == "screenshot")
            words >> step.name;
        for (std::string word; words >> word;)
            if (word == "default")
                step.name = word;
            else
                step.values.push_back(atof(word.c_str()));
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n' || line.back() == ' '))
            line.pop_back();
        step.line = line;
        steps.push_back(step);
    }
    return steps;
}

// MPC-HC's Video Frame settings for every rotation (issue 113): it takes the
// rectangle from the size and aspect ratio reported to it, and the picture
// must fill exactly that. With Crop Black Bars the renderer decides itself.
static bool VideoFrameModes(IBasicVideo2* picture, IExFilterConfig* config, IMediaEventEx* events, const RECT& window)
{
    static const char* const names[] = {"half", "normal", "double", "stretch", "inside", "outside", "zoom 1", "zoom 2"};
    const double windowW = window.right, windowH = window.bottom;
    long uprightW = 0, uprightH = 0;
    int checked = 0;
    bool passed = true;
    for (int rotation : {0, 90, 180, 270})
    {
        config->Flt_SetInt("rotation", rotation);
        long sizeW = 0, sizeH = 0, aspectX = 0, aspectY = 0, left = 0, top = 0, sourceW = 0, sourceH = 0;
        if (FAILED(picture->GetVideoSize(&sizeW, &sizeH)) ||
            FAILED(picture->GetPreferredAspectRatio(&aspectX, &aspectY)) || !sizeH || !aspectY ||
            FAILED(picture->GetSourcePosition(&left, &top, &sourceW, &sourceH)))
            return false;
        if (!rotation)
            uprightW = sizeW, uprightH = sizeH;
        const bool turned = rotation % 180 != 0;
        if (sizeW != (turned ? uprightH : uprightW) || sizeH != (turned ? uprightW : uprightH) || left || top ||
            sourceW != sizeW || sourceH != sizeH)
        {
            printf("FAIL turned %d: size %ldx%ld, source %ld,%ld %ldx%ld\n",
                   rotation,
                   sizeW,
                   sizeH,
                   left,
                   top,
                   sourceW,
                   sourceH);
            passed = false;
        }
        // A chosen part comes back as it was set.
        const long part[] = {sizeW / 8, sizeH / 4, sizeW / 2, sizeH / 2};
        picture->SetSourcePosition(part[0], part[1], part[2], part[3]);
        picture->GetSourcePosition(&left, &top, &sourceW, &sourceH);
        picture->SetDefaultSourcePosition();
        if (std::abs(left - part[0]) > 1 || std::abs(top - part[1]) > 1 || std::abs(sourceW - part[2]) > 1 ||
            std::abs(sourceH - part[3]) > 1)
        {
            printf("FAIL turned %d: source part came back as %ld,%ld %ldx%ld\n", rotation, left, top, sourceW, sourceH);
            passed = false;
        }
        const double shape = double(aspectX) / aspectY, normalW = sizeH * shape, fitW = windowH * shape;
        const double insideW = std::min(windowW, fitW), outsideW = std::max(windowW, fitW);
        for (int mode = 0; mode < 8; ++mode)
        {
            double w = windowW, h = windowH;
            if (mode < 3)
                w = normalW * (mode == 0 ? .5 : mode), h = sizeH * (mode == 0 ? .5 : mode);
            else if (mode > 3)
            {
                w = mode == 4 ? insideW : mode == 5 ? outsideW : insideW + (outsideW - insideW) * (mode - 5) / 3;
                h = w / shape;
            }
            const long wide = lround(w), high = lround(h);
            picture->SetDestinationPosition(lround((windowW - w) / 2), lround((windowH - h) / 2), wide, high);
            int drawnW = 0, drawnH = 0, fileW = 0, fileH = 0;
            for (int wait = 0; wait < 20 && (std::abs(drawnW - wide) > 1 || std::abs(drawnH - high) > 1); ++wait)
            {
                config->Flt_SetBool("cmd_redraw", true);
                Pump(100, events);
                const auto text = StatisticsText(config);
                const auto row = text.find(L"Size: ");
                if (row != std::wstring::npos)
                    swscanf_s(text.c_str() + row, L"Size: %d×%d → %d×%d", &fileW, &fileH, &drawnW, &drawnH);
            }
            ++checked;
            if (std::abs(drawnW - wide) > 1 || std::abs(drawnH - high) > 1)
            {
                printf("FAIL turned %d, %s: drawn %dx%d, player asked for %ldx%ld\n",
                       rotation,
                       names[mode],
                       drawnW,
                       drawnH,
                       wide,
                       high);
                passed = false;
            }
        }
    }
    config->Flt_SetInt("rotation", 0);
    picture->SetDefaultDestinationPosition();
    printf(
        "%s Video Frame settings: %d combinations of size and rotation checked\n", passed ? "PASS" : "FAIL", checked);
    return passed;
}

// Fixed player sequences, in a window of WIDTH x HEIGHT and a picture of
// VIDEO_W x VIDEO_H.
static std::string Scenarios(long width, long height, long videoW, long videoH)
{
    char text[2048];
    snprintf(text,
             sizeof text,
             "run\nwait 1300\npause\nwait 250\n"
             "# MPC-HC fullscreen controls while paused (issue 76)\n"
             "dest 40 0 %ld %ld\nbool cmd_redraw 1\ndest default\nbool cmd_redraw 1\n"
             "window 0 0 %ld %ld\nbool cmd_redraw 1\nwindow 0 0 %ld %ld\nbool cmd_redraw 1\n"
             "# zoom and pan while paused\n"
             "dest %ld %ld %ld %ld\nsource %ld %ld %ld %ld\nsource default\ndest default\n"
             "# Ctrl+J, rotation, display change\n"
             "bool statsEnable 1\nbool statsEnable 0\nint rotation 90\nint rotation 0\nbool displayChange 1\n"
             "# frame step and seeking while paused\n"
             "step\nstep\nseekby 10\nwait 250\n"
             "# playing: fullscreen, window, seek, stop and start\n"
             "run\nwait 1300\ndest 40 0 %ld %ld\nwait 250\ndest default\nwait 250\n"
             "window 0 0 %ld %ld\nwait 250\nwindow 0 0 %ld %ld\nwait 250\n"
             "seekby 20\nwait 1300\n"
             "# MPC-HC's window thread while playing: showing its controls (issue 82)\n"
             "hostcalls 120\n"
             "stop\nwait 200\nrun\nwait 1300\npause\nwait 200\nrun\nwait 800\n",
             width - 40,
             height,
             width * 3 / 4,
             height * 3 / 4,
             width,
             height,
             -width / 4,
             -height / 4,
             width * 5 / 4,
             height * 5 / 4,
             videoW / 4,
             videoH / 4,
             videoW * 3 / 4,
             videoH * 3 / 4,
             width - 40,
             height,
             width * 3 / 4,
             height * 3 / 4,
             width,
             height);
    return text;
}

// What this process holds: grows from round to round when the renderer
// leaves something behind on close (a player like PotPlayer opens many files
// in one process).
struct Holdings
{
    double gpuMb = 0, privateMb = 0;
    DWORD handles = 0, threads = 0, gdi = 0, user = 0;
};

static Holdings Measure()
{
    Holdings h;
    ComPtr<IDXGIFactory1> factory;
    ComPtr<IDXGIAdapter1> adapter;
    ComPtr<IDXGIAdapter3> adapter3;
    if (SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))))
        for (UINT i = 0; factory->EnumAdapters1(i, &adapter) == S_OK; ++i, adapter.Reset())
            if (SUCCEEDED(adapter.As(&adapter3)))
            {
                DXGI_QUERY_VIDEO_MEMORY_INFO local = {}, shared = {};
                adapter3->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &local);
                adapter3->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_NON_LOCAL, &shared);
                h.gpuMb += (local.CurrentUsage + shared.CurrentUsage) / 1048576.0;
            }
    PROCESS_MEMORY_COUNTERS_EX memory = {};
    GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory), sizeof(memory));
    h.privateMb = memory.PrivateUsage / 1048576.0;
    GetProcessHandleCount(GetCurrentProcess(), &h.handles);
    h.gdi = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    h.user = GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS);
    const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    THREADENTRY32 thread = {sizeof(thread)};
    for (BOOL more = Thread32First(snapshot, &thread); more; more = Thread32Next(snapshot, &thread))
        h.threads += thread.th32OwnerProcessID == GetCurrentProcessId();
    CloseHandle(snapshot);
    return h;
}

// One file opened, played and closed again, as a player does it.
struct RoundResult
{
    unsigned long long frames = 0;
    double cpuMs = 0, gpuMs = 0, playingGpuMb = 0;
    int dropped = 0;
    HRESULT result = S_OK;
};

static RoundResult PlayOnce(const std::wstring& file,
                            const std::wstring& lav,
                            const std::wstring& renderer,
                            LAVHWAccel accel,
                            HWND host,
                            double place,
                            DWORD milliseconds)
{
    RoundResult round;
    ComPtr<IGraphBuilder> graph;
    Check(CoCreateInstance(CLSID_FilterGraph, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&graph)), "graph");
    {
        auto source = Create(lav + L"LAVSplitter.ax", CLSID_LAVSplitterSource, "LAV Splitter Source");
        auto video = Create(lav + L"LAVVideo.ax", CLSID_LAVVideo, "LAV Video");
        auto franky = Create(renderer, CLSID_FrankyRenderer, "FrankyRenderer");
        ComPtr<ILAVFSettings> splitterSettings;
        if (SUCCEEDED(source.As(&splitterSettings)))
            splitterSettings->SetRuntimeConfig(TRUE);
        ComPtr<ILAVVideoSettings> videoSettings;
        Check(video.As(&videoSettings), "LAV Video settings");
        videoSettings->SetRuntimeConfig(TRUE);
        videoSettings->SetHWAccel(accel);
        Check(graph->AddFilter(source.Get(), L"LAV Splitter Source"), "add source");
        ComPtr<IFileSourceFilter> load;
        Check(source.As(&load), "file source");
        Check(load->Load(file.c_str(), nullptr), "open file");
        Check(graph->AddFilter(video.Get(), L"LAV Video Decoder"), "add decoder");
        Check(graph->AddFilter(franky.Get(), L"FrankyRenderer"), "add renderer");
        Check(graph->ConnectDirect(FindPin(source.Get(), PINDIR_OUTPUT, &MEDIATYPE_Video).Get(),
                                   FindPin(video.Get(), PINDIR_INPUT, nullptr).Get(),
                                   nullptr),
              "connect decoder");
        Check(graph->ConnectDirect(FindPin(video.Get(), PINDIR_OUTPUT, nullptr).Get(),
                                   FindPin(franky.Get(), PINDIR_INPUT, nullptr).Get(),
                                   nullptr),
              "connect renderer");
        RECT client;
        GetClientRect(host, &client);
        ComPtr<IVideoWindow> window;
        Check(graph.As(&window), "video window");
        window->put_Owner(reinterpret_cast<OAHWND>(host));
        window->put_WindowStyle(WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN);
        window->SetWindowPosition(0, 0, client.right, client.bottom);
        ComPtr<IExFilterConfig> config;
        Check(franky.As(&config), "renderer host interface");
        config->Flt_SetBool("statsEnable", true);
        ComPtr<IPlaceboDiagnostics> diagnostics;
        Check(franky.As(&diagnostics), "renderer diagnostics");
        ComPtr<IMediaControl> control;
        ComPtr<IMediaSeeking> seeking;
        ComPtr<IMediaEventEx> events;
        graph.As(&control);
        graph.As(&seeking);
        graph.As(&events);
        LONGLONG duration = 0, position = 0;
        seeking->GetDuration(&duration);
        position = static_cast<LONGLONG>(duration * place / 100);
        seeking->SetPositions(&position, AM_SEEKING_AbsolutePositioning, nullptr, AM_SEEKING_NoPositioning);
        Check(control->Run(), "play");
        Pump(milliseconds, events.Get());
        PlaceboDiagnostics after;
        diagnostics->GetDiagnostics(&after);
        round.frames = after.frames;
        round.playingGpuMb = Measure().gpuMb;
        round.result = after.result;
        const auto text = StatisticsText(config.Get());
        if (const auto at = text.find(L"Render: "); at != std::wstring::npos)
            swscanf_s(text.c_str() + at, L"Render: %lf ms CPU · %lf ms GPU", &round.cpuMs, &round.gpuMs);
        if (const auto at = text.find(L"Drops: "); at != std::wstring::npos)
            swscanf_s(text.c_str() + at, L"Drops: %d", &round.dropped);
        control->Stop();
        window->put_Visible(OAFALSE);
        window->put_Owner(0);
        // Players take the filters out of the graph before letting it go.
        graph->RemoveFilter(franky.Get());
        graph->RemoveFilter(video.Get());
        graph->RemoveFilter(source.Get());
    }
    graph.Reset();
    CoFreeUnusedLibraries();
    return round;
}

// Opens and closes the files ROUNDS times in this one process and reports
// whether memory, handles, threads or render time keep growing.
static int Soak(const std::vector<std::wstring>& files,
                const std::wstring& lav,
                const std::wstring& renderer,
                LAVHWAccel accel,
                int rounds,
                double place,
                double seconds)
{
    WNDCLASSW cls = {};
    cls.lpfnWndProc = DefWindowProcW;
    cls.hInstance = GetModuleHandleW(nullptr);
    cls.lpszClassName = L"FrankyFileSoak";
    cls.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    RegisterClassW(&cls);
    HWND host = CreateWindowExW(0,
                                cls.lpszClassName,
                                L"FrankyRenderer open and close check",
                                WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                40,
                                40,
                                1280,
                                720,
                                nullptr,
                                nullptr,
                                cls.hInstance,
                                nullptr);
    printf("%d rounds over %zu file(s), %.1f s each\n\n", rounds, files.size(), seconds);
    printf("%5s %-28s %7s %8s %8s %8s %7s %7s %5s %5s %8s %8s %6s\n",
           "round",
           "file",
           "frames",
           "GPU play",
           "GPU MB",
           "priv MB",
           "handles",
           "threads",
           "GDI",
           "USER",
           "CPU ms",
           "GPU ms",
           "drops");
    std::vector<Holdings> held;
    std::vector<RoundResult> played;
    bool failed = false;
    for (int i = 0; i < rounds; ++i)
    {
        const auto& file = files[i % files.size()];
        const auto round = PlayOnce(file, lav, renderer, accel, host, place, DWORD(seconds * 1000));
        Pump(300, nullptr);
        const auto now = Measure();
        held.push_back(now);
        played.push_back(round);
        const auto name = Utf8(file.substr(file.find_last_of(L"\\/") + 1));
        printf("%5d %-28.28s %7llu %8.0f %8.0f %8.0f %7lu %7lu %5lu %5lu %8.2f %8.2f %6d\n",
               i + 1,
               name.c_str(),
               round.frames,
               round.playingGpuMb,
               now.gpuMb,
               now.privateMb,
               now.handles,
               now.threads,
               now.gdi,
               now.user,
               round.cpuMs,
               round.gpuMs,
               round.dropped);
        if (!round.frames || FAILED(round.result))
        {
            printf("FAIL round %d: no playback (%08lX)\n", i + 1, static_cast<unsigned long>(round.result));
            failed = true;
        }
    }
    DestroyWindow(host);
    // After warming up (shader cache, first allocations) the values must stay
    // flat: compare the second fifth with the last fifth of the rounds.
    const size_t fifth = std::max<size_t>(1, held.size() / 5);
    if (held.size() >= 10)
    {
        // The lowest value: pools that come and go do not count, a leak
        // raises the floor.
        const auto average = [&](size_t from, auto value)
        {
            double lowest = value(from);
            for (size_t i = from; i < from + fifth; ++i)
                lowest = std::min(lowest, value(i));
            return lowest;
        };

        struct Limit
        {
            const char* what;
            double limit;
            std::function<double(size_t)> value;
        };

        const Limit checks[] = {
            {"GPU memory (MB)", 64, [&](size_t i) { return held[i].gpuMb; }},
            {"private memory (MB)", 64, [&](size_t i) { return held[i].privateMb; }},
            {"handles", 50, [&](size_t i) { return double(held[i].handles); }},
            {"threads", 4, [&](size_t i) { return double(held[i].threads); }},
            {"GDI objects", 20, [&](size_t i) { return double(held[i].gdi); }},
            {"USER objects", 20, [&](size_t i) { return double(held[i].user); }},
        };
        printf(
            "\nGrowth from rounds %zu-%zu to %zu-%zu:\n", fifth + 1, 2 * fifth, held.size() - fifth + 1, held.size());
        for (const auto& c : checks)
        {
            const double early = average(fifth, c.value), late = average(held.size() - fifth, c.value);
            printf("  %-20s %10.1f -> %10.1f\n", c.what, early, late);
            if (late - early > c.limit)
            {
                printf("FAIL %s grows by %.1f\n", c.what, late - early);
                failed = true;
            }
        }
        // Render time of the same file early and late.
        for (size_t f = 0; f < files.size(); ++f)
        {
            double early = 0, late = 0;
            int earlyCount = 0, lateCount = 0;
            for (size_t i = fifth; i < held.size(); ++i)
                if (i % files.size() == f && played[i].gpuMs > 0)
                {
                    if (i < 2 * fifth + files.size())
                        early += played[i].gpuMs + played[i].cpuMs, ++earlyCount;
                    else if (i >= held.size() - fifth - files.size())
                        late += played[i].gpuMs + played[i].cpuMs, ++lateCount;
                }
            if (earlyCount && lateCount)
            {
                early /= earlyCount;
                late /= lateCount;
                const auto name = Utf8(files[f].substr(files[f].find_last_of(L"\\/") + 1));
                printf("  render %-.28s %6.2f -> %6.2f ms\n", name.c_str(), early, late);
                if (late > early * 1.5 + 1)
                {
                    printf("FAIL render time grows for %s\n", name.c_str());
                    failed = true;
                }
            }
        }
    }
    if (failed)
        return 1;
    printf("\nPASS open and close: %d rounds, nothing grows\n", rounds);
    return 0;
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
    std::vector<std::wstring> also;
    int soak = 0;
    double seconds = 3;
    bool pauseRedraw = false, frameModes = false, scenarios = false, stillOnly = false, followBars = false,
         startGiven = false;
    int slot = -1;
    std::wstring between, stillOut, stillIn;
    std::wstring script;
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
        else if (a == L"--frame-modes")
            frameModes = true;
        else if (a == L"--scenarios")
            scenarios = true;
        else if (a == L"--slot" && more)
            slot = _wtoi(argv[++i]);
        else if (a == L"--between" && more)
            between = argv[++i];
        else if (a == L"--still-out" && more)
            stillOut = argv[++i];
        else if (a == L"--still-in" && more)
            stillIn = argv[++i];
        else if (a == L"--still-only")
            stillOnly = true;
        else if (a == L"--script" && more)
            script = argv[++i];
        else if (a == L"--seconds" && more)
            seconds = _wtof(argv[++i]);
        else if (a == L"--hw" && more)
        {
            const std::wstring mode = argv[++i];
            accel = mode == L"none" ? HWAccel_None : mode == L"dxva2" ? HWAccel_DXVA2CopyBack : HWAccel_D3D11;
        }
        else if (a == L"--follow-bars")
            followBars = true;
        else if (a == L"--at" && more)
        {
            startGiven = true;
            places.clear();
            for (wchar_t* next = argv[++i]; *next;)
            {
                places.push_back(wcstod(next, &next));
                next += *next == L',';
            }
        }
        else if (a == L"--soak" && more)
            soak = _wtoi(argv[++i]);
        else if (a == L"--also" && more)
            also.push_back(argv[++i]);
        else
            file = a;
    }
    if (file.empty() || GetFileAttributesW(file.c_str()) == INVALID_FILE_ATTRIBUTES)
    {
        printf("FAIL no such file: %s\n", Utf8(file).c_str());
        return 2;
    }
    Check(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED), "COM");
    if (soak > 0)
    {
        also.insert(also.begin(), file);
        return Soak(also, lav, renderer, accel, soak, places.front(), seconds);
    }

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
    // DirectVobSub sits between decoder and renderer; XySubFilter only takes
    // the subtitles and hands them to the renderer. The auto-loading
    // DirectVobSub refuses when it sees no reason to load: then the plain one.
    ComPtr<IBaseFilter> middle;
    ComPtr<IPin> middleOut;
    for (size_t next = 0; !between.empty();)
    {
        middle = CreateBetween(between, next);
        if (!middle)
            Fail("no subtitle filter of the DLL connects");
        Check(graph->AddFilter(middle.Get(), L"Between"), "add the filter between");
        middleOut = FindPin(middle.Get(), PINDIR_OUTPUT, nullptr);
        if (!middleOut)
            break;
        const HRESULT in = graph->ConnectDirect(
            FindPin(video.Get(), PINDIR_OUTPUT, nullptr).Get(), FreeInput(middle.Get()).Get(), nullptr);
        if (SUCCEEDED(in))
        {
            Check(graph->ConnectDirect(middleOut.Get(), FindPin(franky.Get(), PINDIR_INPUT, nullptr).Get(), nullptr),
                  "connect the filter between to the renderer");
            break;
        }
        printf("  refused the decoder (%08lX)\n", static_cast<unsigned long>(in));
        graph->RemoveFilter(middle.Get());
        middleOut.Reset();
    }
    if (!middleOut)
        Check(graph->ConnectDirect(FindPin(video.Get(), PINDIR_OUTPUT, nullptr).Get(),
                                   FindPin(franky.Get(), PINDIR_INPUT, nullptr).Get(),
                                   nullptr),
              "connect renderer");
    if (middle)
    {
        auto subtitles = FindPin(source.Get(), PINDIR_OUTPUT, &MEDIATYPE_SubtitleStream);
        if (!subtitles)
            subtitles = FindPin(source.Get(), PINDIR_OUTPUT, &MEDIATYPE_Text);
        const auto input = FreeInput(middle.Get());
        if (subtitles && input)
            printf("Subtitle stream to the filter: %08lX\n",
                   static_cast<unsigned long>(graph->ConnectDirect(subtitles.Get(), input.Get(), nullptr)));
        else
            printf("No subtitle stream connected to the filter\n");
        AM_MEDIA_TYPE type = {};
        ComPtr<IPin> rendererIn = FindPin(franky.Get(), PINDIR_INPUT, nullptr);
        if (SUCCEEDED(rendererIn->ConnectionMediaType(&type)) && type.formattype == FORMAT_VideoInfo2)
        {
            const auto* info = reinterpret_cast<const VIDEOINFOHEADER2*>(type.pbFormat);
            printf("Renderer input %.4s %ldx%ld\n",
                   reinterpret_cast<const char*>(&info->bmiHeader.biCompression),
                   info->bmiHeader.biWidth,
                   info->bmiHeader.biHeight);
        }
        else if (type.formattype == FORMAT_VideoInfo)
        {
            const auto* info = reinterpret_cast<const VIDEOINFOHEADER*>(type.pbFormat);
            printf("Renderer input %.4s %ldx%ld\n",
                   reinterpret_cast<const char*>(&info->bmiHeader.biCompression),
                   info->bmiHeader.biWidth,
                   info->bmiHeader.biHeight);
        }
        if (type.cbFormat)
            CoTaskMemFree(type.pbFormat);
        if (type.pUnk)
            type.pUnk->Release();
    }

    WNDCLASSW cls = {};
    cls.lpfnWndProc = DefWindowProcW;
    cls.hInstance = GetModuleHandleW(nullptr);
    cls.lpszClassName = L"FrankyFilePlayback";
    cls.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    RegisterClassW(&cls);
    // Several runs side by side (run_tests.py --player-matrix): one quarter
    // of the screen each, so no window covers another.
    int windowX = 40, windowY = 40, windowW = 1280, windowH = 720;
    if (slot >= 0)
    {
        RECT work;
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
        windowW = std::min(1280L, (work.right - work.left) / 2 - 20);
        windowH = std::min(long(windowW * 9 / 16 + 40), (work.bottom - work.top) / 2 - 20);
        windowX = work.left + (slot % 2) * ((work.right - work.left) / 2) + 10;
        windowY = work.top + (slot / 2 % 2) * ((work.bottom - work.top) / 2) + 10;
    }
    HWND host = CreateWindowExW(0,
                                cls.lpszClassName,
                                L"FrankyRenderer file playback check",
                                WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                windowX,
                                windowY,
                                windowW,
                                windowH,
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
    if (followBars)
    {
        // Every change of the crop with its place in the file.
        // From the start, or from the first place of --at.
        LONGLONG position = startGiven ? static_cast<LONGLONG>(duration * places.front() / 100) : 0;
        if (position)
            seeking->SetPositions(&position, AM_SEEKING_AbsolutePositioning, nullptr, AM_SEEKING_NoPositioning);
        Check(control->Run(), "run");
        int top = -1, bottom = -1;
        const DWORD start = GetTickCount();
        while (GetTickCount() - start < seconds * 1000 && position < duration - 3000000)
        {
            Pump(50, events.Get());
            seeking->GetCurrentPosition(&position);
            const auto text = StatisticsText(config.Get());
            int x0 = 0, y0 = 0, x1 = 0, y1 = 0, sourceW = 0, sourceH = 0;
            const auto sizeRow = text.find(L"Size: "), cropRow = text.find(L"Crop: ");
            if (sizeRow == std::wstring::npos || cropRow == std::wstring::npos ||
                swscanf_s(text.c_str() + sizeRow, L"Size: %d×%d", &sourceW, &sourceH) != 2 ||
                swscanf_s(text.c_str() + cropRow, L"Crop: %d,%d,%d,%d", &x0, &y0, &x1, &y1) != 4)
                continue;
            if (std::abs(y0 - top) <= sourceH / 100 && std::abs(sourceH - y1 - bottom) <= sourceH / 100)
                continue;
            top = y0;
            bottom = sourceH - y1;
            printf("%7.1f s  bars %d/%d, sides %d/%d\n", position / 1e7, top, bottom, x0, sourceW - x1);
        }
        PlaceboDiagnostics now;
        diagnostics->GetDiagnostics(&now);
        printf("%llu frames, result %08lX\n", now.frames, static_cast<unsigned long>(now.result));
        control->Stop();
        window->put_Visible(OAFALSE);
        window->put_Owner(0);
        DestroyWindow(host);
        return FAILED(now.result) || !now.frames ? 1 : 0;
    }
    if (scenarios || !script.empty())
    {
        std::vector<Step> steps;
        if (scenarios)
        {
            long videoW = 0, videoH = 0;
            picture->GetVideoSize(&videoW, &videoH);
            std::istringstream in(Scenarios(client.right, client.bottom, videoW, videoH));
            steps = ParseSteps(in);
        }
        else
        {
            std::ifstream in(script.c_str());
            if (!in)
                Fail("open the step file");
            steps = ParseSteps(in);
        }
        // A player window larger than this screen keeps its shape, smaller.
        double scale = 1;
        RECT work;
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
        for (const auto& step : steps)
            if (step.what == "window" && step.values.size() == 4)
                scale = std::min({scale,
                                  (work.right - work.left - 40) / std::max(1.0, step.values[0] + step.values[2]),
                                  (work.bottom - work.top - 80) / std::max(1.0, step.values[1] + step.values[3])});
        if (scale < 1)
            printf("Player windows scaled to %.0f%% to fit this screen\n", scale * 100);
        const auto scaled = [scale](double value) { return static_cast<long>(std::lround(value * scale)); };
        const auto seekTo = [&](double seconds)
        {
            if (seconds * 1e7 > duration - 30000000LL || seconds < 0)
            {
                printf("  (position %.1f s is outside this file: %.1f s instead)\n", seconds, duration * .3 / 1e7);
                seconds = duration * .3 / 1e7;
            }
            LONGLONG position = static_cast<LONGLONG>(seconds * 1e7);
            seeking->SetPositions(&position, AM_SEEKING_AbsolutePositioning, nullptr, AM_SEEKING_NoPositioning);
        };
        // Without a start in the steps: the first place of --at.
        if (steps.empty() || (steps.front().what != "seek"))
            seekTo(duration * places.front() / 100 / 1e7);
        else if (!steps.front().values.empty())
            seekTo(steps.front().values[0]);
        if (!stillOut.empty() || !stillIn.empty())
        {
            // Which way up: the first picture against the same picture
            // without the filter between (run_tests.py --between).
            config->Flt_SetBool("statsEnable", false);
            Check(control->Pause(), "pause for the still picture");
            Pump(500, events.Get());
            auto still = Look(picture.Get(), true);
            for (int i = 0; i < 20; ++i)
            {
                Pump(150, events.Get());
                const auto next = Look(picture.Get(), true);
                const bool stable = Difference(still, next) < 1;
                still = next;
                if (stable)
                    break;
            }
            if (!stillOut.empty())
            {
                FILE* out = nullptr;
                if (_wfopen_s(&out, stillOut.c_str(), L"wb") || !out)
                    Fail("write the still picture");
                fwrite(still.grid.data(), sizeof(float), still.grid.size(), out);
                fclose(out);
                printf("Still picture %dx%d saved\n", still.width, still.height);
            }
            if (!stillIn.empty())
            {
                Picture plain;
                plain.grid.resize(still.grid.size());
                FILE* in = nullptr;
                if (_wfopen_s(&in, stillIn.c_str(), L"rb") || !in ||
                    fread(plain.grid.data(), sizeof(float), plain.grid.size(), in) != plain.grid.size())
                    Fail("read the still picture");
                fclose(in);
                const double upright = Difference(still, plain), turned = Difference(Mirrored(still), plain);
                printf("Still picture %dx%d: difference %.1f upright, %.1f turned over\n",
                       still.width,
                       still.height,
                       upright,
                       turned);
                if (turned < upright * .6)
                {
                    puts("FAIL the picture is upside down");
                    failed = true;
                }
            }
            control->Stop();
            Pump(200, events.Get());
            if (stillOnly)
            {
                window->put_Visible(OAFALSE);
                window->put_Owner(0);
                DestroyWindow(host);
                return failed ? 1 : 0;
            }
        }
        // The statistics are part of the still image; off while comparing.
        config->Flt_SetBool("statsEnable", false);
        ComPtr<IVideoFrameStep> stepper;
        graph.As(&stepper);
        ComPtr<IMFVideoProcessor> procAmp;
        franky.As(&procAmp);

        enum
        {
            Stopped,
            Paused,
            Running
        } state = Stopped;

        Picture held, played;
        bool hasHeld = false, hasPlayed = false, runChecked = true;
        DWORD runTick = 0;
        unsigned long long runFrames = 0;
        int number = 0;
        printf("\n%-44s %5s %5s %5s %6s %6s %5s\n", "step", "R", "G", "B", "black", "spread", "diff");
        for (const auto& step : steps)
        {
            ++number;
            const DWORD start = GetTickCount();
            DWORD settle = 120;
            // A new still picture: wait until it stops changing.
            bool newStill = false;
            const auto& v = step.values;
            if (step.what == "wait" && !v.empty())
                settle = static_cast<DWORD>(v[0]);
            else if (step.what == "run")
            {
                Check(control->Run(), "run");
                PlaceboDiagnostics now;
                diagnostics->GetDiagnostics(&now);
                state = Running;
                runTick = GetTickCount();
                runFrames = now.frames;
                runChecked = false;
                hasHeld = false;
            }
            else if (step.what == "pause")
            {
                Check(control->Pause(), "pause");
                state = Paused;
                hasHeld = false;
                newStill = true;
            }
            else if (step.what == "stop")
            {
                control->Stop();
                state = Stopped;
                hasHeld = false;
            }
            else if (step.what == "step" && stepper)
            {
                stepper->Step(1, nullptr);
                state = Paused;
                hasHeld = false;
                newStill = true;
            }
            else if (step.what == "rate" && !v.empty())
                Check(seeking->SetRate(v[0]), "playback rate");
            else if ((step.what == "seek" || step.what == "seekby") && !v.empty())
            {
                LONGLONG now = 0;
                seeking->GetCurrentPosition(&now);
                seekTo(step.what == "seek" ? v[0] : now / 1e7 + v[0]);
                hasHeld = false;
                runTick = GetTickCount();
                newStill = true;
            }
            else if (step.what == "window" && v.size() == 4)
            {
                RECT outer = {0, 0, scaled(v[0] + v[2]), scaled(v[1] + v[3])};
                AdjustWindowRect(&outer, WS_OVERLAPPEDWINDOW, FALSE);
                SetWindowPos(host,
                             nullptr,
                             0,
                             0,
                             outer.right - outer.left,
                             outer.bottom - outer.top,
                             SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
                window->SetWindowPosition(scaled(v[0]), scaled(v[1]), scaled(v[2]), scaled(v[3]));
            }
            else if (step.what == "settingskey")
                failed |= !SettingsKey(host, v.empty() ? 0 : UINT(v[0]), events.Get());
            else if (step.what == "hostcalls" && !v.empty())
            {
                // MPC-HC sets the window and destination on its window thread
                // while the video plays. A call that waited for the next
                // picture left its full screen controls black (issue 82).
                RECT area = {};
                GetClientRect(host, &area);
                LARGE_INTEGER frequency = {};
                QueryPerformanceFrequency(&frequency);
                double worst = 0, total = 0;
                const int calls = int(v[0]);
                for (int i = 0; i < calls; i++)
                {
                    LARGE_INTEGER before = {}, after = {};
                    QueryPerformanceCounter(&before);
                    window->SetWindowPosition(0, 0, area.right, area.bottom);
                    picture->SetDefaultDestinationPosition();
                    QueryPerformanceCounter(&after);
                    const double took = 1000.0 * double(after.QuadPart - before.QuadPart) / double(frequency.QuadPart);
                    worst = std::max(worst, took);
                    total += took;
                    Pump(DWORD(5 + i % 7), events.Get());
                }
                printf("  host window calls while playing: %d, average %.1f ms, longest %.1f ms\n",
                       calls,
                       total / std::max(calls, 1),
                       worst);
                if (worst > 15)
                    Fail("host window calls wait for the next picture (issue 82)");
            }
            else if (step.what == "dest" && step.name == "default")
                picture->SetDefaultDestinationPosition();
            else if (step.what == "dest" && v.size() == 4)
                picture->SetDestinationPosition(
                    scaled(v[0]), scaled(v[1]), scaled(v[2]) - scaled(v[0]), scaled(v[3]) - scaled(v[1]));
            else if (step.what == "source" && step.name == "default")
            {
                // The still image shows the chosen part of the picture.
                picture->SetDefaultSourcePosition();
                hasHeld = false;
            }
            else if (step.what == "source" && v.size() == 4)
            {
                picture->SetSourcePosition(long(v[0]), long(v[1]), long(v[2] - v[0]), long(v[3] - v[1]));
                hasHeld = false;
            }
            else if (step.what == "bool" && !v.empty())
            {
                config->Flt_SetBool(step.name.c_str(), v[0] != 0);
                // The statistics are part of the still image.
                hasHeld = hasHeld && step.name != "statsEnable";
            }
            else if (step.what == "int" && !v.empty())
            {
                // Rotation turns the still image as well.
                config->Flt_SetInt(step.name.c_str(), int(v[0]));
                hasHeld = false;
            }
            else if (step.what == "visible" && !v.empty())
                window->put_Visible(v[0] ? OATRUE : OAFALSE);
            else if (step.what == "windowstate" && !v.empty())
                window->put_WindowState(long(v[0]));
            else if (step.what == "procamp" && v.size() == 5 && procAmp)
            {
                DXVA2_ProcAmpValues values = {DXVA2FloatToFixed(float(v[1])),
                                              DXVA2FloatToFixed(float(v[2])),
                                              DXVA2FloatToFixed(float(v[3])),
                                              DXVA2FloatToFixed(float(v[4]))};
                procAmp->SetProcAmpValues(DWORD(v[0]), &values);
                hasHeld = false;
            }
            else if (step.what == "screenshot" && !step.name.empty())
            {
                // The window's client area as composed on screen, as a BMP file.
                RECT area = {};
                GetClientRect(host, &area);
                const int w = area.right, h = area.bottom;
                HDC screen = GetDC(host), memory = CreateCompatibleDC(screen);
                HBITMAP shot = CreateCompatibleBitmap(screen, w, h);
                const auto old = SelectObject(memory, shot);
                PrintWindow(host, memory, PW_CLIENTONLY | PW_RENDERFULLCONTENT);
                BITMAPINFOHEADER info = {sizeof(info), w, -h, 1, 32, BI_RGB};
                std::vector<BYTE> pixels(size_t(w) * h * 4);
                GetDIBits(memory, shot, 0, h, pixels.data(), reinterpret_cast<BITMAPINFO*>(&info), DIB_RGB_COLORS);
                SelectObject(memory, old);
                DeleteObject(shot);
                DeleteDC(memory);
                ReleaseDC(host, screen);
                FILE* out = nullptr;
                if (!fopen_s(&out, step.name.c_str(), "wb") && out)
                {
                    BITMAPFILEHEADER file = {0x4D42,
                                             DWORD(sizeof(BITMAPFILEHEADER) + sizeof(info) + pixels.size()),
                                             0,
                                             0,
                                             DWORD(sizeof(BITMAPFILEHEADER) + sizeof(info))};
                    fwrite(&file, sizeof(file), 1, out);
                    fwrite(&info, sizeof(info), 1, out);
                    fwrite(pixels.data(), 1, pixels.size(), out);
                    fclose(out);
                }
            }
            else
                printf("  (step not understood: %s)\n", step.line.c_str());
            Pump(settle, events.Get());
            if (newStill && state == Paused)
                for (auto last = Look(picture.Get()); GetTickCount() - start < 3000;)
                {
                    Pump(150, events.Get());
                    const auto now = Look(picture.Get());
                    if (Difference(last, now) < 1)
                        break;
                    last = now;
                }

            PlaceboDiagnostics now;
            diagnostics->GetDiagnostics(&now);
            const auto look = state == Stopped ? Picture() : Look(picture.Get());
            if (state == Stopped)
                printf("%3d %-40.40s (stopped)\n", number, step.line.c_str());
            else
                printf("%3d %-40.40s %5.0f %5.0f %5.0f %5.0f%% %6.1f %5.1f\n",
                       number,
                       step.line.c_str(),
                       look.red,
                       look.green,
                       look.blue,
                       look.black * 100,
                       look.spread,
                       state == Paused && hasHeld ? Difference(held, look) : 0.0);
            const auto problem = [&](const char* what)
            {
                printf("FAIL step %d (%s): %s\n", number, step.line.c_str(), what);
                failed = true;
            };
            if (FAILED(now.result))
                problem("renderer error");
            if (state == Running)
            {
                if (!runChecked && GetTickCount() - runTick >= 1200)
                {
                    runChecked = true;
                    if (now.frames <= runFrames)
                        problem("no new frames while playing");
                }
                if (look.width)
                {
                    played = look;
                    hasPlayed = true;
                }
            }
            else if (state == Paused && look.width)
            {
                const auto flat = [](const Picture& was, const Picture& is) { return was.spread > 4 && is.spread < 1; };
                if (!hasHeld)
                {
                    held = look;
                    hasHeld = true;
                    if (hasPlayed && flat(played, look))
                        problem("the paused picture is flat");
                }
                else if (flat(held, look))
                    problem("the paused picture turned flat");
                else if (held.black < .9 && look.black > .98)
                    problem("the paused picture turned black");
                else if (Difference(held, look) > 3)
                    problem("the paused picture changed");
            }
        }
        config->Flt_SetBool("statsEnable", true);
        control->Run();
        Pump(1000, events.Get());
        printf("\n%s\n", Utf8(StatisticsText(config.Get())).c_str());
        control->Stop();
        window->put_Visible(OAFALSE);
        window->put_Owner(0);
        DestroyWindow(host);
        if (failed)
            return 1;
        printf("\nPASS player steps: %d step(s), picture checked after each\n", number);
        return 0;
    }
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
    {
        // MPC-HC sizes the video frame from the original size and aspect
        // ratio; turned by 90 degrees both swap, as MPC Video Renderer
        // reports them, or the turned picture is letterboxed.
        const auto ask = [&](long& x, long& y, SIZE& size)
        {
            __int64 packed = 0;
            const bool ok = SUCCEEDED(picture->GetPreferredAspectRatio(&x, &y)) &&
                            SUCCEEDED(config->Flt_GetInt64("originalVideoSize", &packed));
            memcpy(&size, &packed, sizeof(size));
            return ok;
        };
        long x = 0, y = 0, turnedX = 0, turnedY = 0;
        SIZE size = {}, turned = {};
        const bool asked = ask(x, y, size);
        config->Flt_SetInt("rotation", 90);
        const bool askedTurned = ask(turnedX, turnedY, turned);
        config->Flt_SetInt("rotation", 0);
        if (!asked || !askedTurned || !size.cx || turnedX != y || turnedY != x || turned.cx != size.cy ||
            turned.cy != size.cx)
        {
            printf("FAIL turned 90 degrees: aspect %ld:%ld -> %ld:%ld, size %ldx%ld -> %ldx%ld\n",
                   x,
                   y,
                   turnedX,
                   turnedY,
                   size.cx,
                   size.cy,
                   turned.cx,
                   turned.cy);
            failed = true;
        }
        else
            printf("Turned 90 degrees: aspect %ld:%ld, size %ldx%ld for the player\n",
                   turnedX,
                   turnedY,
                   turned.cx,
                   turned.cy);
    }
    if (frameModes)
        failed |= !VideoFrameModes(picture.Get(), config.Get(), events.Get(), client);
    control->Stop();
    window->put_Visible(OAFALSE);
    window->put_Owner(0);
    DestroyWindow(host);
    if (failed)
        return 1;
    printf("\nPASS file playback: %zu place(s), frames and statistics\n", places.size());
    return 0;
}
