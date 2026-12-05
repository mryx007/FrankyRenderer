#pragma once
// Menu colour themes. A theme sets the background tones; the accent colour sets
// selection, switches, sliders and hover, all derived from one colour so every
// combination matches. Menu preference only, stored beside the menu settings.
#include <windows.h>
#include <dwmapi.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include "Settings/DisplayProfiles.h"

#pragma comment(lib, "dwmapi.lib") // title bar colours and the Windows accent

struct MenuPalette
{
    UINT32 app, cardHeader, border, textMain, textMuted, textDim, toggleOff, glassTop, glassMid;
    UINT32 accent, accentHover, activeBg, toggleOn, sliderThumb, glassBottom;
    bool light;
    UINT32 sidebar;
};

inline constexpr const wchar_t* MenuThemeNames[] = {L"Indigo", L"Graphite", L"Midnight", L"Ocean", L"Light", L"Night Rose"};
inline constexpr const wchar_t* MenuAccentNames[] = {
    L"Violet", L"Blue", L"Teal", L"Green", L"Orange", L"Pink", L"Windows", L"Theme Accent"};

inline constexpr int NightRoseTheme = 5;
inline constexpr int WindowsMenuAccent = 6, ThemeMenuAccent = 7;
inline constexpr int DefaultMenuTheme = NightRoseTheme, DefaultMenuAccent = ThemeMenuAccent;
inline int g_menuTheme = DefaultMenuTheme, g_menuAccent = DefaultMenuAccent;
// Bumped on every change so open views rebuild their brushes.
inline int g_menuPaletteVersion = 0;

enum class MenuColor { Background, Text, Accent };
inline constexpr UINT32 UseThemeColor = 0xFFFFFFFFu;
inline constexpr const wchar_t* CustomMenuColorKeys[] = {L"BackgroundRGB", L"TextRGB", L"AccentRGB"};
inline std::array<UINT32, std::size(CustomMenuColorKeys)> g_customMenuColors = {UseThemeColor, UseThemeColor, UseThemeColor};

inline UINT32 CustomMenuColor(MenuColor role)
{
    return g_customMenuColors[size_t(role)];
}

inline std::wstring MenuAppearanceKey()
{
    return DisplayProfiles::Root() + L"\\Appearance";
}

inline bool SetCustomMenuColor(MenuColor role, UINT32 color)
{
    const auto index = size_t(role);
    if (g_customMenuColors[index] == color)
        return true;
    if (SettingsStore::Put(MenuAppearanceKey(), CustomMenuColorKeys[index], REG_DWORD, &color, sizeof(color)) !=
        ERROR_SUCCESS)
        return false;
    g_customMenuColors[index] = color;
    ++g_menuPaletteVersion;
    return true;
}

inline bool g_menuShowSidebar = true;

inline void SetMenuShowSidebar(bool show)
{
    const DWORD value = show ? 1 : 0;
    if (SettingsStore::Put(MenuAppearanceKey(), L"ShowSidebar", REG_DWORD, &value, sizeof(value)) == ERROR_SUCCESS)
        g_menuShowSidebar = show;
}

inline void LoadMenuRememberPage();

inline void LoadMenuAppearance()
{
    g_menuTheme = DefaultMenuTheme;
    g_menuAccent = DefaultMenuAccent;
    DWORD value = 0, size = sizeof(value);
    if (SettingsStore::Get(MenuAppearanceKey(), L"Theme", REG_DWORD, &value, &size) == ERROR_SUCCESS &&
        value < std::size(MenuThemeNames))
        g_menuTheme = int(value);
    size = sizeof(value);
    if (SettingsStore::Get(MenuAppearanceKey(), L"Accent", REG_DWORD, &value, &size) == ERROR_SUCCESS &&
        value < std::size(MenuAccentNames))
        g_menuAccent = int(value);
    for (size_t i = 0; i < g_customMenuColors.size(); ++i)
    {
        value = UseThemeColor;
        size = sizeof(value);
        g_customMenuColors[i] =
            SettingsStore::Get(MenuAppearanceKey(), CustomMenuColorKeys[i], REG_DWORD, &value, &size) == ERROR_SUCCESS &&
                    value <= 0xFFFFFFu
                ? value : UseThemeColor;
    }
    value = 1;
    size = sizeof(value);
    g_menuShowSidebar = SettingsStore::Get(MenuAppearanceKey(), L"ShowSidebar", REG_DWORD, &value, &size) !=
                            ERROR_SUCCESS || value != 0;
    LoadMenuRememberPage();
}

