#include "UI/Direct2DSettingsHost.h"
#include "Settings/SettingsIni.h"
#include "Settings/SettingsBackup.h"
#include "Settings/LiveSettings.h"
#include "UI/MenuTheme.h"
#include "UI/Translation.h"
#include "Settings/QualityPresets.h"
#include "Renderer/QualityBenchmark.h"
#include <thread>
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <vector>
#include <string>
#include <string_view>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <memory>
#include <ranges>
#include <unordered_map>
#include <type_traits>
#include <commdlg.h>
#include <shellapi.h>
#include <commctrl.h>
#include <windowsx.h>
#include <cerrno>
#include "UI/ChoicePopup.h"

#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")

using Microsoft::WRL::ComPtr;

#include "UI/Direct2DSettingsModel.h"
#include "UI/ProfilePage.h"
#include "UI/ShortcutsPage.h"

// Animation timer. Windows rounds timers up to its tick (15.6 ms unless a
// program raises the timer resolution): 16 ms would wait two ticks, about
// 32 frames per second; 10 ms (the shortest timer) fires every tick.
static constexpr UINT AnimationTick = USER_TIMER_MINIMUM;
static constexpr wchar_t WikiUrl[] = L"https://mryx007.github.io/FrankyRenderer/";
static constexpr float IconRailWidth = 44.f;
static constexpr float IconRailTop = 112.f;
static constexpr float IconRailInset = 4.f;
static constexpr float IconRailStep = 36.f;
static constexpr float IconRailButtonHeight = 32.f;

// Menu texts outside the settings model, for the translation template.
static std::wstring KeyText(const std::wstring& name);

static constexpr const wchar_t* MenuTexts[] = {L"Key name: Ctrl",
                                               L"Key name: Alt",
                                               L"Key name: Shift",
                                               L"Key name: Space",
                                               L"Key name: Enter",
                                               L"Key name: Tab",
                                               L"Key name: Backspace",
                                               L"Key name: Left",
                                               L"Key name: Right",
                                               L"Key name: Up",
                                               L"Key name: Down",
                                               L"Key name: Page Up",
                                               L"Key name: Page Down",
                                               L"Key name: Home",
                                               L"Key name: End",
                                               L"Key name: Insert",
                                               L"Key name: Delete",
                                               L"Next",
                                               L"On/Off",
                                               L"not available",
                                               L"Press the keys…",
                                               L"None",
                                               L"%s is already used by \"%s\".",
                                               L"On",
                                               L"Off",
                                               L"Shaders",
                                               L"Quality",
                                               L"Custom",
                                               L"Automatic",
                                               L"Picture Controls",
                                               L"Color Adjustment",
                                               L"Keyboard Shortcuts",
                                               L"Shader Chain",
                                               L"Format & Buffering",
                                               L"Scaling & Motion",
                                               L"Reset",
                                               L"Image Analysis",
                                               L"Show Analysis Tools",
                                               L"Smooth Motion",
                                               L"Debanding",
                                               L"Enable Debanding",
                                               L"Image Enhancement",
                                               L"Filter to Edit",
                                               L"Adaptive Sharpen",
                                               L"Black Bar Detection",
                                               L"LUT",
                                               L"No LUT in the video folder",
                                               L"Several LUTs in the video folder",
                                               L"LUT in the video folder unreadable",
                                               L"At %sp this display offers %s Hz.",
                                               L"No 23 or 24 Hz mode, so films cannot switch here.",
                                               L"Other resolutions: %s.",
                                               L"Delete profile?",
                                               L"\"%s\" and its settings will be removed.",
                                               L"Cancel",
                                               L"Delete",
                                               L"Profile",
                                               L"The menu now shows \"%s\". Changes on all pages go into the profile.",
                                               L"Main",
                                               L"Reset all settings of the profile \"%s\" to neutral values?",
                                               L"The profile has neutral settings again.",
                                               L"This folder already belongs to the profile \"%s\".",
                                               L"This Blu-ray ISO already belongs to the profile \"%s\".",
                                               L"No Blu-ray ISO is playing.",
                                               L"This file already belongs to the profile \"%s\".",
                                               L"No file is playing.",
                                               L"Could not save the profile.",
                                               L"Your own settings.",
                                               L"None saved yet.",
                                               L"Display",
                                               L"Rename",
                                               L"Reset Page",
                                               L"Reset Shader",
                                               L"Input",
                                               L"Luma",
                                               L"Chroma",
                                               L"Image",
                                               L"Before Scaling",
                                               L"After Scaling",
                                               L"Output",
                                               L"Saved",
                                               L"Save (%d)",
                                               L"Search settings",
                                               L"Could not open the wiki.",
                                               L"Search Results",
                                               L"Matching settings for: \"%s\"",
                                               L"No settings matching this term found.",
                                               L"All Off",
                                               L"Settings saved.",
                                               L"Could not save settings.",
                                               L"Select an ICC profile file first.",
                                               L"Select a 3D LUT file first.",
                                               L"Select an HDR 3D LUT file first.",
                                               L"Value or combination is outside the supported range.",
                                               L"Could not open the INI file dialog.",
                                               L"All settings exported.",
                                               L"All settings imported.",
                                               L"Replace all settings with the ones in this file?",
                                               L"All display profiles imported.",
                                               L"INI imported. Select Save to keep it.",
                                               L"INI settings imported.",
                                               L"Could not apply INI settings. Check external ICC and LUT files.",
                                               L"Could not read display profiles.",
                                               L"Enter a display name (1 to 80 characters).",
                                               L"Enter a number within the supported range.",
                                               L"Automatic (Windows)",
                                               L"English",
                                               L"Quality",
                                               L"Custom",
                                               L"Measured",
                                               L"Measuring…",
                                               L"Measure this PC",
                                               L"Picks the best settings for this PC.",
                                               L"Measured: %s (%.1f of %.1f ms)",
                                               L"Measured: same as %s (%.1f of %.1f ms)",
                                               L"Could not measure this display.",
                                               L"Measurement failed.",
                                               L"Reset All",
                                               L"Range",
                                               L"Reset Shortcuts",
                                               L"Remove all shortcuts? Ctrl+J stays for the statistics.",
                                               L"Reset all settings for this display to their defaults? Theme and "
                                               L"language stay.",
                                               L"All settings reset to defaults."};

// Translates everything the settings model only displays. Page names, card
// titles and tab names stay English here: the menu logic uses them as
// identifiers, so they are translated when drawn.
static void TranslatePages(std::vector<D2DPage>& pages)
{
    for (auto& page : pages)
    {
        page.subtitle = Tr(page.subtitle);
        for (auto& card : page.cards)
        {
            card.subtitle = Tr(card.subtitle);
            for (auto& c : card.controls)
            {
                c.id = c.name;
                if (page.name == L"General" && card.title == L"Image Analysis" && c.id == L"Image Analysis")
                    c.name = Tr(L"Show Analysis Tools");
                else if (page.name == L"Processing" && card.title == L"Debanding" && c.id == L"Debanding")
                    c.name = Tr(L"Enable Debanding");
                else if (page.name == L"Scaling" && c.id == L"Role")
                    c.name = Tr(L"Filter to Edit");
                else
                    c.name = Tr(c.name);
                // Some descriptions append live details on a new line, e.g. the
                // display modes a monitor offers; translate the text before them.
                const auto lineBreak = c.desc.find(L'\n');
                const auto whole = Tr(c.desc);
                c.desc = whole != c.desc || lineBreak == std::wstring::npos
                             ? whole
                             : Tr(c.desc.substr(0, lineBreak)) + c.desc.substr(lineBreak);
                c.placeholder = Tr(c.placeholder);
                c.invalidText = Tr(c.invalidText);
                c.actionLabel = Tr(c.actionLabel);
                for (auto& choice : c.choices)
                {
                    choice.label = Tr(choice.label);
                    choice.description = Tr(choice.description);
                }
                if (c.detail)
                    c.detail = [detail = c.detail] { return Tr(detail()); };
            }
        }
    }
}

// The native search field inside the drawn header search box.
static D2D1_RECT_F SearchEditRect(const D2D1_RECT_F& box)
{
    return D2D1::RectF(box.left + 32, box.top + 7, box.right - 30, box.bottom - 6);
}

// Decimal places for a slider value, from its step: 0.01 gives two, 1 none.
// The display shows at most two; typing shows the full step precision.
static int SliderDecimals(const D2DControl& c, bool editing = false)
{
    if (c.kind == ControlKind::SliderInt || c.stepVal >= 1.f)
        return 0;
    const int step = c.stepVal > 0 ? std::clamp(int(std::ceil(-std::log10(c.stepVal) - 1e-4)), 0, 4) : 3;
    return editing ? step : std::min(step, 2);
}

static float SliderFraction(const D2DControl& c, float value)
{
    const double low = c.minVal, high = c.maxVal;
    if (c.logarithmic && high > low)
        return float(std::log1p(std::clamp(double(value), low, high) - low) / std::log1p(high - low));
    return high > low ? float(std::clamp((double(value) - low) / (high - low), 0., 1.)) : 0.f;
}

static float SliderValue(const D2DControl& c, float fraction)
{
    const double low = c.minVal, high = c.maxVal;
    if (fraction <= 0)
        return c.minVal;
    if (fraction >= 1)
        return c.maxVal;
    if (c.logarithmic && high > low)
        return float(std::clamp(low + std::expm1(double(fraction) * std::log1p(high - low)), low, high));
    return float(low + std::clamp(double(fraction), 0., 1.) * (high - low));
}

static std::wstring NumberText(const D2DControl& control, float value, bool range = false)
{
    wchar_t text[64];
    const int minimumDecimals = range && control.kind == ControlKind::SliderFloat && control.stepVal < 1.f &&
                                        value != 0 && std::abs(value) < 10.f
                                    ? 1
                                    : 0;
    swprintf_s(text, L"%.*f", std::max(minimumDecimals, SliderDecimals(control, true)), double(value));
    std::wstring result(text);
    const auto point = result.find(L'.');
    if (point != std::wstring::npos)
    {
        while (result.ends_with(L"0") && result.size() > point + 1 + size_t(minimumDecimals))
            result.pop_back();
        if (result.ends_with(L"."))
            result.pop_back();
    }
    if (result.starts_with(L"-0") && result.find_first_not_of(L"-0.") == std::wstring::npos)
        result.erase(0, 1);
    return result;
}

static float NumberStep(const D2DControl& control)
{
    const float step = control.stepVal > 0 ? control.stepVal : 1.f;
    if (control.kind == ControlKind::SliderInt || step >= 1.f)
        return step;
    return step < .01f ? step * 10.f : step * 5.f;
}

static float AdjustedNumber(const D2DControl& control, int direction, int multiplier = 1)
{
    double value = double(control.Value()) + direction * double(NumberStep(control)) * multiplier;
    if (control.stepVal > 0)
        value = std::round(value / double(control.stepVal)) * double(control.stepVal);
    return float(std::clamp(value, double(control.minVal), double(control.maxVal)));
}

// Hit-test region helper
struct HitRegion
{
    enum Type
    {
        None,
        PageSelect,
        Toggle,
        Slider,
        DropdownHeader,
        SearchBox,
        WikiLink,
        SearchClearBtn,
        ResetBtn,
        ResetAllBtn,
        ApplyBtn,
        DisplayProfile,
        QualityPresetBtn,
        ProfileSelectBtn,
        RenameDisplay,
        Number,
        Decrement,
        Increment,
        StepAtLimit, // Responds to hover while the numeric value is at its bound.
        Action,
        ResetValue,
        SettingHelp,
        Scrollbar,
        ShaderItem,
        ShaderToggle,
        TabClose,
        ChoiceTab,
        CardTab,
        Shortcut,
        ShortcutClear
    } type = None;

    D2D1_RECT_F rect = {};
    int pageIndex = -1;
    D2DControl* pControl = nullptr;
    D2D1_RECT_F trackRect = {};
};

static UINT32 SettingTextColor(const MenuPalette& palette)
{
    const auto ink = palette.light ? palette.textMain : MixColor(palette.textMain, palette.app, .12f);
    if (CustomMenuColor(MenuColor::Background) != UseThemeColor || CustomMenuColor(MenuColor::Text) != UseThemeColor)
        return ReadableMenuColor(ink, palette.app, MenuFieldFill(palette), 4.5f);
    return ink;
}

static bool SameHitRect(const D2D1_RECT_F& a, const D2D1_RECT_F& b)
{
    return a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom;
}

#include <cwctype>

static bool MatchesFilter(const std::wstring& text, const std::wstring& query)
{
    size_t start = 0;
    while (start < query.size())
    {
        while (start < query.size() && iswspace(query[start]))
            start++;
        if (start == query.size())
            break;
        size_t end = start;
        while (end < query.size() && !iswspace(query[end]))
            end++;
        const auto term = query.substr(start, end - start);
        if (std::search(text.begin(),
                        text.end(),
                        term.begin(),
                        term.end(),
                        [](wchar_t a, wchar_t b) { return towlower(a) == towlower(b); }) == text.end())
            return false;
        start = end;
    }
    return true;
}

static bool
ControlMatches(const D2DControl& control, const D2DCard& card, const D2DPage& page, const std::wstring& query)
{
    return MatchesFilter(page.name + L" " + Tr(page.name) + L" " + card.title + L" " + Tr(card.title) + L" " +
                             control.id + L" " + control.name + L" " + control.desc,
                         query);
}

static bool SearchShows(const D2DControl& control, const D2DCard& card, const D2DPage& page, const std::wstring& query)
{
    if (control.hidden)
        return control.searchByCard && MatchesFilter(card.title + L" " + Tr(card.title), query);
    return ControlMatches(control, card, page, query);
}

class Direct2DHostWindow
{
  public:
    HWND m_hwnd = nullptr;
    // The settings the controls edit: with a profile shown, the normal settings
    // with it on top. Direct2DSettingsHost::Save gives the normal settings.
    PlaceboSettings* m_pSettings = nullptr;
    bool m_standalone = false;
    float m_hoverProgress = 1;
    ULONGLONG m_hoverStarted = 0;
    int m_hoverPage = -1, m_hoverTab = -1;
    D2D1_RECT_F m_hoverRect = {}, m_previousHoverRect = {}, m_pressRect = {};
    bool m_hoverSlider = false, m_previousHoverSlider = false, m_pressSlider = false;
    ULONGLONG m_contentStarted = 0, m_pressedAt = 0;
    float m_contentProgress = 1;
    int m_previousCard = -1;
    int m_paletteVersion = -1;
    int m_languageVersion = g_menuLanguageVersion;
    int m_profileVersion = ProfilePage::g_version;
    int m_shortcutsVersion = ShortcutsPage::g_version;
    // When a profile was added or the delete dialog closed: the second click
    // of a double-click must not act on the tabs that moved meanwhile.
    ULONGLONG m_profileCreated = 0;
    // Edited in place of a profile tab after a double-click.
    D2DControl m_tabRename;
    // Profile whose close mark was clicked: a dialog asks before deleting it.
    std::wstring m_deleteTab;
    D2D1_RECT_F m_dialogBox = {}, m_dialogConfirm = {}, m_dialogCancel = {};
    D2D1_POINT_2F m_dialogMouse = {-1, -1};

    struct ToggleTween
    {
        float from, target;
        ULONGLONG started;
    };

    std::unordered_map<const D2DControl*, ToggleTween> m_toggleTweens;

    // Text layouts for measuring, kept between paints: the menu repaints up
    // to every refresh while it animates, and its texts rarely change.
    std::unordered_map<std::wstring, ComPtr<IDWriteTextLayout>> m_layouts;

    // Which controls a profile changes, and for which settings that was read.
    // Counts edits and rebuilt pages; either can change what controls show.
    unsigned m_generation = 0;

    // Each card's measured rows, for the width, title and controls they were measured with.
    struct CardLayout
    {
        float width = -1, titleHeight = 0, headerHeight = 0, cardHeight = 0;
        bool showHeader = false;
        std::wstring title;
        std::vector<const D2DControl*> controls;
        std::vector<float> rowHeights;
    };

    std::unordered_map<const D2DCard*, CardLayout> m_cardLayouts;
    PlaceboSettings m_cardLayoutSettings;
    unsigned m_cardLayoutGeneration = ~0u;

    IDWriteTextLayout*
    Layout(const std::wstring& text, IDWriteTextFormat* format, float width, float height, bool noWrap = false)
    {
        if (!format || !m_pDWriteFactory)
            return nullptr;
        // The format's alignment and wrapping change while drawing; they are
        // copied into a layout when it is made, so they are part of the key.
        const int settings[] = {int(format->GetTextAlignment()),
                                int(format->GetParagraphAlignment()),
                                int(format->GetWordWrapping()),
                                int(noWrap)};
        std::wstring key(reinterpret_cast<const wchar_t*>(&format), sizeof(format) / sizeof(wchar_t));
        key.append(reinterpret_cast<const wchar_t*>(&width), sizeof(width) / sizeof(wchar_t));
        key.append(reinterpret_cast<const wchar_t*>(&height), sizeof(height) / sizeof(wchar_t));
        key.append(reinterpret_cast<const wchar_t*>(settings), sizeof(settings) / sizeof(wchar_t));
        key += text;
        if (const auto found = m_layouts.find(key); found != m_layouts.end())
            return found->second.Get();
        ComPtr<IDWriteTextLayout> layout;
        if (FAILED(m_pDWriteFactory->CreateTextLayout(
                text.c_str(), UINT32(text.size()), format, width, height, layout.GetAddressOf())))
            return nullptr;
        if (noWrap)
            layout->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        if (m_layouts.size() >= 4096)
            m_layouts.clear();
        return m_layouts.emplace(std::move(key), std::move(layout)).first->second.Get();
    }

    // The width a text needs on one line in the given format.
    float
    TextWidth(const std::wstring& text, IDWriteTextFormat* format, float room, float fallback, bool noWrap = false)
    {
        DWRITE_TEXT_METRICS metrics = {};
        const auto layout = Layout(text, format, room, 40, noWrap);
        return layout && SUCCEEDED(layout->GetMetrics(&metrics)) ? metrics.widthIncludingTrailingWhitespace : fallback;
    }

    void ContentTransition()
    {
        m_contentStarted = GetTickCount64();
        m_contentProgress = 0;
        m_hoverRect = m_previousHoverRect = {};
        SetTimer(m_hwnd, 17, AnimationTick, nullptr);
    }

    void SelectPage(int index)
    {
        if (index == m_activePage && m_searchQuery.empty())
            return;
        m_activePage = index;
        m_activeCard = 0;
        m_previousCard = -1;
        ContentTransition();
        m_scrollY = 0;
        m_searchQuery.clear();
        m_searchFocused = false;
    }

    float ToggleProgress(const D2DControl& control)
    {
        const float target = control.Value() != 0 ? 1.f : 0.f;
        auto [item, inserted] = m_toggleTweens.try_emplace(&control, ToggleTween{target, target, 0});
        auto& tween = item->second;
        const auto now = GetTickCount64();
        const float t = std::clamp(float(now - tween.started) / 160.f, 0.f, 1.f);
        const float eased = t * t * (3.f - 2.f * t);
        const float position = tween.from + (tween.target - tween.from) * eased;
        if (tween.target != target)
        {
            tween = {position, target, now};
            SetTimer(m_hwnd, 17, AnimationTick, nullptr);
        }
        return position;
    }

    void DrawInteractionFeedback()
    {
        // A profile tab being renamed shows its field, not a hover frame.
        if (m_editControl == &m_tabRename)
            return;
        auto draw = [&](D2D1_RECT_F rect, float opacity, bool slider)
        {
            if (rect.right <= rect.left || rect.bottom <= rect.top || opacity <= 0)
                return;
            if (std::any_of(m_hitRegions.begin(),
                            m_hitRegions.end(),
                            [&](const HitRegion& hit)
                            { return hit.type == HitRegion::SettingHelp && SameHitRect(hit.rect, rect); }))
                return;
            m_brushHoverBg->SetOpacity(opacity * .65f);
            m_brushAccent->SetOpacity(opacity * .48f);
            if (slider)
            {
                const auto circle =
                    D2D1::Ellipse(D2D1::Point2F((rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2),
                                  8.f + opacity * 3.f,
                                  8.f + opacity * 3.f);
                m_pRenderTarget->FillEllipse(circle, m_brushHoverBg.Get());
                m_pRenderTarget->DrawEllipse(circle, m_brushAccent.Get(), 1.2f);
            }
            else
            {
                // Small controls (switches) are capsules; follow their shape.
                const float height = rect.bottom - rect.top;
                const float radius = height <= 24.f ? height / 2 : 6.f;
                m_pRenderTarget->FillRoundedRectangle(D2D1::RoundedRect(rect, radius, radius), m_brushHoverBg.Get());
                m_pRenderTarget->DrawRoundedRectangle(
                    D2D1::RoundedRect(rect, radius, radius), m_brushAccent.Get(), .65f);
            }
            m_brushHoverBg->SetOpacity(1);
            m_brushAccent->SetOpacity(1);
        };
        draw(m_previousHoverRect, 1.f - m_hoverProgress, m_previousHoverSlider);
        draw(m_hoverRect, m_hoverProgress, m_hoverSlider);
        const float pressed = 1.f - std::clamp(float(GetTickCount64() - m_pressedAt) / 160.f, 0.f, 1.f);
        draw(m_pressRect, pressed, m_pressSlider);
    }

    int RailPageAt(float x, float y) const
    {
        if (!g_menuShowSidebar || x < IconRailInset || x >= IconRailWidth || y < IconRailTop)
            return -1;
        const int index = int((y - IconRailTop) / IconRailStep);
        return index < int(m_pages.size()) && y <= IconRailTop + index * IconRailStep + IconRailButtonHeight ? index
                                                                                                             : -1;
    }

    void Hover(int page, int tab = -1, D2D1_RECT_F rect = {}, bool slider = false)
    {
        if (page == m_hoverPage && tab == m_hoverTab && slider == m_hoverSlider && rect.left == m_hoverRect.left &&
            rect.top == m_hoverRect.top && rect.right == m_hoverRect.right && rect.bottom == m_hoverRect.bottom)
            return;
        m_previousHoverSlider = m_hoverSlider;
        m_hoverSlider = slider;
        m_previousHoverRect = m_hoverRect;
        m_hoverRect = rect;
        m_hoverPage = page;
        m_hoverTab = tab;
        m_hoverStarted = GetTickCount64();
        m_hoverProgress = 0;
        SetTimer(m_hwnd, 17, AnimationTick, nullptr);
        InvalidateRect(m_hwnd, nullptr, FALSE);
    }

    void Animate()
    {
        const auto now = GetTickCount64();
        m_hoverProgress = std::clamp(float(now - m_hoverStarted) / 110.f, 0.f, 1.f);
        const float contentT = std::clamp(float(now - m_contentStarted) / 170.f, 0.f, 1.f);
        m_contentProgress = 1.f - (1.f - contentT) * (1.f - contentT) * (1.f - contentT);
        bool toggles = false;
        for (const auto& item : m_toggleTweens)
            toggles |= now - item.second.started < 160;
        if (m_hoverProgress >= 1 && contentT >= 1 && now - m_pressedAt >= 160 && !toggles)
            KillTimer(m_hwnd, 17);
        InvalidateRect(m_hwnd, nullptr, FALSE);
    }

    bool m_displayProfiles = false;
    std::vector<DisplayProfiles::Device> m_devices;
    std::function<HRESULT(const PlaceboSettings&)> m_preview;
    PlaceboSettings m_accepted, m_applied;
    // The choice at the top of the menu: ContentProfiles::DefaultName or a
    // profile, at first the one of the playing video. The menu edits m_editing
    // (empty: Main); m_base holds the display's normal settings and
    // *m_pSettings them with that profile on top. Another choice is previewed
    // on the playing video until the menu closes.
    std::wstring m_selection, m_editing;
    bool m_previewing = false;
    PlaceboSettings m_base;
    std::wstring EditTarget() const;
    void LoadEditTarget();
    void SelectProfile(const std::wstring& selection);
    void SelectProfileMenu(const D2D1_RECT_F& rect);
    void SyncProfiles();
    void ResetControl(D2DControl& c);
    void StepList(int direction);
    bool HandleProfileRequests();
    HWND m_edit = nullptr;
    bool m_renamingDisplay = false;
    D2D1_RECT_F m_displayRect = {};
    D2DControl* m_editControl = nullptr;
    HFONT m_editFont = nullptr;
    std::wstring m_error;
    bool m_pending = false;
    int m_keyboardIndex = -1;
    // The list that Up and Down switch: the last one used or reached with Tab.
    D2DControl* m_arrowList = nullptr;
    float m_editOriginal = 0;
    bool m_editAdjusted = false;
    // Popups and file dialogs run nested message loops in which the player
    // may destroy this window. Callers check this flag before touching members.
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);

    float Scale() const
    {
        return float(GetDpiForWindow(m_hwnd)) / 96.f;
    }

    void Changed();
    void Preview();
    void SelectDisplayProfile(const D2D1_RECT_F& rect);
    void SelectQualityPreset(const D2D1_RECT_F& rect);

    // Quality measurement runs on its own thread; timer 19 polls it.
    struct Measurement
    {
        std::atomic<float> progress = 0;
        std::atomic<bool> cancel = false, done = false;
        BenchmarkResult result;
        std::wstring profile;
    };

    std::shared_ptr<Measurement> m_measurement;
    std::thread m_measureThread;
    void StartMeasurement();
    void FinishMeasurement();
    void ResetAll();
    // Short notice at the bottom of the window, visible with a closed sidebar.
    std::wstring m_toast;
    // Quality origin, recomputed only when the settings change.
    PlaceboSettings m_qualitySettings = {};
    QualityOrigin m_quality;
    bool m_qualityKnown = false;

    QualityOrigin Quality()
    {
        if (!m_qualityKnown || memcmp(&m_qualitySettings, m_pSettings, sizeof(PlaceboSettings)))
        {
            m_qualitySettings = *m_pSettings;
            m_quality = CurrentQuality(*m_pSettings);
            m_qualityKnown = true;
        }
        return m_quality;
    }

