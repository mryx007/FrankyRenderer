#include "UI/Direct2DSettingsHost.cpp"
#include "Settings/SettingsLayout.h"
#include <stdexcept>

static void Require(bool ok, const char* text)
{
    if (!ok)
        throw std::runtime_error(text);
}

int wmain()
{
    // Profiles live under APPDATA; the user's own profiles and choice must not
    // reach the test.
    wchar_t temp[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, temp);
    SetEnvironmentVariableW(L"APPDATA",
                            (std::wstring(temp) + L"FrankyModelTest" + std::to_wstring(GetCurrentProcessId())).c_str());
    try
    {
        PlaceboSettings s;
        auto pages = BuildD2DPages(s);
        int controls = 0, parameters = 0;
        for (const auto& info : BuiltinShaderCatalog)
            parameters += info.count;
        Require(pages.size() == 8, "all sections");
        bool analysis = false;
        for (auto& card : pages[0].cards)
            for (auto& c : card.controls)
                if (c.name == L"Image Analysis")
                {
                    Require(!s.imageAnalysis, "analysis starts disabled");
                    c.set(1);
                    Require(s.imageAnalysis, "one toggle enables complete image analysis");
                    c.reset();
                    Require(!s.imageAnalysis, "analysis resets disabled");
                    analysis = true;
                }
        Require(analysis, "single analysis switch exists");
        Require(MatchesFilter(L"HDR Highlights Exposure", L"  exposure HDR "),
                "search ignores case and outer spaces; all words match");
        Require(!MatchesFilter(L"HDR Highlights Exposure", L"exposure Gamma"), "search excludes missing terms");
        bool shaderSwitch = false;
        for (const auto& page : pages)
            for (const auto& card : page.cards)
                for (const auto& c : card.controls)
                    if (page.name == L"Shaders" && card.title == L"Clarity" && c.name == L"On/Off")
                    {
                        Require(c.hidden, "shader switch stays off the shader page");
                        Require(SearchShows(c, card, page, L"clar"), "search by shader name offers its switch");
                        Require(!SearchShows(c, card, page, L"off"), "search for off does not list every shader");
                        shaderSwitch = true;
                    }
        Require(shaderSwitch, "shader switch exists");
        Require(MatchesFilter(L"Anything", L" \t"), "empty search");
        auto& hdrControls = pages[5].cards[0].controls;
        for (auto& control : hdrControls)
        {
            if (control.name == L"HDR Mode")
            {
                Require(control.choices.size() == 3, "passthrough, display peak and SDR HDR modes");
                for (const auto& choice : control.choices)
                    Require(choice.label.find(L"Protection") == std::wstring::npos, "protection is not an HDR mode");
            }
        }
        int exposureHits = 0, combinedHits = 0;
        for (const auto& p : pages)
            for (const auto& card : p.cards)
                for (const auto& c : card.controls)
                {
                    if (ControlMatches(c, card, p, L"exposure"))
                        exposureHits++;
                    if (ControlMatches(c, card, p, L"highlights exposure"))
                        combinedHits++;
                }
        Require(exposureHits >= 4 && combinedHits == 1, "search across sections and group names");
        for (auto& p : pages)
            for (auto& card : p.cards)
                for (auto& c : card.controls)
                {
                    controls++;
                    if (c.get)
                        Require(std::isfinite(c.Value()), "finite displayed default");
                    if (c.desc.empty())
                    {
                        fwprintf(stderr,
                                 L"Missing explanation: %ls / %ls / %ls\n",
                                 p.name.c_str(),
                                 card.title.c_str(),
                                 c.name.c_str());
                        Require(false, "every control has an explanation");
                    }
                    if (c.kind == ControlKind::SliderInt || c.kind == ControlKind::SliderFloat)
                    {
                        Require(bool(c.defaultValue), "every slider has a real default");
                        if (c.Default() < c.minVal || c.Default() > c.maxVal)
                        {
                            fwprintf(stderr,
                                     L"Default outside range: %ls / %ls: %g [%g, %g]\n",
                                     p.name.c_str(),
                                     c.name.c_str(),
                                     double(c.Default()),
                                     double(c.minVal),
                                     double(c.maxVal));
                            Require(false, "default inside supported range");
                        }
                        Require(SliderFraction(c, c.minVal) == 0 && SliderFraction(c, c.maxVal) == 1,
                                "slider endpoints match the actual range");
                        Require(SliderValue(c, 0) == c.minVal && SliderValue(c, 1) == c.maxVal,
                                "slider reaches both bounds");
                        const float middle = float((double(c.minVal) + c.maxVal) / 2);
                        Require(c.logarithmic || (SliderValue(c, .5f) == middle &&
                                                  std::abs(SliderFraction(c, middle) - .5f) < 1e-5f),
                                "slider midpoint is half the value range, independent of the default");
                        for (float f : {0.f, .1f, .25f, .5f, .75f, .9f, 1.f})
                        {
                            float v = SliderValue(c, f);
                            Require(std::isfinite(v) && v >= c.minVal && v <= c.maxVal, "slider stays in range");
                            Require(std::abs(SliderFraction(c, v) - f) < 1e-5f,
                                    "slider display and dragging use the same mapping");
                        }
                    }
                }
        auto find = [&](const wchar_t* page, const wchar_t* card, const wchar_t* name) -> D2DControl&
        {
            for (auto& p : pages)
                if (p.name == page)
                    for (auto& g : p.cards)
                        if (g.title == card)
                            for (auto& c : g.controls)
                                if (c.name == name)
                                    return c;
            throw std::runtime_error("missing control");
        };
        auto& iterations = find(L"Processing", L"Debanding", L"Iterations");
        for (const auto* name : {L"Threshold", L"Radius", L"Grain"})
        {
            auto& control = find(L"Processing", L"Debanding", name);
            Require(control.logarithmic && control.minVal == 0 && control.maxVal == 1000,
                    "deband sliders retain full range with fine control near zero");
            Require(SliderFraction(control, control.Default()) > .1f,
                    "normal debanding values occupy usable track space");
            float previous = -1;
            for (float value : {0.f, .001f, .01f, .1f, 1.f, 3.f, 4.f, 16.f, 100.f, 1000.f})
            {
                const float position = SliderFraction(control, value);
                Require(position > previous &&
                            std::abs(SliderValue(control, position) - value) <= std::max(.0001f, value * 1e-5f),
                        "log slider is continuous through zero, ordered and invertible");
                previous = position;
            }
        }
        Require(iterations.kind == ControlKind::SliderInt && iterations.Default() == 1 &&
                    SliderFraction(iterations, 1) == 1.f / 16.f,
                "iteration default sits near the left end rather than halfway along the track");
        for (int value = 0; value <= 16; ++value)
            Require(SliderFraction(iterations, float(value)) == value / 16.f &&
                        SliderValue(iterations, value / 16.f) == float(value),
                    "all iteration values, including zero, have uniform slider spacing");
        auto& algorithm = find(L"Processing", L"Deinterlacing", L"Algorithm");
        Require(algorithm.Value() == 1 && algorithm.choices[1].label == L"Bwdif", "Bwdif index");
        algorithm.set(2);
        Require(s.deinterlacing == 2, "Yadif index");
        auto& film = find(L"Processing", L"Deinterlacing", L"Film Detection (IVTC)");
        Require(film.Value() == 0 && film.enabled(), "Film Detection is off by default");
        film.set(1);
        Require(s.ivtc == TRUE, "Film Detection switch");
        film.reset();
        algorithm.set(0);
        Require(!film.enabled(), "Film Detection needs a deinterlacer");
        algorithm.reset();
        auto& temp = find(L"Color Adjustment", L"Picture Controls", L"Temperature (K)");
        Require(temp.maxVal == 6500, "temperature capped at neutral white");
        temp.set(3000);
        Require(std::abs(s.temperature + 1) < 1e-6, "Kelvin conversion");
        Require(temp.Value() == 3000, "Kelvin readback");
        temp.reset();
        auto& tone = find(L"HDR & Color Mapping", L"HDR Output", L"Tone Mapping Function");
        tone.set(1);
        Require(s.toneMapping == 1 && tone.choices[1].label == L"Spline", "Spline index");
        tone.reset();
        auto& scaler = find(L"Scaling", L"Filters", L"Image Upscaler");
        auto& rtx = find(L"Scaling", L"Filters", L"RTX Video Super Resolution");
        Require(!rtx.headerToggle && !s.rtxSuperResolution, "RTX filter row defaults off");
        rtx.set(1);
        Require(!scaler.Enabled(), "RTX owns image upscaling");
        rtx.reset();
        Require(!s.rtxSuperResolution && scaler.Enabled(), "RTX reset restores normal scaler");
        bool documentedSupported = true;
        const int expectedCounts[] = {17, 16, 17, 16, 8};
        for (int role = 0; role < 5; ++role)
        {
            const auto names = D2DScalerNames(role, true, "auto");
            Require(int(names.size()) == expectedCounts[role], "curated scaling preset count");
            for (const auto& name : names)
            {
                Require(!D2DScalerDescription(role, name.c_str()).empty(), "each scaling preset has a description");
                if (name == "custom")
                    continue;
                ScalingSettings test;
                strcpy_s(test.filters[role].filter, name.c_str());
                if (!ValidScaling(test))
                    fprintf(stderr, "Unsupported documented filter: role=%d name=%s\n", role, name.c_str());
                documentedSupported &= ValidScaling(test);
            }
        }
        Require(documentedSupported, "documented filters supported by bundled runtime");
        {
            // The names behind Default must be what the runtime uses.
            auto options = pl_options_alloc(nullptr);
            Require(ApplyScaling(options, ScalingSettings{}), "default scaling applies");
            for (int role : {0, 1, 4})
                Require(ScalingFilter(options, role)->name == D2DAutoScaler(role), "auto names the filter in use");
            Require(!options->params.plane_upscaler && !options->params.plane_downscaler,
                    "auto on the chroma planes follows the image filters");
            Require(D2DScalerLabel(0, "auto") == L"Default (lanczos)" &&
                        D2DScalerLabel(1, "auto") == L"Default (hermite)" &&
                        D2DScalerLabel(4, "auto") == L"Default (oversample)",
                    "names of Default as documented in the wiki");
            Require(pl_color_map_default_params.gamut_mapping == &pl_gamut_map_perceptual,
                    "Default (Perceptual) is the gamut mapping in use");
            pl_options_free(&options);
        }
        for (int role : {1, 3})
        {
            ScalingSettings test;
            strcpy_s(test.filters[role].filter, "box");
            auto options = pl_options_alloc(nullptr);
            Require(ApplyScaling(options, test) && ScalingFilter(options, role) == &pl_filter_box,
                    "box selects the actual built-in averaging filter");
            strcpy_s(test.filters[role].filter, "custom");
            strcpy_s(test.filters[role].preset, "box");
            Require(ApplyScaling(options, test) && ScalingFilter(options, role)->kernel == pl_filter_box.kernel,
                    "custom filter can inherit box averaging");
            pl_options_free(&options);
        }
        {
            // The runtime has no name for Lanczos with 4 taps.
            ScalingSettings test;
            strcpy_s(test.filters[0].filter, "lanczos4");
            strcpy_s(test.filters[1].filter, "custom");
            strcpy_s(test.filters[1].preset, "lanczos4");
            auto options = pl_options_alloc(nullptr);
            Require(ApplyScaling(options, test), "Lanczos with 4 taps applies");
            for (int role : {0, 1})
                Require(ScalingFilter(options, role)->kernel == pl_filter_lanczos.kernel &&
                            ScalingFilter(options, role)->window == pl_filter_lanczos.window &&
                            ScalingFilter(options, role)->radius == 4,
                        "Lanczos with 4 taps, chosen or as the start of a custom filter");
            pl_options_free(&options);
        }
        const auto savedNames = D2DScalerNames(0, true, "sinc");
        Require(savedNames.back() == "sinc", "existing non-curated setting remains represented");
        for (const auto* label : ScalingLabels)
            for (const auto& choice : find(L"Scaling", L"Filters", label).choices)
                Require(choice.listed == (choice.label != L"custom"), "only the custom switch turns custom on");
        {
            // A key for the next filter passes custom, which would lock the selector.
            s.scaling.filters[0] = {};
            Shortcuts::Custom next;
            next.page = L"Scaling";
            next.card = L"Filters";
            next.name = L"Image Upscaler";
            next.mode = Shortcuts::CustomMode::Next;
            for (int press = 0; press < 30; ++press)
            {
                Require(CustomShortcuts::Apply(pages, next) != nullptr, "the key keeps working");
                Require(strcmp(s.scaling.filters[0].filter, "custom") != 0, "the key never picks custom");
            }
            s.scaling.filters[0] = {};
        }
        for (const auto& page : pages)
            for (const auto& card : page.cards)
                for (size_t i = 0; i + 1 < card.controls.size(); ++i)
                    if (card.controls[i].name == L"Enable Smooth Motion")
                        Require(card.controls[i + 1].name == L"Frame Mixer", "Frame Mixer follows Smooth Motion");
        scaler.set(2);
        Require(!strcmp(s.scaling.filters[0].filter, "custom"), "canonical scaling");
        auto& blur = find(L"Scaling", L"Custom: Image Upscaler", L"Blur");
        Require(blur.Enabled(), "custom editing enabled");
        blur.set(1.1f);
        Require((s.scaling.filters[0].overrides & 4) && std::abs(s.scaling.filters[0].values[2] - 1.1f) < 1e-6,
                "scaling override");
        Require(SUCCEEDED(ValidateSettings(s)), "valid custom scaling");
        scaler.reset();
        Require(!blur.Enabled(), "preset disables editor");
        for (int role = 0; role < 5; ++role)
        {
            const auto title = std::wstring(L"Custom: ") + ScalingLabels[role];
            auto& toggle = find(L"Scaling", title.c_str(), L"Enable Custom Settings");
            Require(toggle.headerToggle, "custom switch belongs to card heading");
            auto& starting = find(L"Scaling", title.c_str(), L"Starting Filter");
            auto& preset = find(L"Scaling", L"Filters", ScalingLabels[role]);
            auto& filter = s.scaling.filters[role];
            filter = {};
            strcpy_s(filter.filter, role == 4 ? "hermite" : "lanczos");
            Require(toggle.Enabled() && !starting.Enabled(), "custom switch usable while editor disabled");
            toggle.set(1);
            Require(toggle.Value() == 1 && starting.Enabled() && !strcmp(filter.filter, "custom"),
                    "custom switch enables editor and custom filter");
            Require(!preset.Enabled(), "custom switch disables corresponding preset selector");
            Require(!strcmp(filter.preset, role == 4 ? "hermite" : "lanczos"),
                    "custom switch inherits selected preset");
            filter.overrides = 4;
            filter.values[2] = 1.1f;
            Require(SUCCEEDED(ValidateSettings(s)), "custom switch creates valid settings");
            toggle.set(0);
            Require(!starting.Enabled() && !strcmp(filter.filter, filter.preset),
                    "custom switch restores starting preset");
            Require(preset.Enabled(), "disabling custom re-enables preset selector");
            toggle.set(1);
            Require(filter.overrides == 4 && filter.values[2] == 1.1f, "toggle preserves custom adjustments");
            // Issue #48: a new starting filter starts over; the same one keeps edits.
            strcpy_s(filter.kernel, "sinc");
            strcpy_s(filter.window, "sinc");
            filter.polar = 1;
            starting.set(starting.Value());
            Require(filter.overrides == 4 && filter.values[2] == 1.1f && !strcmp(filter.kernel, "sinc") &&
                        filter.polar == 1,
                    "same starting filter keeps custom edits");
            const float other = starting.Value() == 0 ? 1.f : 0.f;
            starting.set(other);
            Require(filter.overrides == 0 && filter.values[2] == 0 && !strcmp(filter.kernel, "auto") &&
                        !strcmp(filter.window, "auto") && filter.polar == -1 && starting.Value() == other,
                    "new starting filter resets kernel, window, polar and values");
            toggle.reset();
            Require(toggle.Value() == 0 && !starting.Enabled(), "custom switch reset disables editor");
            filter = {};
            // Every choice of the custom editor must be one the renderer accepts:
            // "none" only for the window, never as kernel or starting filter.
            auto& kernel = find(L"Scaling", title.c_str(), L"Kernel");
            auto& window = find(L"Scaling", title.c_str(), L"Window");
            const auto offers = [](const D2DControl& c, const wchar_t* label)
            {
                return std::any_of(
                    c.choices.begin(), c.choices.end(), [&](const auto& choice) { return choice.label == label; });
            };
            Require(!offers(starting, L"none") && !offers(kernel, L"none") && offers(window, L"none"),
                    "custom editor offers none only for the window");
            toggle.set(1);
            int rejected = 0;
            for (auto* control : {&starting, &kernel, &window})
                for (const auto& choice : control->choices)
                {
                    const auto saved = filter;
                    control->set(float(choice.value));
                    if (FAILED(ValidateSettings(s)))
                    {
                        printf("rejected: %ls %ls = %ls\n", title.c_str(), control->name.c_str(), choice.label.c_str());
                        ++rejected;
                    }
                    filter = saved;
                }
            Require(!rejected, "every custom editor choice is accepted");
            toggle.reset();
            filter = {};
        }
        auto& exposure = find(L"HDR & Color Mapping", L"Highlights", L"Exposure");
        exposure.set(-.001f);
        Require(s.tonal.exposure[2] == -.001f && exposure.stepVal == .001f, "fine highlight adjustment");
        auto& temporal = find(L"Processing", L"Dithering", L"Change Dither for Every Frame");
        Require(temporal.Enabled(), "a changing pattern applies to ordinary dithering");
        s.ditherMethod = 4;
        Require(!temporal.Enabled() && find(L"Processing", L"Dithering", L"Algorithm").choices.size() == 14,
                "error diffusion has no changing pattern");
        s.ditherMethod = 0;
        auto& oversample = find(L"Scaling", L"Filters", L"Oversample Threshold");
        strcpy_s(s.scaling.filters[4].filter, "mitchell_clamp");
        Require(!oversample.Enabled(), "the threshold belongs to the oversample mixer");
        strcpy_s(s.scaling.filters[4].filter, "oversample");
        Require(oversample.Enabled(), "the threshold works with the oversample mixer");
        s.scaling.filters[4] = {};
        auto& order = find(L"Shaders", L"AMD CAS", L"Chain Position");
        Require(!order.Enabled(), "no chain order to choose with no shader running");
        order.set(1);
        Require(s.userShaders.order[0] == 0, "a shader that is off keeps its place");
        for (int running : {s.userShaders.order[0], s.userShaders.order[1], s.userShaders.order[2]})
            s.userShaders.shaders[running].enabled = 1;
        const int first = s.userShaders.order[0], second = s.userShaders.order[1], third = s.userShaders.order[2];
        Require(s.shaderAutoOrder && !order.Enabled(), "automatic order is the default and sets the positions");
        s.shaderAutoOrder = FALSE;
        Require(order.Enabled() && order.refreshChoices().size() == 3, "positions count the running shaders");
        order.set(2);
        Require(s.userShaders.order[0] == second && s.userShaders.order[1] == third &&
                    s.userShaders.order[2] == first && order.get() == 2 && ValidUserShaders(s.userShaders),
                "shader reorder among the running shaders");
        order.set(0);
        Require(s.userShaders.order[0] == first && ValidUserShaders(s.userShaders), "shader moves back to the front");
        for (int running : {first, second, third})
            s.userShaders.shaders[running].enabled = 0;
        order.reset();
        auto& recovery = find(L"HDR & Color Mapping", L"Contrast Recovery", L"Contrast Recovery");
        s.contrastRecovery = .5f;
        Require(recovery.Value() == .5f, "preserve legacy values");
        recovery.set(.7f);
        Require(std::abs(D2DMappingValue(s, MappingIndex("contrast_recovery")) - .7f) < 1e-6, "mapping override");
        for (auto& p : pages)
            for (auto& card : p.cards)
                for (auto& c : card.controls)
                    if (c.reset)
                        c.reset();
        Require(SUCCEEDED(ValidateSettings(s)), "reset entire menu valid");
        Require(s.colorMapping.values[MappingIndex("contrast_recovery")][0] == 0 && s.contrastRecovery == 0,
                "reset override and legacy");
        Require(parameters > 60 && controls > 200, "shader parameters and advanced options covered");
        HWND parent = CreateWindowExW(0,
                                      L"STATIC",
                                      L"Hidden menu rendering test",
                                      WS_POPUP,
                                      -10000,
                                      -10000,
                                      1100,
                                      850,
                                      nullptr,
                                      nullptr,
                                      GetModuleHandleW(nullptr),
                                      nullptr);
        Require(parent != nullptr, "hidden rendering parent");
        RECT bounds = {0, 0, 1100, 850};
        HWND view = Direct2DSettingsHost::Create(parent, bounds, &s);
        Require(view != nullptr, "rendering view");
        auto host = reinterpret_cast<Direct2DHostWindow*>(GetWindowLongPtrW(view, GWLP_USERDATA));
        ChoicePopup popup;
        for (int i = 0; i < 60; ++i)
            popup.labels.push_back(L"Choice");
        popup.Move(37);
        Require(popup.active == 37 && popup.first == 37 - popup.rows + 1, "selected choice remains visible");
        popup.Scroll(100);
        Require(popup.first == 60 - popup.rows, "scroll stops at final choice");
        popup.Scroll(-100);
        Require(popup.first == 0, "scroll stops at first choice");
        HWND popupWindow = CreateWindowExW(0,
                                           L"STATIC",
                                           L"",
                                           WS_POPUP,
                                           -10000,
                                           -10000,
                                           popup.width,
                                           popup.rows * popup.rowHeight + 2,
                                           parent,
                                           nullptr,
                                           GetModuleHandleW(nullptr),
                                           nullptr);
        Require(popupWindow != nullptr, "hidden selection input window");
        popup.window = popupWindow;
        SetWindowLongPtrW(popupWindow, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&popup));
        SetWindowLongPtrW(popupWindow, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&ChoicePopup::Proc));
        SendMessageW(popupWindow, WM_MOUSEWHEEL, MAKEWPARAM(0, -WHEEL_DELTA), 0);
        Require(popup.first == 3, "mouse wheel scrolls choices");
        SendMessageW(popupWindow, WM_MOUSEWHEEL, MAKEWPARAM(0, WHEEL_DELTA / 2), 0);
        Require(popup.first == 3, "partial wheel delta is accumulated");
        SendMessageW(popupWindow, WM_MOUSEWHEEL, MAKEWPARAM(0, WHEEL_DELTA / 2), 0);
        Require(popup.first == 0, "accumulated wheel delta scrolls choices");
        SendMessageW(popupWindow, WM_KEYDOWN, VK_END, 0);
        Require(popup.active == 59 && popup.first == 60 - popup.rows, "keyboard reaches final choice");
        SendMessageW(popupWindow, WM_KEYDOWN, VK_RETURN, 0);
        Require(popup.done && popup.selected == 59, "keyboard confirms choice");
        popup.done = false;
        SendMessageW(popupWindow, WM_KEYDOWN, VK_ESCAPE, 0);
        Require(popup.done && popup.selected == -1, "escape cancels choice");
        popup.done = false;
        popup.Scroll(12);
        RECT thumb = popup.Thumb();
        SendMessageW(popupWindow, WM_LBUTTONDOWN, 0, MAKELPARAM(thumb.left + 1, thumb.top + 1));
        SendMessageW(popupWindow, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(thumb.left + 1, 1000));
        SendMessageW(popupWindow, WM_LBUTTONUP, 0, 0);
        Require(popup.first == 60 - popup.rows && popup.dragOffset == -1, "scrollbar dragging reaches last choice");
        SendMessageW(popupWindow, WM_LBUTTONDOWN, 0, MAKELPARAM(40, 16));
        Require(popup.done && popup.selected == 60 - popup.rows, "mouse selects visible choice after scrolling");
        popup.done = false;
        SendMessageW(popupWindow, WM_LBUTTONDOWN, 0, MAKELPARAM(-1, 16));
        Require(popup.done && popup.selected == -1, "outside click cancels selection");
        Require(!(GetWindowLongPtrW(popupWindow, GWL_STYLE) & (WS_BORDER | WS_VSCROLL)),
                "popup has no native border or arrow scrollbar");
        DestroyWindow(popupWindow);
        popup.window = nullptr;
        host->Render();
        Require(host->m_pRenderTarget != nullptr, "Direct2D render target");
        {
            const auto savedSettings = s;
            auto savedPages = host->m_pages;
            s.debandThreshold = 1.5f;
            D2DControl number;
            number.name = L"Threshold";
            number.desc = L"Number entry test";
            number.kind = ControlKind::SliderFloat;
            number.minVal = 0;
            number.maxVal = 10;
            number.stepVal = .001f;
            number.get = [&] { return s.debandThreshold; };
            number.set = [&](float value) { s.debandThreshold = value; };
            number.defaultValue = [] { return 1.5f; };
            number.reset = [&] { s.debandThreshold = 1.5f; };
            host->m_pages = {{L"Numbers", L"", L"Numbers", L"", {{L"Numbers", L"", {number}}}}};
            host->m_activePage = host->m_activeCard = 0;
            host->m_scrollY = 0;
            auto region = [&](HitRegion::Type type)
            {
                host->Render();
                for (const auto& hit : host->m_hitRegions)
                    if (hit.type == type)
                        return hit;
                throw std::runtime_error("missing number interaction");
            };
            auto click = [&](HitRegion::Type type)
            {
                const auto hit = region(type);
                host->OnLButtonDown((hit.rect.left + hit.rect.right) / 2, (hit.rect.top + hit.rect.bottom) / 2);
            };
            click(HitRegion::Increment);
            Require(std::abs(s.debandThreshold - 1.51f) < 1e-5f, "plus uses a modestly coarser step");
            host->m_stepStarted = GetTickCount64() - 2000;
            SendMessageW(view, WM_TIMER, 18, 0);
            Require(std::abs(s.debandThreshold - 1.61f) < 1e-5f, "holding plus repeats and accelerates");
            host->OnLButtonUp(0, 0);
            Require(!host->m_stepControl && GetCapture() != view, "release stops number repetition");
            const auto stopped = s.debandThreshold;
            SendMessageW(view, WM_TIMER, 18, 0);
            Require(s.debandThreshold == stopped, "late timer cannot continue stepping after release");
            click(HitRegion::Decrement);
            host->OnLButtonUp(0, 0);
            Require(std::abs(s.debandThreshold - 1.60f) < 1e-5f, "minus lowers the value");
            click(HitRegion::Number);
            Require(host->m_edit != nullptr, "number field starts direct editing");
            SetWindowTextW(host->m_edit, L"2,003");
            host->EndEdit();
            Require(std::abs(s.debandThreshold - 2.003f) < 1e-5f, "direct entry retains fine decimal precision");
            Require(NumberText(number, s.debandThreshold) == L"2.003", "drawn number does not hide fine precision");
            Require(NumberText(number, 0) == L"0" && NumberText(number, 3) == L"3" && NumberText(number, .5f) == L"0.5",
                    "values inside number fields do not gain trailing decimal zeros");
            Require(NumberText(number, 0, true) == L"0" && NumberText(number, 2, true) == L"2.0" &&
                        NumberText(number, 100, true) == L"100" && NumberText(number, 1000, true) == L"1000",
                    "small nonzero range endpoints have one decimal, large whole endpoints stay compact");
            auto integer = number;
            integer.kind = ControlKind::SliderInt;
            Require(NumberText(integer, 1) == L"1", "integer fields do not gain decimal places");
            Require(NumberText(integer, 0, true) == L"0", "integer range endpoints remain whole numbers");
            click(HitRegion::Number);
            SetWindowTextW(host->m_edit, L"11");
            host->EndEdit();
            Require(std::abs(s.debandThreshold - 2.003f) < 1e-5f, "out-of-range direct entry is rejected");
            click(HitRegion::ResetValue);
            Require(s.debandThreshold == 1.5f, "individual reset remains available");
            s.debandThreshold = 10;
            host->Render();
            for (const auto& hit : host->m_hitRegions)
                Require(hit.type != HitRegion::Increment && hit.type != HitRegion::Slider,
                        "upper limit disables plus and numbers have no slider track");
            s.debandThreshold = 0;
            host->Render();
            for (const auto& hit : host->m_hitRegions)
                Require(hit.type != HitRegion::Decrement, "lower limit disables minus");
            click(HitRegion::Number);
            wchar_t zeroText[64];
            GetWindowTextW(host->m_edit, zeroText, 64);
            Require(!wcscmp(zeroText, L"0"), "zero remains plain zero while editing the field");
            host->EndEdit(false);
            click(HitRegion::Increment);
            host->StopNumberRepeat();
            Require(!host->m_stepControl && GetCapture() != view,
                    "cancelling repeat releases mouse capture even without a button-up event");
            host->m_pages = std::move(savedPages);
            s = host->m_accepted = savedSettings;
            host->m_pending = false;
            host->m_error.clear();
            host->Render();
            puts("PASS number fields: plus/minus, accelerated hold, release, fine direct entry, limits and reset");
        }
        {
            int processing = -1;
            for (int i = 0; i < int(host->m_pages.size()); ++i)
                if (host->m_pages[i].name == L"Processing")
                    processing = i;
            Require(processing >= 0, "processing navigation exists");
            const int savedPage = host->m_activePage, savedCard = host->m_activeCard;
            const auto railY = [](int page) { return IconRailTop + page * IconRailStep + IconRailButtonHeight / 2; };
            g_menuShowSidebar = true;
            host->m_activePage = processing;
            host->m_activeCard = 1;
            host->m_scrollY = 24;
            host->m_contentStarted = 123;
            host->m_contentProgress = 1;
            for (int i = 0; i < 5; ++i)
                host->OnLButtonDown(IconRailWidth / 2, railY(processing));
            Require(host->m_activeCard == 1 && host->m_scrollY == 24 && host->m_contentStarted == 123 &&
                        host->m_contentProgress == 1,
                    "repeated active rail clicks preserve tab, scroll and animation state");
            host->Render();
            Require(host->m_pRenderTarget != nullptr, "icon rail renders without a device error");
            bool pageMenu = false;
            for (const auto& hit : host->m_hitRegions)
                pageMenu |= hit.type == HitRegion::PageSelect;
            Require(pageMenu, "page title opens the page menu");
            const int nextPage = (processing + 1) % int(host->m_pages.size());
            host->OnLButtonDown(IconRailWidth / 2, railY(nextPage));
            Require(host->m_activePage == nextPage && host->m_activeCard == 0 && host->m_scrollY == 0 &&
                        host->m_contentProgress == 0,
                    "different page still resets state and starts its transition");
            host->m_searchQuery = L"Threshold";
            host->OnLButtonDown(IconRailWidth / 2, railY(nextPage));
            Require(host->m_searchQuery.empty(), "selecting a page still leaves search results");
            host->m_activePage = savedPage;
            host->m_activeCard = savedCard;
            host->m_contentProgress = 1;
            host->m_previousCard = -1;
            host->Render();
            puts("PASS repeated active navigation clicks do not restart the page or reset its state");
        }
        {
            auto savedPages = host->m_pages;
            D2DControl control;
            control.name = L"Test";
            control.kind = ControlKind::Toggle;
            host->m_pages = {{L"Layout", L"", L"Layout", L"", {{L"Test", L"", {control}}}}};
            host->m_activePage = 0;
            host->m_scrollY = 0;
            host->m_pRenderTarget->SetDpi(96.f, 96.f);
            // One card without tabs fits exactly, with no extra trailing padding.
            Require(SUCCEEDED(host->m_pRenderTarget->Resize(D2D1::SizeU(960, 206))), "fitting layout target");
            host->Render();
            Require(host->m_maxScrollY == 0, "last card fits without scrolling into trailing padding");
            Require(SUCCEEDED(host->m_pRenderTarget->Resize(D2D1::SizeU(960, 196))), "overflow layout target");
            host->Render();
            Require(host->m_maxScrollY > 0, "actual clipped content remains scrollable");
            host->m_scrollY = host->m_maxScrollY;
            Require(SUCCEEDED(host->m_pRenderTarget->Resize(D2D1::SizeU(960, 218))), "restore fitting target");
            host->Render();
            Require(host->m_maxScrollY == 0 && host->m_scrollY == 0, "resize removes stale scroll offset");
            for (const auto& hit : host->m_hitRegions)
                Require(hit.type != HitRegion::Scrollbar, "fitting content has no scrollbar hit region");
            host->m_pages = std::move(savedPages);
        }
        for (UINT dpi : {96u, 120u, 144u})
        {
            const auto preferred = SIZE{MulDiv(1040, dpi, 96), MulDiv(720, dpi, 96)};
            const auto content = SettingsLayout::ContentSize(preferred, dpi, dpi);
            const auto frame =
                SettingsLayout::FitFrame({content.cx, content.cy + MulDiv(84, dpi, 96)}, {1920, 1040}, dpi);
            Require(frame.cx <= 1728 && frame.cy <= 936, "Full HD frame leaves desktop margins at every DPI");
            const auto viewSize = D2D1::SizeU(frame.cx, frame.cy - MulDiv(84, dpi, 96));
            Require(SUCCEEDED(host->m_pRenderTarget->Resize(viewSize)), "resize Full HD render target");
            host->m_pRenderTarget->SetDpi(float(dpi), float(dpi));
            for (int page = 0; page < int(host->m_pages.size()); ++page)
            {
                host->m_activePage = page;
                host->m_scrollY = 0;
                // Settings beside the icon rail.
                host->Render();
                const auto size = host->m_pRenderTarget->GetSize();
                // Controls scrolled out of view have empty (clipped) hit areas.
                for (const auto& hit : host->m_hitRegions)
                    if ((hit.type == HitRegion::DropdownHeader || hit.type == HitRegion::Slider) &&
                        hit.rect.right > hit.rect.left)
                        Require(hit.rect.left >= IconRailWidth && hit.rect.right <= size.width - 16,
                                "Full HD controls remain inside content area");
                const float railBottom =
                    IconRailTop + float(host->m_pages.size() - 1) * IconRailStep + IconRailButtonHeight;
                Require(railBottom <= size.height, "Full HD icon rail shows every page");
            }
        }
        Require(SUCCEEDED(host->m_pRenderTarget->Resize(D2D1::SizeU(1100, 850))), "restore model render target");
        host->m_pRenderTarget->SetDpi(96.f, 96.f);
        host->m_activePage = 0;
        host->Render();
        Require(host->m_fmtNav->GetTextAlignment() == DWRITE_TEXT_ALIGNMENT_LEADING,
                "navigation remains left aligned after repeated paint");
        bool resetInContent = false;
        for (const auto& hit : host->m_hitRegions)
            if (hit.type == HitRegion::ResetBtn)
                resetInContent = hit.rect.left > 240;
        Require(resetInContent, "reset belongs to content header");
        host->m_searchQuery = L"Custom: Image Upscaler";
        host->m_scrollY = 0;
        host->Render();
        int headerSwitches = 0;
        for (const auto& hit : host->m_hitRegions)
        {
            if (hit.type == HitRegion::Toggle && hit.pControl && hit.pControl->headerToggle)
            {
                ++headerSwitches;
            }
        }
        Require(headerSwitches == 1, "custom card renders one heading switch without duplicate row");
        host->m_searchQuery.clear();
        // Tabs keep pages short; a low view still has to scroll.
        Require(SUCCEEDED(host->m_pRenderTarget->Resize(D2D1::SizeU(1100, 360))), "low render target");
        host->Render();
        bool scrollbar = false, apply = false;
        for (const auto& hit : host->m_hitRegions)
        {
            scrollbar |= hit.type == HitRegion::Scrollbar && hit.pageIndex == -1;
            apply |= hit.type == HitRegion::ApplyBtn;
        }
        Require(scrollbar && !apply, "visible page scrollbar and no live preview button");
        Require(SUCCEEDED(host->m_pRenderTarget->Resize(D2D1::SizeU(1100, 850))), "restore model render target");
        // The settings file, import and export are on the Profiles page.
        {
            int fileActions = 0;
            for (const auto& page : host->m_pages)
                for (const auto& card : page.cards)
                    if (page.name == L"Profiles" && card.tab == ProfilePage::DefaultTab &&
                        card.title == L"Settings File")
                        for (const auto& c : card.controls)
                        {
                            Require(c.kind == ControlKind::Action && c.action, "settings file rows are buttons");
                            if (c.id == L"Import Settings" || c.id == L"Export Settings")
                            {
                                c.action(nullptr);
                                Require(ProfilePage::g_requestTransfer == (c.id == L"Import Settings" ? 1 : 2),
                                        "import and export ask the host for its file dialog");
                                ProfilePage::g_requestTransfer = 0;
                            }
                            fileActions +=
                                c.id == L"Settings Folder" || c.id == L"Import Settings" || c.id == L"Export Settings";
                        }
            Require(fileActions == 3, "settings folder, import and export are on the Profiles page");
        }
        const auto beforeImport = s;
        auto imported = SettingsIni::Parse(SettingsIni::Serialize(beforeImport));
        imported.brightness = .1875f;
        unsigned previews = 0;
        host->m_preview = [&](const PlaceboSettings&)
        {
            ++previews;
            return E_FAIL;
        };
        Require(FAILED(host->ApplyImported(imported)) && previews == 1 &&
                    SettingsIni::Serialize(s) == SettingsIni::Serialize(beforeImport),
                "failed imported preview preserves draft");
        host->m_preview = [&](const PlaceboSettings&)
        {
            ++previews;
            return S_OK;
        };
        Require(SUCCEEDED(host->ApplyImported(imported)) && s.brightness == imported.brightness &&
                    host->m_applied.brightness == imported.brightness && !host->m_pending,
                "INI import applies once and refreshes accepted settings");
        Require(SUCCEEDED(host->ApplyImported(beforeImport)), "restore before import test");
        host->m_preview = {};
        // Processing and Color: first tabs fit without scrolling. General's
        // Output tab grew (image analysis placement, display mode) and scrolls.
        for (int index : {1, 3})
        {
            host->m_activePage = index;
            host->m_scrollY = 0;
            host->Render();
            Require(host->m_maxScrollY == 0, "short sections fit without unnecessary scrolling");
        }
        host->m_activePage = 5; // Shaders
        host->Render();
        int shaderRows = 0, enabledSwitches = 0;
        bool shaderScrollbar = false;
        for (const auto& hit : host->m_hitRegions)
        {
            shaderRows += hit.type == HitRegion::ShaderItem;
            enabledSwitches += hit.type == HitRegion::Toggle && hit.pControl && hit.pControl->id == L"Enabled";
            shaderScrollbar |= hit.type == HitRegion::Scrollbar && hit.pageIndex == -2;
        }
        Require(shaderRows == 7 && enabledSwitches == 0 && shaderScrollbar,
                "compact shader list switches shaders; the editor holds only parameters");
        host->m_shaderOffset = ShaderListedCount() - 7;
        host->m_selectedShader = 20;
        host->Render();
        Require(host->m_shaderList.right > host->m_shaderList.left, "last shader reachable");
        if (GetEnvironmentVariableW(L"PLACEBO_RENDERER_TEST_ROOT", nullptr, 0))
        {
            const auto aId = DisplayProfiles::Hash(L"ui:monitor"), bId = DisplayProfiles::Hash(L"ui:tv");
            auto a = s, b = s;
            wcscpy_s(a.displayProfile, aId.c_str());
            a.brightness = .21f;
            wcscpy_s(b.displayProfile, bId.c_str());
            b.brightness = -.31f;
            Require(SUCCEEDED(SaveSettings(a)) && SUCCEEDED(SaveSettings(b)), "UI profile fixtures");
            host->m_displayProfiles = true;
            host->m_devices = {{aId, L"Monitor", L"ui:monitor", nullptr, true}, {bId, L"TV", L"ui:tv", nullptr, true}};
            host->m_preview = {};
            host->AdoptDisplayProfile(aId);
            Require(s.brightness == .21f && s.displayProfile == aId, "select monitor draft");
            host->AdoptDisplayProfile(bId);
            Require(s.brightness == -.31f && s.displayProfile == bId,
                    "select TV draft without applying monitor values");
            auto portable = SettingsIni::Parse(SettingsIni::Serialize(a));
            std::wstring importedId;
            host->m_preview = [&](const PlaceboSettings& next)
            {
                importedId = next.displayProfile;
                return S_OK;
            };
            Require(SUCCEEDED(host->ApplyImported(portable)) && importedId == bId && s.displayProfile == bId,
                    "import targets selected device and cannot change profile identity");
            // The display is chosen and renamed in the Default tab of the Profiles page.
            int displayChoices = 0, renameFields = 0;
            for (const auto& page : host->m_pages)
                for (const auto& card : page.cards)
                    if (page.name == L"Profiles" && card.tab == ProfilePage::DefaultTab)
                        for (const auto& c : card.controls)
                        {
                            displayChoices += c.id == L"Display" && c.kind == ControlKind::Choice;
                            renameFields += c.id == L"Display Name" && c.kind == ControlKind::Text;
                        }
            Require(displayChoices == 1 && renameFields == 1, "display choice and rename are on the Profiles page");
            // A profile chosen at the top: the menu edits it and the profile keeps
            // only its change, while the renderer and the page keep Default.
            {
                wchar_t temp[MAX_PATH] = {}, appData[MAX_PATH] = {};
                GetTempPathW(MAX_PATH, temp);
                GetEnvironmentVariableW(L"APPDATA", appData, MAX_PATH);
                const auto folder =
                    std::wstring(temp) + L"FrankyModelProfiles" + std::to_wstring(GetCurrentProcessId());
                SetEnvironmentVariableW(L"APPDATA", folder.c_str());
                ContentProfiles::Profile anime;
                anime.name = L"Anime";
                Require(ContentProfiles::Save(anime), "test profile saved");
                PlaceboSettings sent = s;
                host->m_preview = [&](const PlaceboSettings& next)
                {
                    sent = next;
                    return S_OK;
                };
                const float normal = s.saturation;
                host->SelectProfile(L"Anime");
                Require(host->m_editing == L"Anime", "chosen profile is edited");
                s.saturation = normal + .25f;
                host->Changed();
                host->Preview();
                const auto stored = ContentProfiles::Load();
                Require(stored.size() == 1 && stored[0].overrides.size() == 1 &&
                            stored[0].overrides.count({"Renderer", "saturation"}),
                        "profile keeps only its change");
                Require(sent.saturation == normal && host->m_base.saturation == normal,
                        "renderer keeps the normal settings");
                PlaceboSettings out;
                Direct2DSettingsHost::Save(view, &out);
                Require(out.saturation == normal, "page applies the normal settings");
                host->SelectProfile(ContentProfiles::DefaultName);
                Require(host->m_editing.empty() && s.saturation == normal, "Default shows the normal settings");
                Require(ContentProfiles::Preview(L"") == ContentProfiles::DefaultName, "video previews the choice");
                // A profile's own key chooses it in the open menu, pressed again Main;
                // the key arrives through the menu's message hook.
                {
                    Require(Shortcuts::AssignProfile(L"Anime", Shortcuts::Combo(VK_F7, false, false, false)) < 0,
                            "profile key assigned");
                    auto press = [&](WPARAM key = VK_F7)
                    {
                        PostMessageW(view, WM_KEYDOWN, key, 1);
                        MSG msg;
                        for (int i = 0; i < 4; ++i)
                            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
                            {
                                TranslateMessage(&msg);
                                DispatchMessageW(&msg);
                            }
                    };
                    press();
                    Require(host->m_editing == L"Anime" && ContentProfiles::Preview(L"") == L"Anime",
                            "profile key in the menu chooses the profile");
                    press();
                    Require(host->m_editing.empty() && ContentProfiles::Preview(L"") == ContentProfiles::DefaultName,
                            "pressed again, the menu shows Main");
                    Require(Shortcuts::Assign(Shortcuts::Action::MainProfile,
                                              Shortcuts::Combo(VK_F8, false, false, false)) < 0,
                            "Main's key assigned");
                    press();
                    press(VK_F8);
                    Require(host->m_editing.empty() && ContentProfiles::Preview(L"") == ContentProfiles::DefaultName,
                            "Main's key in the menu shows Main");
                    Require(Shortcuts::AssignProfile(L"Anime", 0) < 0 &&
                                Shortcuts::Assign(Shortcuts::Action::MainProfile, 0) < 0,
                            "profile keys removed");
                }
                // #45: a new profile starts with built-in values and keeps them
                // when Main changes; its reset arrow returns to the built-in value.
                {
                    auto control = [&](const wchar_t* id) -> D2DControl*
                    {
                        for (auto& page : host->m_pages)
                            for (auto& card : page.cards)
                                for (auto& c : card.controls)
                                    if (c.id == id)
                                        return &c;
                        return nullptr;
                    };
                    const PlaceboSettings fresh;
                    s.brightness = .5f;
                    host->Changed();
                    host->Preview();
                    Require(host->m_base.brightness == .5f, "Main keeps its brightness");
                    ProfilePage::Create();
                    host->Changed();
                    const auto created = host->m_editing;
                    Require(!created.empty() && s.brightness == fresh.brightness,
                            "a new profile starts with the built-in brightness");
                    host->SelectProfile(ContentProfiles::DefaultName);
                    host->ResetControl(*control(L"Brightness"));
                    host->Changed();
                    host->Preview();
                    Require(host->m_base.brightness == fresh.brightness, "reset in Main returns to built-in");
                    s.brightness = .3f;
                    host->Changed();
                    host->Preview();
                    host->SelectProfile(created);
                    Require(s.brightness == fresh.brightness, "Main's later change does not reach the new profile");
                    s.brightness = .2f;
                    host->Changed();
                    host->Preview();
                    host->ResetControl(*control(L"Brightness"));
                    host->Changed();
                    host->Preview();
                    Require(s.brightness == fresh.brightness, "reset in a profile returns to the built-in value");
                    host->SelectProfile(ContentProfiles::DefaultName);
                    Require(s.brightness == .3f, "Main keeps its own value");
                    // The playing Blu-ray ISO goes into one profile only.
                    auto add = [&](size_t index) -> D2DControl*
                    {
                        for (auto& page : host->m_pages)
                            for (auto& card : page.cards)
                                for (auto& c : card.controls)
                                    if (c.id == L"Add Playing Blu-ray ISO" &&
                                        card.tab == ProfilePage::Profiles()[index].name)
                                        return &c;
                        return nullptr;
                    };
                    const BlurayDisc::Disc film{std::wstring(64, L'a'), L"FILM"};
                    Require(ProfilePage::Profiles().size() == 2 && add(0) && !add(0)->Enabled(),
                            "nothing to add without a Blu-ray ISO");
                    ContentProfiles::PublishPlaying(L"", L"", film);
                    Require(add(0)->Enabled(), "a playing Blu-ray ISO can be added");
                    auto first = add(0)->action, second = add(1)->action;
                    first(nullptr);
                    host->Changed();
                    second(nullptr);
                    const auto notice = std::exchange(ProfilePage::g_notice, {});
                    const auto kept = ContentProfiles::Load();
                    Require(!notice.empty() && kept[0].blurays.size() == 1 && kept[0].blurays[0].name == L"FILM" &&
                                kept[1].blurays.empty(),
                            "a Blu-ray ISO belongs to one profile");
                    // The menu lists a changed profile when it draws next.
                    host->Render();
                    Require(control(L"FILM"), "the added ISO is listed");
                    auto remove = control(L"FILM")->action;
                    remove(nullptr);
                    host->Changed();
                    host->Render();
                    Require(!control(L"FILM") && ContentProfiles::Load()[0].blurays.empty(), "the ISO is removed");
                    // The playing file too, by its name.
                    auto addFile = [&](size_t index) -> D2DControl*
                    {
                        for (auto& page : host->m_pages)
                            for (auto& card : page.cards)
                                for (auto& c : card.controls)
                                    if (c.id == L"Add Playing File" && card.tab == ProfilePage::Profiles()[index].name)
                                        return &c;
                        return nullptr;
                    };
                    ContentProfiles::PublishPlaying(L"", L"");
                    Require(addFile(0) && !addFile(0)->Enabled(), "nothing to add without a file");
                    ContentProfiles::PublishPlaying(L"D:\\Filme\\Dunkel.mkv", L"");
                    Require(addFile(0)->Enabled(), "a playing file can be added");
                    auto firstFile = addFile(0)->action, secondFile = addFile(1)->action;
                    firstFile(nullptr);
                    host->Changed();
                    secondFile(nullptr);
                    const auto fileNotice = std::exchange(ProfilePage::g_notice, {});
                    const auto withFile = ContentProfiles::Load();
                    Require(!fileNotice.empty() && withFile[0].files == std::vector<std::wstring>{L"Dunkel.mkv"} &&
                                withFile[1].files.empty(),
                            "a file belongs to one profile");
                    host->Render();
                    Require(control(L"Dunkel.mkv"), "the added file is listed");
                    auto removeFile = control(L"Dunkel.mkv")->action;
                    removeFile(nullptr);
                    host->Changed();
                    host->Render();
                    Require(!control(L"Dunkel.mkv") && ContentProfiles::Load()[0].files.empty(), "the file is removed");
                    ContentProfiles::PublishPlaying(L"", L"");
                    puts("PASS new profile starts neutral and stays apart from Main (#45)");
                }
                SetEnvironmentVariableW(L"APPDATA", appData);
                std::filesystem::remove_all(folder);
            }
            auto rect = host->m_displayRect;
            rect.left += 10;
            rect.right -= 10;
            rect.top += 6;
            rect.bottom -= 5;
            host->BeginEdit(nullptr, rect, true);
            SetWindowTextW(host->m_edit, L"Wohnzimmer-TV");
            SendMessageW(host->m_edit, WM_KEYDOWN, VK_RETURN, 0);
            SettingsStore::Key key;
            Require(SettingsStore::Open(DisplayProfiles::Key(bId), key) == ERROR_SUCCESS, "renamed key");
            Require(DisplayProfiles::ReadString(key, L"DisplayName") == L"Wohnzimmer-TV",
                    "inline rename persists with Enter");
            host->BeginEdit(nullptr, rect, true);
            SetWindowTextW(host->m_edit, L"Discard this");
            SendMessageW(host->m_edit, WM_KEYDOWN, VK_ESCAPE, 0);
            Require(SettingsStore::Open(DisplayProfiles::Key(bId), key) == ERROR_SUCCESS, "rename cancel key");
            Require(DisplayProfiles::ReadString(key, L"DisplayName") == L"Wohnzimmer-TV", "Escape cancels rename");
            host->BeginEdit(nullptr, rect, true);
            SetWindowTextW(host->m_edit, L"TV after click");
            host->OnLButtonDown(260, 100);
            Require(SettingsStore::Open(DisplayProfiles::Key(bId), key) == ERROR_SUCCESS, "rename click key");
            Require(DisplayProfiles::ReadString(key, L"DisplayName") == L"TV after click",
                    "click outside saves rename without Enter");
            host->BeginEdit(nullptr, rect, true);
            SetWindowTextW(host->m_edit, L"TV after OK focus");
            SetFocus(parent);
            Require(!host->m_edit, "leaving edit for parent button ends rename");
            Require(SettingsStore::Open(DisplayProfiles::Key(bId), key) == ERROR_SUCCESS, "rename focus key");
            Require(DisplayProfiles::ReadString(key, L"DisplayName") == L"TV after OK focus",
                    "focus loss saves rename without Enter");
            host->m_preview = {};
        }
        Direct2DSettingsHost::Destroy(view);
        {
            // Remember Last Page: reopen on the page, tab and scroll position
            // of the last close; switched off, the first page again.
            SetMenuRememberPage(true);
            HWND first = Direct2DSettingsHost::Create(parent, bounds, &s);
            auto* a = reinterpret_cast<Direct2DHostWindow*>(GetWindowLongPtrW(first, GWLP_USERDATA));
            int scaling = -1;
            for (int i = 0; i < int(a->m_pages.size()); ++i)
                if (a->m_pages[size_t(i)].name == L"Scaling")
                    scaling = i;
            Require(scaling > 0, "scaling page for the remembered position");
            const auto tabs = CardTabs(a->m_pages[size_t(scaling)]);
            Require(tabs.size() > 1, "scaling page has several tabs");
            a->m_activePage = scaling;
            a->m_activeCard = int(tabs.size()) - 1;
            a->m_scrollY = 120;
            Direct2DSettingsHost::Destroy(first);
            HWND second = Direct2DSettingsHost::Create(parent, bounds, &s);
            auto* b = reinterpret_cast<Direct2DHostWindow*>(GetWindowLongPtrW(second, GWLP_USERDATA));
            Require(b->m_activePage == scaling && b->m_activeCard == int(tabs.size()) - 1 && b->m_scrollY == 120,
                    "the menu reopens where it was closed");
            Direct2DSettingsHost::Destroy(second);
            SetMenuRememberPage(false);
            HWND third = Direct2DSettingsHost::Create(parent, bounds, &s);
            auto* c = reinterpret_cast<Direct2DHostWindow*>(GetWindowLongPtrW(third, GWLP_USERDATA));
            Require(c->m_activePage == 0 && c->m_activeCard == 0 && c->m_scrollY == 0,
                    "switched off, the menu opens on the first page");
            Direct2DSettingsHost::Destroy(third);
        }
        DestroyWindow(parent);
        printf(
            "Direct2D model: %d controls, %d shader parameters; search, explanations, slider ranges, bindings, reset and ordering passed.\n",
            controls,
            parameters);
        return 0;
    }
    catch (const std::exception& e)
    {
        fprintf(stderr, "Direct2D model FAILED: %s\n", e.what());
        return 1;
    }
}