// "Remember Last Page": the window opens where it was closed (page, tab and
// scroll position), stored by name so new pages in later versions do not
// shift it.
inline bool g_menuRememberPage = false;

inline void LoadMenuRememberPage()
{
    DWORD value = 0, size = sizeof(value);
    g_menuRememberPage =
        SettingsStore::Get(MenuAppearanceKey(), L"RememberPage", REG_DWORD, &value, &size) == ERROR_SUCCESS &&
        value == 1;
}

inline void SetMenuRememberPage(bool remember)
{
    g_menuRememberPage = remember;
    const DWORD value = remember ? 1 : 0;
    SettingsStore::Put(MenuAppearanceKey(), L"RememberPage", REG_DWORD, &value, sizeof(value));
}

struct MenuPosition
{
    std::wstring page, tab;
    int scroll = 0;
};

inline void SaveMenuPosition(const MenuPosition& at)
{
    SettingsStore::Batch batch;
    const auto key = MenuAppearanceKey();
    SettingsStore::Put(key, L"LastPage", REG_SZ, at.page.c_str(), DWORD((at.page.size() + 1) * sizeof(wchar_t)));
    SettingsStore::Put(key, L"LastTab", REG_SZ, at.tab.c_str(), DWORD((at.tab.size() + 1) * sizeof(wchar_t)));
    const DWORD scroll = DWORD(std::max(0, at.scroll));
    SettingsStore::Put(key, L"LastScroll", REG_DWORD, &scroll, sizeof(scroll));
}

inline MenuPosition LoadMenuPosition()
{
    MenuPosition at;
    const auto key = MenuAppearanceKey();
    auto text = [&](const wchar_t* name)
    {
        wchar_t value[256] = {};
        DWORD size = sizeof(value);
        return SettingsStore::Get(key, name, REG_SZ, value, &size) == ERROR_SUCCESS ? std::wstring(value)
                                                                                    : std::wstring();
    };
    at.page = text(L"LastPage");
    at.tab = text(L"LastTab");
    DWORD scroll = 0, size = sizeof(scroll);
    if (SettingsStore::Get(key, L"LastScroll", REG_DWORD, &scroll, &size) == ERROR_SUCCESS && scroll < 100000)
        at.scroll = int(scroll);
    return at;
}

inline void SetMenuAppearance(int theme, int accent)
{
    if (theme == g_menuTheme && accent == g_menuAccent)
        return;
    g_menuTheme = theme;
    g_menuAccent = accent;
    ++g_menuPaletteVersion;
    const DWORD values[] = {DWORD(theme), DWORD(accent)};
    SettingsStore::Batch batch;
    SettingsStore::Put(MenuAppearanceKey(), L"Theme", REG_DWORD, &values[0], sizeof(DWORD));
    SettingsStore::Put(MenuAppearanceKey(), L"Accent", REG_DWORD, &values[1], sizeof(DWORD));
}

// Linear mix of two 0xRRGGBB colours; t = 0 gives a, t = 1 gives b.
inline UINT32 MixColor(UINT32 a, UINT32 b, float t)
{
    UINT32 out = 0;
    for (int shift : {16, 8, 0})
    {
        const float x = float((a >> shift) & 255), y = float((b >> shift) & 255);
        out |= UINT32(x + (y - x) * t + .5f) << shift;
    }
    return out;
}

inline UINT32 MenuFieldFill(const MenuPalette& palette)
{
    return MixColor(palette.app, palette.light ? 0x000000u : 0xFFFFFFu, palette.light ? .06f : .04f);
}

