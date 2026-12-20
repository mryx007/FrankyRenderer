#pragma once
#include <windows.h>

// Marks the open settings window (its property frame). The mark sits on the
// window, so it also works when the player loaded the renderer from another
// folder than the registered one, which provides the settings page.
inline constexpr wchar_t OpenMenuMark[] = L"FrankyRenderer.OpenMenu";

// Brings the open settings window of this process to the front. False when none
// is open.
inline bool ShowOpenMenu()
{
    HWND menu = nullptr;
    EnumWindows(
        [](HWND window, LPARAM result) -> BOOL
        {
            DWORD process = 0;
            GetWindowThreadProcessId(window, &process);
            if (process != GetCurrentProcessId() || !GetPropW(window, OpenMenuMark))
                return TRUE;
            *reinterpret_cast<HWND*>(result) = window;
            return FALSE;
        },
        LPARAM(&menu));
    if (!menu)
        return false;
    SetForegroundWindow(menu);
    return true;
}