    void ShowToast(const std::wstring& text);
    void DrawToast(D2D1_SIZE_F size);
    void DrawDeleteDialog(D2D1_SIZE_F size);
    void CloseDeleteDialog(bool confirm);
    void AdoptDisplayProfile(const std::wstring& id);
    void TransferIni(bool importing);
    HRESULT ApplyImported(const PlaceboSettings& candidate);
    // Key field on the Shortcuts page waiting for keys (D2DControl::shortcut), or -1.
    int m_shortcutCapture = -1;
    HHOOK m_captureHook = nullptr;
    static inline HWND s_captureWindow = nullptr;
    static constexpr UINT CaptureKeyMessage = WM_APP + 0x5c1;
    static LRESULT CALLBACK CaptureProc(int, WPARAM, LPARAM);
    void StartShortcutCapture(int action);
    void StopShortcutCapture();
    void OnShortcutKey(UINT key, bool control, bool alt, bool shift);
    // A profile's own key also works while the menu is open: it chooses that
    // profile at the top, pressed again Main. Taken before the player's
    // accelerators, like the key fields.
    HHOOK m_profileHook = nullptr;
    static inline HWND s_profileWindow = nullptr;
    static constexpr UINT ProfileKeyMessage = WM_APP + 0x5c2;
    static constexpr UINT ListKeyMessage = WM_APP + 0x5c3;
    static LRESULT CALLBACK ProfileKeyProc(int, WPARAM, LPARAM);
    void OnProfileKey(int shortcut);
    void BeginEdit(D2DControl*, const D2D1_RECT_F&, bool renameDisplay = false);
    void EndEdit(bool accept = true);
    void EditChanged();
    static LRESULT CALLBACK EditProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);

    // Direct2D & DirectWrite core
    ComPtr<ID2D1Factory> m_pD2DFactory;
    ComPtr<ID2D1HwndRenderTarget> m_pRenderTarget;
    ComPtr<IDWriteFactory> m_pDWriteFactory;

    // Brushes
    ComPtr<ID2D1SolidColorBrush> m_brushBgCardHeader;
    ComPtr<ID2D1SolidColorBrush> m_brushBorderCard;
    ComPtr<ID2D1SolidColorBrush> m_brushBorderSubtle;
    ComPtr<ID2D1SolidColorBrush> m_brushTextMain;
    ComPtr<ID2D1SolidColorBrush> m_brushSettingText;
    ComPtr<ID2D1SolidColorBrush> m_brushTextMuted;
    ComPtr<ID2D1SolidColorBrush> m_brushTextDim;
    ComPtr<ID2D1SolidColorBrush> m_brushAccent;
    ComPtr<ID2D1SolidColorBrush> m_brushAccentHover;
    ComPtr<ID2D1SolidColorBrush> m_brushFieldBg;
    ComPtr<ID2D1SolidColorBrush> m_brushHoverBg;
    ComPtr<ID2D1SolidColorBrush> m_brushActiveBg;
    ComPtr<ID2D1SolidColorBrush> m_brushToggleOn;
    ComPtr<ID2D1SolidColorBrush> m_brushToggleOff;
    ComPtr<ID2D1SolidColorBrush> m_brushSliderTrack;
    ComPtr<ID2D1SolidColorBrush> m_brushSliderFill;
    ComPtr<ID2D1SolidColorBrush> m_brushSliderThumb;
    // A switch's track colour while it moves; recoloured for each switch.
    ComPtr<ID2D1SolidColorBrush> m_brushToggleTrack;

    // Text formats
    ComPtr<IDWriteTextFormat> m_fmtTitle;
    ComPtr<IDWriteTextFormat> m_fmtSubtitle;
    ComPtr<IDWriteTextFormat> m_fmtNav;
    ComPtr<IDWriteTextFormat> m_fmtTab;
    ComPtr<IDWriteTextFormat> m_fmtCardTitle;
    ComPtr<IDWriteTextFormat> m_fmtCardSubtitle;
    ComPtr<IDWriteTextFormat> m_fmtLabel;
    ComPtr<IDWriteTextFormat> m_fmtDesc;
    // Text fields: regular weight, drawn with GDI metrics like their edit control.
    ComPtr<IDWriteTextFormat> m_fmtTextField;
    ComPtr<IDWriteTextFormat> m_fmtValue;
    ComPtr<IDWriteTextFormat> m_fmtChoice;
    ComPtr<IDWriteTextFormat> m_fmtRange;
    ComPtr<IDWriteTextFormat> m_fmtIcon;
    ComPtr<IDWriteTextFormat> m_fmtSelectedIcon;

    // Layout & State
    int m_activePage = 0;
    int m_activeCard = 0;
    float m_scrollY = 0.0f;
    float m_maxScrollY = 0.0f;
    // Rows of the shader list shown at once.
    static constexpr int ShaderListRows = 7;
    int m_selectedShader = 0, m_shaderOffset = 0;
    int m_scrollDrag = 0;
    float m_scrollGrab = 0;
    D2D1_RECT_F m_scrollTrack = {}, m_scrollThumb = {}, m_shaderList = {};
    void DrawScrollbar(D2D1_RECT_F track, float offset, float extent, float viewport, int target);
    std::wstring m_searchQuery;
    bool m_searchFocused = false;
    D2D1_RECT_F m_searchBox = {};
    // Values as last loaded or saved; the Save button shows how many differ.
    PlaceboSettings m_saved;
    int m_unsaved = 0;
    void DrawSearchBox(D2D1_RECT_F box);
    void CountUnsaved();

    // Dragging / Active interaction
    D2DControl* m_pDraggingSlider = nullptr;
    D2D1_RECT_F m_draggingTrackRect = {};
    D2DControl* m_stepControl = nullptr;
    int m_stepDirection = 0;
    ULONGLONG m_stepStarted = 0;

    void StopNumberRepeat()
    {
        const bool wasRepeating = m_stepControl != nullptr;
        m_stepControl = nullptr;
        m_stepDirection = 0;
        if (m_hwnd)
            KillTimer(m_hwnd, 18);
        if (wasRepeating && m_hwnd && GetCapture() == m_hwnd)
            ReleaseCapture();
    }

    // Hit regions collected during render pass
    std::vector<HitRegion> m_hitRegions;

    // Pages model
    std::vector<D2DPage> m_pages;

    Direct2DHostWindow(HWND hwnd, PlaceboSettings* settings, bool standalone)
        : m_hwnd(hwnd), m_pSettings(settings), m_standalone(standalone)
    {
        m_accepted = m_applied = m_saved = m_base = *settings;
        const auto playing = ContentProfiles::PlayingProfile();
        m_selection = playing.empty() ? ContentProfiles::DefaultName : playing;
        m_editing = EditTarget();
        if (!m_editing.empty())
            LoadEditTarget();
        InitPages();
        RestorePosition();
        InitD2D();
    }

    // "Remember Last Page": back to the page, tab and scroll position of the
    // last close. A page or tab that no longer exists keeps the first page.
    void RestorePosition();
    void SavePosition() const;

    ~Direct2DHostWindow()
    {
        SavePosition();
        *m_alive = false;
        StopShortcutCapture();
        // The playing video returns to the profile its folder gives it.
        if (m_previewing)
        {
            ContentProfiles::StopPreview();
            if (m_preview)
                m_preview(m_base);
        }
        // Slider changes of the last moments are still waiting for the file.
        SettingsStore::Flush();
        if (m_measureThread.joinable())
        {
            m_measurement->cancel = true;
            m_measureThread.join();
        }
        if (m_editFont)
            DeleteObject(m_editFont);
        DiscardDeviceResources();
    }

    void InitPages();
    HRESULT InitD2D();
    HRESULT CreateTextFormats();
    HRESULT CreateDeviceResources();
    void DiscardDeviceResources();
    void Render();
    void OnLButtonDown(float x, float y);
    void OnMouseMove(float x, float y, WPARAM flags);
    void OnLButtonUp(float x, float y);
    void OnMouseWheel(short delta, float x, float y);
    void RehoverAfterScroll();
    void OnChar(wchar_t ch);
    void OnKeyDown(WPARAM key);

    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
};

// Custom filter role shown in the Scaling / Custom Filters tab. Menu state
// only; it selects which of the five identical role cards is edited.
static int g_customRole = 0;
static const wchar_t* const CustomRoleCard = L"Custom Filter Role";

static UINT32 MenuColorValue(MenuColor role)
{
    const auto palette = CurrentMenuPalette();
    switch (role)
    {
    case MenuColor::Background:
        return palette.app;
    case MenuColor::Text:
        return palette.textMain;
    case MenuColor::Accent:
        return palette.accent;
    }
    return 0;
}

static D2DControl MenuColorPicker(const wchar_t* name, const wchar_t* help, MenuColor role)
{
    auto control = D2DAction(
        name,
        L"Choose Color…",
        [role](HWND owner)
        {
            const UINT32 stored = CustomMenuColor(role);
            const UINT32 initial = stored == UseThemeColor ? MenuColorValue(role) : stored;
            static std::array<COLORREF, 16> recent = []
            {
                std::array<COLORREF, 16> colors;
                colors.fill(RGB(255, 255, 255));
                return colors;
            }();
            CHOOSECOLORW picker = {sizeof(picker)};
            picker.hwndOwner = owner;
            picker.rgbResult = MenuColorRef(initial);
            picker.lpCustColors = recent.data();
            picker.Flags = CC_RGBINIT | CC_FULLOPEN;
            if (ChooseColorW(&picker))
            {
                const UINT32 color = (UINT32(GetRValue(picker.rgbResult)) << 16) |
                                     (UINT32(GetGValue(picker.rgbResult)) << 8) | GetBValue(picker.rgbResult);
                if (!SetCustomMenuColor(role, color))
                    MessageBoxW(
                        owner, Tr(L"Could not save settings.").c_str(), L"FrankyRenderer", MB_OK | MB_ICONERROR);
            }
        },
        help);
    control.actionSwatch = [role] { return MenuColorValue(role); };
    control.reset = [role] { SetCustomMenuColor(role, UseThemeColor); };
    return control;
}

static std::vector<D2DPage> PreviewPages(PlaceboSettings& settings)
{
    auto source = BuildD2DPages(settings);
    const wchar_t* names[] = {L"General", L"Processing", L"Scaling", L"Color", L"HDR", L"Shaders"};
    // Glyphs every Segoe MDL2 version has; Windows 10 lacks newer ones.
    const wchar_t* icons[] = {L"\xE713", L"\xE9E9", L"\xE9A6", L"\xE790", L"\xE793", L"\xE81E"};
    const wchar_t* help[] = {L"Output precision, display mode switching, background and image analysis.",
                             L"Image cleanup, field processing, dithering and black bar handling.",
                             L"Built-in scaling filters, RTX Video Super Resolution and custom filters.",
                             L"Picture controls and display calibration.",
                             L"HDR output, tone mapping, gamut mapping and tonal zones.",
                             L"User shader chain."};
    std::vector<D2DPage> result;
    for (size_t i = 0; i < 6; ++i)
        result.push_back({names[i], icons[i], names[i], help[i], {}});
    bool roleAdded = false;
    for (auto& page : source)
        for (auto& card : page.cards)
        {
            int target = 0;
            if (page.name == L"General")
                target = 0;
            else if (page.name == L"Processing" || page.name == L"Black Bars / Zoom")
                target = 1;
            else if (page.name == L"Scaling")
                target = 2;
            else if (page.name == L"Color Adjustment" || page.name == L"Color Management")
                target = 3;
            else if (page.name == L"HDR & Color Mapping")
                target = 4;
            else if (page.name == L"Shaders")
                target = 5;
            if (card.title.starts_with(L"Custom:") && !roleAdded)
            {
                D2DCard role{
                    CustomRoleCard, L"The custom filter settings below apply to the selected scaler role.", {}};
                D2DControl c;
                c.name = L"Role";
                c.desc = L"Scaler role whose custom filter is edited.";
                c.kind = ControlKind::Choice;
                for (int i = 0; i < int(std::size(ScalingLabels)); ++i)
                    c.choices.push_back({i, ScalingLabels[i]});
                c.get = [] { return float(g_customRole); };
                c.set = [](float v) { g_customRole = int(v); };
                c.defaultValue = [] { return 0.f; };
                c.reset = [] { g_customRole = 0; };
                role.controls.push_back(std::move(c));
                result[target].cards.push_back(std::move(role));
                roleAdded = true;
            }
            result[target].cards.push_back(std::move(card));
        }
    {
        D2DCard look{L"Menu Appearance", L"Look and behaviour of this settings window. Applies immediately.", {}};
        auto choice = [](const wchar_t* name, const wchar_t* desc, const auto& names, int* field, bool theme)
        {
            D2DControl c;
            c.name = name;
            c.desc = desc;
            c.kind = ControlKind::Choice;
            for (int i = 0; i < int(std::size(names)); ++i)
                c.choices.push_back({i, names[i]});
            c.get = [field] { return float(*field); };
            c.set = [theme](float v)
            {
                if (theme)
                    SetMenuAppearance(int(v), g_menuAccent);
                else
                {
                    SetCustomMenuColor(MenuColor::Accent, UseThemeColor);
                    SetMenuAppearance(g_menuTheme, int(v));
                }
            };
            c.defaultValue = [theme] { return float(theme ? DefaultMenuTheme : DefaultMenuAccent); };
            c.reset = [theme]
            {
                theme ? SetMenuAppearance(DefaultMenuTheme, g_menuAccent)
                      : SetMenuAppearance(g_menuTheme, DefaultMenuAccent);
            };
            return c;
        };
        look.controls.push_back(choice(L"Theme", L"", MenuThemeNames, &g_menuTheme, true));
        look.controls.push_back(choice(L"Accent Color", L"", MenuAccentNames, &g_menuAccent, false));
        look.controls.push_back(MenuColorPicker(
            L"Window Background", L"Background across the entire settings window.", MenuColor::Background));
        look.controls.push_back(MenuColorPicker(L"Menu Text", L"Text color for the settings menu.", MenuColor::Text));
        look.controls.push_back(MenuColorPicker(
            L"Menu Highlights", L"Color of active icons, tabs, switches and focus.", MenuColor::Accent));
        auto resetColors = D2DAction(L"Custom Colors",
                                     L"Use Theme Colors",
                                     [](HWND owner)
                                     {
                                         SettingsStore::Batch batch;
                                         bool ok = true;
                                         for (size_t i = 0; i < g_customMenuColors.size(); ++i)
                                             ok &= SetCustomMenuColor(MenuColor(i), UseThemeColor);
                                         if (!ok)
                                             MessageBoxW(owner,
                                                         Tr(L"Could not save settings.").c_str(),
                                                         L"FrankyRenderer",
                                                         MB_OK | MB_ICONERROR);
                                     });
        resetColors.enabled = []
        {
            return std::any_of(g_customMenuColors.begin(),
                               g_customMenuColors.end(),
                               [](UINT32 color) { return color != UseThemeColor; });
        };
        look.controls.push_back(std::move(resetColors));
        {
            // Automatic follows the Windows display language; embedded
            // translations are listed by their own name ("Deutsch").
            auto languages = std::make_shared<std::vector<std::wstring>>(std::vector<std::wstring>{L"", L"en"});
            for (const auto& name : MenuTranslation::Embedded())
                languages->push_back(name);
            D2DControl c;
            c.name = L"Language";
            c.desc = L"Language of this settings window. Automatic follows Windows; missing translations show English.";
            c.kind = ControlKind::Choice;
            c.choices.push_back({0, L"Automatic (Windows)"});
            c.choices.push_back({1, L"English"});
            for (int i = 2; i < int(languages->size()); ++i)
                c.choices.push_back({i, MenuTranslation::NativeName((*languages)[i])});
            c.get = [languages]
            {
                const auto current = g_menuLanguage == L"en" ? g_menuLanguage : MenuTranslation::Upper(g_menuLanguage);
                const auto found = std::find(languages->begin(), languages->end(), current);
                return float(found == languages->end() ? 0 : found - languages->begin());
            };
            c.set = [languages](float v)
            { SetMenuLanguage((*languages)[std::clamp(int(v), 0, int(languages->size()) - 1)]); };
            c.defaultValue = [] { return 0.f; };
            c.reset = [] { SetMenuLanguage(L""); };
            look.controls.push_back(std::move(c));
        }
        {
            D2DControl c;
            c.name = L"Remember Last Page";
            c.desc = L"Opens this window on the page you left.";
            c.kind = ControlKind::Toggle;
            c.minVal = 0;
            c.maxVal = 1;
            c.stepVal = 1;
            c.get = [] { return g_menuRememberPage ? 1.f : 0.f; };
            c.set = [](float v) { SetMenuRememberPage(v != 0); };
            c.defaultValue = [] { return 0.f; };
            c.reset = [] { SetMenuRememberPage(false); };
            look.controls.push_back(std::move(c));
        }
        {
            D2DControl sidebar;
            sidebar.name = L"Show Sidebar";
            sidebar.desc = L"Show page shortcuts beside the settings. All pages are also available from the page menu.";
            sidebar.kind = ControlKind::Toggle;
            sidebar.maxVal = 1.f;
            sidebar.stepVal = 1.f;
            sidebar.get = [] { return g_menuShowSidebar ? 1.f : 0.f; };
            sidebar.set = [](float value) { SetMenuShowSidebar(value != 0.f); };
            sidebar.defaultValue = [] { return 1.f; };
            sidebar.reset = [] { SetMenuShowSidebar(true); };
            look.controls.push_back(std::move(sidebar));
        }
        result[0].cards.push_back(std::move(look));
    }
    result.push_back(ProfilePage::Build(settings));
    result.push_back(ShortcutsPage::Build());
    return result;
}

static std::wstring TabGroup(const D2DPage& page, const D2DCard& card)
{
    const auto& title = card.title;
    if (!card.tab.empty())
        return card.tab;
    if (page.name == L"General")
        return title == L"Background & Transparency" ? L"Background"
               : title == L"Menu Appearance"         ? L"Appearance"
                                                     : L"Output";
    if (page.name == L"Processing")
        return title == L"Debanding" || title == L"Adaptive Sharpen" ? L"Image Cleanup"
               : title == L"Detection & Zoom"                        ? L"Black Bars / Zoom"
                                                                     : L"Deinterlacing & Dithering";
    if (page.name == L"Scaling")
        return title.starts_with(L"Custom:") || title == CustomRoleCard ? L"Custom Filters" : L"Filters";
    if (page.name == L"Color")
        return title == L"Picture Controls" ? L"Picture Controls" : L"Calibration";
    if (page.name == L"HDR")
    {
        if (title == L"HDR Output" || title == L"HDR Peak Detection")
            return L"Output & Peak Detection";
        if (title == L"Shadows" || title == L"Midtones" || title == L"Highlights")
            return L"Tone Controls";
        if (title == L"Gamut Mapping Constants" || title == L"Mapping LUT Quality" || title == L"Mapping Visualization")
            return L"Gamut Mapping";
        return L"Tone Mapping";
    }
    return title;
}

// Only the custom filter card of the selected role is shown.
static bool HiddenCustomRole(const D2DPage& page, const D2DCard& card)
{
    if (!card.title.starts_with(L"Custom:"))
        return false;
    int index = 0;
    for (const auto& other : page.cards)
    {
        if (&other == &card)
            return index != g_customRole;
        index += other.title.starts_with(L"Custom:");
    }
    return false;
}

static std::vector<std::wstring> CardTabs(const D2DPage& page)
{
    std::vector<std::wstring> result;
    for (const auto& card : page.cards)
    {
        const auto group = TabGroup(page, card);
        if (std::find(result.begin(), result.end(), group) == result.end())
            result.push_back(group);
    }
    return result;
}

// Use stable menu IDs and wiki anchors, shared by the English and German articles.
static std::wstring WikiLinkFor(std::wstring_view page, std::wstring_view tab, int role)
{
    static constexpr struct
    {
        std::wstring_view page, tab, chapter, anchor;
    } routes[] = {
        {L"General", L"Output", L"General", L"general-output"},
        {L"General", L"Background", L"General", L"general-background-transparency"},
        {L"General", L"Appearance", L"General", L"general-themes"},
        {L"General", L"", L"General", L""},
        {L"Processing", L"Image Cleanup", L"Processing", L"processing-debanding"},
        {L"Processing", L"Deinterlacing & Dithering", L"Processing", L"processing-deinterlacing"},
        {L"Processing", L"Black Bars / Zoom", L"Black-Bars-and-Zoom", L"black-bars-zoom-detection-zoom"},
        {L"Processing", L"", L"Processing", L""},
        {L"Scaling", L"Filters", L"Scaling", L"scaling-filters"},
        {L"Scaling", L"", L"Scaling", L""},
        {L"Color", L"Calibration", L"Color-Management", L""},
        {L"Color", L"", L"Color-Adjustment", L"color-adjustment-picture-controls"},
        {L"HDR", L"Output & Peak Detection", L"HDR-and-Color-Mapping", L"hdr-color-mapping-hdr-output"},
        {L"HDR", L"Tone Mapping", L"HDR-and-Color-Mapping", L"hdr-color-mapping-tone-mapping-knee"},
        {L"HDR", L"Gamut Mapping", L"HDR-and-Color-Mapping", L"hdr-color-mapping-gamut-mapping-constants"},
        {L"HDR", L"Tone Controls", L"HDR-and-Color-Mapping", L"hdr-color-mapping-shadows"},
        {L"HDR", L"", L"HDR-and-Color-Mapping", L""},
        {L"Shaders", L"", L"Shaders", L"shaders-chain-controls"},
        {L"Profiles", L"", L"Profiles", L""},
        {L"Shortcuts", L"", L"Shortcuts", L""},
    };

    static constexpr std::wstring_view customFilterAnchors[] = {
        L"scaling-custom-image-upscaler",
        L"scaling-custom-image-downscaler",
        L"scaling-custom-plane-upscaler-chroma-alpha",
        L"scaling-custom-plane-downscaler-chroma-alpha",
        L"scaling-custom-frame-mixer",
    };
    static_assert(std::size(customFilterAnchors) == std::size(ScalingLabels));

    std::wstring_view chapter = L"Using-the-menu", anchor;
    for (const auto& route : routes)
        if (route.page == page && (route.tab.empty() || route.tab == tab))
        {
            chapter = route.chapter;
            anchor = route.anchor;
            break;
        }
    if (page == L"Scaling" && tab == L"Custom Filters" && role >= 0 && role < int(std::size(customFilterAnchors)))
        anchor = customFilterAnchors[role];

    std::wstring url = WikiUrl;
    url += MenuLocale().starts_with(L"de") ? L"?page=" : L"?lang=en&page=";
    url += chapter;
    if (!anchor.empty())
    {
        url += L'#';
        url += anchor;
    }
    return url;
}

void Direct2DHostWindow::RestorePosition()
{
    if (!g_menuRememberPage)
        return;
    const auto at = LoadMenuPosition();
    for (size_t i = 0; i < m_pages.size(); ++i)
        if (m_pages[i].name == at.page)
        {
            m_activePage = int(i);
            const auto tabs = CardTabs(m_pages[i]);
            const auto tab = std::find(tabs.begin(), tabs.end(), at.tab);
            m_activeCard = tab != tabs.end() ? int(tab - tabs.begin()) : 0;
            // Render clamps it to the page's height.
            m_scrollY = float(at.scroll);
            return;
        }
}

void Direct2DHostWindow::SavePosition() const
{
    if (!g_menuRememberPage || m_activePage < 0 || m_activePage >= int(m_pages.size()))
        return;
    MenuPosition at;
    at.page = m_pages[size_t(m_activePage)].name;
    const auto tabs = CardTabs(m_pages[size_t(m_activePage)]);
    if (m_activeCard >= 0 && m_activeCard < int(tabs.size()))
        at.tab = tabs[size_t(m_activeCard)];
    at.scroll = int(m_scrollY);
    SaveMenuPosition(at);
}

void Direct2DHostWindow::InitPages()
{
    StopNumberRepeat();
    ++m_generation;
    // Switch animations belong to controls by address. Rebuilt controls get
    // new addresses, some of them those of other switches: carry the state
    // over by name, or switches flicker after a change on the Profiles page.
    std::map<std::wstring, ToggleTween> tweens;
    std::wstring arrowList;
    const auto visit = [this](auto&& each)
    {
        for (auto& page : m_pages)
            for (auto& card : page.cards)
                for (auto& control : card.controls)
                {
                    const auto key = page.name + L'\n' + card.tab + L'\n' + card.title + L'\n' +
                                     (control.id.empty() ? control.name : control.id);
                    each(key, control);
                    if (control.include)
                        each(key + L"\ninclude", *control.include);
                }
    };
    visit(
        [&](const std::wstring& key, const D2DControl& control)
        {
            if (const auto found = m_toggleTweens.find(&control); found != m_toggleTweens.end())
                tweens[key] = found->second;
            if (&control == m_arrowList)
                arrowList = key;
        });
    m_toggleTweens.clear();
    m_arrowList = nullptr;
    m_pages = PreviewPages(*m_pSettings);
    TranslatePages(m_pages);
    visit(
        [&](const std::wstring& key, D2DControl& control)
        {
            if (const auto found = tweens.find(key); found != tweens.end())
                m_toggleTweens[&control] = found->second;
            if (!arrowList.empty() && key == arrowList)
                m_arrowList = &control;
        });
    CountUnsaved();
}

HRESULT Direct2DHostWindow::InitD2D()
{
    HRESULT hr = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, m_pD2DFactory.GetAddressOf());
    if (FAILED(hr))
        return hr;

    hr = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,
                             __uuidof(IDWriteFactory),
                             reinterpret_cast<IUnknown**>(m_pDWriteFactory.GetAddressOf()));
    if (FAILED(hr))
        return hr;

    return CreateTextFormats();
}

// Text formats for the menu language; rebuilt when the language changes.
HRESULT Direct2DHostWindow::CreateTextFormats()
{
    // Cached layouts and row heights belong to the old formats.
    m_layouts.clear();
    m_cardLayouts.clear();
    const wchar_t* fontName = L"Segoe UI";
    const auto locale = MenuLocale();
    const auto makeFormat = [&](DWRITE_FONT_WEIGHT weight, float size, ComPtr<IDWriteTextFormat>& out)
    {
        m_pDWriteFactory->CreateTextFormat(fontName,
                                           nullptr,
                                           weight,
                                           DWRITE_FONT_STYLE_NORMAL,
                                           DWRITE_FONT_STRETCH_NORMAL,
                                           size,
                                           locale.c_str(),
                                           out.ReleaseAndGetAddressOf());
    };

    makeFormat(DWRITE_FONT_WEIGHT_NORMAL, 18.f, m_fmtTitle);
    makeFormat(DWRITE_FONT_WEIGHT_NORMAL, 13.0f, m_fmtSubtitle);
    makeFormat(DWRITE_FONT_WEIGHT_NORMAL, 14.0f, m_fmtNav);
    makeFormat(DWRITE_FONT_WEIGHT_SEMI_BOLD, 15.0f, m_fmtTab);
    makeFormat(DWRITE_FONT_WEIGHT_SEMI_BOLD, 16.0f, m_fmtCardTitle);
    makeFormat(DWRITE_FONT_WEIGHT_NORMAL, 12.0f, m_fmtCardSubtitle);
    makeFormat(DWRITE_FONT_WEIGHT_MEDIUM, 14.0f, m_fmtLabel);
    makeFormat(DWRITE_FONT_WEIGHT_NORMAL, 12.0f, m_fmtDesc);
    // Text fields match the choice boxes beside them.
    makeFormat(DWRITE_FONT_WEIGHT_NORMAL, 14.0f, m_fmtTextField);
    makeFormat(DWRITE_FONT_WEIGHT_NORMAL, 13.0f, m_fmtValue);
    makeFormat(DWRITE_FONT_WEIGHT_NORMAL, 14.f, m_fmtChoice);
    makeFormat(DWRITE_FONT_WEIGHT_NORMAL, 12.f, m_fmtRange);
    // Windows 11 icons where installed; Segoe MDL2 uses the same code points.
    const wchar_t* iconFont = L"Segoe MDL2 Assets";
    ComPtr<IDWriteFontCollection> fonts;
    UINT32 index = 0;
    BOOL fluent = FALSE;
    if (SUCCEEDED(m_pDWriteFactory->GetSystemFontCollection(fonts.GetAddressOf())) &&
        SUCCEEDED(fonts->FindFamilyName(L"Segoe Fluent Icons", &index, &fluent)) && fluent)
        iconFont = L"Segoe Fluent Icons";
    const auto makeIconFormat = [&](float size, DWRITE_FONT_WEIGHT weight, ComPtr<IDWriteTextFormat>& format)
    {
        if (SUCCEEDED(m_pDWriteFactory->CreateTextFormat(iconFont,
                                                         nullptr,
                                                         weight,
                                                         DWRITE_FONT_STYLE_NORMAL,
                                                         DWRITE_FONT_STRETCH_NORMAL,
                                                         size,
                                                         locale.c_str(),
                                                         format.ReleaseAndGetAddressOf())))
        {
            format->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            format->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        }
    };
    makeIconFormat(20.f, fluent ? DWRITE_FONT_WEIGHT_NORMAL : DWRITE_FONT_WEIGHT_SEMI_BOLD, m_fmtIcon);
    makeIconFormat(24.f, DWRITE_FONT_WEIGHT_BOLD, m_fmtSelectedIcon);

    if (!m_fmtTitle || !m_fmtSubtitle || !m_fmtNav || !m_fmtTab || !m_fmtCardTitle || !m_fmtCardSubtitle ||
        !m_fmtLabel || !m_fmtDesc || !m_fmtTextField || !m_fmtValue || !m_fmtChoice || !m_fmtRange || !m_fmtIcon ||
        !m_fmtSelectedIcon)
        return E_FAIL;
    if (m_fmtDesc)
        m_fmtDesc->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);
    if (m_fmtValue)
    {
        m_fmtValue->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        m_fmtValue->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        m_fmtValue->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    }
    m_fmtTitle->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    m_fmtTitle->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    m_fmtChoice->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    m_fmtChoice->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    m_fmtRange->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    m_fmtRange->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    // One line like the single-line edit control.
    m_fmtTextField->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    m_fmtTextField->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    return S_OK;
}

