// Up and Down switch the marked list of the settings menu without opening it.
// Drives the real menu window on an invisible desktop.
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <d2d1.h>
#include <dwrite.h>
#include <dwmapi.h>
#include <wrl/client.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cwctype>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <ranges>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
#define private public
#include "UI/Direct2DSettingsHost.cpp"
#undef private

static int failures = 0;

static void Expect(bool ok, const char* what)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    failures += !ok;
}

static WPARAM popupKeys[4] = {};
static std::function<void()> whileOpen;
static LPARAM clickAt = 0;

static void CALLBACK PressPopupKeys(HWND, UINT, UINT_PTR timer, DWORD)
{
    KillTimer(nullptr, timer);
    if (HWND popup = FindWindowW(L"FrankyChoicePopup", nullptr))
    {
        if (clickAt)
            SendMessageW(popup, WM_LBUTTONDOWN, MK_LBUTTON, clickAt);
        for (const auto key : popupKeys)
            if (key)
            {
                SendMessageW(popup, WM_KEYDOWN, key, 0);
                if (whileOpen && IsWindow(popup))
                    whileOpen();
            }
    }
}

static int Run()
{
    PlaceboSettings settings;
    HWND parent = CreateWindowExW(0,
                                  L"STATIC",
                                  L"Menu keys",
                                  WS_POPUP | WS_VISIBLE,
                                  0,
                                  0,
                                  1000,
                                  900,
                                  nullptr,
                                  nullptr,
                                  GetModuleHandleW(nullptr),
                                  nullptr);
    HWND view = Direct2DSettingsHost::Create(parent, {0, 0, 1000, 900}, &settings, true);
    if (!view)
        return 2;
    auto* menu = reinterpret_cast<Direct2DHostWindow*>(GetWindowLongPtrW(view, GWLP_USERDATA));
    const auto draw = [&] { menu->Render(); };
    const auto open = [&](const wchar_t* page, const wchar_t* tab)
    {
        for (size_t i = 0; i < menu->m_pages.size(); ++i)
            if (menu->m_pages[i].name == page)
            {
                menu->SelectPage(int(i));
                const auto tabs = CardTabs(menu->m_pages[i]);
                const auto found = std::ranges::find(tabs, tab);
                menu->m_activeCard = found == tabs.end() ? 0 : int(found - tabs.begin());
            }
        menu->m_contentProgress = 1;
        draw();
    };
    // The nth list on the page as drawn.
    const auto list = [&](size_t n) -> HitRegion
    {
        for (const auto& hit : menu->m_hitRegions)
            if (hit.type == HitRegion::DropdownHeader && !n--)
                return hit;
        return {};
    };
    const auto click = [&](D2D1_RECT_F r)
    {
        const float scale = menu->Scale();
        const LPARAM at = MAKELPARAM(int((r.left + r.right) / 2 * scale), int((r.top + r.bottom) / 2 * scale));
        SendMessageW(view, WM_LBUTTONDOWN, MK_LBUTTON, at);
        SendMessageW(view, WM_LBUTTONUP, 0, at);
        draw();
    };
    const auto choose = [&](const HitRegion& hit, WPARAM first, WPARAM second, WPARAM third = 0, WPARAM fourth = 0)
    {
        popupKeys[0] = first;
        popupKeys[1] = second;
        popupKeys[2] = third;
        popupKeys[3] = fourth;
        SetTimer(nullptr, 0, 50, PressPopupKeys);
        click(hit.rect);
    };
    const auto key = [&](WPARAM k)
    {
        SendMessageW(view, WM_KEYDOWN, k, 0);
        draw();
    };
    // As in a player: its own shortcuts see every key of the thread first (Up
    // and Down change the volume), and the keyboard may be on another control.
    HWND button = CreateWindowExW(0,
                                  L"BUTTON",
                                  L"OK",
                                  WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                                  900,
                                  870,
                                  80,
                                  25,
                                  parent,
                                  nullptr,
                                  GetModuleHandleW(nullptr),
                                  nullptr);
    int volume = 0;
    const auto typed = [&](WPARAM k, LPARAM flags = 1)
    {
        PostMessageW(GetFocus(), WM_KEYDOWN, k, flags);
        MSG message;
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
            if (message.message == WM_KEYDOWN && (message.wParam == VK_UP || message.wParam == VK_DOWN))
                ++volume;
            else if (!IsDialogMessageW(parent, &message))
            {
                TranslateMessage(&message);
                DispatchMessageW(&message);
            }
        draw();
    };
    const auto listed = [](const D2DControl& c)
    {
        std::vector<int> values;
        for (const auto& item : c.choices)
            if (item.listed)
                values.push_back(item.value);
        return values;
    };

    open(L"Scaling", L"Filters");
    const auto upscaler = list(0), downscaler = list(1);
    if (!upscaler.pControl || !downscaler.pControl)
        return 3;
    const auto values = listed(*upscaler.pControl);
    const float other = downscaler.pControl->Value();
    const float opening = upscaler.pControl->Value();
    key(VK_DOWN);
    Expect(upscaler.pControl->Value() == opening, "no list marked: arrow keys change nothing");

    choose(upscaler, VK_HOME, VK_RETURN);
    Expect(int(upscaler.pControl->Value()) == values[0], "choose the first entry in the open list");
    Expect(menu->m_arrowList == upscaler.pControl && menu->m_keyboardIndex >= 0, "the used list stays marked");
    bool steps = true;
    for (size_t i = 1; i < values.size(); ++i)
    {
        key(VK_DOWN);
        steps &= int(upscaler.pControl->Value()) == values[i] && menu->m_keyboardIndex >= 0 &&
                 menu->m_hitRegions[size_t(menu->m_keyboardIndex)].pControl == upscaler.pControl;
    }
    Expect(steps, "Down goes through every entry and the mark stays on its list");
    key(VK_DOWN);
    Expect(int(upscaler.pControl->Value()) == values.back(), "Down stops at the last entry");
    key(VK_UP);
    Expect(int(upscaler.pControl->Value()) == values[values.size() - 2], "Up goes back");
    Expect(downscaler.pControl->Value() == other, "the other list is untouched");

    choose(upscaler, VK_HOME, VK_RETURN);
    typed(VK_DOWN);
    Expect(!volume && int(upscaler.pControl->Value()) == values[1], "the marked list gets the key before the player");
    typed(VK_DOWN, 1 | 1 << 30);
    Expect(!volume && int(upscaler.pControl->Value()) == values[2], "a held key keeps switching");
    SetFocus(button);
    typed(VK_UP);
    Expect(!volume && int(upscaler.pControl->Value()) == values[1], "also with the keyboard on the OK button");
    SetFocus(view);
    menu->m_searchFocused = true;
    menu->BeginEdit(nullptr, SearchEditRect(menu->m_searchBox));
    typed(VK_DOWN);
    Expect(int(upscaler.pControl->Value()) == values[1], "typing in the search box switches no list");
    menu->EndEdit();
    click(D2D1::RectF(400, 2, 402, 4));
    volume = 0;
    typed(VK_DOWN);
    Expect(volume == 1, "without a marked list the player keeps its keys");
    choose(upscaler, VK_HOME, VK_RETURN);

    // Keys in the open list: one click on the box is enough.
    std::vector<int> seen;
    whileOpen = [&] { seen.push_back(int(upscaler.pControl->Value())); };
    choose(upscaler, VK_DOWN, VK_DOWN, VK_UP, VK_RETURN);
    Expect(seen.size() >= 3 && seen[0] == values[1] && seen[1] == values[2] && seen[2] == values[1] &&
               int(upscaler.pControl->Value()) == values[1],
           "one click on the box: Up and Down switch at once in the open list");
    choose(upscaler, VK_DOWN, VK_DOWN, VK_ESCAPE);
    Expect(int(upscaler.pControl->Value()) == values[1], "Escape goes back to the filter from before");
    seen.clear();
    click(D2D1::RectF(400, 2, 402, 4));
    choose(upscaler, VK_ESCAPE, 0);
    Expect(menu->m_arrowList == upscaler.pControl, "opening a list marks it, also without choosing");
    key(VK_DOWN);
    Expect(int(upscaler.pControl->Value()) == values[2], "and the keys go on after it is closed");
    whileOpen = {};
    choose(upscaler, VK_HOME, VK_RETURN);

    // The mark must go with the click itself, not with a later redraw.
    choose(upscaler, VK_HOME, VK_RETURN);
    ValidateRect(view, nullptr);
    SendMessageW(view, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(int(401 * menu->Scale()), int(3 * menu->Scale())));
    Expect(menu->m_keyboardIndex < 0 && GetUpdateRect(view, nullptr, FALSE),
           "a click on an empty place removes the mark at once");
    SendMessageW(view, WM_LBUTTONUP, 0, 0);
    draw();
    clickAt = MAKELPARAM(-300, -300);
    choose(upscaler, 0, 0);
    Expect(!menu->m_arrowList && menu->m_keyboardIndex < 0,
           "a click beside the open list closes it and removes the mark");
    clickAt = MAKELPARAM(10, -10);
    choose(upscaler, 0, 0);
    Expect(menu->m_arrowList == upscaler.pControl, "a click on the box itself only closes the list");
    clickAt = 0;
    choose(upscaler, VK_HOME, VK_RETURN);

    // Many keys before the menu draws again, as with a held key.
    for (size_t i = 0; i < values.size() + 5; ++i)
        SendMessageW(view, WM_KEYDOWN, VK_UP, 0);
    draw();
    Expect(int(upscaler.pControl->Value()) == values[0], "held key reaches the first entry");

    const float scrolled = menu->m_scrollY;
    menu->m_scrollY = 100000;
    draw();
    const bool hidden = menu->m_keyboardIndex < 0;
    key(VK_DOWN);
    Expect(hidden && int(upscaler.pControl->Value()) == values[0], "a list scrolled out of view does not change");
    menu->m_scrollY = scrolled;
    draw();

    click(D2D1::RectF(400, 2, 402, 4));
    Expect(!menu->m_arrowList && menu->m_keyboardIndex < 0, "a click elsewhere removes the mark");
    const float before = upscaler.pControl->Value();
    key(VK_DOWN);
    Expect(upscaler.pControl->Value() == before, "after that arrow keys change nothing");

    for (int i = 0; i < 200 && menu->m_arrowList != downscaler.pControl; ++i)
        key(VK_TAB);
    const float tabbed = downscaler.pControl->Value();
    key(VK_DOWN);
    if (downscaler.pControl->Value() == tabbed)
        key(VK_UP);
    Expect(menu->m_arrowList == downscaler.pControl && downscaler.pControl->Value() != tabbed,
           "Tab reaches a list and the arrow keys switch it");

    // Every list of every page: no crash, the mark follows, also when the menu is rebuilt.
    int lists = 0;
    bool all = true;
    std::vector<std::pair<std::wstring, std::wstring>> places;
    for (const auto& page : menu->m_pages)
        for (const auto& tab : CardTabs(page).empty() ? std::vector<std::wstring>{L""} : CardTabs(page))
            places.emplace_back(page.name, tab);
    for (const auto& [page, tab] : places)
        for (float scroll = 0; scroll < 6000; scroll += 700)
        {
            open(page.c_str(), tab.c_str());
            if (scroll > menu->m_maxScrollY + 700)
                break;
            menu->m_scrollY = std::min(scroll, menu->m_maxScrollY);
            draw();
            for (size_t n = 0; list(n).pControl; ++n)
            {
                menu->m_arrowList = list(n).pControl;
                draw();
                const auto id = menu->m_arrowList->id;
                const float old = menu->m_arrowList->Value();
                key(VK_DOWN);
                if (menu->m_arrowList && menu->m_arrowList->Value() == old)
                    key(VK_UP);
                const bool ok = menu->m_arrowList && menu->m_arrowList->id == id &&
                                (menu->m_arrowList->Value() != old || listed(*menu->m_arrowList).size() < 2);
                if (!ok)
                    printf("  %ls / %ls / %ls: %s\n",
                           page.c_str(),
                           tab.c_str(),
                           id.c_str(),
                           menu->m_arrowList ? "unchanged" : "mark lost");
                all &= ok;
                ++lists;
                if (menu->m_arrowList)
                    menu->m_arrowList->set(old);
                menu->Changed();
                draw();
            }
        }
    printf("  %d lists stepped\n", lists);
    Expect(all && lists > 20, "arrow keys work in the lists of every page");
    DestroyWindow(parent);
    return failures ? 1 : 0;
}

int main()
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    if (!GetEnvironmentVariableW(L"PLACEBO_RENDERER_TEST_ROOT", nullptr, 0))
    {
        puts("FAIL run it through run_tests.py --menu-keys");
        return 1;
    }
    wchar_t name[80];
    swprintf_s(name, L"FrankyMenuKeys-%lu", GetCurrentProcessId());
    HDESK desktop = CreateDesktopW(name, nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    if (!desktop || !SetThreadDesktop(desktop) || FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)))
    {
        puts("FAIL private test desktop unavailable");
        return 1;
    }
    const int result = Run();
    if (result > 1)
        printf("FAIL menu setup %d\n", result);
    return result;
}
