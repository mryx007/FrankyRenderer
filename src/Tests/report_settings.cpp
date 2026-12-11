// Turns a diagnostic report's [Settings] (the settings backup format) into the
// renderer's own settings at PLACEBO_RENDERER_TEST_INI, for report replays
// (Tests/run_tests.py --replay). Written as the settings without a display;
// the renderer's first start copies them into its display's profile, as it
// does when settings from an older version meet a new display.
#include "Settings/SettingsIni.h"
#include <cstdio>
#include <fstream>
#include <sstream>

int wmain(int argc, wchar_t** argv)
{
    if (argc != 2)
    {
        puts("usage: report_settings BACKUP.ini (PLACEBO_RENDERER_TEST_INI names the target)");
        return 2;
    }
    wchar_t target[MAX_PATH] = {};
    if (!GetEnvironmentVariableW(L"PLACEBO_RENDERER_TEST_INI", target, MAX_PATH))
    {
        puts("PLACEBO_RENDERER_TEST_INI is not set; refusing to touch the real settings.");
        return 2;
    }
    std::ifstream in(argv[1], std::ios::binary);
    std::stringstream text;
    text << in.rdbuf();
    try
    {
        auto settings = SettingsIni::Parse(text.str());
        settings.displayProfile[0] = 0;
        const HRESULT hr = SaveSettings(settings);
        if (FAILED(hr))
        {
            printf("Saving the settings failed: %08lX\n", hr);
            return 1;
        }
    }
    catch (const std::exception& e)
    {
        printf("The report's settings could not be read: %s\n", e.what());
        return 1;
    }
    return 0;
}