inline UINT32 WindowsAccent()
{
    DWORD color = 0;
    BOOL opaque = FALSE;
    if (FAILED(DwmGetColorizationColor(&color, &opaque)))
        return 0xB59AFF;
    return color & 0xFFFFFF;
}

inline COLORREF MenuColorRef(UINT32 c)
{
    return RGB((c >> 16) & 255, (c >> 8) & 255, c & 255);
}

inline float MenuLuminance(UINT32 color)
{
    const auto channel = [color](int shift)
    {
        const float s = float((color >> shift) & 255) / 255.f;
        return s <= .04045f ? s / 12.92f : std::pow((s + .055f) / 1.055f, 2.4f);
    };
    return .2126f * channel(16) + .7152f * channel(8) + .0722f * channel(0);
}

// Keep a chosen foreground readable across the two ends of the menu's background range.
inline UINT32 ReadableMenuColor(UINT32 color, UINT32 firstSurface, UINT32 secondSurface, float minimum)
{
    const float a = MenuLuminance(firstSurface), b = MenuLuminance(secondSurface);
    const auto contrast = [&](UINT32 foreground)
    {
        const float ink = MenuLuminance(foreground);
        const auto ratio = [ink](float surface)
        { return (std::max(ink, surface) + .05f) / (std::min(ink, surface) + .05f); };
        return std::min(ratio(a), ratio(b));
    };
    if (contrast(color) >= minimum)
        return color;
    const UINT32 target = contrast(0xFFFFFFu) >= contrast(0x000000u) ? 0xFFFFFFu : 0x000000u;
    for (int step = 1; step < 20; ++step)
    {
        const UINT32 mixed = MixColor(color, target, step / 20.f);
        if (contrast(mixed) >= minimum)
            return mixed;
    }
    return target;
}