HRESULT Direct2DHostWindow::CreateDeviceResources()
{
    if (m_pRenderTarget)
        return S_OK;

    RECT rc;
    GetClientRect(m_hwnd, &rc);
    D2D1_SIZE_U size = D2D1::SizeU(rc.right - rc.left, rc.bottom - rc.top);
    if (size.width == 0 || size.height == 0)
        size = D2D1::SizeU(1024, 720);

    D2D1_RENDER_TARGET_PROPERTIES rtp = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_DEFAULT, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));

    D2D1_HWND_RENDER_TARGET_PROPERTIES hrtp = D2D1::HwndRenderTargetProperties(m_hwnd, size);

    if (!m_pD2DFactory)
        return E_FAIL;
    HRESULT hr = m_pD2DFactory->CreateHwndRenderTarget(rtp, hrtp, m_pRenderTarget.GetAddressOf());
    if (FAILED(hr))
        return hr;
    m_pRenderTarget->SetDpi(float(GetDpiForWindow(m_hwnd)), float(GetDpiForWindow(m_hwnd)));

    // Solid color brushes
    const auto p = CurrentMenuPalette();
    m_pRenderTarget->CreateSolidColorBrush(D2D1::ColorF(p.cardHeader), m_brushBgCardHeader.GetAddressOf());
    m_pRenderTarget->CreateSolidColorBrush(D2D1::ColorF(p.border), m_brushBorderCard.GetAddressOf());
    m_pRenderTarget->CreateSolidColorBrush(p.light ? D2D1::ColorF(0, 0, 0, .07f) : D2D1::ColorF(1, 1, 1, .05f),
                                           m_brushBorderSubtle.GetAddressOf());
    m_pRenderTarget->CreateSolidColorBrush(D2D1::ColorF(p.textMain), m_brushTextMain.GetAddressOf());
    m_pRenderTarget->CreateSolidColorBrush(D2D1::ColorF(SettingTextColor(p)), m_brushSettingText.GetAddressOf());
    m_pRenderTarget->CreateSolidColorBrush(D2D1::ColorF(p.textMuted), m_brushTextMuted.GetAddressOf());
    m_pRenderTarget->CreateSolidColorBrush(D2D1::ColorF(p.textDim), m_brushTextDim.GetAddressOf());
    m_pRenderTarget->CreateSolidColorBrush(D2D1::ColorF(p.accent), m_brushAccent.GetAddressOf());
    m_pRenderTarget->CreateSolidColorBrush(D2D1::ColorF(p.accentHover), m_brushAccentHover.GetAddressOf());
    m_pRenderTarget->CreateSolidColorBrush(D2D1::ColorF(MenuFieldFill(p)), m_brushFieldBg.GetAddressOf());
    m_pRenderTarget->CreateSolidColorBrush(D2D1::ColorF(p.accent, .08f), m_brushHoverBg.GetAddressOf());
    m_pRenderTarget->CreateSolidColorBrush(D2D1::ColorF(p.activeBg), m_brushActiveBg.GetAddressOf());
    m_pRenderTarget->CreateSolidColorBrush(D2D1::ColorF(p.toggleOn), m_brushToggleOn.GetAddressOf());
    m_pRenderTarget->CreateSolidColorBrush(D2D1::ColorF(p.toggleOff), m_brushToggleOff.GetAddressOf());
    m_pRenderTarget->CreateSolidColorBrush(D2D1::ColorF(p.toggleOff), m_brushSliderTrack.GetAddressOf());
    m_pRenderTarget->CreateSolidColorBrush(D2D1::ColorF(p.accent), m_brushSliderFill.GetAddressOf());
    m_pRenderTarget->CreateSolidColorBrush(D2D1::ColorF(p.sliderThumb), m_brushSliderThumb.GetAddressOf());

    if (!m_brushBgCardHeader || !m_brushBorderCard || !m_brushAccent || !m_brushBorderSubtle || !m_brushTextMain ||
        !m_brushSettingText || !m_brushTextMuted || !m_brushTextDim || !m_brushAccent || !m_brushAccentHover ||
        !m_brushFieldBg || !m_brushHoverBg || !m_brushActiveBg || !m_brushToggleOn || !m_brushToggleOff ||
        !m_brushSliderTrack || !m_brushSliderFill || !m_brushSliderThumb)
    {
        DiscardDeviceResources();
        return E_OUTOFMEMORY;
    }
    return S_OK;
}

void Direct2DHostWindow::DiscardDeviceResources()
{
    m_pRenderTarget.Reset();
    m_brushBgCardHeader.Reset();
    m_brushBorderCard.Reset();
    m_brushBorderSubtle.Reset();
    m_brushTextMain.Reset();
    m_brushSettingText.Reset();
    m_brushTextMuted.Reset();
    m_brushTextDim.Reset();
    m_brushAccent.Reset();
    m_brushAccentHover.Reset();
    m_brushFieldBg.Reset();
    m_brushHoverBg.Reset();
    m_brushActiveBg.Reset();
    m_brushToggleOn.Reset();
    m_brushToggleOff.Reset();
    m_brushSliderTrack.Reset();
    m_brushSliderFill.Reset();
    m_brushSliderThumb.Reset();
    m_brushToggleTrack.Reset();
}

