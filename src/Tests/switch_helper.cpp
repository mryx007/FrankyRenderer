// Switches Windows HDR of the main display and RTX Super Resolution of the
// NVIDIA app for run_tests.py: reads lines such as "hdr on" or "rtx on" and
// answers each. When its input closes, also because the caller was killed,
// everything goes back to how it was.
#include "Renderer/WindowsHdrSwitch.h"
#include <cstdio>
#include <optional>
#include <string>

namespace
{
std::wstring MainDisplay()
{
    MONITORINFOEXW info = {};
    info.cbSize = sizeof(info);
    return GetMonitorInfoW(MonitorFromPoint({}, MONITOR_DEFAULTTOPRIMARY), &info) ? info.szDevice : L"";
}

bool ReachHdr(const std::wstring& device, bool wanted)
{
    const auto display = WindowsHdr::Query(device.c_str());
    if (!display || !display->supported)
        return false;
    if (display->enabled == wanted)
        return true;
    if (!WindowsHdr::Set(device.c_str(), *display, wanted))
        return false;
    for (int i = 0; i < 50; ++i)
    {
        Sleep(100);
        if (const auto now = WindowsHdr::Query(device.c_str()); now && now->enabled == wanted)
        {
            Sleep(1500); // the desktop follows a moment later
            return true;
        }
    }
    return false;
}

// RTX Super Resolution, switched as the NVIDIA app does it: with its own
// NvCpl.dll. The registry alone does not reach the running driver. This is no
// public API, so nothing is written unless two settings read from it match the
// registry.
class RtxSwitch
{
    using Call = int(__cdecl*)(void*, void*, void*, void*);

    enum Setting : UINT_PTR
    {
        SuperResolution = 0x317,
        VideoFlags = 0x330
    };

    static constexpr int Auto = 5;

    Call get = nullptr, set = nullptr;
    std::optional<int> before;

    static std::optional<int> Stored(const wchar_t* value)
    {
        const std::wstring adapters =
            L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\";
        for (int i = 0; i < 16; ++i)
        {
            wchar_t number[8];
            swprintf_s(number, L"%04d", i);
            DWORD data = 0, size = sizeof(data);
            if (RegGetValueW(
                    HKEY_LOCAL_MACHINE, (adapters + number).c_str(), value, RRF_RT_REG_DWORD, nullptr, &data, &size) ==
                ERROR_SUCCESS)
                return int(data);
        }
        return {};
    }

    std::optional<int> Live(Setting setting) const
    {
        int target[32] = {}, value[32] = {};
        if (get(reinterpret_cast<void*>(1), target, reinterpret_cast<void*>(setting), value))
            return {};
        return value[0];
    }

    bool Write(int wanted) const
    {
        int target[32] = {}, value[32] = {wanted};
        return !set(reinterpret_cast<void*>(1), target, reinterpret_cast<void*>(SuperResolution), value) &&
               Live(SuperResolution) == wanted;
    }

    bool Open()
    {
        if (set)
            return true;
        wchar_t app[MAX_PATH];
        DWORD size = sizeof(app);
        if (RegGetValueW(HKEY_LOCAL_MACHINE,
                         L"SOFTWARE\\NVIDIA Corporation\\Global\\NvApp",
                         L"FullPath",
                         RRF_RT_REG_SZ,
                         nullptr,
                         app,
                         &size) != ERROR_SUCCESS)
            return false;
        // ...\NVIDIA App\CEF\NVIDIA App.exe
        std::wstring path = app;
        for (int i = 0; i < 2; ++i)
            path.resize(path.find_last_of(L'\\') == path.npos ? 0 : path.find_last_of(L'\\'));
        const HMODULE module =
            path.empty() ? nullptr
                         : LoadLibraryExW((path + L"\\NvCpl\\NvCpl.dll").c_str(),
                                          nullptr,
                                          LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
        if (!module)
            return false;
        const auto init = reinterpret_cast<Call>(GetProcAddress(module, "NvCplApiInit"));
        get = reinterpret_cast<Call>(GetProcAddress(module, "NvCplApiGetSetting"));
        const auto write = reinterpret_cast<Call>(GetProcAddress(module, "NvCplApiSetSetting"));
        if (!init || !get || !write || init(nullptr, nullptr, nullptr, nullptr))
            return false;
        const auto resolution = Stored(L"_User_Global_VAL_SuperResolution"),
                   flags = Stored(L"_User_Global_VAL_RTXVideoFlags");
        if (!resolution || !flags || Live(SuperResolution) != resolution || Live(VideoFlags) != flags)
            return false;
        set = write;
        return true;
    }

  public:
    const char* TurnOn()
    {
        if (!Open())
            return "unavailable";
        const auto now = Live(SuperResolution);
        if (!now)
            return "failed";
        if (*now)
            return "already on";
        before = now;
        return Write(Auto) ? "ok" : "failed";
    }

    bool Restore()
    {
        return !before || Write(*before);
    }
};
} // namespace

int main()
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    // One run at a time decides about the display and the driver.
    const HANDLE turn = CreateMutexW(nullptr, FALSE, L"FrankyRendererTestSwitches");
    if (!turn || WaitForSingleObject(turn, 10 * 60 * 1000) == WAIT_TIMEOUT)
        return 1;
    const auto device = MainDisplay();
    const auto hdr = WindowsHdr::Query(device.c_str());
    const bool hasHdr = hdr && hdr->supported;
    RtxSwitch rtx;
    puts(!hasHdr ? "unsupported" : hdr->enabled ? "on" : "off");
    char line[16];
    while (fgets(line, sizeof(line), stdin))
    {
        const std::string wish = line;
        if (wish == "rtx on\n")
            puts(rtx.TurnOn());
        else if (wish == "hdr on\n" || wish == "hdr off\n")
            puts(ReachHdr(device, wish == "hdr on\n") ? "ok" : "failed");
        else
            puts("unknown");
    }
    const bool rtxRestored = rtx.Restore(), hdrRestored = !hasHdr || ReachHdr(device, hdr->enabled);
    ReleaseMutex(turn);
    // NVIDIA's library leaves a thread running; do not wait for it.
    TerminateProcess(GetCurrentProcess(), (rtxRestored ? 0 : 1) | (hdrRestored ? 0 : 2));
}