inline MenuPalette CurrentMenuPalette()
{
    static constexpr MenuPalette themes[] = {
        // app, header, border, text, muted, dim, toggleOff, glassTop, glassMid
        {0x101321,
         0x2B2E49,
         0x3A405F,
         0xF3F3FF,
         0xC0C5E2,
         0x959EBE,
         0x414B68,
         0x25283F,
         0x171A30},
        {0x111214,
         0x222328,
         0x303238,
         0xF2F3F5,
         0xC2C5CC,
         0x8E929B,
         0x45484F,
         0x25272B,
         0x17181B},
        {0x000000,
         0x17181D,
         0x2A2C33,
         0xF2F3F5,
         0xB9BCC4,
         0x858993,
         0x3A3D45,
         0x15161A,
         0x0A0B0E},
        {0x0E1620,
         0x223446,
         0x2F4A60,
         0xEEF6FF,
         0xB8CADC,
         0x8AA2B8,
         0x3C5468,
         0x1E3040,
         0x122030},
        // Soft light grey cards on a slightly darker window, no pure white.
        {0xEEEFF2,
         0xEBECEF,
         0xD8DADF,
         0x1B1D24,
         0x464B5A,
         0x737A8B,
         0xC3C7D2,
         0xF4F5F9,
         0xE8EAF1,
         0,
         0,
         0,
         0,
         0,
         0,
         true},
        // Night Rose: one continuous dark base with warmer accent colors.
        {0x1B1D2C,
         0x303246,
         0x3B3E54,
         0xF2F3F5,
         0xC4C5D4,
         0x9396AE,
         0x40435A,
         0x25283A,
         0x1B1D2C}};
    static constexpr UINT32 accents[] = {0xB59AFF, 0x79A5D2, 0x4FD1C5, 0x7BD88F, 0xFFAB5C, 0xFF8FC7};
    auto p = themes[std::clamp(g_menuTheme, 0, int(std::size(themes)) - 1)];
    p.cardHeader = MixColor(p.app, p.cardHeader, .25f);
    const auto customBackground = CustomMenuColor(MenuColor::Background);
    const auto customText = CustomMenuColor(MenuColor::Text);
    const auto customAccent = CustomMenuColor(MenuColor::Accent);
    const bool systemAccent = g_menuAccent == WindowsMenuAccent;
    const UINT32 themeAccent = g_menuTheme == NightRoseTheme ? 0xB32F5Cu : 0x79A5D2u;
    UINT32 base = themeAccent;
    if (customAccent != UseThemeColor)
        base = customAccent;
    else if (systemAccent)
        base = WindowsAccent();
    else if (g_menuAccent >= 0 && g_menuAccent < int(std::size(accents)))
        base = accents[g_menuAccent];
    if (customBackground != UseThemeColor)
    {
        p.app = customBackground;
        p.light = MenuLuminance(p.app) > .18f;
        const UINT32 shade = p.light ? 0x000000u : 0xFFFFFFu;
        p.cardHeader = MixColor(p.app, shade, .055f);
        p.border = MixColor(p.app, shade, .20f);
        p.toggleOff = MixColor(p.app, shade, .24f);
        p.glassTop = p.cardHeader;
        p.glassMid = p.app;
    }
    p.sidebar = p.app;
    if (customBackground != UseThemeColor || customText != UseThemeColor)
    {
        const UINT32 ink = customText != UseThemeColor ? customText : (p.light ? 0x1B1D24u : 0xF2F3F5u);
        p.textMain = ReadableMenuColor(ink, p.app, p.cardHeader, 5.f);
        p.textMuted = ReadableMenuColor(MixColor(p.textMain, p.app, .20f), p.app, p.cardHeader, 4.5f);
        p.textDim = ReadableMenuColor(MixColor(p.textMain, p.app, .36f), p.app, p.cardHeader, 3.5f);
    }
    if (customAccent != UseThemeColor || customBackground != UseThemeColor)
    {
        p.accent = ReadableMenuColor(base, p.app, p.cardHeader, 3.5f);
        p.accentHover = MixColor(p.accent, p.textMain, .35f);
        p.activeBg = MixColor(p.app, p.accent, .14f);
        p.toggleOn = p.accent;
        p.sliderThumb = MenuLuminance(p.toggleOn) > .30f ? 0x111214u : 0xFFFFFFu;
        p.glassBottom = MixColor(p.sidebar, p.accent, .08f);
        return p;
    }
    if (p.light)
    {
        // On white the pastel accents need more depth to stay readable.
        p.accent = MixColor(base, 0x000000, .3f);
        p.accentHover = MixColor(base, 0x000000, .45f);
        p.activeBg = MixColor(p.app, base, .12f);
        p.toggleOn = MixColor(base, 0x000000, .25f);
        p.sliderThumb = 0xFFFFFF;
        p.glassBottom = MixColor(p.sidebar, base, .08f);
        return p;
    }
    // Lift dark system accents so text and outlines on them stay readable.
    p.accent = systemAccent ? MixColor(base, 0xFFFFFF, .25f) : base;
    p.accentHover = MixColor(p.accent, 0xFFFFFF, .5f);
    p.activeBg = MixColor(p.app, p.accent, .14f);
    p.toggleOn = MixColor(p.accent, 0x000000, .2f);
    p.sliderThumb = MixColor(p.accent, 0xFFFFFF, .8f);
    p.glassBottom = MixColor(p.sidebar, p.accent, .08f);
    return p;
}

// Title bar of the window that hosts the menu.
inline void ApplyMenuFrameColors(HWND root)
{
    const auto p = CurrentMenuPalette();
    const BOOL dark = !p.light;
    DwmSetWindowAttribute(root, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof(dark));
    const COLORREF caption = MenuColorRef(p.app), text = MenuColorRef(p.textMain), border = MenuColorRef(p.border);
    DwmSetWindowAttribute(root, 35 /* DWMWA_CAPTION_COLOR */, &caption, sizeof(caption));
    DwmSetWindowAttribute(root, 36 /* DWMWA_TEXT_COLOR */, &text, sizeof(text));
    DwmSetWindowAttribute(root, 34 /* DWMWA_BORDER_COLOR */, &border, sizeof(border));
}
