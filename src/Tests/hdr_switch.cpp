// Switches Windows HDR of the main display for run_tests.py: reads "on" or
// "off" lines and answers each with the state reached. When its input closes,
// also because the caller was killed, the display goes back to how it was.
#include "Renderer/WindowsHdrSwitch.h"
#include <cstdio>
#include <cstring>

static std::wstring MainDisplay()
{
    MONITORINFOEXW info = {};
    info.cbSize = sizeof(info);
    return GetMonitorInfoW(MonitorFromPoint({}, MONITOR_DEFAULTTOPRIMARY), &info) ? info.szDevice : L"";
}

static bool Reach(const std::wstring& device, bool wanted)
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

int main()
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    // One run at a time decides about the display.
    const HANDLE turn = CreateMutexW(nullptr, FALSE, L"FrankyRendererTestHdrSwitch");
    if (!turn || WaitForSingleObject(turn, 10 * 60 * 1000) == WAIT_TIMEOUT)
        return 1;
    const auto device = MainDisplay();
    const auto before = WindowsHdr::Query(device.c_str());
    puts(!before || !before->supported ? "unsupported" : before->enabled ? "on" : "off");
    char line[16];
    while (fgets(line, sizeof(line), stdin))
        puts(Reach(device, !strncmp(line, "on", 2)) ? "ok" : "failed");
    const bool restored = !before || !before->supported || Reach(device, before->enabled);
    ReleaseMutex(turn);
    return restored ? 0 : 1;
}
