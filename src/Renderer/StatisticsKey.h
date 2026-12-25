#pragma once
#include <windows.h>
#include <mutex>
#include <vector>
#include <algorithm>
#include "Settings/Shortcuts.h"

// Thread-local message hooks only in this process, never a global keyboard hook.
// Consume the renderer's shortcuts (Ctrl+J and those assigned on the Shortcuts
// page) before the host's accelerator handling, and post them to the renderer
// window. No renderer pointers are retained by the hook callback.
namespace StatisticsKey
{
// wParam: a Shortcuts::Action, Count + a custom entry, or a profile key
// (Shortcuts::FindAny).
inline constexpr UINT ActionMessage = WM_APP + 0x4b1;

// The renderer action for a key message with the given modifiers, or -1.
inline int ActionFor(UINT message, WPARAM key, bool control, bool alt, bool shift)
{
    if ((message != WM_KEYDOWN && message != WM_SYSKEYDOWN) || Shortcuts::ModifierKey(UINT(key)))
        return -1;
    return Shortcuts::FindAny(Shortcuts::Combo(UINT(key), control, alt, shift));
}

struct Entry
{
    HWND window;
    DWORD thread;
};

struct Hook
{
    DWORD thread;
    HHOOK handle;
};

inline std::mutex lock;
inline std::vector<Entry> windows;
inline std::vector<Hook> hooks;

// The settings window must run on the player's own thread: the video window can
// belong to the filter graph's thread, where the player would stay disabled.
// Set by the renderer; called from the player's message loop.
inline void (*openSettings)(HWND video) = nullptr;
inline HWND settingsVideo = nullptr;

inline UINT SettingsMessage()
{
    static const UINT message = RegisterWindowMessageW(L"FrankyRenderer.OpenSettings");
    return message;
}

// Asks the player's thread to open the settings for this video window.
inline void RequestSettings(HWND video)
{
    PostMessageW(GetAncestor(video, GA_ROOT), SettingsMessage(), reinterpret_cast<WPARAM>(video), 0);
}

inline void CALLBACK SettingsTimer(HWND, UINT, UINT_PTR id, DWORD)
{
    KillTimer(nullptr, id);
    HWND video = nullptr;
    {
        std::lock_guard guard(lock);
        std::swap(video, settingsVideo);
    }
    if (video && openSettings)
        openSettings(video);
}

// Leaves the hook before the window opens: its message loop runs until it closes.
inline bool HandleSettings(MSG& message)
{
    if (message.message != SettingsMessage())
        return false;
    const HWND video = reinterpret_cast<HWND>(message.wParam);
    std::lock_guard guard(lock);
    if (std::any_of(windows.begin(),
                    windows.end(),
                    [&](const Entry& e) { return e.window == video && e.thread == GetCurrentThreadId(); }) &&
        (settingsVideo || SetTimer(nullptr, 0, USER_TIMER_MINIMUM, SettingsTimer)))
        settingsVideo = video;
    message.message = WM_NULL;
    message.wParam = message.lParam = 0;
    return true;
}

inline bool Handle(MSG& message, bool control, bool alt, bool shift, HWND foreground)
{
    if (message.message != WM_KEYDOWN && message.message != WM_SYSKEYDOWN)
        return false;
    HWND target = nullptr;
    {
        std::lock_guard guard(lock);
        for (const auto& entry : windows)
            if (entry.thread == GetCurrentThreadId() && GetAncestor(entry.window, GA_ROOT) == foreground)
            {
                target = entry.window;
                break;
            }
    }
    if (!target)
        return false;
    // Only now read the assignments: most key presses belong to other windows.
    const int action = ActionFor(message.message, message.wParam, control, alt, shift);
    if (action < 0)
        return false;
    if (!(message.lParam & (1LL << 30)))
        PostMessageW(target, ActionMessage, WPARAM(action), 0);
    message.message = WM_NULL;
    message.wParam = message.lParam = 0;
    return true;
}

inline LRESULT CALLBACK Procedure(int code, WPARAM w, LPARAM l)
{
    if (code >= 0 && w == PM_REMOVE && !HandleSettings(*reinterpret_cast<MSG*>(l)))
        Handle(*reinterpret_cast<MSG*>(l),
               !!(GetKeyState(VK_CONTROL) & 0x8000),
               !!(GetKeyState(VK_MENU) & 0x8000),
               !!(GetKeyState(VK_SHIFT) & 0x8000),
               GetAncestor(GetForegroundWindow(), GA_ROOT));
    return CallNextHookEx(nullptr, code, w, l);
}

inline void Detach(HWND window)
{
    std::lock_guard guard(lock);
    windows.erase(std::remove_if(windows.begin(), windows.end(), [&](const Entry& e) { return e.window == window; }),
                  windows.end());
    for (auto it = hooks.begin(); it != hooks.end();)
        if (std::none_of(windows.begin(), windows.end(), [&](const Entry& e) { return e.thread == it->thread; }))
        {
            UnhookWindowsHookEx(it->handle);
            it = hooks.erase(it);
        }
        else
            ++it;
}

inline void Attach(HWND window)
{
    const HWND root = GetAncestor(window, GA_ROOT);
    DWORD process = 0;
    DWORD thread = GetWindowThreadProcessId(root, &process);
    if (!thread || process != GetCurrentProcessId())
        return;
    std::lock_guard guard(lock);
    for (const auto& entry : windows)
        if (entry.window == window && entry.thread == thread)
            return;
    windows.erase(std::remove_if(windows.begin(), windows.end(), [&](const Entry& e) { return e.window == window; }),
                  windows.end());
    if (std::none_of(hooks.begin(), hooks.end(), [&](const Hook& h) { return h.thread == thread; }))
    {
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(&Procedure),
                           &module);
        HHOOK hook = SetWindowsHookExW(WH_GETMESSAGE, Procedure, module, thread);
        if (!hook)
            return;
        hooks.push_back({thread, hook});
    }
    windows.push_back({window, thread});
}
}