void Direct2DHostWindow::Render()
{
    if (!m_fmtTitle || !m_fmtSubtitle || !m_fmtNav || !m_fmtTab || !m_fmtCardTitle || !m_fmtCardSubtitle ||
        !m_fmtLabel || !m_fmtDesc || !m_fmtTextField || !m_fmtValue || !m_fmtIcon || !m_fmtSelectedIcon)
        return;
    // A new theme or accent colour rebuilds all brushes.
    // A new menu language rebuilds the translated settings model.
    if (m_languageVersion != g_menuLanguageVersion || m_profileVersion != ProfilePage::g_version ||
        m_shortcutsVersion != ShortcutsPage::g_version)
    {
        if (m_languageVersion != g_menuLanguageVersion)
            CreateTextFormats();
        m_languageVersion = g_menuLanguageVersion;
        m_profileVersion = ProfilePage::g_version;
        m_shortcutsVersion = ShortcutsPage::g_version;
        InitPages();
        SyncProfiles();
        // Controls and tabs may have moved: drop highlights left at old places.
        m_hoverRect = m_previousHoverRect = m_pressRect = {};
        m_hoverTab = -1;
        // Profiles come and go: open a requested profile tab, keep the index valid.
        if (m_activePage >= 0 && m_activePage < int(m_pages.size()) && m_pages[m_activePage].name == L"Profiles")
        {
            const auto tabs = CardTabs(m_pages[m_activePage]);
            const auto wanted = std::find(tabs.begin(), tabs.end(), ProfilePage::g_selectTab);
            if (wanted != tabs.end())
                m_activeCard = int(wanted - tabs.begin());
            else if (m_activeCard >= int(tabs.size()))
                m_activeCard = 0;
            // A deleted last profile leaves the index on "+": select the tab before it.
            if (m_activeCard > 0 && tabs[size_t(m_activeCard)] == ProfilePage::NewTab)
                --m_activeCard;
            m_previousCard = -1;
        }
        ProfilePage::g_selectTab.clear();
    }
    if (m_paletteVersion != g_menuPaletteVersion)
    {
        DiscardDeviceResources();
        m_paletteVersion = g_menuPaletteVersion;
        // The window around the menu (standalone window or the player's
        // property frame) follows the theme as well.
        const HWND root = GetAncestor(m_hwnd, GA_ROOT);
        ApplyMenuFrameColors(root);
        if (!m_standalone)
            RedrawWindow(root, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN);
    }
    if (FAILED(CreateDeviceResources()))
        return;

    m_hitRegions.clear();
    m_fmtNav->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);

    D2D1_SIZE_F size = m_pRenderTarget->GetSize();
    m_pRenderTarget->BeginDraw();
    m_pRenderTarget->Clear(D2D1::ColorF(CurrentMenuPalette().app));

    const float sidebarWidth = g_menuShowSidebar ? IconRailWidth : 0.f;
    const float contentX = g_menuShowSidebar ? IconRailWidth : 16.f;
    const float contentW = size.width - contentX - 24.0f;

    m_pRenderTarget->PushAxisAlignedClip(D2D1::RectF(sidebarWidth, 0, size.width, size.height),
                                         D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    struct RenderCardItem
    {
        const D2DCard* pCard = nullptr;
        std::wstring pageName;
        std::vector<const D2DControl*> visibleControls;
        bool repeatsTabTitle = false;
    };

    std::vector<RenderCardItem> cardsToRender;

    bool isSearching = !m_searchQuery.empty();
    float currentY = 16.0f;

    // Search stays at the right edge; reset actions share the register row.
    const float contentRight = contentX + contentW;
    constexpr float wikiWidth = 68.f, wikiGap = 8.f;
    const float searchRight = contentRight - wikiWidth - wikiGap;
    auto measure = [&](const std::wstring& text) { return std::ceil(TextWidth(text, m_fmtNav.Get(), 400, 120)); };
    // The quality preset stays visible on every page; it shows Custom once a
    // setting it covers was changed by hand. In a narrow window the page title
    // keeps its room: the caption goes first, then the search narrows.
    const auto origin = Quality();
    auto presetName = Tr(origin.preset >= 0 ? QualityPresetNames[origin.preset]
                         : origin.measured  ? L"Measured"
                                            : L"Custom");
    if (m_measurement)
        presetName = Tr(L"Measuring…") + L" " + std::to_wstring(int(m_measurement->progress * 100)) + L"%";
    auto presetLabel = Tr(L"Quality") + L": " + presetName;
    // The profile the menu shows: at first the one of the playing video.
    const auto profileName = !_wcsicmp(m_selection.c_str(), ContentProfiles::DefaultName) ? Tr(L"Main") : m_selection;
    auto profileLabel = Tr(L"Profile") + L": " + profileName;
    const float searchWidth = std::clamp((searchRight - contentX) * .28f, 120.f, 240.f);
    const float choiceRoom = std::max(70.f, (searchRight - contentX - searchWidth - 200.f - 36.f) / 2.f);
    constexpr float headerChoicePadding = 52.f;
    if (measure(profileLabel) + headerChoicePadding > choiceRoom)
        profileLabel = profileName;
    if (measure(presetLabel) + headerChoicePadding > choiceRoom)
        presetLabel = presetName;
    const float profileWidth = std::min(measure(profileLabel) + headerChoicePadding, choiceRoom);
    const float presetWidth = std::min(measure(presetLabel) + headerChoicePadding, choiceRoom);
    const float choiceY = currentY - 2.f;
    float headerActionsLeft = searchRight - searchWidth - 12.f;
    const std::wstring activeName =
        m_activePage >= 0 && m_activePage < int(m_pages.size()) ? m_pages[m_activePage].name : std::wstring();
    const bool showReset = !isSearching && !activeName.empty() && activeName != L"Profiles";
    float actionsRight = contentRight;
    if (showReset)
    {
        const auto button = [&](const std::wstring& label, HitRegion::Type type)
        {
            const float width = measure(label) + 22.f;
            const auto rect = D2D1::RectF(actionsRight - width, currentY + 57.f, actionsRight, currentY + 83.f);
            const auto opacity = m_brushFieldBg->GetOpacity();
            m_brushFieldBg->SetOpacity(.5f);
            m_pRenderTarget->FillRoundedRectangle(D2D1::RoundedRect(rect, 4.f, 4.f), m_brushFieldBg.Get());
            m_brushFieldBg->SetOpacity(opacity);
            const auto paragraph = m_fmtNav->GetParagraphAlignment();
            m_fmtNav->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            m_fmtNav->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            m_pRenderTarget->DrawText(
                label.c_str(), UINT32(label.size()), m_fmtNav.Get(), rect, m_brushTextMuted.Get());
            m_fmtNav->SetParagraphAlignment(paragraph);
            m_fmtNav->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            HitRegion hit;
            hit.type = type;
            hit.rect = rect;
            m_hitRegions.push_back(hit);
            actionsRight = rect.left - 8.f;
        };
        if (activeName != L"Shortcuts")
            button(Tr(L"Reset All"), HitRegion::ResetAllBtn);
        button(Tr(activeName == L"Shaders"     ? L"Reset Shader"
                  : activeName == L"Shortcuts" ? L"Reset Shortcuts"
                                               : L"Reset Page"),
               HitRegion::ResetBtn);
    }
    const float resetLeft = actionsRight - (m_standalone ? 114.f : 0.f);
    // The standalone settings window edits a draft; Save keeps it and shows
    // how many settings differ from what was last saved.
    if (m_standalone)
    {
        wchar_t label[64] = {};
        wcsncpy_s(label, Tr(L"Saved").c_str(), _TRUNCATE);
        if (m_unsaved)
            swprintf_s(label, Tr(L"Save (%d)").c_str(), m_unsaved);
        const auto save = D2D1::RectF(actionsRight - 104.f, currentY + 54.f, actionsRight, currentY + 86.f);
        m_pRenderTarget->FillRoundedRectangle(D2D1::RoundedRect(save, 5, 5),
                                              m_unsaved ? m_brushActiveBg.Get() : m_brushFieldBg.Get());
        m_pRenderTarget->DrawRoundedRectangle(
            D2D1::RoundedRect(save, 5, 5), m_unsaved ? m_brushAccent.Get() : m_brushBorderCard.Get(), .7f);
        m_fmtNav->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        m_pRenderTarget->DrawText(label,
                                  UINT32(wcslen(label)),
                                  m_fmtNav.Get(),
                                  D2D1::RectF(save.left, save.top + 8, save.right, save.bottom),
                                  m_unsaved ? m_brushTextMain.Get() : m_brushTextDim.Get());
        m_fmtNav->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        HitRegion saveHit;
        saveHit.type = HitRegion::ApplyBtn;
        saveHit.rect = save;
        m_hitRegions.push_back(saveHit);
    }
    {
        const auto& label = presetLabel;
        const auto box = D2D1::RectF(headerActionsLeft - presetWidth, choiceY, headerActionsLeft, choiceY + 36.f);
        const auto paragraph = m_fmtNav->GetParagraphAlignment();
        m_fmtNav->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        m_pRenderTarget->DrawText(label.c_str(),
                                  UINT32(label.size()),
                                  m_fmtNav.Get(),
                                  D2D1::RectF(box.left + 10.f, box.top, box.right - 28.f, box.bottom),
                                  m_brushTextMuted.Get(),
                                  D2D1_DRAW_TEXT_OPTIONS_CLIP);
        m_fmtNav->SetParagraphAlignment(paragraph);
        const float x = box.right - 15.f, y = (box.top + box.bottom) / 2.f;
        m_pRenderTarget->DrawLine(
            D2D1::Point2F(x - 3.f, y - 1.5f), D2D1::Point2F(x, y + 1.5f), m_brushTextMuted.Get(), 1.1f);
        m_pRenderTarget->DrawLine(
            D2D1::Point2F(x, y + 1.5f), D2D1::Point2F(x + 3.f, y - 1.5f), m_brushTextMuted.Get(), 1.1f);
        HitRegion presetHit;
        presetHit.type = HitRegion::QualityPresetBtn;
        presetHit.rect = box;
        m_hitRegions.push_back(presetHit);
        headerActionsLeft = box.left - 10;
    }
    {
        // A named profile is distinguished by its text rather than a surrounding frame.
        const auto box = D2D1::RectF(headerActionsLeft - profileWidth, choiceY, headerActionsLeft, choiceY + 36.f);
        const auto paragraph = m_fmtNav->GetParagraphAlignment();
        m_fmtNav->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        m_pRenderTarget->DrawText(profileLabel.c_str(),
                                  UINT32(profileLabel.size()),
                                  m_fmtNav.Get(),
                                  D2D1::RectF(box.left + 10.f, box.top, box.right - 28.f, box.bottom),
                                  m_brushTextMuted.Get(),
                                  D2D1_DRAW_TEXT_OPTIONS_CLIP);
        m_fmtNav->SetParagraphAlignment(paragraph);
        const float x = box.right - 15.f, y = (box.top + box.bottom) / 2.f;
        m_pRenderTarget->DrawLine(
            D2D1::Point2F(x - 3.f, y - 1.5f), D2D1::Point2F(x, y + 1.5f), m_brushTextMuted.Get(), 1.1f);
        m_pRenderTarget->DrawLine(
            D2D1::Point2F(x, y + 1.5f), D2D1::Point2F(x + 3.f, y - 1.5f), m_brushTextMuted.Get(), 1.1f);
        HitRegion profileHit;
        profileHit.type = HitRegion::ProfileSelectBtn;
        profileHit.rect = box;
        m_hitRegions.push_back(profileHit);
        headerActionsLeft = box.left - 10;
    }
    DrawSearchBox(D2D1::RectF(searchRight - searchWidth, currentY, searchRight, currentY + 32));
    {
        constexpr wchar_t wikiLabel[] = L"Wiki \u2197";
        const auto box = D2D1::RectF(contentRight - wikiWidth, currentY, contentRight, currentY + 32.f);
        const auto paragraph = m_fmtNav->GetParagraphAlignment();
        m_fmtNav->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        m_fmtNav->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        m_pRenderTarget->DrawText(
            wikiLabel, UINT32(std::size(wikiLabel) - 1), m_fmtNav.Get(), box, m_brushTextMuted.Get());
        m_fmtNav->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        m_fmtNav->SetParagraphAlignment(paragraph);
        HitRegion wiki;
        wiki.type = HitRegion::WikiLink;
        wiki.rect = box;
        m_hitRegions.push_back(wiki);
    }

    if (m_activePage >= 0 && m_activePage < int(m_pages.size()))
    {
        const auto title = Tr(m_pages[m_activePage].title);
        const float titleWidth = std::ceil(TextWidth(title, m_fmtTitle.Get(), 1200.f, 150.f, true)) + 32.f;
        const float right = std::min(contentX + titleWidth, headerActionsLeft - 8.f);
        if (right > contentX + 30.f)
        {
            const auto box = D2D1::RectF(contentX, currentY + 2.f, right, currentY + 30.f);
            const auto field = D2D1::RoundedRect(box, 6.f, 6.f);
            m_pRenderTarget->FillRoundedRectangle(field, m_brushFieldBg.Get());
            m_pRenderTarget->DrawRoundedRectangle(field, m_brushBorderCard.Get(), .65f);
            m_pRenderTarget->DrawText(title.c_str(),
                                      UINT32(title.size()),
                                      m_fmtTitle.Get(),
                                      D2D1::RectF(box.left + 8.f, box.top, box.right - 21.f, box.bottom),
                                      m_brushTextMain.Get(),
                                      D2D1_DRAW_TEXT_OPTIONS_CLIP);
            const float x = box.right - 11.f, y = (box.top + box.bottom) / 2.f;
            m_pRenderTarget->DrawLine(
                D2D1::Point2F(x - 3.5f, y - 1.75f), D2D1::Point2F(x, y + 1.75f), m_brushTextMuted.Get(), 1.15f);
            m_pRenderTarget->DrawLine(
                D2D1::Point2F(x, y + 1.75f), D2D1::Point2F(x + 3.5f, y - 1.75f), m_brushTextMuted.Get(), 1.15f);
            HitRegion pageSelect;
            pageSelect.type = HitRegion::PageSelect;
            pageSelect.rect = box;
            m_hitRegions.insert(m_hitRegions.begin(), pageSelect);
        }
    }

    if (!isSearching)
    {
        if (m_activePage >= 0 && m_activePage < static_cast<int>(m_pages.size()))
        {
            const auto& page = m_pages[m_activePage];
            const auto tabs = CardTabs(page);

            // These pages have a single view rather than tabs that switch cards.
            const bool singleRegister = page.name == L"Shortcuts" || page.name == L"Shaders";
            const std::vector<std::wstring> singleLabel =
                singleRegister
                    ? std::vector<std::wstring>{page.name == L"Shaders" ? L"Shader Chain" : L"Keyboard Shortcuts"}
                    : std::vector<std::wstring>{};
            const auto& registers = singleRegister ? singleLabel : tabs;
            const int activeRegister = singleRegister ? 0 : m_activeCard;

            const auto tabLabel = [&](const std::wstring& name)
            {
                // Keep the saved tab identifier when changing its caption.
                auto label =
                    page.name == L"Processing" && name == L"Image Cleanup" ? Tr(L"Image Enhancement") : Tr(name);
                if (label.starts_with(L"Custom: "))
                    label.erase(0, 8);
                const auto suffix = label.find(L" (Chroma / Alpha)");
                if (suffix != std::wstring::npos)
                    label.erase(suffix);
                return label;
            };
            currentY += 52.f;
            if (singleRegister || registers.size() > 1)
            {
                const float firstTabY = currentY;
                // Lay out register registers before drawing the shared lower edge.
                std::vector<D2D1_RECT_F> tabRects;
                std::vector<D2D1_RECT_F> tabRows;
                float tabX = contentX;
                float tabY = currentY;
                for (const auto& name : registers)
                {
                    const auto label = tabLabel(name);
                    const bool closable =
                        page.name == L"Profiles" && name != ProfilePage::NewTab && name != ProfilePage::DefaultTab;
                    const bool adds = page.name == L"Profiles" && name == ProfilePage::NewTab;
                    const float textWidth = TextWidth(label, m_fmtTab.Get(), 2000, float(label.size()) * 8.f, true);
                    const float width =
                        adds ? 44.f
                             : std::min(contentW,
                                        std::max(112.f, std::ceil(textWidth) + 40.f + (closable ? 22.f : 0.f)));
                    const float right = tabY == firstTabY ? resetLeft - 8.f : contentX + contentW;
                    if (tabX + width > right && (tabX > contentX || tabY == firstTabY))
                    {
                        tabY += 44.f;
                        tabX = contentX;
                    }
                    const auto rect = D2D1::RectF(tabX, tabY, tabX + width, tabY + 36.f);
                    tabRects.push_back(rect);
                    if (tabRows.empty() || tabRows.back().top != tabY)
                        tabRows.push_back(rect);
                    else
                        tabRows.back().right = rect.right;
                    tabX += width + 3.f;
                }
                // Wrapped registers keep their order; new profiles end up in the last row.
                for (const auto& row : tabRows)
                    m_pRenderTarget->DrawLine(D2D1::Point2F(contentX, row.bottom),
                                              D2D1::Point2F(contentX + contentW, row.bottom),
                                              m_brushBorderCard.Get(),
                                              1.5f);
                for (size_t i = 0; i < registers.size(); ++i)
                {
                    const auto label = tabLabel(registers[i]);
                    // Profile registers carry a close mark; it opens a dialog that asks first.
                    const bool closable = page.name == L"Profiles" && registers[i] != ProfilePage::NewTab &&
                                          registers[i] != ProfilePage::DefaultTab;
                    const float closeWidth = closable ? 22.f : 0.f;
                    const bool adds = page.name == L"Profiles" && registers[i] == ProfilePage::NewTab;
                    const auto tab = tabRects[i];
                    currentY = tab.top;
                    const bool selected = int(i) == activeRegister;
                    if (selected)
                    {
                        auto* underline = m_brushAccent.Get();
                        m_pRenderTarget->DrawLine(D2D1::Point2F(tab.left + 16.f, tab.bottom),
                                                  D2D1::Point2F(tab.right - 16.f, tab.bottom),
                                                  underline,
                                                  2.f);
                    }
                    // Centre the label in the tab, which is at least 112 pixels wide.
                    const auto wrap = m_fmtTab->GetWordWrapping();
                    const auto paragraph = m_fmtTab->GetParagraphAlignment();
                    m_fmtTab->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
                    m_fmtTab->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                    m_fmtTab->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                    auto labelRect = tab;
                    labelRect.right -= closeWidth;
                    // Hover brightens the label; selection is marked by the accent underline.
                    ID2D1Brush* textBrush = selected               ? m_brushAccent.Get()
                                            : int(i) == m_hoverTab ? m_brushTextMain.Get()
                                                                   : m_brushTextMuted.Get();
                    if (adds)
                    {
                        const auto center = D2D1::Point2F((tab.left + tab.right) / 2, (tab.top + tab.bottom) / 2);
                        m_pRenderTarget->DrawLine(D2D1::Point2F(center.x - 6.f, center.y),
                                                  D2D1::Point2F(center.x + 6.f, center.y),
                                                  textBrush,
                                                  2.f);
                        m_pRenderTarget->DrawLine(D2D1::Point2F(center.x, center.y - 6.f),
                                                  D2D1::Point2F(center.x, center.y + 6.f),
                                                  textBrush,
                                                  2.f);
                    }
                    else
                        m_pRenderTarget->DrawText(label.c_str(),
                                                  UINT32(label.size()),
                                                  m_fmtTab.Get(),
                                                  labelRect,
                                                  textBrush,
                                                  D2D1_DRAW_TEXT_OPTIONS_CLIP);
                    if (closable)
                    {
                        const auto close =
                            D2D1::RectF(tab.right - 28.f, tab.top + 4.f, tab.right - 6.f, tab.bottom - 4.f);
                        // Drawn as two strokes: crisper and larger than a text glyph.
                        const auto center =
                            D2D1::Point2F((close.left + close.right) / 2, (close.top + close.bottom) / 2);
                        m_pRenderTarget->DrawLine(D2D1::Point2F(center.x - 4.5f, center.y - 4.5f),
                                                  D2D1::Point2F(center.x + 4.5f, center.y + 4.5f),
                                                  textBrush,
                                                  1.6f);
                        m_pRenderTarget->DrawLine(D2D1::Point2F(center.x - 4.5f, center.y + 4.5f),
                                                  D2D1::Point2F(center.x + 4.5f, center.y - 4.5f),
                                                  textBrush,
                                                  1.6f);
                        HitRegion closeHit;
                        closeHit.type = HitRegion::TabClose;
                        closeHit.pageIndex = int(i);
                        closeHit.rect = close;
                        m_hitRegions.push_back(closeHit);
                    }
                    m_fmtTab->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                    m_fmtTab->SetParagraphAlignment(paragraph);
                    m_fmtTab->SetWordWrapping(wrap);
                    if (!singleRegister)
                    {
                        HitRegion hit;
                        hit.type = HitRegion::CardTab;
                        hit.pageIndex = int(i);
                        hit.rect = tab;
                        m_hitRegions.push_back(hit);
                    }
                }
                currentY = tabRows.back().top + 46.f;
            }
            else
                currentY += 42.f; // the reset button's row, like a row of tabs

            if (page.name == L"Shaders")
                for (auto& shaderCard : m_pages[size_t(m_activePage)].cards)
                    for (auto& control : shaderCard.controls)
                        if (control.refreshChoices)
                            control.choices = control.refreshChoices();
            // The shader that was selected can have been deleted from its folder.
            if (page.name == L"Shaders" && !ShaderListed(m_selectedShader))
                if (const auto list = ShaderListOrder(); !list.empty())
                    m_selectedShader = list.front();
            const D2DCard* rolePicker = nullptr;
            for (const auto& card : page.cards)
            {
                if (page.name == L"Shaders" && card.title != ShaderCatalog[m_selectedShader].label)
                    continue;
                if (page.name != L"Shaders" && TabGroup(page, card) != tabs[size_t(m_activeCard)])
                    continue;
                if (page.name == L"Scaling" && card.title == CustomRoleCard)
                {
                    rolePicker = &card;
                    continue;
                }
                if (HiddenCustomRole(page, card))
                    continue;
                RenderCardItem item;
                item.pCard = &card;
                item.pageName = page.name;
                item.repeatsTabTitle = cardsToRender.empty() && page.name != L"Shaders" && tabs.size() > 1 &&
                                       Tr(card.title) == Tr(tabs[size_t(m_activeCard)]);
                // The selected custom filter displays the role picker as its first row.
                if (rolePicker && card.title.starts_with(L"Custom:"))
                    for (const auto& control : rolePicker->controls)
                        if (!control.hidden)
                            item.visibleControls.push_back(&control);
                for (const auto& c : card.controls)
                    if (!c.hidden)
                        item.visibleControls.push_back(&c);
                cardsToRender.push_back(item);
            }
        }
    }
    else
    {
        // Keep the page selector available while searching across all pages.
        wchar_t hint[512] = {};
        swprintf_s(hint, Tr(L"Matching settings for: \"%s\"").c_str(), m_searchQuery.c_str());
        std::wstring queryHint = hint;
        D2D1_RECT_F subRect = D2D1::RectF(contentX, currentY + 40.f, contentX + contentW, currentY + 59.f);
        m_pRenderTarget->DrawText(
            queryHint.c_str(), (UINT32)queryHint.length(), m_fmtSubtitle.Get(), subRect, m_brushTextMuted.Get());

        currentY += 62.0f;

        // Gather matches from ALL pages
        for (const auto& page : m_pages)
        {
            for (const auto& card : page.cards)
            {
                RenderCardItem item;
                item.pCard = &card;
                item.pageName = page.name;
                for (const auto& c : card.controls)
                {
                    if (SearchShows(c, card, page, m_searchQuery))
                    {
                        item.visibleControls.push_back(&c);
                    }
                }
                if (!item.visibleControls.empty())
                {
                    cardsToRender.push_back(item);
                }
            }
        }
    }

    if (isSearching && cardsToRender.empty())
    {
        D2D1_RECT_F emptyRect = D2D1::RectF(contentX, currentY + 40.0f, contentX + contentW, currentY + 70.0f);
        if (m_fmtNav)
            m_fmtNav->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        const auto noMatches = Tr(L"No settings matching this term found.");
        m_pRenderTarget->DrawText(
            noMatches.c_str(), UINT32(noMatches.size()), m_fmtNav.Get(), emptyRect, m_brushTextDim.Get());
        if (m_fmtNav)
            m_fmtNav->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
    }

    const float viewportTop = currentY;
    const size_t fixedHitCount = m_hitRegions.size();
    m_pRenderTarget->PushAxisAlignedClip(D2D1::RectF(sidebarWidth, viewportTop, size.width, size.height),
                                         D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    m_pRenderTarget->PushLayer(D2D1::LayerParameters(D2D1::RectF(sidebarWidth, viewportTop, size.width, size.height),
                                                     nullptr,
                                                     D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
                                                     D2D1::Matrix3x2F::Identity(),
                                                     .3f + .7f * m_contentProgress),
                               nullptr);
    const bool showShaders = !isSearching && activeName == L"Shaders";
    if ((!cardsToRender.empty() || showShaders) && size.height > viewportTop + 8.f)
        currentY += 10.f;
    currentY -= m_scrollY;
    const auto textHeightFor = [&](const std::wstring& text, IDWriteTextFormat* format, float width)
    {
        if (text.empty())
            return 0.f;
        DWRITE_TEXT_METRICS metrics = {};
        const auto layout = Layout(text, format, std::max(1.f, width), 4096.f);
        return layout && SUCCEEDED(layout->GetMetrics(&metrics)) ? metrics.height : 0.f;
    };
    const auto drawSectionHeading = [&](const std::wstring& title, float top, float width, float titleHeight)
    {
        m_pRenderTarget->DrawText(
            title.c_str(),
            UINT32(title.size()),
            m_fmtCardTitle.Get(),
            D2D1::RectF(contentX + 16.f, top + 6.f, contentX + 16.f + width, top + 6.f + titleHeight),
            m_brushTextMain.Get());
        const float underlineY = top + 10.f + titleHeight;
        const float titleRoom = std::max(0.f, width);
        const float underlineWidth =
            std::min(titleRoom, TextWidth(title, m_fmtCardTitle.Get(), std::max(1.f, titleRoom), 0.f));
        const auto opacity = m_brushAccent->GetOpacity();
        m_brushAccent->SetOpacity(opacity * .80f);
        m_pRenderTarget->DrawLine(D2D1::Point2F(contentX + 16.f, underlineY),
                                  D2D1::Point2F(contentX + 16.f + underlineWidth, underlineY),
                                  m_brushAccent.Get(),
                                  2.f);
        m_brushAccent->SetOpacity(opacity);
    };
    m_shaderList = {};
    if (showShaders)
    {
        m_shaderList = D2D1::RectF(contentX, currentY, contentX + contentW, currentY + 54 + ShaderListRows * 32);
        const auto shaderList = ShaderListOrder();
        for (int row = 0; row < ShaderListRows; row++)
        {
            int pos = m_shaderOffset + row;
            if (pos >= int(shaderList.size()))
                break;
            int id = shaderList[size_t(pos)];
            auto r =
                D2D1::RectF(contentX + 6, currentY + 6 + row * 32, contentX + contentW - 20, currentY + 38 + row * 32);
            // The card below the list names the selected shader; the rows mark
            // no selection.
            const bool on = m_pSettings->userShaders.shaders[id].enabled != 0;
            std::wstring text = ShaderCatalog[id].label;
            auto label = r;
            label.left += 12;
            label.top += 7;
            m_pRenderTarget->DrawText(text.c_str(),
                                      UINT32(text.size()),
                                      m_fmtNav.Get(),
                                      label,
                                      on ? m_brushAccent.Get() : m_brushTextMuted.Get());
            // Small switch: enables the shader without selecting it.
            const auto track = D2D1::RectF(r.right - 46, r.top + 7, r.right - 14, r.top + 25);
            // Where the shader runs; only switched-on shaders read their file.
            if (on)
                if (const auto stage = std::wstring(ShaderStageLabel(ShaderStage(id))); !stage.empty())
                {
                    const auto translated = Tr(stage.c_str());
                    m_pRenderTarget->DrawText(translated.c_str(),
                                              UINT32(translated.size()),
                                              m_fmtValue.Get(),
                                              D2D1::RectF(track.left - 140, r.top, track.left - 10, r.bottom),
                                              m_brushTextMuted.Get());
                }
            m_pRenderTarget->FillRoundedRectangle(D2D1::RoundedRect(track, 9, 9),
                                                  on ? m_brushToggleOn.Get() : m_brushToggleOff.Get());
            m_pRenderTarget->FillEllipse(
                D2D1::Ellipse(D2D1::Point2F(on ? track.right - 9 : track.left + 9, track.top + 9), 6, 6),
                m_brushSliderThumb.Get());
            HitRegion toggle;
            toggle.type = HitRegion::ShaderToggle;
            // Hug the track so hover and press feedback draw a capsule.
            toggle.rect = D2D1::RectF(track.left - 3, track.top - 3, track.right + 3, track.bottom + 3);
            toggle.pageIndex = id;
            m_hitRegions.push_back(toggle);
            HitRegion h;
            h.type = HitRegion::ShaderItem;
            h.rect = r;
            h.pageIndex = id;
            m_hitRegions.push_back(h);
        }
        DrawScrollbar(
            D2D1::RectF(
                contentX + contentW - 14, currentY + 6, contentX + contentW - 4, currentY + 6 + ShaderListRows * 32),
            float(m_shaderOffset),
            float(ShaderListedCount()),
            ShaderListRows,
            -2);
        auto button = D2D1::RectF(contentX + contentW - 110,
                                  currentY + 14 + ShaderListRows * 32,
                                  contentX + contentW - 16,
                                  currentY + 44 + ShaderListRows * 32);
        m_pRenderTarget->FillRoundedRectangle(D2D1::RoundedRect(button, 2, 2), m_brushFieldBg.Get());
        const auto allOff = Tr(L"All Off");
        const auto paragraph = m_fmtNav->GetParagraphAlignment();
        m_fmtNav->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        m_fmtNav->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        m_pRenderTarget->DrawText(allOff.c_str(), UINT32(allOff.size()), m_fmtNav.Get(), button, m_brushTextMain.Get());
        m_fmtNav->SetParagraphAlignment(paragraph);
        m_fmtNav->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        auto& controls = m_pages[m_activePage].cards.front().controls;
        if (!controls.empty())
        {
            HitRegion h;
            h.type = HitRegion::Action;
            h.rect = button;
            h.pControl = &controls.front();
            m_hitRegions.push_back(h);
        }
        currentY += 68 + ShaderListRows * 32;
    }

    auto drawToggle = [&](D2DControl& ctrl, float x, float y)
    {
        const auto track = D2D1::RectF(x, y, x + 40.f, y + 22.f);
        const auto rounded = D2D1::RoundedRect(track, 11.f, 11.f);
        const float position = ToggleProgress(ctrl);
        const auto off = m_brushToggleOff->GetColor(), on = m_brushToggleOn->GetColor();
        const auto color = D2D1::ColorF(
            off.r + (on.r - off.r) * position, off.g + (on.g - off.g) * position, off.b + (on.b - off.b) * position);
        if (m_brushToggleTrack)
            m_brushToggleTrack->SetColor(color);
        else
            m_pRenderTarget->CreateSolidColorBrush(color, m_brushToggleTrack.GetAddressOf());
        m_pRenderTarget->FillRoundedRectangle(rounded,
                                              m_brushToggleTrack ? m_brushToggleTrack.Get() : m_brushToggleOff.Get());
        m_pRenderTarget->DrawRoundedRectangle(rounded, m_brushBorderCard.Get(), .65f);
        m_pRenderTarget->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + 11.f + 18.f * position, y + 11.f), 7.5f, 7.5f),
                                     m_brushSliderThumb.Get());
        if (ctrl.Enabled())
        {
            HitRegion hit;
            hit.type = HitRegion::Toggle;
            hit.rect = track;
            hit.pControl = &ctrl;
            m_hitRegions.push_back(hit);
        }
    };
    // A setting is changed when it differs from its built-in value, in Main and
    // in a profile alike; only then its reset button is shown, and its name gets a dot.
    const auto modifiedFor = [&](const D2DControl& ctrl)
    {
        if (ctrl.kind == ControlKind::SliderInt || ctrl.kind == ControlKind::SliderFloat)
            return std::abs(ctrl.Value() - ctrl.Default()) > std::max(1e-6f, ctrl.stepVal * .5f);
        if (ctrl.kind == ControlKind::Toggle || ctrl.kind == ControlKind::Choice)
            return ctrl.Value() != ctrl.Default();
        return false;
    };
    // A control's description.
    const auto describe = [&](const D2DControl& c)
    {
        auto text = c.detail ? c.detail() : c.desc;
        return text.empty() ? c.desc : text;
    };

    constexpr float helpWidth = 22.f;
    const auto labelEnd = [&](const std::wstring& name, IDWriteTextFormat* format, float width)
    {
        DWRITE_HIT_TEST_METRICS end = {};
        FLOAT x = 0.f, y = 0.f;
        if (!name.empty())
            if (const auto layout = Layout(name, format, std::max(1.f, width), 4096.f))
                layout->HitTestTextPosition(UINT32(name.size() - 1), TRUE, &x, &y, &end);
        return D2D1::Point2F(std::clamp(x, 0.f, std::max(0.f, width)),
                             end.top + (end.height > 0.f ? end.height / 2.f : 9.f));
    };
    const auto drawHelpIcon = [&](D2DControl& control, float x, float y)
    {
        const auto rect = D2D1::RectF(x - 9.f, std::max(viewportTop, y - 9.f), x + 9.f, std::min(size.height, y + 9.f));
        if (rect.bottom <= rect.top)
            return;
        auto* ink = SameHitRect(rect, m_hoverRect) ? m_brushTextMuted.Get() : m_brushTextDim.Get();
        m_pRenderTarget->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(x, y), 5.5f, 5.5f), ink, .8f);
        m_pRenderTarget->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x, y - 2.4f), .65f, .65f), ink);
        m_pRenderTarget->DrawLine(D2D1::Point2F(x, y - .3f), D2D1::Point2F(x, y + 2.8f), ink, 1.f);
        HitRegion help;
        help.type = HitRegion::SettingHelp;
        help.rect = rect;
        help.pControl = &control;
        m_hitRegions.push_back(help);
    };

    // A number's range as a chip after its name: on the name's last line when
    // it fits there, else on a line of its own below the name.
    struct RangeChip
    {
        std::wstring label, values;
        float labelWidth = 0, width = 0, x = 0, y = 0, extra = 0;
    };

    const auto rangeChip = [&](const D2DControl& c, float width, float suffixWidth)
    {
        RangeChip chip;
        if (c.kind != ControlKind::SliderInt && c.kind != ControlKind::SliderFloat)
            return chip;
        chip.label = Tr(L"Range");
        chip.values = NumberText(c, c.minVal, true) + L" – " + NumberText(c, c.maxVal, true);
        const auto measure = [&](const std::wstring& text)
        { return std::ceil(TextWidth(text, m_fmtRange.Get(), 1000, float(text.size()) * 7.f)); };
        chip.labelWidth = measure(chip.label);
        chip.width = 10.f + chip.labelWidth + 5.f + measure(chip.values) + 10.f;
        const auto end = labelEnd(c.name, m_fmtLabel.Get(), width - suffixWidth);
        chip.x = end.x + suffixWidth + 8.f;
        chip.y = end.y - 7.f;
        if (chip.x + chip.width > width)
        {
            chip.x = 0.f;
            chip.y += 21.f;
            chip.extra = 21.f;
        }
        return chip;
    };
    float contentBottom = currentY + m_scrollY;
    // Measured rows depend on the controls' texts: measure again after an
    // edit, new pages or other settings (a profile, an import).
    if (m_cardLayoutGeneration != m_generation || memcmp(&m_cardLayoutSettings, m_pSettings, sizeof(PlaceboSettings)))
    {
        m_cardLayouts.clear();
        m_cardLayoutGeneration = m_generation;
        memcpy(&m_cardLayoutSettings, m_pSettings, sizeof(PlaceboSettings));
    }
    for (const auto& item : cardsToRender)
    {
        const auto& card = *item.pCard;
        const auto& visibleControls = item.visibleControls;

        constexpr float groupGap = 24.f;
        // Give repeated tab headings a more specific display title while keeping the model's identifiers.
        const auto title = isSearching && item.pageName == L"Shortcuts" && card.title.empty() ? L"Keyboard Shortcuts"
                           : item.pageName == L"Color" && card.title == L"Picture Controls"   ? L"Color Adjustment"
                           : item.pageName == L"General" && card.title == L"Output"           ? L"Format & Buffering"
                           : item.pageName == L"Scaling" && card.title == L"Filters"          ? L"Scaling & Motion"
                           : item.pageName == L"Scaling" && card.title == CustomRoleCard      ? L"Custom Filters"
                                                                                              : card.title.c_str();
        const bool hasSectionTitle = *title != L'\0';
        std::wstring headerTitle = Tr(title);
        if (isSearching && hasSectionTitle)
            headerTitle += L"  (" + Tr(item.pageName) + L")";
        D2DControl* headerToggle = nullptr;
        if (!card.title.empty())
        {
            for (const auto& control : card.controls)
                if (control.headerToggle)
                {
                    headerToggle = const_cast<D2DControl*>(&control);
                    break;
                }
        }
        const bool showHeader = hasSectionTitle && (!item.repeatsTabTitle || card.title != title || headerToggle);
        const bool hasHeaderHelp = headerToggle && !describe(*headerToggle).empty();
        const float headerTextWidth = contentW - (headerToggle ? 88.f : 32.f) - (hasHeaderHelp ? helpWidth : 0.f);
        // Row heights stay valid until the width, the texts or a setting change.
        auto& cached = m_cardLayouts[&card];
        const bool layoutCurrent = cached.width == contentW && cached.title == headerTitle &&
                                   cached.controls == visibleControls && cached.showHeader == showHeader;
        if (!layoutCurrent)
        {
            cached = {};
            cached.width = contentW;
            cached.title = headerTitle;
            cached.controls = visibleControls;
            cached.showHeader = showHeader;
            cached.titleHeight = showHeader ? textHeightFor(headerTitle, m_fmtCardTitle.Get(), headerTextWidth) : 0.f;
            cached.headerHeight = showHeader ? std::max(38.f, 17.f + cached.titleHeight) : 12.f;
        }
        auto& rowHeights = cached.rowHeights;
        const float titleHeight = cached.titleHeight;
        const float headerHeight = cached.headerHeight;
        float cardHeight = layoutCurrent ? cached.cardHeight : headerHeight;
        static const std::vector<const D2DControl*> measured;
        for (const auto* control : layoutCurrent ? measured : visibleControls)
        {
            if (control == headerToggle)
            {
                rowHeights.push_back(0);
                continue;
            }
            if (control->treeLevel >= 0)
            {
                // Compact tree rows, main categories a little taller.
                const float height = control->treeLevel == 0 ? 36.f : 30.f;
                rowHeights.push_back(height);
                cardHeight += height;
                continue;
            }
            if (control->kind == ControlKind::Tabs)
            {
                rowHeights.push_back(54.f);
                cardHeight += 54.f;
                continue;
            }
            const float indent = control->include ? 52.f : 0.f;
            const float textWidth = contentW - 316.f - indent;
            const float suffixWidth = describe(*control).empty() ? 0.f : helpWidth;
            const float labelHeight = textHeightFor(control->name, m_fmtLabel.Get(), textWidth - suffixWidth);
            const float height = std::max(48.f, 19.f + labelHeight + rangeChip(*control, textWidth, suffixWidth).extra);
            rowHeights.push_back(height);
            cardHeight += height;
        }
        cached.cardHeight = cardHeight;
        // A card wholly outside the window only takes its room.
        if (currentY + cardHeight < 0 || currentY > size.height)
        {
            contentBottom = currentY + m_scrollY + cardHeight;
            currentY += cardHeight + groupGap;
            continue;
        }
        if (showShaders || item.pCard != cardsToRender.front().pCard)
            m_pRenderTarget->DrawLine(D2D1::Point2F(contentX + 16.f, currentY - 10.f),
                                      D2D1::Point2F(contentX + contentW - 16.f, currentY - 10.f),
                                      m_brushBorderCard.Get(),
                                      1.5f);
        if (showHeader)
        {
            drawSectionHeading(headerTitle, currentY, headerTextWidth, titleHeight);
            if (headerToggle)
            {
                const float switchX = contentX + contentW - 56.f;
                const float centerY = currentY + headerHeight / 2.f;
                if (hasHeaderHelp)
                    drawHelpIcon(*headerToggle, switchX - 14.f, centerY);
                drawToggle(*headerToggle, switchX, centerY - 11.f);
            }
        }

        float rowY = currentY + headerHeight;
        for (size_t ci = 0; ci < visibleControls.size(); ++ci)
        {
            auto& ctrl = const_cast<D2DControl&>(*visibleControls[ci]);
            if (&ctrl == headerToggle)
                continue;
            const float rowHeight = rowHeights[ci];
            if (rowY + rowHeight < 0 || rowY > size.height)
            {
                rowY += rowHeight;
                continue;
            }
            const bool enabled = ctrl.Enabled();

            if (rowY > currentY + headerHeight && ctrl.treeLevel != 0)
            {
                const float dividerY = rowY - .5f;
                m_pRenderTarget->DrawLine(D2D1::Point2F(contentX + 16.f, dividerY),
                                          D2D1::Point2F(contentX + contentW - 16.f, dividerY),
                                          m_brushBorderSubtle.Get(),
                                          1.f);
            }

            // A key field: the keys, or a hint; an x before it removes the keys.
            const auto drawKeyField = [&](const D2D1_RECT_F& r)
            {
                const bool capturing = m_shortcutCapture == ctrl.shortcut;
                const auto rounded = D2D1::RoundedRect(r, 2, 2);
                m_pRenderTarget->FillRoundedRectangle(rounded, m_brushFieldBg.Get());
                if (capturing)
                    m_pRenderTarget->DrawRoundedRectangle(rounded, m_brushAccent.Get(), 1.f);
                const auto keys = Shortcuts::Format(DWORD(ctrl.Value()), KeyText);
                // While waiting, the current keys stay visible: Delete removes
                // them, another combination replaces them.
                const auto shown = !keys.empty() ? keys : capturing ? Tr(L"Press the keys…") : Tr(L"None");
                auto text = r;
                text.left += 8;
                text.right -= 6;
                m_pRenderTarget->PushAxisAlignedClip(r, D2D1_ANTIALIAS_MODE_ALIASED);
                m_pRenderTarget->DrawText(shown.c_str(),
                                          (UINT32)shown.size(),
                                          m_fmtTextField.Get(),
                                          text,
                                          keys.empty() ? m_brushTextMuted.Get() : m_brushSettingText.Get(),
                                          D2D1_DRAW_TEXT_OPTIONS_CLIP,
                                          DWRITE_MEASURING_MODE_GDI_CLASSIC);
                m_pRenderTarget->PopAxisAlignedClip();
                HitRegion h;
                h.type = HitRegion::Shortcut;
                h.rect = r;
                h.pControl = &ctrl;
                if (enabled)
                    m_hitRegions.push_back(h);
                // An x in front of an assigned field removes its keys.
                if (!keys.empty() && enabled)
                {
                    const auto clear = D2D1::RectF(r.left - 34, r.top + 2, r.left - 10, r.bottom - 2);
                    const auto center = D2D1::Point2F((clear.left + clear.right) / 2, (clear.top + clear.bottom) / 2);
                    m_pRenderTarget->DrawLine(D2D1::Point2F(center.x - 4.5f, center.y - 4.5f),
                                              D2D1::Point2F(center.x + 4.5f, center.y + 4.5f),
                                              m_brushTextDim.Get(),
                                              1.6f);
                    m_pRenderTarget->DrawLine(D2D1::Point2F(center.x - 4.5f, center.y + 4.5f),
                                              D2D1::Point2F(center.x + 4.5f, center.y - 4.5f),
                                              m_brushTextDim.Get(),
                                              1.6f);
                    HitRegion x;
                    x.type = HitRegion::ShortcutClear;
                    x.rect = clear;
                    x.pControl = &ctrl;
                    m_hitRegions.push_back(x);
                }
            };

            if (ctrl.treeLevel >= 0)
            {
                const bool branch = ctrl.kind == ControlKind::Action;
                const float treeRight = contentX + contentW - 16.f;
                const bool top = ctrl.treeLevel == 0;
                const float x = contentX + 10.f + 20.f * float(ctrl.treeLevel);
                const float midY = rowY + rowHeight / 2.f;
                if (top && ci > 0)
                    m_pRenderTarget->DrawLine(D2D1::Point2F(contentX + 16.f, rowY),
                                              D2D1::Point2F(treeRight, rowY),
                                              m_brushBorderCard.Get(),
                                              1.5f);
                if (branch)
                {
                    // Chevron: right when closed, down when open.
                    const float cx = x + 8.f;
                    auto brush = top ? m_brushTextMain.Get() : m_brushTextDim.Get();
                    if (ctrl.treeOpen)
                    {
                        m_pRenderTarget->DrawLine(
                            D2D1::Point2F(cx - 4, midY - 2), D2D1::Point2F(cx, midY + 2), brush, 1.6f);
                        m_pRenderTarget->DrawLine(
                            D2D1::Point2F(cx, midY + 2), D2D1::Point2F(cx + 4, midY - 2), brush, 1.6f);
                    }
                    else
                    {
                        m_pRenderTarget->DrawLine(
                            D2D1::Point2F(cx - 2, midY - 4), D2D1::Point2F(cx + 2, midY), brush, 1.6f);
                        m_pRenderTarget->DrawLine(
                            D2D1::Point2F(cx + 2, midY), D2D1::Point2F(cx - 2, midY + 4), brush, 1.6f);
                    }
                }
                auto* format = top ? m_fmtNav.Get() : m_fmtLabel.Get();
                const float labelLeft = x + 22.f;
                const float labelRight = branch ? contentX + contentW - 16.f : treeRight - 220.f;
                const auto paragraph = format->GetParagraphAlignment();
                const auto wrapping = format->GetWordWrapping();
                format->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
                const bool hasHelp = !branch && !describe(ctrl).empty();
                const float labelTextRight = labelRight - (hasHelp ? helpWidth : 0.f);
                const auto labelRect = D2D1::RectF(labelLeft, rowY, labelTextRight, rowY + rowHeight);
                m_pRenderTarget->DrawText(ctrl.name.c_str(),
                                          UINT32(ctrl.name.size()),
                                          format,
                                          labelRect,
                                          enabled ? (top ? m_brushTextMain.Get() : m_brushSettingText.Get())
                                                  : m_brushTextDim.Get(),
                                          D2D1_DRAW_TEXT_OPTIONS_CLIP);
                const auto labelWidth = [&]
                {
                    const float width = TextWidth(ctrl.name, format, 2000, float(ctrl.name.size()) * 7.f);
                    return std::ceil(width);
                };
                // How many keys a closed group holds, so they can be found again.
                if (branch && ctrl.treeCount > 0)
                {
                    const auto number = std::to_wstring(ctrl.treeCount);
                    const float left = std::min(labelLeft + labelWidth() + 8.f, labelRight - 24.f);
                    const auto pill =
                        D2D1::RectF(left, midY - 9.f, left + 12.f + 7.f * float(number.size()), midY + 9.f);
                    m_pRenderTarget->FillRoundedRectangle(D2D1::RoundedRect(pill, 9, 9), m_brushActiveBg.Get());
                    m_pRenderTarget->DrawText(
                        number.c_str(), UINT32(number.size()), m_fmtRange.Get(), pill, m_brushAccentHover.Get());
                }
                if (hasHelp)
                    drawHelpIcon(ctrl, std::min(labelLeft + labelWidth(), labelTextRight) + 12.f, midY);
                format->SetParagraphAlignment(paragraph);
                format->SetWordWrapping(wrapping);
                if (branch)
                {
                    HitRegion h;
                    h.type = HitRegion::Action;
                    h.rect = D2D1::RectF(contentX + 4, rowY + 2, contentX + contentW - 4, rowY + rowHeight - 2);
                    h.pControl = &ctrl;
                    m_hitRegions.push_back(h);
                }
                else
                    drawKeyField(D2D1::RectF(treeRight - 180, rowY + 2, treeRight, rowY + rowHeight - 2));
                rowY += rowHeight;
                continue;
            }

            if (ctrl.kind == ControlKind::Tabs)
            {
                // Choices as tabs in one row, styled like the page tabs.
                float tabX = contentX + 16;
                for (const auto& choice : ctrl.choices)
                {
                    const auto label = choice.label;
                    const float textWidth = TextWidth(label, m_fmtNav.Get(), 2000, float(label.size()) * 8.f);
                    const auto tab = D2D1::RectF(tabX, rowY + 12.f, tabX + std::ceil(textWidth) + 32.f, rowY + 42.f);
                    const bool selected = int(ctrl.Value()) == choice.value;
                    m_pRenderTarget->FillRoundedRectangle(D2D1::RoundedRect(tab, 2, 2),
                                                          selected ? m_brushActiveBg.Get() : m_brushFieldBg.Get());
                    if (selected)
                        m_pRenderTarget->DrawLine(D2D1::Point2F(tab.left + 8.f, tab.bottom),
                                                  D2D1::Point2F(tab.right - 8.f, tab.bottom),
                                                  m_brushAccent.Get(),
                                                  2.f);
                    const auto paragraph = m_fmtNav->GetParagraphAlignment();
                    m_fmtNav->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                    m_fmtNav->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                    m_pRenderTarget->DrawText(label.c_str(),
                                              UINT32(label.size()),
                                              m_fmtNav.Get(),
                                              tab,
                                              selected ? m_brushAccentHover.Get() : m_brushTextMuted.Get());
                    m_fmtNav->SetParagraphAlignment(paragraph);
                    m_fmtNav->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                    HitRegion hit;
                    hit.type = HitRegion::ChoiceTab;
                    hit.rect = tab;
                    hit.pControl = &ctrl;
                    hit.pageIndex = choice.value;
                    m_hitRegions.push_back(hit);
                    tabX = tab.right + 7.f;
                }
                if (!describe(ctrl).empty())
                    drawHelpIcon(ctrl, std::min(tabX + 5.f, contentX + contentW - 26.f), rowY + 27.f);
                rowY += rowHeight;
                continue;
            }

            const auto dimDisabledRow = [&]
            {
                m_pRenderTarget->PushLayer(
                    D2D1::LayerParameters(D2D1::RectF(contentX, rowY, contentX + contentW, rowY + rowHeight),
                                          nullptr,
                                          D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
                                          D2D1::Matrix3x2F::Identity(),
                                          .48f),
                    nullptr);
            };
            if (!enabled && !ctrl.include)
                dimDisabledRow();

            // Leave room after the name for its info icon and keep the range outside that space.
            const float indent = ctrl.include ? 52.f : 0.f;
            const bool hasHelp = !describe(ctrl).empty();
            const float suffixWidth = hasHelp ? helpWidth : 0.f;
            const float textWidth = contentW - 316.f - indent;
            const auto labelRect = D2D1::RectF(contentX + 16.f + indent,
                                               rowY + 9.f,
                                               contentX + contentW - 300.f - suffixWidth,
                                               rowY + rowHeight - 4.f);
            if (isSearching && m_pDWriteFactory)
            {
                // Mark the matched part of the name.
                auto lowerName = ctrl.name, lowerQuery = m_searchQuery;
                CharLowerBuffW(lowerName.data(), DWORD(lowerName.size()));
                CharLowerBuffW(lowerQuery.data(), DWORD(lowerQuery.size()));
                const auto at = lowerName.find(lowerQuery);
                ComPtr<IDWriteTextLayout> layout;
                if (at != std::wstring::npos &&
                    SUCCEEDED(m_pDWriteFactory->CreateTextLayout(ctrl.name.c_str(),
                                                                 UINT32(ctrl.name.size()),
                                                                 m_fmtLabel.Get(),
                                                                 labelRect.right - labelRect.left,
                                                                 labelRect.bottom - labelRect.top,
                                                                 layout.GetAddressOf())))
                {
                    DWRITE_HIT_TEST_METRICS ranges[8];
                    UINT32 count = 0;
                    if (SUCCEEDED(layout->HitTestTextRange(
                            UINT32(at), UINT32(lowerQuery.size()), labelRect.left, labelRect.top, ranges, 8, &count)))
                    {
                        m_brushHoverBg->SetOpacity(2.2f);
                        for (UINT32 i = 0; i < count; ++i)
                            m_pRenderTarget->FillRoundedRectangle(
                                D2D1::RoundedRect(D2D1::RectF(ranges[i].left - 1,
                                                              ranges[i].top,
                                                              ranges[i].left + ranges[i].width + 1,
                                                              ranges[i].top + ranges[i].height),
                                                  3,
                                                  3),
                                m_brushHoverBg.Get());
                        m_brushHoverBg->SetOpacity(1.f);
                    }
                }
            }
            m_pRenderTarget->DrawText(
                ctrl.name.c_str(), (UINT32)ctrl.name.length(), m_fmtLabel.Get(), labelRect, m_brushSettingText.Get());
            if (modifiedFor(ctrl) && !ctrl.include)
                m_pRenderTarget->FillEllipse(D2D1::Ellipse(D2D1::Point2F(contentX + 8, rowY + 18.5f), 3, 3),
                                             m_brushAccent.Get());

            if (const auto chip = rangeChip(ctrl, textWidth, suffixWidth); chip.width > 0)
            {
                const auto rect = D2D1::RectF(labelRect.left + chip.x,
                                              labelRect.top + chip.y,
                                              labelRect.left + chip.x + chip.width,
                                              labelRect.top + chip.y + 18.f);
                m_pRenderTarget->FillRoundedRectangle(D2D1::RoundedRect(rect, 9.f, 9.f), m_brushFieldBg.Get());
                // Extra information: quieter than the name it follows.
                const auto alignment = m_fmtRange->GetTextAlignment();
                const auto paragraph = m_fmtRange->GetParagraphAlignment();
                m_fmtRange->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                m_fmtRange->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                m_pRenderTarget->DrawText(chip.label.c_str(),
                                          UINT32(chip.label.size()),
                                          m_fmtRange.Get(),
                                          D2D1::RectF(rect.left + 10.f, rect.top, rect.right, rect.bottom),
                                          m_brushTextDim.Get());
                m_pRenderTarget->DrawText(
                    chip.values.c_str(),
                    UINT32(chip.values.size()),
                    m_fmtRange.Get(),
                    D2D1::RectF(rect.left + 15.f + chip.labelWidth, rect.top, rect.right, rect.bottom),
                    m_brushTextMuted.Get());
                m_fmtRange->SetParagraphAlignment(paragraph);
                m_fmtRange->SetTextAlignment(alignment);
            }

            // Keep the label readable when its profile toggle is still available.
            if (!enabled && ctrl.include)
                dimDisabledRow();

            // Right: Control area aligned to cardRight - 16
            const float rightEdge = contentX + contentW - 16.0f;

            // Reset arrow left of a slider's value.
            auto drawReset = [&](const D2D1_RECT_F& resetRect)
            {
                if (!ctrl.reset || !modifiedFor(ctrl))
                    return;
                // Draw the reference orientation explicitly: clockwise
                // arc with its arrowhead at the upper-right corner.
                const auto center = D2D1::Point2F(resetRect.left + 17, resetRect.top + 17);
                const auto end = D2D1::Point2F(center.x + 4.14f, center.y - 4.14f);
                ComPtr<ID2D1PathGeometry> arc;
                ComPtr<ID2D1GeometrySink> sink;
                if (SUCCEEDED(m_pD2DFactory->CreatePathGeometry(&arc)) && SUCCEEDED(arc->Open(&sink)))
                {
                    sink->BeginFigure(D2D1::Point2F(center.x + 5.85f, center.y), D2D1_FIGURE_BEGIN_HOLLOW);
                    sink->AddArc(D2D1::ArcSegment(
                        end, D2D1::SizeF(5.85f, 5.85f), 0, D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_LARGE));
                    sink->EndFigure(D2D1_FIGURE_END_OPEN);
                    if (SUCCEEDED(sink->Close()))
                        m_pRenderTarget->DrawGeometry(arc.Get(), m_brushTextMain.Get(), 1.7f);
                    m_pRenderTarget->DrawLine(D2D1::Point2F(end.x - 4.55f, end.y + .65f),
                                              D2D1::Point2F(end.x + .65f, end.y + .65f),
                                              m_brushTextMain.Get(),
                                              1.7f);
                    m_pRenderTarget->DrawLine(D2D1::Point2F(end.x + .65f, end.y + .65f),
                                              D2D1::Point2F(end.x + .65f, end.y - 4.55f),
                                              m_brushTextMain.Get(),
                                              1.7f);
                }
                HitRegion reset;
                reset.type = HitRegion::ResetValue;
                reset.rect = resetRect;
                reset.pControl = &ctrl;
                if (enabled)
                    m_hitRegions.push_back(reset);
            };

            if (ctrl.kind == ControlKind::Toggle)
            {
                drawToggle(ctrl, rightEdge - 40.f, rowY + 16.f);
            }
            else if (ctrl.kind == ControlKind::SliderInt || ctrl.kind == ControlKind::SliderFloat)
            {
                const float numBoxW = 156.f, buttonW = 28.f, gap = 4.f;
                const float plusX = rightEdge - buttonW;
                const float numBoxX = plusX - gap - numBoxW;
                const float minusX = numBoxX - gap - buttonW;
                const auto numRect = D2D1::RectF(numBoxX, rowY + 13.f, numBoxX + numBoxW, rowY + 41.f);
                m_pRenderTarget->FillRoundedRectangle(D2D1::RoundedRect(numRect, 2.f, 2.f), m_brushFieldBg.Get());
                const auto value = NumberText(ctrl, ctrl.Value());
                m_pRenderTarget->DrawText(value.c_str(),
                                          UINT32(value.size()),
                                          m_fmtValue.Get(),
                                          D2D1::RectF(numRect.left + 4, numRect.top, numRect.right - 4, numRect.bottom),
                                          m_brushSettingText.Get());
                HitRegion number;
                number.type = HitRegion::Number;
                number.rect = numRect;
                number.pControl = &ctrl;
                if (enabled)
                    m_hitRegions.push_back(number);
                const auto drawStep = [&](float left, bool increase)
                {
                    const auto rect = D2D1::RectF(left, rowY + 13.f, left + buttonW, rowY + 41.f);
                    const bool available =
                        enabled && (increase ? ctrl.Value() < ctrl.maxVal : ctrl.Value() > ctrl.minVal);
                    m_pRenderTarget->FillRoundedRectangle(D2D1::RoundedRect(rect, 4, 4), m_brushFieldBg.Get());
                    const float cx = left + buttonW / 2.f, cy = rowY + 27.f;
                    auto brush = available ? m_brushTextMain.Get() : m_brushTextDim.Get();
                    m_pRenderTarget->DrawLine(D2D1::Point2F(cx - 4, cy), D2D1::Point2F(cx + 4, cy), brush, 1.5f);
                    if (increase)
                        m_pRenderTarget->DrawLine(D2D1::Point2F(cx, cy - 4), D2D1::Point2F(cx, cy + 4), brush, 1.5f);
                    if (enabled)
                    {
                        HitRegion hit;
                        hit.type = available ? (increase ? HitRegion::Increment : HitRegion::Decrement)
                                             : HitRegion::StepAtLimit;
                        hit.rect = rect;
                        hit.pControl = available ? &ctrl : nullptr;
                        m_hitRegions.push_back(hit);
                    }
                };
                drawStep(minusX, false);
                drawStep(plusX, true);
                drawReset(D2D1::RectF(minusX - 40.f, rowY + 10.f, minusX - 6.f, rowY + 44.f));
            }
            else if (ctrl.kind == ControlKind::Choice)
            {
                const float boxW = 220.0f;
                const float boxH = 28.0f;
                float boxX = rightEdge - boxW;
                float boxY = rowY + 13.0f;

                D2D1_RECT_F dropRect = D2D1::RectF(boxX, boxY, boxX + boxW, boxY + boxH);
                D2D1_ROUNDED_RECT roundedDrop = D2D1::RoundedRect(dropRect, 2.f, 2.f);
                m_pRenderTarget->FillRoundedRectangle(roundedDrop, m_brushFieldBg.Get());

                // Find selected label
                int curChoice = int(ctrl.Value());
                std::wstring curText = L"Select...";
                for (const auto& item : ctrl.choices)
                {
                    if (item.value == curChoice)
                    {
                        curText = item.label;
                        break;
                    }
                }

                D2D1_RECT_F textRect = D2D1::RectF(boxX + 10, boxY, boxX + boxW - 28, boxY + boxH);
                m_pRenderTarget->DrawText(curText.c_str(),
                                          (UINT32)curText.length(),
                                          m_fmtChoice.Get(),
                                          textRect,
                                          m_brushSettingText.Get(),
                                          D2D1_DRAW_TEXT_OPTIONS_CLIP);

                // Draw at a fixed logical size so the arrow stays clear at every DPI.
                const auto arrowCenter = D2D1::Point2F(boxX + boxW - 16, boxY + boxH / 2);
                m_pRenderTarget->DrawLine(D2D1::Point2F(arrowCenter.x - 3.5f, arrowCenter.y - 1.75f),
                                          D2D1::Point2F(arrowCenter.x, arrowCenter.y + 1.75f),
                                          m_brushTextDim.Get(),
                                          1.15f);
                m_pRenderTarget->DrawLine(D2D1::Point2F(arrowCenter.x, arrowCenter.y + 1.75f),
                                          D2D1::Point2F(arrowCenter.x + 3.5f, arrowCenter.y - 1.75f),
                                          m_brushTextDim.Get(),
                                          1.15f);

                HitRegion hr;
                hr.type = HitRegion::DropdownHeader;
                hr.rect = dropRect;
                hr.pControl = &ctrl;
                if (enabled)
                    m_hitRegions.push_back(hr);
            }

            else if (ctrl.kind == ControlKind::Text)
            {
                D2D1_RECT_F r = D2D1::RectF(rightEdge - 220, rowY + 13, rightEdge, rowY + 41);
                const D2D1_ROUNDED_RECT rounded = D2D1::RoundedRect(r, 2.f, 2.f);
                m_pRenderTarget->FillRoundedRectangle(rounded, m_brushFieldBg.Get());
                const auto value = ctrl.getText ? ctrl.getText() : std::wstring();
                const auto& shown = value.empty() ? ctrl.placeholder : value;
                auto text = r;
                text.left += 8;
                text.right -= 6;
                m_pRenderTarget->PushAxisAlignedClip(r, D2D1_ANTIALIAS_MODE_ALIASED);
                m_pRenderTarget->DrawText(shown.c_str(),
                                          (UINT32)shown.size(),
                                          m_fmtTextField.Get(),
                                          text,
                                          value.empty() ? m_brushTextMuted.Get() : m_brushSettingText.Get(),
                                          D2D1_DRAW_TEXT_OPTIONS_CLIP,
                                          DWRITE_MEASURING_MODE_GDI_CLASSIC);
                m_pRenderTarget->PopAxisAlignedClip();
                HitRegion h;
                h.type = HitRegion::Number;
                h.rect = r;
                h.pControl = &ctrl;
                if (enabled)
                    m_hitRegions.push_back(h);
            }
            else if (ctrl.kind == ControlKind::Shortcut)
                drawKeyField(D2D1::RectF(rightEdge - 220, rowY + 13, rightEdge, rowY + 41));
            else if (ctrl.kind == ControlKind::Action)
            {
                D2D1_RECT_F r = D2D1::RectF(rightEdge - 220, rowY + 13, rightEdge, rowY + 41);
                m_pRenderTarget->FillRoundedRectangle(D2D1::RoundedRect(r, 2, 2), m_brushFieldBg.Get());
                // Same font as the choice boxes beside them.
                auto text = r;
                text.left += 10;
                if (ctrl.actionSwatch)
                {
                    ComPtr<ID2D1SolidColorBrush> swatch;
                    if (SUCCEEDED(m_pRenderTarget->CreateSolidColorBrush(D2D1::ColorF(ctrl.actionSwatch()),
                                                                         swatch.GetAddressOf())))
                    {
                        const auto shape = D2D1::RoundedRect(
                            D2D1::RectF(text.left, r.top + 6.f, text.left + 19.f, r.bottom - 6.f), 2.f, 2.f);
                        m_pRenderTarget->FillRoundedRectangle(shape, swatch.Get());
                        m_pRenderTarget->DrawRoundedRectangle(shape, m_brushBorderCard.Get(), .65f);
                        text.left += 27.f;
                    }
                }
                m_pRenderTarget->DrawText(ctrl.actionLabel.c_str(),
                                          (UINT32)ctrl.actionLabel.size(),
                                          m_fmtChoice.Get(),
                                          text,
                                          m_brushSettingText.Get());
                HitRegion h;
                h.type = HitRegion::Action;
                h.rect = r;
                h.pControl = &ctrl;
                if (enabled)
                    m_hitRegions.push_back(h);
            }
            if (!enabled)
                m_pRenderTarget->PopLayer();
            if (hasHelp)
            {
                const auto end = labelEnd(ctrl.name, m_fmtLabel.Get(), textWidth - suffixWidth);
                drawHelpIcon(ctrl, labelRect.left + end.x + 12.f, labelRect.top + end.y);
            }
            if (ctrl.include)
                drawToggle(*ctrl.include, contentX + 16, rowY + 16.f);
            rowY += rowHeight;
        }

        contentBottom = currentY + m_scrollY + cardHeight;
        currentY += cardHeight + groupGap;
    }

    m_pRenderTarget->PopLayer();
    // Clip hit areas as well as drawing so scrolled controls cannot cover the fixed tabs.
    for (size_t i = fixedHitCount; i < m_hitRegions.size(); ++i)
    {
        auto& rect = m_hitRegions[i].rect;
        rect.top = std::max(rect.top, viewportTop);
        rect.bottom = std::min(rect.bottom, size.height);
        if (rect.bottom < rect.top)
            rect = {};
    }
    m_pRenderTarget->PopAxisAlignedClip();
    // Spacing after the final card must not make an otherwise complete page scroll.
    const float overflow = contentBottom - size.height;
    m_maxScrollY = overflow > .5f ? std::ceil(overflow + 8.f) : 0.f;
    const float clampedScroll = std::clamp(m_scrollY, 0.f, m_maxScrollY);
    if (clampedScroll != m_scrollY)
    {
        m_scrollY = clampedScroll;
        InvalidateRect(m_hwnd, nullptr, FALSE);
    }

    m_pRenderTarget->PopAxisAlignedClip();
    if (g_menuShowSidebar && size.height > viewportTop + 12.f)
    {
        const float opacity = m_brushBorderCard->GetOpacity();
        m_brushBorderCard->SetOpacity(opacity * .9f);
        m_pRenderTarget->DrawLine(D2D1::Point2F(sidebarWidth, viewportTop + 2.f),
                                  D2D1::Point2F(sidebarWidth, size.height - 10.f),
                                  m_brushBorderCard.Get(),
                                  1.5f);
        m_brushBorderCard->SetOpacity(opacity);
    }
    DrawScrollbar(D2D1::RectF(size.width - 16, 8, size.width - 5, size.height - 8),
                  m_scrollY,
                  m_maxScrollY + size.height,
                  size.height,
                  -1);

    // A changed value can add or remove rows and buttons: find the list again.
    if (m_arrowList)
    {
        const auto list =
            std::ranges::find_if(m_hitRegions,
                                 [this](const HitRegion& hit)
                                 { return hit.type == HitRegion::DropdownHeader && hit.pControl == m_arrowList; });
        m_keyboardIndex = list == m_hitRegions.end() ? -1 : int(list - m_hitRegions.begin());
    }
    if (m_keyboardIndex >= 0 && m_keyboardIndex < int(m_hitRegions.size()) &&
        m_hitRegions[m_keyboardIndex].type != HitRegion::StepAtLimit)
        m_pRenderTarget->DrawRoundedRectangle(
            D2D1::RoundedRect(D2D1::RectF(m_hitRegions[m_keyboardIndex].rect.left - 3,
                                          m_hitRegions[m_keyboardIndex].rect.top - 3,
                                          m_hitRegions[m_keyboardIndex].rect.right + 3,
                                          m_hitRegions[m_keyboardIndex].rect.bottom + 3),
                              6,
                              6),
            m_brushAccentHover.Get(),
            1.f);
    if (g_menuShowSidebar)
    {
        for (size_t i = 0; i < m_pages.size(); ++i)
        {
            const float top = IconRailTop + float(i) * IconRailStep;
            const auto rect = D2D1::RectF(IconRailInset, top, IconRailWidth, top + IconRailButtonHeight);
            const bool selected = int(i) == m_activePage;
            auto* ink = selected                ? m_brushAccent.Get()
                        : int(i) == m_hoverPage ? m_brushTextMain.Get()
                                                : m_brushTextDim.Get();
            m_pRenderTarget->DrawText(
                m_pages[i].icon.c_str(), 1, selected ? m_fmtSelectedIcon.Get() : m_fmtIcon.Get(), rect, ink);
        }
    }
    DrawInteractionFeedback();
    if (m_deleteTab.empty() && m_toast.empty())
        for (const auto& hit : m_hitRegions)
        {
            const bool hovered = m_hoverProgress > 0.f && SameHitRect(hit.rect, m_hoverRect);
            const bool focused =
                size_t(m_keyboardIndex) < m_hitRegions.size() && &hit == &m_hitRegions[size_t(m_keyboardIndex)];
            if (hit.type != HitRegion::SettingHelp || hit.rect.bottom <= hit.rect.top || (!hovered && !focused))
                continue;
            const auto description = describe(*hit.pControl);
            constexpr float padX = 14.f, padY = 11.f, gap = 8.f;
            const float areaLeft = contentX + gap, areaRight = contentX + contentW - gap;
            const float textRoom = std::min(540.f, areaRight - areaLeft - 2.f * padX);
            const float heightRoom = size.height - 2.f * (padY + gap);
            if (description.empty() || textRoom <= 0.f || heightRoom <= 0.f)
                break;
            const auto layout = Layout(description, m_fmtDesc.Get(), textRoom, heightRoom);
            DWRITE_TEXT_METRICS metrics = {};
            if (!layout || FAILED(layout->GetMetrics(&metrics)))
                break;
            const float width = std::min(textRoom, std::ceil(metrics.width)) + 2.f * padX;
            const float height = std::min(heightRoom, std::ceil(metrics.height)) + 2.f * padY;
            float left = hit.rect.right + gap;
            float top = hit.rect.top;
            if (left + width > areaRight)
            {
                left = hit.rect.left - gap - width;
                if (left < areaLeft)
                {
                    left = std::clamp(hit.rect.left, areaLeft, std::max(areaLeft, areaRight - width));
                    top = hit.rect.bottom + gap;
                    if (top + height > size.height - gap)
                        top = hit.rect.top - gap - height;
                }
            }
            top = std::clamp(top, gap, std::max(gap, size.height - height - gap));
            const auto box = D2D1::RectF(left, top, left + width, top + height);
            m_pRenderTarget->FillRoundedRectangle(D2D1::RoundedRect(box, 3.f, 3.f), m_brushBgCardHeader.Get());
            m_pRenderTarget->PushAxisAlignedClip(box, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            m_pRenderTarget->DrawTextLayout(
                D2D1::Point2F(left + padX, top + padY), layout, m_brushTextMain.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
            m_pRenderTarget->PopAxisAlignedClip();
            break;
        }
    DrawDeleteDialog(size);
    if (!m_error.empty())
    {
        ShowToast(Tr(m_error));
        m_error.clear();
    }
    DrawToast(size);
    HRESULT hr = m_pRenderTarget->EndDraw();
    if (hr == D2DERR_RECREATE_TARGET)
    {
        DiscardDeviceResources();
        InvalidateRect(m_hwnd, nullptr, FALSE);
    }
}

void Direct2DHostWindow::Changed()
{
    ++m_generation;
    if (HandleProfileRequests())
        return;
    if (FAILED(ValidateSettings(*m_pSettings)))
    {
        m_error = m_pSettings->iccEnabled && !m_pSettings->iccPath[0]   ? L"Select an ICC profile file first."
                  : m_pSettings->lutEnabled && !m_pSettings->lutPath[0] ? L"Select a 3D LUT file first."
                  : m_pSettings->hdrLutEnabled && !m_pSettings->hdrLutPath[0]
                      ? L"Select an HDR 3D LUT file first."
                      : L"Value or combination is outside the supported range.";
        *m_pSettings = m_accepted;
        InvalidateRect(m_hwnd, nullptr, FALSE);
        return;
    }
    const bool reordered =
        memcmp(m_accepted.userShaders.order, m_pSettings->userShaders.order, sizeof(m_pSettings->userShaders.order)) !=
        0;
    m_accepted = *m_pSettings;
    if (m_editing.empty())
        m_base = *m_pSettings;
    m_error.clear();
    CountUnsaved();
    if (reordered)
    {
        EndEdit();
        m_pDraggingSlider = nullptr;
        m_keyboardIndex = -1;
        InitPages();
    }
    if (!m_standalone)
        SendMessageW(GetParent(m_hwnd), WM_APP + 302, 0, 0);
    if (!m_pending)
    {
        m_pending = true;
        PostMessageW(m_hwnd, WM_APP + 301, 0, 0);
    }
    InvalidateRect(m_hwnd, nullptr, FALSE);
}

void Direct2DHostWindow::DrawSearchBox(D2D1_RECT_F box)
{
    m_searchBox = box;
    const auto rounded = D2D1::RoundedRect(box, 6, 6);
    m_pRenderTarget->FillRoundedRectangle(rounded, m_brushFieldBg.Get());
    m_pRenderTarget->DrawRoundedRectangle(
        rounded, m_searchFocused ? m_brushAccent.Get() : m_brushBorderCard.Get(), m_searchFocused ? 1.f : .65f);
    // Magnifier
    const float middle = (box.top + box.bottom) / 2;
    m_pRenderTarget->DrawEllipse(
        D2D1::Ellipse(D2D1::Point2F(box.left + 16, middle - 1), 5, 5), m_brushTextMuted.Get(), 1.5f);
    m_pRenderTarget->DrawLine(D2D1::Point2F(box.left + 19.5f, middle + 2.5f),
                              D2D1::Point2F(box.left + 23, middle + 6),
                              m_brushTextMuted.Get(),
                              1.5f);
    const auto text = SearchEditRect(box);
    const bool typing = m_edit && !m_editControl && !m_renamingDisplay;
    if (typing)
    {
        // Keep the native field inside the box when the layout changes.
        const float scale = Scale();
        SetWindowPos(m_edit,
                     nullptr,
                     int(text.left * scale),
                     int(text.top * scale),
                     int((text.right - text.left) * scale),
                     int((text.bottom - text.top) * scale),
                     SWP_NOZORDER | SWP_NOACTIVATE);
    }
    if (!typing)
    {
        const bool empty = m_searchQuery.empty();
        const auto hint = Tr(L"Search settings");
        const auto& shown = empty ? hint : m_searchQuery;
        const auto wrap = m_fmtNav->GetWordWrapping();
        m_fmtNav->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        // Draw on the whole pixel where the native field puts its text.
        const float scale = Scale();
        const float left = std::floor(text.left * scale) / scale;
        const float top = std::floor(text.top * scale) / scale;
        m_pRenderTarget->DrawText(shown.c_str(),
                                  UINT32(shown.size()),
                                  m_fmtNav.Get(),
                                  D2D1::RectF(left, top, text.right, text.bottom),
                                  empty ? m_brushTextDim.Get() : m_brushTextMain.Get(),
                                  D2D1_DRAW_TEXT_OPTIONS_CLIP,
                                  DWRITE_MEASURING_MODE_GDI_CLASSIC);
        m_fmtNav->SetWordWrapping(wrap);
    }
    if (!m_searchQuery.empty())
    {
        const auto clear = D2D1::RectF(box.right - 28, box.top, box.right - 4, box.bottom);
        m_fmtNav->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        m_pRenderTarget->DrawText(L"\u2715",
                                  1,
                                  m_fmtNav.Get(),
                                  D2D1::RectF(clear.left, clear.top + 8, clear.right, clear.bottom),
                                  m_brushTextMuted.Get());
        m_fmtNav->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        HitRegion hit;
        hit.type = HitRegion::SearchClearBtn;
        hit.rect = clear;
        m_hitRegions.push_back(hit);
    }
    HitRegion hit;
    hit.type = HitRegion::SearchBox;
    hit.rect = box;
    m_hitRegions.push_back(hit);
}

// Counts the settings that differ from the last loaded or saved values. The
// controls read the live settings, so they are evaluated once against each.
void Direct2DHostWindow::CountUnsaved()
{
    const auto collect = [&]()
    {
        std::vector<std::wstring> values;
        for (const auto& page : m_pages)
            for (const auto& card : page.cards)
            {
                if (card.title == CustomRoleCard || card.title == L"Menu Appearance")
                    continue; // menu-local, applies immediately
                for (const auto& c : card.controls)
                {
                    if (c.kind == ControlKind::Action || c.kind == ControlKind::Shortcut)
                        continue; // shortcuts apply at once, outside OK/Cancel
                    if (c.kind == ControlKind::Text)
                        values.push_back(c.getText ? c.getText() : std::wstring());
                    else
                        values.push_back(std::to_wstring(c.Value()));
                }
            }
        return values;
    };
    // A profile is saved at once; Save keeps the normal settings.
    if (!m_editing.empty())
    {
        m_unsaved = 0;
        return;
    }
    const auto now = collect();
    const auto current = *m_pSettings;
    *m_pSettings = m_saved;
    const auto before = collect();
    *m_pSettings = current;
    m_unsaved = 0;
    for (size_t i = 0; i < now.size() && i < before.size(); ++i)
        m_unsaved += now[i] != before[i];
}

void Direct2DHostWindow::DrawScrollbar(D2D1_RECT_F track, float offset, float extent, float viewport, int target)
{
    if (extent <= viewport || viewport <= 0)
        return;
    const float length = track.bottom - track.top;
    const float thumb = std::min(length, std::max(28.f, length * viewport / extent));
    const float top = track.top + (length - thumb) * std::clamp(offset / (extent - viewport), 0.f, 1.f);
    auto r = D2D1::RectF(track.left, top, track.right, top + thumb);
    // Thumb without a track, wider while dragged (Windows 11 style).
    const float width = m_scrollDrag == target ? 8.f : 6.f;
    const auto visible = D2D1::RectF(track.right - 2 - width, top + 2, track.right - 2, top + thumb - 2);
    const auto old = m_brushTextDim->GetOpacity();
    m_brushTextDim->SetOpacity(m_scrollDrag == target ? .8f : .5f);
    m_pRenderTarget->FillRoundedRectangle(D2D1::RoundedRect(visible, width / 2, width / 2), m_brushTextDim.Get());
    m_brushTextDim->SetOpacity(old);
    HitRegion hit;
    hit.type = HitRegion::Scrollbar;
    hit.rect = track;
    hit.trackRect = r;
    hit.pageIndex = target;
    m_hitRegions.push_back(hit);
}

void Direct2DHostWindow::Preview()
{
    m_pending = false;
    // A profile keeps what differs from Main; the renderer gets the normal
    // settings and reads the profile from disk.
    if (!m_editing.empty())
    {
        const auto profiles = ContentProfiles::Load();
        if (const auto* found = ContentProfiles::Find(profiles, m_editing))
        {
            auto profile = *found;
            profile.overrides = ContentProfiles::Differences(m_base, *m_pSettings);
            if (profile.overrides != found->overrides && !ContentProfiles::Save(profile))
                m_error = L"Could not save the profile.";
        }
    }
    if (m_preview)
    {
        auto hr = m_preview(m_base);
        if (FAILED(hr))
        {
            *m_pSettings = m_accepted = m_applied;
            wchar_t text[100];
            swprintf_s(text, L"Could not apply settings (0x%08X).", unsigned(hr));
            m_error = text;
        }
        else
            m_applied = *m_pSettings;
    }
    InvalidateRect(m_hwnd, nullptr, FALSE);
}

void Direct2DHostWindow::TransferIni(bool importing)
{
    EndEdit();
    if (m_pending)
        Preview();
    wchar_t path[32768] = L"Settings.ini";
    OPENFILENAMEW dialog = {sizeof(dialog)};
    dialog.hwndOwner = m_hwnd;
    dialog.lpstrFile = path;
    dialog.nMaxFile = DWORD(std::size(path));
    dialog.lpstrFilter = L"INI settings (*.ini)\0*.ini\0\0";
    dialog.lpstrDefExt = L"ini";
    dialog.lpstrTitle = importing ? L"Import renderer settings" : L"Export renderer settings";
    dialog.Flags =
        OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | (importing ? OFN_FILEMUSTEXIST : OFN_OVERWRITEPROMPT);
    const auto alive = m_alive;
    const BOOL chosen = importing ? GetOpenFileNameW(&dialog) : GetSaveFileNameW(&dialog);
    if (!*alive)
        return;
    if (!chosen)
    {
        if (CommDlgExtendedError())
            m_error = L"Could not open the INI file dialog.";
        InvalidateRect(m_hwnd, nullptr, FALSE);
        return;
    }
    try
    {
        if (!importing)
        {
            // An export is the settings file itself (Settings.ini).
            if (SUCCEEDED(SettingsIni::ExportText(path, SettingsStore::Text(), m_error)))
                m_error = L"All settings exported.";
        }
        else if (const auto text = SettingsBackup::ReadFile(path); SettingsStore::IsSettingsText(text))
        {
            if (MessageBoxW(m_hwnd,
                            Tr(L"Replace all settings with the ones in this file?").c_str(),
                            Tr(L"Import Settings").c_str(),
                            MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES ||
                !*alive)
                return;
            if (!SettingsStore::ReplaceAll(text))
                throw std::runtime_error("Could not apply INI settings. Check external ICC and LUT files.");
            // The menu, its theme and shortcuts, and the playing video follow.
            LoadMenuAppearance();
            LoadMenuLanguage();
            ++g_menuPaletteVersion;
            Shortcuts::g_cachedAt = Shortcuts::g_customAt = 0;
            Shortcuts::g_profilesAt = 0;
            ++ProfilePage::g_version;
            const std::wstring selected = m_pSettings->displayProfile;
            m_devices = DisplayProfiles::All();
            if (DisplayProfiles::ValidId(selected))
            {
                const auto imported = LoadSettings(selected);
                if (m_preview)
                    m_preview(imported);
                AdoptDisplayProfile(selected);
            }
            InitPages();
            m_error = L"All settings imported.";
        }
        else
        {
            const auto entries = SettingsIni::ReadEntries(text, 16 * 1024 * 1024, 131072);
            const auto version = entries.find({"FrankyRenderer", "FormatVersion"});
            HRESULT hr;
            if (version != entries.end() && version->second == "2")
            {
                const auto profiles = SettingsBackup::Parse(text);
                for (const auto& [id, profile] : profiles)
                    LiveSettings::RememberMetadata(GetParent(m_hwnd), id);
                hr = SettingsBackup::Apply(profiles, m_preview);
                if (SUCCEEDED(hr))
                {
                    const std::wstring selected = m_pSettings->displayProfile;
                    m_devices = DisplayProfiles::All();
                    AdoptDisplayProfile(selected);
                    m_error = L"All display profiles imported.";
                }
            }
            else
            {
                hr = ApplyImported(SettingsIni::Parse(text));
                if (SUCCEEDED(hr))
                    m_error = m_standalone ? L"INI imported. Select Save to keep it." : L"INI settings imported.";
            }
            if (FAILED(hr))
                m_error = L"Could not apply INI settings. Check external ICC and LUT files.";
        }
    }
    catch (const std::exception& ex)
    {
        const std::string message = ex.what();
        m_error.assign(message.begin(), message.end());
    }
    InvalidateRect(m_hwnd, nullptr, FALSE);
}

HRESULT Direct2DHostWindow::ApplyImported(const PlaceboSettings& candidate)
{
    auto selected = candidate;
    wcscpy_s(selected.displayProfile, m_pSettings->displayProfile);
    auto hr = ValidateSettings(selected);
    if (FAILED(hr))
        return hr;
    hr = m_preview ? m_preview(selected) : S_OK;
    if (FAILED(hr))
        return hr;
    EndEdit();
    // An import replaces the normal settings; a profile shown stays on top.
    m_base = selected;
    m_pending = false;
    m_scrollY = 0;
    m_searchQuery.clear();
    m_searchFocused = false;
    LoadEditTarget();
    return S_OK;
}

void Direct2DHostWindow::SelectDisplayProfile(const D2D1_RECT_F& rect)
{
    EndEdit();
    if (m_pending)
        Preview();
    const auto result = EnsureDisplayProfiles(DisplayProfiles::Connected(), LoadSettings());
    if (FAILED(result))
    {
        m_error = L"Could not read display profiles.";
        return;
    }
    m_devices = DisplayProfiles::All();
    const auto devices = m_devices;
    ChoicePopup popup;
    for (size_t i = 0; i < devices.size(); ++i)
    {
        popup.labels.push_back(devices[i].name + (devices[i].connected ? L"" : L" (Disconnected)"));
        if (devices[i].id == m_pSettings->displayProfile)
            popup.selected = int(i);
    }
    if (devices.empty())
        return;
    RECT anchor = {
        int(rect.left * Scale()), int(rect.top * Scale()), int(rect.right * Scale()), int(rect.bottom * Scale())};
    MapWindowPoints(m_hwnd, nullptr, reinterpret_cast<POINT*>(&anchor), 2);
    const auto alive = m_alive;
    const int selected = popup.Show(m_hwnd, anchor, Scale());
    if (!*alive || selected < 0 || devices[selected].id == m_pSettings->displayProfile)
        return;
    AdoptDisplayProfile(devices[selected].id);
}

void Direct2DHostWindow::SelectQualityPreset(const D2D1_RECT_F& rect)
{
    EndEdit();
    if (m_measurement)
        return;
    ChoicePopup popup;
    for (const auto* name : QualityPresetNames)
        popup.labels.push_back(Tr(name));
    // The last entry measures instead of applying fixed values.
    const int measure = int(popup.labels.size());
    popup.labels.push_back(Tr(L"Measure this PC"));
    // Custom stays last: the own values from before the last preset, kept per
    // display or profile, so they can always be brought back.
    const auto key = m_editing.empty() ? std::wstring(m_base.displayProfile) : L"profile-" + m_editing;
    PlaceboSettings saved;
    const bool haveCustom = LoadCustomQuality(key, saved);
    const int custom = int(popup.labels.size());
    popup.labels.push_back(Tr(L"Custom"));
    const auto origin = Quality();
    const bool isCustom = origin.preset < 0 && !origin.measured;
    popup.selected = origin.measured ? measure : isCustom ? custom : origin.preset;
    RECT anchor = {
        int(rect.left * Scale()), int(rect.top * Scale()), int(rect.right * Scale()), int(rect.bottom * Scale())};
    MapWindowPoints(m_hwnd, nullptr, reinterpret_cast<POINT*>(&anchor), 2);
    const auto alive = m_alive;
    const int selected = popup.Show(m_hwnd, anchor, Scale());
    if (!*alive || selected < 0)
        return;
    if (selected == custom)
    {
        if (isCustom || !haveCustom)
            return;
        CopyQualitySettings(saved, *m_pSettings);
        m_pSettings->measuredQuality = 0;
    }
    else
    {
        // Leaving own values keeps them for Custom.
        if (isCustom)
            SaveCustomQuality(key, *m_pSettings);
        if (selected == measure)
        {
            StartMeasurement();
            return;
        }
        ApplyQualityPreset(*m_pSettings, selected);
    }
    // Controls hold their own copies of choice lists; rebuild them for the new values.
    m_pDraggingSlider = nullptr;
    m_keyboardIndex = -1;
    m_hitRegions.clear();
    InitPages();
    Changed();
}

void Direct2DHostWindow::StartMeasurement()
{
    // The display profile being edited decides the GPU and display mode.
    HMONITOR monitor = MonitorFromWindow(m_hwnd, MONITOR_DEFAULTTONEAREST);
    for (const auto& device : m_devices)
        if (device.connected && device.id == m_pSettings->displayProfile && device.monitor)
            monitor = device.monitor;
    BenchmarkTarget target;
    if (!FindBenchmarkTarget(monitor, target) &&
        !FindBenchmarkTarget(MonitorFromWindow(m_hwnd, MONITOR_DEFAULTTONEAREST), target))
    {
        ShowToast(Tr(L"Could not measure this display."));
        return;
    }
    auto job = std::make_shared<Measurement>();
    job->profile = m_pSettings->displayProfile;
    const PlaceboSettings settings = *m_pSettings;
    m_measurement = job;
    m_measureThread = std::thread(
        [job, settings, target]
        {
            QualityBenchmark benchmark;
            job->result = benchmark.Run(settings, target, &job->progress, &job->cancel);
            job->done = true;
        });
    SetTimer(m_hwnd, 19, 100, nullptr);
    InvalidateRect(m_hwnd, nullptr, FALSE);
}

void Direct2DHostWindow::FinishMeasurement()
{
    KillTimer(m_hwnd, 19);
    m_measureThread.join();
    const auto job = std::move(m_measurement);
    // A profile switch while measuring leaves the new profile untouched.
    if (job->profile != m_pSettings->displayProfile)
    {
        InvalidateRect(m_hwnd, nullptr, FALSE);
        return;
    }
    if (!job->result.ok)
    {
        ShowToast(Tr(L"Measurement failed."));
        return;
    }
    EndEdit();
    ApplyMeasuredQuality(*m_pSettings, job->result.upgrades);
    m_pDraggingSlider = nullptr;
    m_keyboardIndex = -1;
    m_hitRegions.clear();
    InitPages();
    Changed();
    // Name the preset when the result equals one, so an unchanged header
    // label still shows that the measurement happened.
    wchar_t summary[256] = {};
    const int same = MeasuredPresetMatch(job->result.upgrades);
    if (same >= 0)
        swprintf_s(summary,
                   Tr(L"Measured: same as %s (%.1f of %.1f ms)").c_str(),
                   Tr(QualityPresetNames[same]).c_str(),
                   job->result.milliseconds,
                   job->result.budget);
    else
        swprintf_s(summary,
                   Tr(L"Measured: %s (%.1f of %.1f ms)").c_str(),
                   DescribeMeasuredQuality(job->result.upgrades).c_str(),
                   job->result.milliseconds,
                   job->result.budget);
    ShowToast(summary);
}

void Direct2DHostWindow::ResetAll()
{
    EndEdit();
    const auto alive = m_alive;
    if (!m_editing.empty())
    {
        const int answer = MessageBoxW(
            m_hwnd,
            ProfilePage::Fill(Tr(L"Reset all settings of the profile \"%s\" to neutral values?"), m_editing).c_str(),
            Tr(L"Reset All").c_str(),
            MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2);
        if (!*alive || answer != IDYES)
            return;
        // As when the profile was created: neutral video settings, the display's from Main.
        ContentProfiles::Profile neutral;
        neutral.overrides = ContentProfiles::Neutral(m_base);
        *m_pSettings = ContentProfiles::Apply(m_base, neutral);
        m_pDraggingSlider = nullptr;
        m_keyboardIndex = -1;
        m_hitRegions.clear();
        InitPages();
        Changed();
        ShowToast(Tr(L"The profile has neutral settings again."));
        return;
    }
    const int answer =
        MessageBoxW(m_hwnd,
                    Tr(L"Reset all settings for this display to their defaults? Theme and language stay.").c_str(),
                    Tr(L"Reset All").c_str(),
                    MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2);
    if (!*alive || answer != IDYES)
        return;
    PlaceboSettings defaults;
    wcscpy_s(defaults.displayProfile, m_base.displayProfile);
    *m_pSettings = defaults;
    m_pDraggingSlider = nullptr;
    m_keyboardIndex = -1;
    m_hitRegions.clear();
    InitPages();
    Changed();
    ShowToast(Tr(L"All settings reset to defaults."));
}

void Direct2DHostWindow::ShowToast(const std::wstring& text)
{
    m_toast = text;
    SetTimer(m_hwnd, 20, 4000, nullptr);
    InvalidateRect(m_hwnd, nullptr, FALSE);
}

void Direct2DHostWindow::DrawToast(D2D1_SIZE_F size)
{
    if (m_toast.empty())
        return;
    ComPtr<IDWriteTextLayout> layout;
    DWRITE_TEXT_METRICS metrics = {};
    const float maxWidth = std::max(120.f, size.width - 48.f);
    if (FAILED(m_pDWriteFactory->CreateTextLayout(
            m_toast.c_str(), UINT32(m_toast.size()), m_fmtNav.Get(), maxWidth - 32, 200, layout.GetAddressOf())) ||
        FAILED(layout->GetMetrics(&metrics)))
        return;
    const float w = std::ceil(metrics.width) + 32, h = std::ceil(metrics.height) + 20;
    const auto box = D2D1::RectF((size.width - w) / 2, size.height - h - 20, (size.width + w) / 2, size.height - 20);
    m_pRenderTarget->FillRoundedRectangle(D2D1::RoundedRect(box, 8, 8), m_brushBgCardHeader.Get());
    m_pRenderTarget->DrawRoundedRectangle(D2D1::RoundedRect(box, 8, 8), m_brushAccent.Get(), .7f);
    m_pRenderTarget->DrawTextLayout(D2D1::Point2F(box.left + 16, box.top + 10), layout.Get(), m_brushTextMain.Get());
}

// Asks before a profile is deleted: the menu dims and a card in the theme's
// colours offers Delete and Cancel.
void Direct2DHostWindow::DrawDeleteDialog(D2D1_SIZE_F size)
{
    if (m_deleteTab.empty())
    {
        m_dialogBox = m_dialogConfirm = m_dialogCancel = {};
        return;
    }
    ComPtr<ID2D1SolidColorBrush> shade, danger;
    if (FAILED(m_pRenderTarget->CreateSolidColorBrush(D2D1::ColorF(0, .55f), shade.GetAddressOf())) ||
        FAILED(m_pRenderTarget->CreateSolidColorBrush(D2D1::ColorF(0xE5484D), danger.GetAddressOf())))
        return;
    m_pRenderTarget->FillRectangle(D2D1::RectF(0, 0, size.width, size.height), shade.Get());

    const float w = std::min(380.f, size.width - 32.f), h = 158.f;
    m_dialogBox = D2D1::RectF((size.width - w) / 2, (size.height - h) / 2, (size.width + w) / 2, (size.height + h) / 2);
    m_pRenderTarget->FillRoundedRectangle(D2D1::RoundedRect(m_dialogBox, 10, 10), m_brushBgCardHeader.Get());
    m_pRenderTarget->DrawRoundedRectangle(D2D1::RoundedRect(m_dialogBox, 10, 10), m_brushBorderCard.Get(), 1);

    const auto title = Tr(L"Delete profile?");
    m_pRenderTarget->DrawText(
        title.c_str(),
        UINT32(title.size()),
        m_fmtCardTitle.Get(),
        D2D1::RectF(m_dialogBox.left + 22, m_dialogBox.top + 18, m_dialogBox.right - 22, m_dialogBox.top + 44),
        m_brushTextMain.Get());
    auto body = Tr(L"\"%s\" and its settings will be removed.");
    if (const auto at = body.find(L"%s"); at != std::wstring::npos)
        body.replace(at, 2, m_deleteTab);
    m_pRenderTarget->DrawText(
        body.c_str(),
        UINT32(body.size()),
        m_fmtDesc.Get(),
        D2D1::RectF(m_dialogBox.left + 22, m_dialogBox.top + 52, m_dialogBox.right - 22, m_dialogBox.bottom - 56),
        m_brushTextMuted.Get());

    m_dialogConfirm =
        D2D1::RectF(m_dialogBox.right - 122, m_dialogBox.bottom - 50, m_dialogBox.right - 22, m_dialogBox.bottom - 18);
    m_dialogCancel =
        D2D1::RectF(m_dialogConfirm.left - 110, m_dialogConfirm.top, m_dialogConfirm.left - 10, m_dialogConfirm.bottom);
    const auto over = [&](const D2D1_RECT_F& r)
    {
        return m_dialogMouse.x >= r.left && m_dialogMouse.x <= r.right && m_dialogMouse.y >= r.top &&
               m_dialogMouse.y <= r.bottom;
    };
    const auto button = [&](const D2D1_RECT_F& r, const std::wstring& text, bool destructive)
    {
        const auto rounded = D2D1::RoundedRect(r, 6, 6);
        if (destructive)
        {
            danger->SetOpacity(over(r) ? 1.f : .85f);
            m_pRenderTarget->FillRoundedRectangle(rounded, danger.Get());
        }
        else
        {
            m_pRenderTarget->FillRoundedRectangle(rounded, m_brushFieldBg.Get());
            if (over(r))
                m_pRenderTarget->FillRoundedRectangle(rounded, m_brushHoverBg.Get());
        }
        const auto paragraph = m_fmtChoice->GetParagraphAlignment();
        m_fmtChoice->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        m_fmtChoice->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        m_pRenderTarget->DrawText(text.c_str(), UINT32(text.size()), m_fmtChoice.Get(), r, m_brushTextMain.Get());
        m_fmtChoice->SetParagraphAlignment(paragraph);
        m_fmtChoice->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
    };
    button(m_dialogCancel, Tr(L"Cancel"), false);
    button(m_dialogConfirm, Tr(L"Delete"), true);
}

void Direct2DHostWindow::CloseDeleteDialog(bool confirm)
{
    const auto name = m_deleteTab;
    m_deleteTab.clear();
    if (confirm && !name.empty())
        ProfilePage::Delete(name);
    // The tabs may move; drop highlights and ignore a following double-click.
    m_hoverRect = m_previousHoverRect = m_pressRect = {};
    m_hoverTab = -1;
    m_profileCreated = GetTickCount64();
    m_dialogMouse = {-1, -1};
    InvalidateRect(m_hwnd, nullptr, FALSE);
}

// The profile the menu edits; empty for Main or a profile that is gone.
std::wstring Direct2DHostWindow::EditTarget() const
{
    if (m_selection.empty() || !_wcsicmp(m_selection.c_str(), ContentProfiles::DefaultName))
        return {};
    const auto profiles = ContentProfiles::Load();
    const auto* found = ContentProfiles::Find(profiles, m_selection);
    return found ? found->name : std::wstring();
}

// Shows the edited profile on top of the normal settings.
void Direct2DHostWindow::LoadEditTarget()
{
    m_editing = EditTarget();
    auto view = m_base;
    if (!m_editing.empty())
    {
        const auto profiles = ContentProfiles::Load();
        if (const auto* found = ContentProfiles::Find(profiles, m_editing))
            view = ContentProfiles::Apply(m_base, *found);
    }
    *m_pSettings = m_accepted = m_applied = view;
    m_pDraggingSlider = nullptr;
    m_keyboardIndex = -1;
    m_hitRegions.clear();
    InitPages();
    if (m_hwnd)
        InvalidateRect(m_hwnd, nullptr, FALSE);
}

// Chooses Main or a profile for the menu; the playing video previews it
// while the menu is open.
void Direct2DHostWindow::SelectProfile(const std::wstring& selection)
{
    EndEdit();
    if (m_pending)
        Preview();
    m_selection = selection;
    ContentProfiles::StartPreview(selection);
    m_previewing = true;
    LoadEditTarget();
    if (m_preview)
        m_preview(m_base);
}

void Direct2DHostWindow::SelectProfileMenu(const D2D1_RECT_F& rect)
{
    EndEdit();
    // Names only, so the list is as narrow as the box.
    const auto profiles = ContentProfiles::Load();
    std::vector<std::wstring> choices = {ContentProfiles::DefaultName};
    ChoicePopup popup;
    popup.labels = {Tr(L"Main")};
    for (const auto& profile : profiles)
    {
        choices.push_back(profile.name);
        popup.labels.push_back(profile.name);
    }
    popup.selected = 0;
    for (size_t i = 1; i < choices.size(); ++i)
        if (!_wcsicmp(choices[i].c_str(), m_selection.c_str()))
            popup.selected = int(i);
    RECT anchor = {
        int(rect.left * Scale()), int(rect.top * Scale()), int(rect.right * Scale()), int(rect.bottom * Scale())};
    MapWindowPoints(m_hwnd, nullptr, reinterpret_cast<POINT*>(&anchor), 2);
    const auto alive = m_alive;
    const int selected = popup.Show(m_hwnd, anchor, Scale());
    if (!*alive || selected < 0)
        return;
    SelectProfile(choices[size_t(selected)]);
}

// After the Profiles page changed profiles: follow a renamed profile, fall
// back to Default for a deleted one, and let the renderer read them again.
void Direct2DHostWindow::SyncProfiles()
{
    if (m_pending)
        Preview();
    if (!ProfilePage::g_renamedFrom.empty() && !_wcsicmp(m_selection.c_str(), ProfilePage::g_renamedFrom.c_str()))
    {
        m_selection = ProfilePage::g_renamedTo;
        if (m_previewing)
            ContentProfiles::StartPreview(m_selection);
    }
    ProfilePage::g_renamedFrom.clear();
    if (_wcsicmp(m_selection.c_str(), ContentProfiles::DefaultName) && EditTarget().empty())
    {
        m_selection = ContentProfiles::DefaultName;
        if (m_previewing)
            ContentProfiles::StartPreview(m_selection);
    }
    if (EditTarget() != m_editing)
        LoadEditTarget();
    if (m_preview)
        m_preview(m_base);
}

// A reset returns to the built-in value, in Main and in a profile alike.
void Direct2DHostWindow::ResetControl(D2DControl& c)
{
    if (c.reset)
        c.reset();
}

// Carries out what a Profiles page control asked for; true when the settings
// shown were replaced and the change needs no further handling.
bool Direct2DHostWindow::HandleProfileRequests()
{
    if (ProfilePage::g_requestTransfer)
    {
        const bool importing = ProfilePage::g_requestTransfer == 1;
        ProfilePage::g_requestTransfer = 0;
        TransferIni(importing);
        return true;
    }
    if (!ProfilePage::g_notice.empty())
    {
        ShowToast(ProfilePage::g_notice);
        ProfilePage::g_notice.clear();
    }
    if (!ProfilePage::g_requestDisplay.empty())
    {
        const auto id = ProfilePage::g_requestDisplay;
        ProfilePage::g_requestDisplay.clear();
        if (id != m_base.displayProfile)
        {
            if (m_pending)
                Preview();
            if (SUCCEEDED(EnsureDisplayProfiles(DisplayProfiles::Connected(), LoadSettings())))
            {
                m_devices = DisplayProfiles::All();
                AdoptDisplayProfile(id);
            }
            else
                m_error = L"Could not read display profiles.";
        }
        return true;
    }
    if (ProfilePage::g_selectionRequested)
    {
        ProfilePage::g_selectionRequested = false;
        const auto name = ProfilePage::g_requestSelection;
        // A new profile starts as after a fresh install, except for the display.
        if (std::exchange(ProfilePage::g_selectionCreated, false))
        {
            if (m_pending)
                Preview();
            const auto profiles = ContentProfiles::Load();
            if (const auto* found = ContentProfiles::Find(profiles, name))
            {
                auto created = *found;
                created.overrides = ContentProfiles::Neutral(m_base);
                if (!ContentProfiles::Save(created))
                    m_error = L"Could not save the profile.";
            }
        }
        SelectProfile(name);
        ShowToast(ProfilePage::Fill(Tr(L"The menu now shows \"%s\". Changes on all pages go into the profile."), name));
        return true;
    }
    return false;
}

void Direct2DHostWindow::AdoptDisplayProfile(const std::wstring& id)
{
    if (!DisplayProfiles::ValidId(id))
        return;
    EndEdit();
    m_base = m_saved = LoadSettings(id);
    m_pending = false;
    LoadEditTarget();
}

// Parses an edited number; rejects partial input and values outside the control.
static bool ParseEditNumber(const D2DControl& c, std::wstring number, float& out)
{
    std::replace(number.begin(), number.end(), L',', L'.');
    if (number.empty())
        return false;
    wchar_t* end = nullptr;
    errno = 0;
    const double v = wcstod(number.c_str(), &end);
    if (end == number.c_str() || *end || errno == ERANGE || !std::isfinite(v) || v < c.minVal || v > c.maxVal ||
        (c.kind == ControlKind::SliderInt && std::floor(v) != v))
        return false;
    out = float(v);
    return true;
}

void Direct2DHostWindow::EndEdit(bool accept)
{
    if (m_edit)
    {
        HWND edit = m_edit;
        wchar_t text[256];
        GetWindowTextW(edit, text, 256);
        if (m_renamingDisplay && accept)
        {
            if (SUCCEEDED(DisplayProfiles::Rename(m_pSettings->displayProfile, text)))
                m_devices = DisplayProfiles::All();
            else
                m_error = L"Enter a display name (1 to 80 characters).";
            InvalidateRect(m_hwnd, nullptr, FALSE);
        }
        // Clear the edit state first: committing can rebuild the pages.
        auto control = m_editControl;
        m_edit = nullptr;
        m_editControl = nullptr;
        m_renamingDisplay = false;
        DestroyWindow(edit);
        if (!control)
            return;
        float value = 0;
        if (control->kind == ControlKind::Text)
        {
            if (!accept || (control->getText && control->getText() == text))
                return;
            if (!control->setText || !control->setText(text))
            {
                m_error = control->invalidText.empty() ? L"Invalid text." : control->invalidText;
                InvalidateRect(m_hwnd, nullptr, FALSE);
                return;
            }
            Changed();
        }
        else if (!accept)
        {
            if (m_editAdjusted)
            {
                control->set(m_editOriginal);
                Changed();
            }
        }
        else if (!ParseEditNumber(*control, text, value))
        {
            if (m_editAdjusted)
            {
                control->set(m_editOriginal);
                Changed();
            }
            m_error = L"Enter a number within the supported range.";
            InvalidateRect(m_hwnd, nullptr, FALSE);
        }
        else if (value != control->Value())
        {
            control->set(value);
            Changed();
        }
    }
}

void Direct2DHostWindow::BeginEdit(D2DControl* control, const D2D1_RECT_F& r, bool renameDisplay)
{
    EndEdit();
    m_editControl = control;
    m_renamingDisplay = renameDisplay;
    m_editOriginal = control ? control->Value() : 0;
    m_editAdjusted = false;
    float scale = Scale();
    wchar_t text[64] = {};
    if (control)
    {
        if (control->kind == ControlKind::SliderInt || control->kind == ControlKind::SliderFloat)
            swprintf_s(text, L"%s", NumberText(*control, control->Value()).c_str());
        else
            swprintf_s(text, L"%.9g", double(control->Value()));
    }
    // Numbers are centred in their box; keep them in place while typing.
    const bool number =
        control && (control->kind == ControlKind::SliderInt || control->kind == ControlKind::SliderFloat);
    m_edit = CreateWindowExW(0,
                             L"EDIT",
                             text,
                             WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL | (number ? ES_CENTER : 0),
                             int(r.left * scale),
                             int(r.top * scale),
                             int((r.right - r.left) * scale),
                             int((r.bottom - r.top) * scale),
                             m_hwnd,
                             reinterpret_cast<HMENU>(7001),
                             nullptr,
                             nullptr);
    SendMessageW(m_edit, EM_SETLIMITTEXT, 127, 0);
    if (control && control->kind == ControlKind::Text)
    {
        SendMessageW(m_edit, EM_SETLIMITTEXT, 255, 0);
        SetWindowTextW(m_edit, control->getText ? control->getText().c_str() : L"");
    }
    else if (renameDisplay)
    {
        SendMessageW(m_edit, EM_SETLIMITTEXT, 80, 0);
        for (const auto& device : m_devices)
            if (device.id == m_pSettings->displayProfile)
                SetWindowTextW(m_edit, device.name.c_str());
    }
    else if (!control)
        SetWindowTextW(m_edit, m_searchQuery.c_str());
    if (m_editFont)
        DeleteObject(m_editFont);
    // Text controls and the search box keep the 14 DIP font they are drawn
    // with; DirectWrite draws both as Segoe UI Semibold. GDI turns Segoe UI
    // semibold into bold, so the semibold face is named directly.
    // Numbers are drawn at 13 DIP with grayscale smoothing; GDI regular with
    // grayscale smoothing matches their stroke, ClearType makes them look thinner.
    const bool matchDrawn = (control && control->kind == ControlKind::Text) || (!control && !renameDisplay);
    const std::wstring gdiFace = MenuGdiFont();
    const wchar_t* face = matchDrawn && gdiFace == L"Segoe UI" ? L"Segoe UI Semibold" : gdiFace.c_str();
    m_editFont = CreateFontW(-int((matchDrawn ? 14 : 13) * scale + .5f),
                             0,
                             0,
                             0,
                             matchDrawn ? FW_SEMIBOLD : FW_NORMAL,
                             FALSE,
                             FALSE,
                             FALSE,
                             DEFAULT_CHARSET,
                             0,
                             0,
                             number ? ANTIALIASED_QUALITY : CLEARTYPE_QUALITY,
                             0,
                             face);
    SendMessageW(m_edit, WM_SETFONT, reinterpret_cast<WPARAM>(m_editFont), TRUE);
    if (matchDrawn || number)
        SendMessageW(m_edit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, 0);
    if (number)
    {
        // A one-line edit draws its text at the top. Make it one line high and
        // centre it in the box, where the number is drawn, so it does not jump.
        // GDI sets the glyphs 1 DIP lower than DirectWrite in the same line.
        TEXTMETRICW metrics = {};
        if (HDC dc = GetDC(m_edit))
        {
            const auto old = SelectObject(dc, m_editFont);
            GetTextMetricsW(dc, &metrics);
            SelectObject(dc, old);
            ReleaseDC(m_edit, dc);
        }
        if (metrics.tmHeight > 0)
        {
            const int middle = int((r.top + r.bottom) * .5f * scale + .5f);
            SetWindowPos(m_edit,
                         nullptr,
                         int(r.left * scale),
                         middle - metrics.tmHeight / 2 - int(scale + .5f),
                         int((r.right - r.left) * scale),
                         metrics.tmHeight,
                         SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }
    SetWindowSubclass(m_edit, EditProc, 1, reinterpret_cast<DWORD_PTR>(this));
    SetFocus(m_edit);
    SendMessageW(m_edit, EM_SETSEL, 0, -1);
}

void Direct2DHostWindow::EditChanged()
{
    if (!m_edit)
        return;
    wchar_t text[128];
    GetWindowTextW(m_edit, text, 128);
    if (m_renamingDisplay)
        return;
    if (!m_editControl)
    {
        m_searchQuery = text;
        const auto first = m_searchQuery.find_first_not_of(L" \t\r\n");
        if (first == std::wstring::npos)
            m_searchQuery.clear();
        else
            m_searchQuery = m_searchQuery.substr(first, m_searchQuery.find_last_not_of(L" \t\r\n") - first + 1);
        m_scrollY = 0;
        m_keyboardIndex = -1;
        m_arrowList = nullptr;
        InvalidateRect(m_hwnd, nullptr, FALSE);
        return;
    }
    // Numbers apply on Enter, Tab or leaving the field; partial input such as
    // "10" on the way to "1000" must not reach the renderer.
}

LRESULT CALLBACK Direct2DHostWindow::EditProc(HWND h, UINT msg, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR data)
{
    auto p = reinterpret_cast<Direct2DHostWindow*>(data);
    if (msg == WM_GETDLGCODE)
        return DLGC_WANTALLKEYS;
    // Leaving the field (for example to the host's OK button) commits it.
    if (msg == WM_KILLFOCUS && (p->m_renamingDisplay || p->m_editControl))
    {
        p->EndEdit();
        return 0;
    }
    if (msg == WM_KEYDOWN)
    {
        if (p->m_renamingDisplay && (w == VK_RETURN || w == VK_ESCAPE))
        {
            p->EndEdit(w == VK_RETURN);
            InvalidateRect(p->m_hwnd, nullptr, FALSE);
            SetFocus(p->m_hwnd);
            return 0;
        }
        if (w == VK_ESCAPE && !p->m_editControl)
        {
            p->m_searchQuery.clear();
            p->m_scrollY = 0;
            p->m_searchFocused = false;
            InvalidateRect(p->m_hwnd, nullptr, FALSE);
        }
        if (w == VK_RETURN || w == VK_ESCAPE || w == VK_TAB)
        {
            p->EndEdit(w != VK_ESCAPE);
            SetFocus(p->m_hwnd);
            return 0;
        }
        if (p->m_editControl && p->m_editControl->kind != ControlKind::Text && (w == VK_UP || w == VK_DOWN))
        {
            // Arrow steps preview immediately; Escape still restores the opening value.
            auto c = p->m_editControl;
            wchar_t current[128];
            GetWindowTextW(h, current, 128);
            float v = c->Value();
            ParseEditNumber(*c, current, v);
            v = std::clamp(v + (w == VK_UP ? NumberStep(*c) : -NumberStep(*c)), c->minVal, c->maxVal);
            c->set(v);
            p->m_editAdjusted = true;
            p->Changed();
            wchar_t text[64];
            swprintf_s(text, L"%s", NumberText(*c, c->Value()).c_str());
            SetWindowTextW(h, text);
            SendMessageW(h, EM_SETSEL, 0, -1);
            return 0;
        }
    }
    return DefSubclassProc(h, msg, w, l);
}

void Direct2DHostWindow::OnLButtonDown(float x, float y)
{
    StopNumberRepeat();
    // Any click ends waiting for keys; a click on the same field only ends it.
    const int capturing = m_shortcutCapture;
    StopShortcutCapture();
    const auto alive = m_alive;
    EndEdit();
    SetFocus(m_hwnd);
    // The delete dialog takes every click; outside it counts as Cancel.
    if (!m_deleteTab.empty())
    {
        const auto inside = [&](const D2D1_RECT_F& r)
        { return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom; };
        if (inside(m_dialogConfirm))
            CloseDeleteDialog(true);
        else if (inside(m_dialogCancel) || !inside(m_dialogBox))
            CloseDeleteDialog(false);
        return;
    }
    if (g_menuShowSidebar && x < IconRailWidth)
    {
        const int page = RailPageAt(x, y);
        if (page >= 0)
        {
            SelectPage(page);
            InvalidateRect(m_hwnd, nullptr, FALSE);
        }
        return;
    }
    for (const auto& h : m_hitRegions)
        if (h.type == HitRegion::Scrollbar && x >= h.rect.left && x <= h.rect.right && y >= h.rect.top &&
            y <= h.rect.bottom)
        {
            m_scrollDrag = h.pageIndex;
            m_scrollTrack = h.rect;
            m_scrollThumb = h.trackRect;
            m_scrollGrab = y >= h.trackRect.top && y <= h.trackRect.bottom ? y - h.trackRect.top
                                                                           : (h.trackRect.bottom - h.trackRect.top) / 2;
            SetCapture(m_hwnd);
            OnMouseMove(x, y, MK_LBUTTON);
            return;
        }
    // Copy the region: popup/file dialogs can cause paint and rebuild the list.
    for (const auto region : m_hitRegions)
    {
        const auto& h = region;
        if (x < h.rect.left || x > h.rect.right || y < h.rect.top || y > h.rect.bottom)
            continue;
        if (h.type == HitRegion::StepAtLimit)
            return;
        // Search and text tabs provide their own feedback instead of a button frame.
        m_pressRect = h.type == HitRegion::SearchBox || h.type == HitRegion::TabClose ||
                              (h.type == HitRegion::CardTab || h.type == HitRegion::SettingHelp)
                          ? D2D1_RECT_F{}
                          : h.rect;
        m_pressSlider = h.type == HitRegion::Slider;
        if (m_pressSlider && h.pControl)
        {
            const float center = h.trackRect.left + SliderFraction(*h.pControl, h.pControl->Value()) *
                                                        (h.trackRect.right - h.trackRect.left);
            const float middle = (h.trackRect.top + h.trackRect.bottom) / 2;
            m_pressRect = D2D1::RectF(center - 9, middle - 9, center + 9, middle + 9);
        }
        m_pressedAt = GetTickCount64();
        SetTimer(m_hwnd, 17, AnimationTick, nullptr);
        if (h.type == HitRegion::PageSelect)
        {
            ChoicePopup popup;
            popup.selected = m_activePage;
            for (const auto& page : m_pages)
                popup.labels.push_back(Tr(page.title));
            RECT anchor = {int(h.rect.left * Scale()),
                           int(h.rect.top * Scale()),
                           int(h.rect.right * Scale()),
                           int(h.rect.bottom * Scale())};
            MapWindowPoints(m_hwnd, nullptr, reinterpret_cast<POINT*>(&anchor), 2);
            const int selected = popup.Show(m_hwnd, anchor, Scale());
            if (*alive && selected >= 0 && selected < int(m_pages.size()))
            {
                SelectPage(selected);
                InvalidateRect(m_hwnd, nullptr, FALSE);
            }
            return;
        }
        else if (h.type == HitRegion::WikiLink)
        {
            std::wstring url;
            if (m_searchQuery.empty() && m_activePage >= 0 && m_activePage < int(m_pages.size()))
            {
                const auto& page = m_pages[m_activePage];
                const auto tabs = CardTabs(page);
                const std::wstring_view tab = m_activeCard >= 0 && m_activeCard < int(tabs.size())
                                                  ? std::wstring_view(tabs[m_activeCard])
                                                  : std::wstring_view();
                url = WikiLinkFor(page.name, tab, g_customRole);
            }
            else
                url = WikiLinkFor({}, {}, g_customRole);
            if (reinterpret_cast<INT_PTR>(
                    ShellExecuteW(m_hwnd, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) <= 32)
                ShowToast(Tr(L"Could not open the wiki."));
            return;
        }
        else if (h.type == HitRegion::ChoiceTab && h.pControl)
        {
            if (int(h.pControl->Value()) != h.pageIndex)
            {
                h.pControl->set(float(h.pageIndex));
                Changed();
            }
            InvalidateRect(m_hwnd, nullptr, FALSE);
            return;
        }
        else if (h.type == HitRegion::TabClose)
        {
            // Opens the dialog that asks before deleting.
            const auto tabs = CardTabs(m_pages[size_t(m_activePage)]);
            if (size_t(h.pageIndex) < tabs.size())
            {
                m_deleteTab = tabs[size_t(h.pageIndex)];
                m_hoverRect = m_previousHoverRect = m_pressRect = {};
                m_hoverTab = -1;
                POINT cursor = {};
                GetCursorPos(&cursor);
                ScreenToClient(m_hwnd, &cursor);
                m_dialogMouse = D2D1::Point2F(float(cursor.x) / Scale(), float(cursor.y) / Scale());
            }
            InvalidateRect(m_hwnd, nullptr, FALSE);
            return;
        }
        else if (h.type == HitRegion::CardTab)
        {
            // The "+" tab adds a profile at once and opens its tab.
            if (m_pages[m_activePage].name == L"Profiles")
                if (const auto tabs = CardTabs(m_pages[m_activePage]);
                    size_t(h.pageIndex) < tabs.size() && tabs[size_t(h.pageIndex)] == ProfilePage::NewTab)
                {
                    ProfilePage::Create();
                    HandleProfileRequests();
                    m_profileCreated = GetTickCount64();
                    // The tabs move; drop the highlight left on the old "+" place.
                    m_hoverRect = m_previousHoverRect = m_pressRect = {};
                    m_hoverTab = -1;
                    InvalidateRect(m_hwnd, nullptr, FALSE);
                    return;
                }
            if (m_activeCard != h.pageIndex)
            {
                m_previousCard = m_activeCard;
                m_activeCard = h.pageIndex;
                ContentTransition();
            }
            m_scrollY = 0;
            InvalidateRect(m_hwnd, nullptr, FALSE);
            return;
        }
        else if (h.type == HitRegion::SearchBox)
        {
            m_searchFocused = true;
            BeginEdit(nullptr, SearchEditRect(m_searchBox));
        }
        else if (h.type == HitRegion::SearchClearBtn)
        {
            m_searchQuery.clear();
            m_scrollY = 0;
            m_searchFocused = true;
            BeginEdit(nullptr, SearchEditRect(m_searchBox));
        }
        else if (h.type == HitRegion::ShaderToggle)
        {
            auto& shader = m_pSettings->userShaders.shaders[h.pageIndex];
            if (ShaderCatalog[h.pageIndex].usable)
                shader.enabled = !shader.enabled;
            Changed();
        }
        else if (h.type == HitRegion::ShaderItem)
        {
            m_selectedShader = h.pageIndex;
            InvalidateRect(m_hwnd, nullptr, FALSE);
        }
        else if (h.type == HitRegion::ResetBtn)
        {
            // Every key at once: ask first.
            if (m_pages[m_activePage].name == L"Shortcuts" &&
                MessageBoxW(m_hwnd,
                            Tr(L"Remove all shortcuts? Ctrl+J stays for the statistics.").c_str(),
                            Tr(L"Reset Shortcuts").c_str(),
                            MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES)
                return;
            if (!*alive)
                return;
            const bool shaders = m_pages[m_activePage].name == L"Shaders";
            for (auto& card : m_pages[m_activePage].cards)
            {
                if (shaders && card.title != ShaderCatalog[m_selectedShader].label)
                    continue;
                for (auto& c : card.controls)
                    // The chain order belongs to all shaders, not the selected one.
                    if (c.reset && !(shaders && c.id == L"Chain Position"))
                        ResetControl(c);
            }
            Changed();
        }
        else if (h.type == HitRegion::RenameDisplay)
        {
            auto rect = m_displayRect;
            rect.left += 10;
            rect.right -= 10;
            rect.top += 6;
            rect.bottom -= 5;
            BeginEdit(nullptr, rect, true);
            return;
        }
        else if (h.type == HitRegion::DisplayProfile)
        {
            const auto rect = h.rect;
            SelectDisplayProfile(rect);
            return;
        }
        else if (h.type == HitRegion::ResetAllBtn)
        {
            ResetAll();
            return;
        }
        else if (h.type == HitRegion::QualityPresetBtn)
        {
            const auto rect = h.rect;
            SelectQualityPreset(rect);
            return;
        }
        else if (h.type == HitRegion::ProfileSelectBtn)
        {
            const auto rect = h.rect;
            SelectProfileMenu(rect);
            return;
        }
        else if (h.type == HitRegion::ApplyBtn)
        {
            const auto hr = SaveSettings(m_base);
            m_error = SUCCEEDED(hr) ? L"Settings saved." : L"Could not save settings.";
            if (SUCCEEDED(hr))
            {
                m_saved = m_base;
                CountUnsaved();
            }
        }
        else if (h.type == HitRegion::SettingHelp)
            return;
        else if (h.pControl)
        {
            auto c = h.pControl;
            m_searchFocused = false;
            if (h.type == HitRegion::Toggle)
            {
                c->set(c->Value() ? 0 : 1);
                Changed();
            }
            else if (h.type == HitRegion::ResetValue)
            {
                ResetControl(*c);
                Changed();
            }
            else if (h.type == HitRegion::Increment || h.type == HitRegion::Decrement)
            {
                const int direction = h.type == HitRegion::Increment ? 1 : -1;
                const float value = AdjustedNumber(*c, direction);
                if (value != c->Value())
                {
                    m_stepControl = c;
                    m_stepDirection = direction;
                    m_stepStarted = GetTickCount64();
                    SetCapture(m_hwnd);
                    SetTimer(m_hwnd, 18, 350, nullptr);
                    c->set(value);
                    Changed();
                }
            }
            else if (h.type == HitRegion::Number && c->kind == ControlKind::Text)
            {
                // Edit exactly where the drawn text sits, so it does not jump.
                auto r = h.rect;
                r.left += 8;
                r.right -= 6;
                r.top += 4;
                r.bottom -= 4;
                BeginEdit(c, r);
            }
            else if (h.type == HitRegion::ShortcutClear)
            {
                if (c->shortcut >= Shortcuts::ProfileBase)
                {
                    Shortcuts::AssignProfile(Shortcuts::ProfileName(c->shortcut), 0);
                    ++ShortcutsPage::g_version; // counts in the groups
                }
                else if (c->shortcut >= Shortcuts::Count)
                {
                    const size_t leaf = size_t(c->shortcut - Shortcuts::Count);
                    if (leaf < ShortcutsPage::g_leaves.size())
                        Shortcuts::AssignTarget(ShortcutsPage::g_leaves[leaf], 0);
                    ++ShortcutsPage::g_version; // counts in the groups
                }
                else
                    Shortcuts::Assign(Shortcuts::Action(c->shortcut), 0);
                InvalidateRect(m_hwnd, nullptr, FALSE);
            }
            else if (h.type == HitRegion::Shortcut)
            {
                if (capturing != c->shortcut)
                    StartShortcutCapture(c->shortcut);
            }
            else if (h.type == HitRegion::Number)
            {
                auto rect = h.rect;
                rect.left += 4;
                rect.right -= 4;
                rect.top += 4;
                rect.bottom -= 4;
                BeginEdit(c, rect);
            }
            else if (h.type == HitRegion::Slider)
            {
                m_pDraggingSlider = c;
                m_draggingTrackRect = h.trackRect;
                SetCapture(m_hwnd);
                OnMouseMove(x, y, MK_LBUTTON);
            }
            else if (h.type == HitRegion::Action)
            {
                if (c->action)
                    c->action(m_hwnd);
                if (!*alive)
                    return;
                Changed();
            }
            else if (h.type == HitRegion::DropdownHeader)
            {
                ChoicePopup popup;
                auto choices = c->choices;
                std::erase_if(choices, [](const ChoiceItem& item) { return !item.listed; });
                for (size_t i = 0; i < choices.size(); ++i)
                {
                    popup.labels.push_back(choices[i].label);
                    if (int(c->Value()) == choices[i].value)
                        popup.selected = int(i);
                }
                RECT anchor = {int(h.rect.left * Scale()),
                               int(h.rect.top * Scale()),
                               int(h.rect.right * Scale()),
                               int(h.rect.bottom * Scale())};
                MapWindowPoints(m_hwnd, nullptr, reinterpret_cast<POINT*>(&anchor), 2);
                // A click marks the list: Up and Down switch it at once, open or closed.
                // A change can rebuild the menu, so use the mark, not the old control.
                m_arrowList = c;
                const float opening = c->Value();
                const auto apply = [&](float value)
                {
                    if (!*alive || !m_arrowList || m_arrowList->Value() == value)
                        return;
                    m_arrowList->set(value);
                    Changed();
                    InvalidateRect(m_hwnd, nullptr, FALSE);
                };
                popup.keys = [&](int index)
                {
                    apply(float(choices[size_t(index)].value));
                    const int now = *alive && m_arrowList ? int(m_arrowList->Value()) : -1;
                    const auto entry = std::ranges::find(choices, now, &ChoiceItem::value);
                    return entry == choices.end() ? -1 : int(entry - choices.begin());
                };
                const int selected = popup.Show(m_hwnd, anchor, Scale());
                if (!*alive)
                    return;
                if (selected >= 0)
                    apply(float(choices[size_t(selected)].value));
                else if (popup.escaped)
                    apply(opening);
                if (popup.clickedAway)
                {
                    m_arrowList = nullptr;
                    m_keyboardIndex = -1;
                }
            }
        }
        InvalidateRect(m_hwnd, nullptr, FALSE);
        return;
    }
    m_searchFocused = false;
}

void Direct2DHostWindow::OnMouseMove(float x, float y, WPARAM flags)
{
    TRACKMOUSEEVENT tracking = {sizeof(tracking), TME_LEAVE, m_hwnd, 0};
    TrackMouseEvent(&tracking);
    if (!m_deleteTab.empty())
    {
        m_dialogMouse = D2D1::Point2F(x, y);
        InvalidateRect(m_hwnd, nullptr, FALSE);
        return;
    }
    const int hovered = RailPageAt(x, y);
    int tab = -1;
    bool slider = false;
    D2D1_RECT_F interactive = {};
    for (const auto& hit : m_hitRegions)
        if (x >= hit.rect.left && x <= hit.rect.right && y >= hit.rect.top && y <= hit.rect.bottom &&
            hit.type != HitRegion::Scrollbar && hit.type != HitRegion::SearchBox && hit.type != HitRegion::TabClose)
        {
            if (hit.type == HitRegion::CardTab)
                tab = hit.pageIndex;
            interactive = hit.type == HitRegion::CardTab ? D2D1_RECT_F{} : hit.rect;
            // A shader's switch belongs to its row: the row stays marked.
            if (hit.type == HitRegion::ShaderToggle)
                for (const auto& row : m_hitRegions)
                    if (row.type == HitRegion::ShaderItem && row.pageIndex == hit.pageIndex)
                        interactive = row.rect;
            if (hit.type == HitRegion::Slider && hit.pControl)
            {
                const float center = hit.trackRect.left + SliderFraction(*hit.pControl, hit.pControl->Value()) *
                                                              (hit.trackRect.right - hit.trackRect.left);
                const float middle = (hit.trackRect.top + hit.trackRect.bottom) / 2;
                if (std::abs(x - center) <= 12.f && std::abs(y - middle) <= 12.f)
                {
                    interactive = D2D1::RectF(center - 9, middle - 9, center + 9, middle + 9);
                    slider = true;
                }
                else
                    interactive = {};
            }
            break;
        }
    Hover(hovered, tab, interactive, slider);

    if (m_scrollDrag && (flags & MK_LBUTTON))
    {
        float thumb = m_scrollThumb.bottom - m_scrollThumb.top;
        float travel = m_scrollTrack.bottom - m_scrollTrack.top - thumb;
        float f = travel > 0 ? std::clamp((y - m_scrollTrack.top - m_scrollGrab) / travel, 0.f, 1.f) : 0;
        EndEdit();
        if (m_scrollDrag == -2)
            m_shaderOffset = int(std::round(f * std::max(0, ShaderListedCount() - ShaderListRows)));
        else
            m_scrollY = f * m_maxScrollY;
        InvalidateRect(m_hwnd, nullptr, FALSE);
        return;
    }
    if (m_pDraggingSlider && (flags & MK_LBUTTON))
    {
        auto c = m_pDraggingSlider;
        float fraction = std::clamp(
            (x - m_draggingTrackRect.left) / (m_draggingTrackRect.right - m_draggingTrackRect.left), 0.f, 1.f);
        float value = SliderValue(*c, fraction);
        if (c->stepVal > 0)
            value = std::round(value / c->stepVal) * c->stepVal;
        c->set(std::clamp(value, c->minVal, c->maxVal));
        Changed();
    }
}

void Direct2DHostWindow::OnLButtonUp(float x, float y)
{
    if (m_stepControl)
    {
        StopNumberRepeat();
        if (GetCapture() == m_hwnd)
            ReleaseCapture();
    }
    if (m_scrollDrag)
    {
        m_scrollDrag = 0;
        ReleaseCapture();
    }
    if (m_pDraggingSlider)
    {
        m_pDraggingSlider = nullptr;
        ReleaseCapture();
        InvalidateRect(m_hwnd, nullptr, FALSE);
    }
}

void Direct2DHostWindow::OnMouseWheel(short delta, float x, float y)
{
    if (!m_deleteTab.empty())
        return;
    if (m_shaderList.right > m_shaderList.left && x >= m_shaderList.left && x <= m_shaderList.right &&
        y >= m_shaderList.top && y <= m_shaderList.bottom)
    {
        m_shaderOffset =
            std::clamp(m_shaderOffset - int(delta / 120) * 3, 0, std::max(0, ShaderListedCount() - ShaderListRows));
        InvalidateRect(m_hwnd, nullptr, FALSE);
        return;
    }
    EndEdit();
    m_scrollY = std::clamp(m_scrollY - static_cast<float>(delta) * 0.45f, 0.0f, m_maxScrollY);
    RehoverAfterScroll();
}

// The hover highlight is kept in window coordinates. After the content moved,
// draw it at the new scroll position and highlight what is now under the
// mouse, instead of leaving the old highlight where the control used to be.
void Direct2DHostWindow::RehoverAfterScroll()
{
    m_hoverRect = m_previousHoverRect = m_pressRect = {};
    m_hoverTab = -1;
    InvalidateRect(m_hwnd, nullptr, FALSE);
    UpdateWindow(m_hwnd); // rebuilds the hit regions
    POINT cursor = {};
    RECT client = {};
    if (GetCursorPos(&cursor) && ScreenToClient(m_hwnd, &cursor) && GetClientRect(m_hwnd, &client) &&
        PtInRect(&client, cursor))
        OnMouseMove(float(cursor.x) / Scale(), float(cursor.y) / Scale(), 0);
}

void Direct2DHostWindow::OnChar(wchar_t ch)
{
    if (!m_searchFocused)
        return;
    if (ch == VK_BACK)
    {
        if (!m_searchQuery.empty())
            m_searchQuery.pop_back();
    }
    else if (ch >= 32)
    {
        m_searchQuery.push_back(ch);
    }
    m_scrollY = 0;
    InvalidateRect(m_hwnd, nullptr, FALSE);
}

// While a key field waits, key presses for this window are taken before the
// player's accelerators (Ctrl+O would open a file) and reach OnShortcutKey.
LRESULT CALLBACK Direct2DHostWindow::CaptureProc(int code, WPARAM w, LPARAM l)
{
    auto& message = *reinterpret_cast<MSG*>(l);
    if (code >= 0 && w == PM_REMOVE && s_captureWindow &&
        (message.message == WM_KEYDOWN || message.message == WM_SYSKEYDOWN) &&
        GetAncestor(message.hwnd, GA_ROOT) == GetAncestor(s_captureWindow, GA_ROOT))
    {
        const LPARAM modifiers = ((GetKeyState(VK_CONTROL) & 0x8000) ? 1 : 0) |
                                 ((GetKeyState(VK_MENU) & 0x8000) ? 2 : 0) | ((GetKeyState(VK_SHIFT) & 0x8000) ? 4 : 0);
        PostMessageW(s_captureWindow, CaptureKeyMessage, message.wParam, modifiers);
        message.message = WM_NULL;
        message.wParam = message.lParam = 0;
    }
    return CallNextHookEx(nullptr, code, w, l);
}

void Direct2DHostWindow::StartShortcutCapture(int action)
{
    StopShortcutCapture();
    if (action < 0 ||
        (action >= Shortcuts::Count + int(ShortcutsPage::g_leaves.size()) && Shortcuts::ProfileName(action).empty()))
        return;
    HMODULE module = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&CaptureProc),
                       &module);
    m_captureHook = SetWindowsHookExW(WH_GETMESSAGE, CaptureProc, module, GetCurrentThreadId());
    if (!m_captureHook)
        return;
    s_captureWindow = m_hwnd;
    m_shortcutCapture = action;
    InvalidateRect(m_hwnd, nullptr, FALSE);
}

LRESULT CALLBACK Direct2DHostWindow::ProfileKeyProc(int code, WPARAM w, LPARAM l)
{
    auto& message = *reinterpret_cast<MSG*>(l);
    // Up and Down belong to the marked list, wherever the keyboard is in this
    // window: a click does not take it from the host's buttons.
    if (code >= 0 && w == PM_REMOVE && s_profileWindow && !s_captureWindow && message.message == WM_KEYDOWN &&
        (message.wParam == VK_UP || message.wParam == VK_DOWN) &&
        GetAncestor(message.hwnd, GA_ROOT) == GetAncestor(s_profileWindow, GA_ROOT))
    {
        const auto* menu = reinterpret_cast<Direct2DHostWindow*>(GetWindowLongPtrW(s_profileWindow, GWLP_USERDATA));
        wchar_t kind[16] = {};
        const bool typing = GetClassNameW(GetFocus(), kind, 16) && !_wcsicmp(kind, L"Edit");
        const bool modified = (GetKeyState(VK_CONTROL) | GetKeyState(VK_MENU) | GetKeyState(VK_SHIFT)) & 0x8000;
        if (menu && menu->m_arrowList && menu->m_keyboardIndex >= 0 && !typing && !modified)
        {
            PostMessageW(s_profileWindow, ListKeyMessage, message.wParam, 0);
            message.message = WM_NULL;
            message.wParam = message.lParam = 0;
        }
    }
    if (code >= 0 && w == PM_REMOVE && s_profileWindow && !s_captureWindow &&
        (message.message == WM_KEYDOWN || message.message == WM_SYSKEYDOWN) && !(message.lParam & (1 << 30)) &&
        !Shortcuts::ModifierKey(UINT(message.wParam)) &&
        GetAncestor(message.hwnd, GA_ROOT) == GetAncestor(s_profileWindow, GA_ROOT))
    {
        const bool control = GetKeyState(VK_CONTROL) & 0x8000, alt = GetKeyState(VK_MENU) & 0x8000;
        // Typing in a text field keeps its plain keys.
        wchar_t kind[16] = {};
        const bool typing = !control && !alt && GetClassNameW(GetFocus(), kind, 16) && !_wcsicmp(kind, L"Edit");
        const int shortcut = typing ? -1
                                    : Shortcuts::FindAny(Shortcuts::Combo(
                                          UINT(message.wParam), control, alt, GetKeyState(VK_SHIFT) & 0x8000));
        if (shortcut >= Shortcuts::ProfileBase || shortcut == int(Shortcuts::Action::MainProfile))
        {
            PostMessageW(s_profileWindow, ProfileKeyMessage, WPARAM(shortcut), 0);
            message.message = WM_NULL;
            message.wParam = message.lParam = 0;
        }
    }
    return CallNextHookEx(nullptr, code, w, l);
}

void Direct2DHostWindow::OnProfileKey(int shortcut)
{
    if (shortcut == int(Shortcuts::Action::MainProfile))
    {
        SelectProfile(ContentProfiles::DefaultName);
        return;
    }
    const auto profiles = ContentProfiles::Load();
    const auto* profile = ContentProfiles::Find(profiles, Shortcuts::ProfileName(shortcut));
    if (!profile)
        return;
    SelectProfile(_wcsicmp(m_editing.c_str(), profile->name.c_str()) ? profile->name
                                                                     : std::wstring(ContentProfiles::DefaultName));
}

void Direct2DHostWindow::StopShortcutCapture()
{
    if (m_captureHook)
        UnhookWindowsHookEx(m_captureHook);
    m_captureHook = nullptr;
    if (s_captureWindow == m_hwnd)
        s_captureWindow = nullptr;
    if (m_shortcutCapture >= 0 && m_hwnd)
        InvalidateRect(m_hwnd, nullptr, FALSE);
    m_shortcutCapture = -1;
}

// A key name as Windows shows it in the menu language ("Strg" in German);
// English, and keys without a translation, keep their own name.
static std::wstring KeyText(const std::wstring& name)
{
    const auto id = L"Key name: " + name;
    const auto text = Tr(id);
    return text == id ? name : text;
}

// The name of a fixed action, custom entry or profile, for messages.
static std::wstring ShortcutName(int index)
{
    if (index >= Shortcuts::ProfileBase || index == int(Shortcuts::Action::MainProfile))
        return Tr(L"Profiles") + L" \x203A " +
               (index == int(Shortcuts::Action::MainProfile) ? Tr(L"Main") : Shortcuts::ProfileName(index));
    if (index < Shortcuts::Count)
        return Tr(Shortcuts::Actions[index].name);
    const auto list = Shortcuts::LoadCustom();
    const size_t custom = size_t(index - Shortcuts::Count);
    return custom < list.size() ? ShortcutsPage::CustomLabel(list[custom]) : std::wstring();
}

void Direct2DHostWindow::OnShortcutKey(UINT key, bool control, bool alt, bool shift)
{
    const int action = m_shortcutCapture;
    if (action < 0 || Shortcuts::ModifierKey(key))
        return; // wait for the key that goes with the modifiers
    if (key == VK_ESCAPE && !control && !alt && !shift)
    {
        StopShortcutCapture();
        return;
    }
    const DWORD combo = (key == VK_DELETE || key == VK_BACK) && !control && !alt && !shift
                            ? 0
                            : Shortcuts::Combo(key, control, alt, shift);
    const bool profile = action >= Shortcuts::ProfileBase;
    const size_t leaf = size_t(action - Shortcuts::Count);
    if (profile ? Shortcuts::ProfileName(action).empty()
                : action >= Shortcuts::Count && leaf >= ShortcutsPage::g_leaves.size())
        return;
    const int other = profile                     ? Shortcuts::AssignProfile(Shortcuts::ProfileName(action), combo)
                      : action < Shortcuts::Count ? Shortcuts::Assign(Shortcuts::Action(action), combo)
                                                  : Shortcuts::AssignTarget(ShortcutsPage::g_leaves[leaf], combo);
    if (other < 0)
        ++ShortcutsPage::g_version; // counts in the groups
    if (other < 0 && !combo)
    {
        // Removed: keep waiting, so new keys can follow right away.
        InvalidateRect(m_hwnd, nullptr, FALSE);
        return;
    }
    else if (other >= 0)
    {
        // Keep waiting: another combination can be pressed right away.
        wchar_t text[256];
        swprintf_s(text,
                   Tr(L"%s is already used by \"%s\".").c_str(),
                   Shortcuts::Format(combo, KeyText).c_str(),
                   ShortcutName(other).c_str());
        ShowToast(text);
        return;
    }
    StopShortcutCapture();
}

// Switches the marked list to its previous or next entry without opening it.
void Direct2DHostWindow::StepList(int direction)
{
    auto* c = m_arrowList;
    if (!c->Enabled())
        return;
    auto choices = c->choices;
    std::erase_if(choices, [](const ChoiceItem& item) { return !item.listed; });
    const auto current = std::ranges::find(choices, int(c->Value()), &ChoiceItem::value);
    const int index = current == choices.end() ? -1 : int(current - choices.begin());
    const int next = std::clamp(index + direction, 0, std::max(0, int(choices.size()) - 1));
    if (choices.empty() || next == index)
        return;
    c->set(float(choices[size_t(next)].value));
    Changed();
    InvalidateRect(m_hwnd, nullptr, FALSE);
}

void Direct2DHostWindow::OnKeyDown(WPARAM key)
{
    if (!m_deleteTab.empty())
    {
        if (key == VK_ESCAPE || key == VK_RETURN)
            CloseDeleteDialog(key == VK_RETURN);
        return;
    }
    if (key == 'F' && (GetKeyState(VK_CONTROL) & 0x8000))
    {
        m_searchFocused = true;
        BeginEdit(nullptr, SearchEditRect(m_searchBox));
        return;
    }
    if (key == VK_NEXT || key == VK_PRIOR || key == VK_HOME || key == VK_END)
    {
        EndEdit();
        m_scrollY = key == VK_HOME ? 0
                    : key == VK_END
                        ? m_maxScrollY
                        : std::clamp(m_scrollY + (key == VK_NEXT ? 1 : -1) * m_pRenderTarget->GetSize().height * .8f,
                                     0.f,
                                     m_maxScrollY);
        RehoverAfterScroll();
        return;
    }
    if (key == VK_TAB && !m_hitRegions.empty())
    {
        const int n = int(m_hitRegions.size());
        const bool backwards = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        int next = m_keyboardIndex >= 0 && m_keyboardIndex < n ? m_keyboardIndex : (backwards ? 0 : n - 1);
        m_keyboardIndex = -1;
        for (int i = 0; i < n; ++i)
        {
            next = (next + (backwards ? n - 1 : 1)) % n;
            if (m_hitRegions[next].type != HitRegion::StepAtLimit)
            {
                m_keyboardIndex = next;
                m_arrowList =
                    m_hitRegions[next].type == HitRegion::DropdownHeader ? m_hitRegions[next].pControl : nullptr;
                break;
            }
        }
        InvalidateRect(m_hwnd, nullptr, FALSE);
        return;
    }
    if ((key == VK_UP || key == VK_DOWN) && m_arrowList)
    {
        // Only while its frame is visible, so nothing changes unseen.
        if (m_keyboardIndex >= 0)
            StepList(key == VK_UP ? -1 : 1);
        return;
    }
    if (m_keyboardIndex >= 0 && m_keyboardIndex < int(m_hitRegions.size()))
    {
        const auto h = m_hitRegions[m_keyboardIndex];
        if (key == VK_SPACE || key == VK_RETURN)
        {
            const auto alive = m_alive;
            OnLButtonDown((h.rect.left + h.rect.right) / 2, (h.rect.top + h.rect.bottom) / 2);
            if (*alive)
                OnLButtonUp(0, 0);
            return;
        }
        if ((key == VK_UP || key == VK_DOWN) && h.pControl && h.type != HitRegion::SettingHelp &&
            (h.pControl->kind == ControlKind::SliderInt || h.pControl->kind == ControlKind::SliderFloat))
        {
            auto c = h.pControl;
            c->set(AdjustedNumber(*c, key == VK_UP ? 1 : -1));
            Changed();
            return;
        }
    }
    if (key == VK_ESCAPE)
    {
        if (m_searchFocused)
        {
            m_searchFocused = false;
            m_searchQuery.clear();
            InvalidateRect(m_hwnd, nullptr, FALSE);
        }
    }
}

LRESULT CALLBACK Direct2DHostWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    Direct2DHostWindow* pThis = reinterpret_cast<Direct2DHostWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));

    switch (msg)
    {
    case WM_GETDLGCODE:
        return DLGC_WANTTAB | DLGC_WANTARROWS | DLGC_WANTCHARS;
    case WM_NCCREATE:
    {
        CREATESTRUCTW* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        auto* self = static_cast<Direct2DHostWindow*>(cs->lpCreateParams);
        self->m_hwnd = hwnd;
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(&ProfileKeyProc),
                           &module);
        self->m_profileHook = SetWindowsHookExW(WH_GETMESSAGE, ProfileKeyProc, module, GetCurrentThreadId());
        if (self->m_profileHook)
            s_profileWindow = hwnd;
        return TRUE;
    }
    case WM_APP + 301:
        if (pThis)
            pThis->Preview();
        return 0;
    case WM_DISPLAYCHANGE:
        if (pThis && pThis->m_displayProfiles)
        {
            EnsureDisplayProfiles(DisplayProfiles::Connected(), LoadSettings());
            pThis->m_devices = DisplayProfiles::All();
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_COMMAND:
        if (pThis && LOWORD(wParam) == 7001 && HIWORD(wParam) == EN_CHANGE)
            pThis->EditChanged();
        return 0;
    case WM_CTLCOLOREDIT:
        if (pThis)
        {
            const auto palette = CurrentMenuPalette();
            const bool searchField = !pThis->m_editControl && !pThis->m_renamingDisplay;
            const auto background = MenuColorRef(MenuFieldFill(palette));
            const auto dc = reinterpret_cast<HDC>(wParam);
            SetTextColor(dc, MenuColorRef(searchField ? palette.textMain : SettingTextColor(palette)));
            SetBkColor(dc, background);
            SetDCBrushColor(dc, background);
            return reinterpret_cast<LRESULT>(GetStockObject(DC_BRUSH));
        }
        break;
    case WM_CAPTURECHANGED:
        if (pThis)
        {
            pThis->StopNumberRepeat();
            pThis->m_pDraggingSlider = nullptr;
            pThis->m_scrollDrag = 0;
        }
        return 0;
    case WM_DPICHANGED_AFTERPARENT:
        if (pThis)
        {
            pThis->EndEdit();
            pThis->DiscardDeviceResources();
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        BeginPaint(hwnd, &ps);
        if (pThis)
            pThis->Render();
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_SIZE:
    {
        if (pThis && pThis->m_pRenderTarget)
        {
            RECT rc;
            GetClientRect(hwnd, &rc);
            D2D1_SIZE_U size = D2D1::SizeU(rc.right - rc.left, rc.bottom - rc.top);
            const auto previous = pThis->m_pRenderTarget->GetPixelSize();
            if (!size.width || !size.height || (previous.width == size.width && previous.height == size.height))
                return 0;
            pThis->EndEdit();
            // Layouts measured for the old width are of no further use; while
            // the window is dragged larger they would only pile up.
            pThis->m_layouts.clear();
            if (FAILED(pThis->m_pRenderTarget->Resize(size)))
                pThis->DiscardDeviceResources();
            // Resize discards the back buffer; paint it before the frame can
            // present the newly exposed area with stale or empty contents.
            InvalidateRect(hwnd, nullptr, FALSE);
            UpdateWindow(hwnd);
        }
        return 0;
    }
    case WM_LBUTTONDOWN:
    {
        if (pThis)
        {
            // A click moves the keyboard frame away; using a list marks it again.
            // Drawn right away: a click on an empty place redraws nothing else.
            if (pThis->m_keyboardIndex >= 0)
                InvalidateRect(hwnd, nullptr, FALSE);
            pThis->m_arrowList = nullptr;
            pThis->m_keyboardIndex = -1;
            pThis->OnLButtonDown(float(GET_X_LPARAM(lParam)) / pThis->Scale(),
                                 float(GET_Y_LPARAM(lParam)) / pThis->Scale());
        }
        return 0;
    }
    case WM_LBUTTONDBLCLK:
    {
        if (pThis)
        {
            // A double-click on "+" creates one profile, not two or a rename.
            if (!pThis->m_deleteTab.empty() || GetTickCount64() - pThis->m_profileCreated <= GetDoubleClickTime())
                return 0;
            float x = float(GET_X_LPARAM(lParam)) / pThis->Scale(), y = float(GET_Y_LPARAM(lParam)) / pThis->Scale();
            bool toggled = false;
            for (const auto& h : pThis->m_hitRegions)
                if (h.type == HitRegion::ShaderItem && x >= h.rect.left && x <= h.rect.right && y >= h.rect.top &&
                    y <= h.rect.bottom)
                {
                    auto& shader = pThis->m_pSettings->userShaders.shaders[h.pageIndex];
                    if (ShaderCatalog[h.pageIndex].usable)
                        shader.enabled = !shader.enabled;
                    pThis->Changed();
                    toggled = true;
                    break;
                }
            // A profile tab is renamed in place; its close mark keeps its clicks.
            const auto& active = pThis->m_pages[size_t(pThis->m_activePage)];
            const auto inside = [&](const HitRegion& h)
            { return x >= h.rect.left && x <= h.rect.right && y >= h.rect.top && y <= h.rect.bottom; };
            const bool onClose =
                std::any_of(pThis->m_hitRegions.begin(),
                            pThis->m_hitRegions.end(),
                            [&](const HitRegion& h) { return h.type == HitRegion::TabClose && inside(h); });
            for (const auto& h : pThis->m_hitRegions)
                if (!toggled && !onClose && h.type == HitRegion::CardTab && active.name == L"Profiles" && inside(h))
                {
                    const auto tabs = CardTabs(active);
                    if (size_t(h.pageIndex) < tabs.size() && tabs[size_t(h.pageIndex)] != ProfilePage::NewTab &&
                        tabs[size_t(h.pageIndex)] != ProfilePage::DefaultTab)
                    {
                        // The field takes the label's place inside the tab.
                        pThis->m_tabRename = ProfilePage::RenameControl(tabs[size_t(h.pageIndex)]);
                        pThis->m_hoverRect = pThis->m_previousHoverRect = pThis->m_pressRect = {};
                        pThis->BeginEdit(
                            &pThis->m_tabRename,
                            D2D1::RectF(
                                h.rect.left + 12.f, h.rect.top + 6.f, h.rect.right - 30.f, h.rect.bottom - 6.f));
                        toggled = true;
                    }
                    break;
                }
            // Elsewhere a quick second click is an ordinary click (e.g. the menu button).
            if (!toggled)
                pThis->OnLButtonDown(x, y);
        }
        return 0;
    }
    case WM_TIMER:
        if (pThis && wParam == 18)
        {
            auto control = pThis->m_stepControl;
            if (!control || !control->Enabled() || GetCapture() != hwnd)
            {
                pThis->StopNumberRepeat();
                return 0;
            }
            const auto held = GetTickCount64() - pThis->m_stepStarted;
            const int multiplier = held >= 4500 ? 1000 : held >= 3000 ? 100 : held >= 1500 ? 10 : 1;
            const float value = AdjustedNumber(*control, pThis->m_stepDirection, multiplier);
            if (value == control->Value())
            {
                pThis->StopNumberRepeat();
                ReleaseCapture();
                return 0;
            }
            SetTimer(hwnd, 18, 75, nullptr);
            control->set(value);
            pThis->Changed();
            return 0;
        }
        if (pThis && wParam == 17)
        {
            pThis->Animate();
            return 0;
        }
        if (pThis && wParam == 20)
        {
            KillTimer(hwnd, 20);
            pThis->m_toast.clear();
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (pThis && wParam == 19)
        {
            if (pThis->m_measurement && pThis->m_measurement->done)
                pThis->FinishMeasurement();
            else
                InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        break;
    case WM_MOUSELEAVE:
        if (pThis)
            pThis->Hover(-1);
        return 0;
    case WM_MOUSEMOVE:
    {
        if (pThis)
            pThis->OnMouseMove(
                float(GET_X_LPARAM(lParam)) / pThis->Scale(), float(GET_Y_LPARAM(lParam)) / pThis->Scale(), wParam);
        return 0;
    }
    case WM_LBUTTONUP:
    {
        if (pThis)
            pThis->OnLButtonUp(float(GET_X_LPARAM(lParam)) / pThis->Scale(),
                               float(GET_Y_LPARAM(lParam)) / pThis->Scale());
        return 0;
    }
    case WM_MOUSEWHEEL:
    {
        if (pThis)
        {
            POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            ScreenToClient(hwnd, &pt);
            pThis->OnMouseWheel(
                GET_WHEEL_DELTA_WPARAM(wParam), float(pt.x) / pThis->Scale(), float(pt.y) / pThis->Scale());
        }
        return 0;
    }
    case WM_CHAR:
    {
        if (pThis)
            pThis->OnChar(static_cast<wchar_t>(wParam));
        return 0;
    }
    case WM_KEYDOWN:
    {
        if (pThis)
            pThis->OnKeyDown(wParam);
        return 0;
    }
    case WM_SETFOCUS:
    {
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case Direct2DHostWindow::ListKeyMessage:
        if (pThis)
            pThis->OnKeyDown(wParam);
        return 0;
    case Direct2DHostWindow::ProfileKeyMessage:
        if (pThis)
            pThis->OnProfileKey(int(wParam));
        return 0;
    case Direct2DHostWindow::CaptureKeyMessage:
    {
        if (pThis)
            pThis->OnShortcutKey(UINT(wParam), lParam & 1, lParam & 2, lParam & 4);
        return 0;
    }
    case WM_KILLFOCUS:
    {
        if (pThis)
        {
            pThis->StopShortcutCapture();
            pThis->StopNumberRepeat();
            pThis->m_searchFocused = false;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }
    case WM_ERASEBKGND:
        return 1; // Prevent flicker
    case WM_NCDESTROY:
    {
        if (pThis)
        {
            if (pThis->m_profileHook)
                UnhookWindowsHookEx(pThis->m_profileHook);
            if (Direct2DHostWindow::s_profileWindow == hwnd)
                Direct2DHostWindow::s_profileWindow = nullptr;
            delete pThis;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        }
        return 0;
    }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

HWND Direct2DSettingsHost::Create(HWND parent,
                                  const RECT& bounds,
                                  PlaceboSettings* settings,
                                  bool standalone,
                                  std::function<HRESULT(const PlaceboSettings&)> preview,
                                  bool displayProfiles)
{
    LoadMenuAppearance();
    LoadMenuLanguage();
    HMODULE hInstance = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&Direct2DSettingsHost::Create),
                       &hInstance);

    WNDCLASSEXW wc = {sizeof(wc)};
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = Direct2DHostWindow::WndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = L"FrankyDirect2DSettingsHost";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    RegisterClassExW(&wc);

    int w = bounds.right - bounds.left;
    int h = bounds.bottom - bounds.top;

    Direct2DHostWindow* pHost = new Direct2DHostWindow(nullptr, settings, standalone);

    pHost->m_preview = std::move(preview);
    pHost->m_displayProfiles = displayProfiles;
    if (displayProfiles)
        pHost->m_devices = DisplayProfiles::All();

    DWORD style = WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS | WS_TABSTOP;
    if (standalone)
        style = WS_CHILD | WS_VISIBLE;

    HWND hwnd = CreateWindowExW(
        0, L"FrankyDirect2DSettingsHost", L"", style, bounds.left, bounds.top, w, h, parent, nullptr, hInstance, pHost);

    if (hwnd)
    {
        pHost->m_hwnd = hwnd;
    }

    return hwnd;
}

void Direct2DSettingsHost::Destroy(HWND hwnd)
{
    if (hwnd && IsWindow(hwnd))
    {
        auto instance = reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(hwnd, GWLP_HINSTANCE));
        DestroyWindow(hwnd);
        UnregisterClassW(L"FrankyDirect2DSettingsHost", instance);
    }
}

void Direct2DSettingsHost::Resize(HWND hwnd, const RECT& bounds)
{
    if (hwnd && IsWindow(hwnd))
    {
        SetWindowPos(hwnd,
                     nullptr,
                     bounds.left,
                     bounds.top,
                     bounds.right - bounds.left,
                     bounds.bottom - bounds.top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

void Direct2DSettingsHost::Save(HWND hwnd, PlaceboSettings* outSettings)
{
    if (!hwnd || !outSettings)
        return;
    Direct2DHostWindow* pThis = reinterpret_cast<Direct2DHostWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (pThis)
        *outSettings = pThis->m_base;
}

std::vector<std::pair<std::wstring, std::wstring>> Direct2DSettingsHost::TranslatableTexts()
{
    std::vector<std::pair<std::wstring, std::wstring>> out;
    auto add = [&](const std::wstring& text, const std::wstring& note)
    {
        // Technical names (filter ids such as ewa_lanczos, "auto (lanczos)") and plain numbers stay as they are.
        std::wstring_view name = text;
        if (name.starts_with(L"auto (") && name.ends_with(L')'))
            name = name.substr(6, name.size() - 7);
        const bool technical =
            std::all_of(name.begin(),
                        name.end(),
                        [](wchar_t c) { return iswlower(c) || iswdigit(c) || c == L'_' || c == L'.' || c == L'-'; });
        if (!text.empty() && !technical && std::any_of(text.begin(), text.end(), iswalpha))
            out.emplace_back(text, note);
    };
    PlaceboSettings draft;
    ProfilePage::g_template = true; // no user profiles or folders in the template
    const auto pages = PreviewPages(draft);
    ProfilePage::g_template = false;
    for (const auto& page : pages)
    {
        add(page.name, L"Category");
        add(page.title, L"Category heading");
        add(page.subtitle, L"Category description");
        for (const auto& tab : CardTabs(page))
            add(tab, L"Tab (" + page.name + L")");
        for (const auto& card : page.cards)
        {
            const auto where = page.name + L" > " + card.title;
            add(card.title, L"Section heading (" + page.name + L")");
            add(card.subtitle, L"Section description (" + where + L")");
            for (const auto& c : card.controls)
            {
                add(c.name, L"Setting name (" + where + L")");
                add(c.desc, L"Setting description (" + where + L" > " + c.name + L")");
                add(c.placeholder, L"Input hint (" + where + L" > " + c.name + L")");
                add(c.invalidText, L"Input error (" + where + L" > " + c.name + L")");
                add(c.actionLabel, L"Button (" + where + L" > " + c.name + L")");
                for (const auto& choice : c.choices)
                {
                    add(choice.label, L"Choice (" + where + L" > " + c.name + L")");
                    add(choice.description, L"Choice description (" + where + L" > " + c.name + L")");
                }
            }
        }
    }
    for (const auto* text : MenuTexts)
        add(text,
            std::wstring_view(text).starts_with(L"Key name: ")
                ? L"Keyboard key: translate only the key's name, without \"Key name:\" (German \"Strg\" for Ctrl)"
                : L"Menu text; keep %d and %s placeholders");
    for (size_t i = 0; i < std::size(QualityPresetNames); ++i)
    {
        add(QualityPresetNames[i], L"Quality preset (header)");
        add(QualityPresetDescriptions[i], L"Quality preset description (header)");
    }
    return out;
}
