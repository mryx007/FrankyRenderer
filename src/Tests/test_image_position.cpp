#include "Renderer/Backend.h"
#include "Renderer/ImagePosition.h"
#include "Settings/SettingsIni.h"
#include <d3d11_1.h>
#include <wrl/client.h>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <thread>
#include <chrono>
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

static void Require(bool ok, const char* text)
{
    if (!ok)
    {
        std::printf("FAIL %s\n", text);
        std::exit(1);
    }
}

// Anamorphic lens: what the lens makes of the squeezed picture must be the
// picture of a screen that is wider by its factor, subtitles included.
static void TestAnamorphic()
{
    PlaceboSettings saved;
    saved.anamorphic = TRUE;
    saved.anamorphicFactor = 1.25f;
    Require(SUCCEEDED(ValidateSettings(saved)) && BackendSettings(saved).anamorphic == 1.25f, "lens factor");
    const auto loaded = SettingsIni::Parse(SettingsIni::Serialize(saved));
    Require(loaded.anamorphic && loaded.anamorphicFactor == 1.25f, "lens INI round trip");
    Require(SUCCEEDED(SaveSettings(saved)) && LoadSettings().anamorphicFactor == 1.25f, "saved lens factor");
    saved.anamorphic = FALSE;
    Require(BackendSettings(saved).anamorphic == 1, "lens off");
    saved.anamorphicFactor = 2.5f;
    Require(FAILED(ValidateSettings(saved)), "impossible lens factor rejected");
    Require(SUCCEEDED(SaveSettings(PlaceboSettings{})), "restore settings");

    constexpr int w = 1280, h = 720, outW = 960, outH = 540, wideW = 1280;
    constexpr float lens = float(wideW) / outW;
    VideoFrame frame;
    frame.width = frame.stride = w;
    frame.height = h;
    frame.aspectX = 16;
    frame.aspectY = 9;
    frame.color = pl_color_space_bt709;

    struct Case
    {
        const char* name;
        int bar;                    // encoded black rows above and below the picture
        bool detect;                // the user's own black bar switches
        std::array<int, 4> margins; // black left, top, right, bottom of the squeezed picture
    };

    // 1280x540 is exactly 16:9 times the factor: it fills the screen.
    for (const Case& c : {Case{"scope film", 90, false, {0, 0, 0, 0}},
                          Case{"scope film, detection on", 90, true, {0, 0, 0, 0}},
                          Case{"16:9 film", 0, false, {120, 0, 120, 0}},
                          Case{"small bars", 20, false, {99, 0, 99, 0}}})
    {
        std::vector<uint8_t> source(w * h * 3 / 2, 128);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const double r = std::hypot(x - w / 2, y - h / 2);
                source[size_t(y) * w + x] =
                    y < c.bar || y >= h - c.bar ? uint8_t(16) : uint8_t(130 + 60 * std::sin(r / 25));
            }
        const auto render = [&](int width, float factor, bool subtitles)
        {
            PlaceboBackend backend;
            RenderSettings settings;
            settings.peakDetect = settings.colorAdjustment = false;
            settings.anamorphic = lens;
            settings.blackBars.enabled = c.detect || factor == 1;
            settings.blackBars.crop = TRUE;
            Require(SUCCEEDED(backend.SetSettings(settings)), "lens settings");
            if (subtitles)
                backend.SetOverlayPainter(
                    [&](ID3D11Device*, ID3D11DeviceContext* context, int paintW, int paintH, const RECT& video)
                    {
                        Require(paintW == wideW && paintH == outH && video.right <= wideW, "subtitle view");
                        Microsoft::WRL::ComPtr<ID3D11RenderTargetView> view;
                        Microsoft::WRL::ComPtr<ID3D11DeviceContext1> context1;
                        context->OMGetRenderTargets(1, &view, nullptr);
                        Require(SUCCEEDED(context->QueryInterface(IID_PPV_ARGS(&context1))), "context");
                        const float white[4] = {1, 1, 1, 1};
                        const D3D11_RECT text = {video.left + 200, 440, video.right - 200, 500};
                        context1->ClearView(view.Get(), white, &text, 1);
                        return S_OK;
                    });
            Require(SUCCEEDED(backend.Upload(frame, source.data(), source.size())), "upload lens picture");
            std::vector<uint8_t> pixels;
            for (const auto until = GetTickCount64() + 5000; !backend.BlackBars().measured && GetTickCount64() < until;)
                Require(SUCCEEDED(backend.RenderOffscreen(width, outH, pixels, false, 8, false, factor)), "measure");
            Require(backend.BlackBars().measured, "bars measured without the user's switches");
            Require(SUCCEEDED(backend.RenderOffscreen(width, outH, pixels, false, 8, false, factor)), "lens picture");
            return pixels;
        };
        for (const bool subtitles : {false, true})
        {
            const auto squeezed = render(outW, lens, subtitles), wide = render(wideW, 1, subtitles);
            const auto lit = [&](int x, int y) { return squeezed[(size_t(y) * outW + x) * 4 + 1] > 25; };
            std::array<int, 4> margins = {};
            while (margins[0] < outW / 2 && !lit(margins[0], outH / 2))
                ++margins[0];
            while (margins[1] < outH / 2 && !lit(outW / 2, margins[1]))
                ++margins[1];
            while (margins[2] < outW / 2 && !lit(outW - 1 - margins[2], outH / 2))
                ++margins[2];
            while (margins[3] < outH / 2 && !lit(outW / 2, outH - 1 - margins[3]))
                ++margins[3];
            // Widen the squeezed picture like the lens and compare.
            double difference = 0;
            for (int y = 0; y < outH; ++y)
                for (int x = 0; x < wideW; ++x)
                {
                    const float at = std::clamp((x + .5f) / lens - .5f, 0.f, outW - 1.f);
                    const int left = int(at), right = std::min(left + 1, outW - 1);
                    const float part = at - left;
                    const float value = squeezed[(size_t(y) * outW + left) * 4 + 1] * (1 - part) +
                                        squeezed[(size_t(y) * outW + right) * 4 + 1] * part;
                    difference += std::abs(value - wide[(size_t(y) * wideW + x) * 4 + 1]);
                }
            difference /= double(wideW) * outH;
            printf("lens, %s%s: margins L %d, T %d, R %d, B %d, difference %.3f of 255\n",
                   c.name,
                   subtitles ? " with subtitles" : "",
                   margins[0],
                   margins[1],
                   margins[2],
                   margins[3],
                   difference);
            for (int i = 0; i < 4; ++i)
                // The detector keeps a few black rows as a safety margin.
                Require(std::abs(margins[i] - c.margins[i]) <= 8, "margins of the squeezed picture");
            Require(difference < 1, "the lens shows the picture of a wider screen");
        }
    }
    puts("PASS anamorphic lens");
}

// Every black bar option with the lens: widened again, the picture must be the
// one the same options give on a screen wider by the factor.
static void TestLensOptions(int only = -1)
{
    constexpr int w = 1280, h = 720, outW = 960, outH = 540, wideW = 1280;
    constexpr float lens = float(wideW) / outW;
    VideoFrame frame;
    frame.width = frame.stride = w;
    frame.height = h;
    frame.aspectX = 16;
    frame.aspectY = 9;
    frame.color = pl_color_space_bt709;
    const auto film = [&](int barX, int barY, bool caption)
    {
        std::vector<uint8_t> source(w * h * 3 / 2, 128);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const bool black = x < barX || x >= w - barX || y < barY || y >= h - barY;
                const double r = std::hypot(x - w * .4, y - h * .45);
                source[size_t(y) * w + x] = black ? uint8_t(16) : uint8_t(130 + 60 * std::sin(r / 25));
                if (caption && y >= h - 45 && y < h - 15 && x >= 420 && x < 860)
                    source[size_t(y) * w + x] = 235;
            }
        return source;
    };

    struct Screen
    {
        PlaceboBackend backend;
        int width;
        float factor;
        std::vector<uint8_t> pixels;

        void Render(bool player = false)
        {
            Require(SUCCEEDED(backend.RenderOffscreen(width, outH, pixels, false, 8, player, factor)), "lens render");
        }
    };

    int compared = 0, failed = 0;
    double worst = 0;
    const auto compare = [&](Screen& squeezed, Screen& wide, const std::string& name)
    {
        double sum = 0;
        int distant = 0;
        for (int y = 0; y < outH; ++y)
            for (int x = 0; x < wideW; ++x)
            {
                const float at = std::clamp((x + .5f) / lens - .5f, 0.f, outW - 1.f);
                const int left = int(at), right = std::min(left + 1, outW - 1);
                const float part = at - left;
                const double off = std::abs(squeezed.pixels[(size_t(y) * outW + left) * 4 + 1] * (1 - part) +
                                            squeezed.pixels[(size_t(y) * outW + right) * 4 + 1] * part -
                                            wide.pixels[(size_t(y) * wideW + x) * 4 + 1]);
                sum += off;
                distant += off > 60;
            }
        const double mean = sum / (double(wideW) * outH), distantShare = 100. * distant / (double(wideW) * outH);
        const bool ok = mean < 1 && distantShare < .3;
        ++compared;
        failed += !ok;
        worst = std::max(worst, mean);
        if (!ok)
            printf("DIFFERENT %s: %.3f of 255, %.2f %% far off\n", name.c_str(), mean, distantShare);
    };
    RenderSettings base;
    base.peakDetect = base.colorAdjustment = false;
    base.anamorphic = lens;
    // The wide screen always detects and crops, as the lens does by itself.
    const auto apply = [&](Screen& screen, RenderSettings settings)
    {
        if (screen.factor == 1)
            settings.blackBars.enabled = settings.blackBars.crop = TRUE;
        Require(SUCCEEDED(screen.backend.SetSettings(settings)), "lens option settings");
    };
    const auto settle = [&](Screen& screen, auto done)
    {
        screen.Render(); // new settings and pictures only count from here
        for (const auto until = GetTickCount64() + 6000; !done(screen.backend.BlackBars()) && GetTickCount64() < until;)
        {
            screen.Render();
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        const bool ok = done(screen.backend.BlackBars());
        screen.Render();
        return ok;
    };
    const auto measured = [](const BlackBarStatus& s) { return s.measured; };
    const auto protecting = [](const BlackBarStatus& s) { return s.protectingSubtitles; };

    struct Film
    {
        const char* name;
        int barX, barY;
    };

    constexpr Film films[] = {{"scope", 0, 90},
                              {"16:9", 0, 0},
                              {"small bars", 0, 20},
                              {"near scope", 0, 84},
                              {"4:3", 160, 0},
                              {"bars on all sides", 80, 60}};
    for (const Film& f : films)
        for (const bool caption : {false, true})
            for (const int angle : {0, 90, 180})
            {
                if (only >= 0 && &f != films + only)
                    continue;
                if ((caption && f.barY < 60) || (caption && angle == 90))
                    continue;
                Screen squeezed{.width = outW, .factor = lens}, wide{.width = wideW, .factor = 1};
                std::vector<std::vector<uint8_t>> shapes;
                for (const int keep : {1, 0})
                    for (const int zoom : {0, 1, 2})
                        for (const int position : {0, 1, 2})
                            for (const int user : {0, 1, 2})
                            {
                                if (user != 0 && position == 2)
                                    continue;
                                RenderSettings settings = base;
                                settings.blackBars.enabled = user != 0;
                                settings.blackBars.crop = user != 1;
                                settings.blackBars.keepSubtitles = keep;
                                settings.blackBars.zoom = zoom;
                                settings.imagePosition = position;
                                const bool first = !squeezed.backend.BlackBars().measured;
                                for (Screen* screen : {&squeezed, &wide})
                                {
                                    apply(*screen, settings);
                                    if (first)
                                    {
                                        Require(SUCCEEDED(screen->backend.SetRotation(angle)), "rotation");
                                        const auto clean = film(f.barX, f.barY, false);
                                        Require(SUCCEEDED(screen->backend.Upload(frame, clean.data(), clean.size())),
                                                "upload");
                                        Require(settle(*screen, measured), "bars measured");
                                        const auto shown = film(f.barX, f.barY, caption);
                                        Require(SUCCEEDED(screen->backend.Upload(frame, shown.data(), shown.size())),
                                                "upload");
                                    }
                                    Require(settle(*screen, measured), "bars still measured");
                                    if (caption && keep)
                                        Require(settle(*screen, protecting), "caption seen");
                                }
                                if (std::find(shapes.begin(), shapes.end(), wide.pixels) == shapes.end())
                                    shapes.push_back(wide.pixels);
                                compare(squeezed,
                                        wide,
                                        std::string(f.name) + (caption ? " + caption" : "") + ", angle " +
                                            std::to_string(angle) + ", keep " + std::to_string(keep) + ", zoom " +
                                            std::to_string(zoom) + ", position " + std::to_string(position) +
                                            ", user switches " + std::to_string(user));
                            }
                printf("lens options, %s%s, angle %d: %zu different pictures\n",
                       f.name,
                       caption ? " + caption" : "",
                       angle,
                       shapes.size());
            }

    // Follow Changing Black Bars: scope, IMAX scene without bars, scope again.
    for (const int zoom : {0, 1, 2})
    {
        if (only >= 0 && only < 6)
            break;
        Screen squeezed{.width = outW, .factor = lens}, wide{.width = wideW, .factor = 1};
        RenderSettings settings = base;
        settings.blackBars.dynamic = TRUE;
        settings.blackBars.zoom = zoom;
        for (const int bar : {90, 0, 90})
        {
            for (Screen* screen : {&squeezed, &wide})
            {
                apply(*screen, settings);
                const auto source = film(0, bar, false);
                Require(SUCCEEDED(screen->backend.Upload(frame, source.data(), source.size())), "upload");
                const bool followed = settle(*screen,
                                             [bar](const BlackBarStatus& s)
                                             { return s.measured && std::abs(int(s.active.top) - bar) <= 8; });
                Require(followed, "changing bars followed");
            }
            compare(squeezed, wide, "changing bars " + std::to_string(bar) + ", zoom " + std::to_string(zoom));
        }
    }

    // A frame the player chose: zoomed in, stretched, normal size.
    for (const RECT& r : {RECT{-240, -135, 1200, 675}, RECT{-100, -50, 1060, 590}, RECT{320, 180, 640, 360}})
    {
        if (only >= 0 && only < 6)
            break;
        Screen squeezed{.width = outW, .factor = lens}, wide{.width = wideW, .factor = 1};
        constexpr int shift = (wideW - outW) / 2;
        const auto source = film(0, 90, false);
        for (Screen* screen : {&squeezed, &wide})
        {
            apply(*screen, base);
            Require(SUCCEEDED(screen->backend.Upload(frame, source.data(), source.size())), "upload");
            const int by = screen->factor == 1 ? shift : 0;
            screen->backend.SetGeometry(RECT{}, RECT{r.left + by, r.top, r.right + by, r.bottom});
            Require(settle(*screen, measured), "bars measured");
            screen->Render(true);
        }
        compare(squeezed, wide, "player frame " + std::to_string(r.left) + "," + std::to_string(r.top));
    }
    printf("lens options: %d combinations, %d different, worst %.3f of 255\n", compared, failed, worst);
    Require(failed == 0, "every black bar option works with the lens");
    puts("PASS lens with every black bar option");
}

// Every packaged shader with the lens, against the wider screen. Run by hand
// with --lens-shaders CASE [FOLDER [FIRST]]; needs shaders\PlayKit next to the test.
static void TestLensShaders(int number, const char* folder, int first)
{
    struct Case
    {
        const char* name;
        int w, h, bar;
    };

    constexpr Case cases[] = {{"enlarged, scope", 480, 270, 34},
                              {"enlarged, 16:9", 480, 270, 0},
                              {"same size, scope", 960, 540, 68},
                              {"same size, 16:9", 960, 540, 0},
                              {"reduced, scope", 1920, 1080, 136},
                              {"reduced, 16:9", 1920, 1080, 0}};
    const Case& c = cases[number];
    constexpr int outW = 960, outH = 540, wideW = 1280;
    constexpr float lens = float(wideW) / outW;
    VideoFrame frame;
    frame.width = frame.stride = c.w;
    frame.height = c.h;
    frame.aspectX = 16;
    frame.aspectY = 9;
    frame.color = pl_color_space_bt709;
    std::vector<uint8_t> source(size_t(c.w) * c.h * 3 / 2, 128);
    const double size = c.w / 960.;
    unsigned seed = 1;
    const auto noise = [&] { return int((seed = seed * 1664525 + 1013904223) >> 24) % 9 - 4; };
    for (int y = 0; y < c.h; ++y)
        for (int x = 0; x < c.w; ++x)
        {
            const double u = x / size, v = y / size;
            int value = 60 + int(u / 12); // gradient
            if (u < 320)
                value = 120 + int(70 * std::sin(std::hypot(u - 160, v - 270) / 5)) + noise(); // fine rings, noise
            else if (u > 640)
                value = (int(u / 24) + int(v / 24)) % 2 ? 190 : 50; // hard edges
            source[size_t(y) * c.w + x] = y < c.bar || y >= c.h - c.bar ? uint8_t(16) : uint8_t(value);
        }
    for (int y = c.bar / 2; y < (c.h - c.bar) / 2; ++y)
        for (int x = 0; x < c.w / 2; ++x)
        {
            uint8_t* uv = &source[size_t(c.w) * c.h + size_t(y) * c.w + x * 2];
            const double u = x * 2 / size, v = y * 2 / size;
            uv[0] = uint8_t(128 + 50 * std::sin(u / 30));
            uv[1] = uint8_t((int(u / 48) + int(v / 48)) % 2 ? 90 : 160);
        }
    const auto draw = [&](int shader, int width, float factor)
    {
        PlaceboBackend backend;
        RenderSettings settings;
        settings.peakDetect = settings.colorAdjustment = false;
        settings.ditherMethod = 3;
        settings.anamorphic = lens;
        settings.blackBars.enabled = settings.blackBars.crop = TRUE;
        if (shader >= 0)
            settings.userShaders.shaders[shader].enabled = 1;
        Require(SUCCEEDED(backend.SetSettings(settings)), "shader settings");
        Require(SUCCEEDED(backend.Upload(frame, source.data(), source.size())), "upload shader picture");
        std::vector<uint8_t> pixels, before;
        for (const auto until = GetTickCount64() + 40000; !backend.BlackBars().measured && GetTickCount64() < until;)
            Require(SUCCEEDED(backend.RenderOffscreen(width, outH, pixels, false, 8, false, factor)), "measure");
        Require(backend.BlackBars().measured, "bars measured");
        for (int i = 0; i < 20 && (i < 3 || pixels != before); ++i)
        {
            before = pixels;
            Require(SUCCEEDED(backend.RenderOffscreen(width, outH, pixels, false, 8, false, factor)), "shader picture");
        }
        return pixels;
    };
    const auto widen = [&](const std::vector<uint8_t>& squeezed)
    {
        std::vector<uint8_t> out(size_t(wideW) * outH * 4, 255);
        for (int y = 0; y < outH; ++y)
            for (int x = 0; x < wideW; ++x)
            {
                const float at = std::clamp((x + .5f) / lens - .5f, 0.f, outW - 1.f);
                const int left = int(at), right = std::min(left + 1, outW - 1);
                for (int p = 0; p < 3; ++p)
                    out[(size_t(y) * wideW + x) * 4 + p] =
                        uint8_t(squeezed[(size_t(y) * outW + left) * 4 + p] * (1 - at + left) +
                                squeezed[(size_t(y) * outW + right) * 4 + p] * (at - left) + .5f);
            }
        return out;
    };
    const auto difference = [](const std::vector<uint8_t>& a, const std::vector<uint8_t>& b)
    {
        double sum = 0;
        for (size_t i = 0; i < a.size(); ++i)
            sum += i % 4 == 3 ? 0 : std::abs(a[i] - b[i]);
        return sum / (double(a.size()) * .75);
    };
    const auto plain = draw(-1, outW, lens), plainWide = draw(-1, wideW, 1);
    const auto plainLens = widen(plain);
    printf("%-18s %-30s lens/wide %6.3f\n", c.name, "no shader", difference(plainLens, plainWide));
    for (int id = first; id < ShaderBuiltinCount; ++id)
    {
        const auto squeezed = draw(id, outW, lens), wide = draw(id, wideW, 1);
        const auto seen = widen(squeezed);
        printf("%-18s %-30s lens/wide %6.3f  effect lens %6.3f wide %6.3f\n",
               c.name,
               ShaderCatalog[id].file,
               difference(seen, wide),
               difference(squeezed, plain),
               difference(wide, plainWide));
        if (folder)
        {
            std::ofstream file(std::string(folder) + "/" + std::to_string(number) + "_" + ShaderCatalog[id].file +
                                   ".rgba",
                               std::ios::binary);
            file.write(reinterpret_cast<const char*>(seen.data()), std::streamsize(seen.size()));
            file.write(reinterpret_cast<const char*>(wide.data()), std::streamsize(wide.size()));
        }
    }
}

// Shaders that compare colours with the source must look at the cropped place:
// PixelClipper read the encoded bars and turned the picture's edges grey.
static void TestCroppedChromaShaders()
{
    constexpr int w = 640, h = 360, outW = 1280, outH = 720;

    struct Format
    {
        const char* name;
        PixelFormat format;
        int chromaRows;
    };

    for (const Format& f : {Format{"4:2:0", PixelFormat::NV12, h / 2}, Format{"4:2:2", PixelFormat::NV16, h}})
        for (const auto& [barX, barY] : {std::pair{0, 0}, std::pair{0, 48}, std::pair{80, 0}, std::pair{40, 40}})
        {
            VideoFrame frame;
            frame.width = frame.stride = w;
            frame.height = h;
            frame.aspectX = 16;
            frame.aspectY = 9;
            frame.format = f.format;
            frame.color = pl_color_space_bt709;
            const int step = h / f.chromaRows;
            const auto black = [&](int x, int y) { return x < barX || x >= w - barX || y < barY || y >= h - barY; };
            std::vector<uint8_t> source(size_t(w) * (h + f.chromaRows), 128);
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                    source[size_t(y) * w + x] = black(x, y) ? uint8_t(16) : uint8_t(110 + x / 12);
            for (int y = 0; y < f.chromaRows; ++y)
                for (int x = 0; x < w; ++x)
                    if (!black(x, y * step))
                        source[size_t(w) * (h + y) + x] = (x / 32 + y * step / 32) % 2 ? 90 : 170;
            const auto draw = [&](const char* shader)
            {
                PlaceboBackend backend;
                RenderSettings settings;
                settings.peakDetect = settings.colorAdjustment = false;
                settings.ditherMethod = 3;
                settings.blackBars.enabled = settings.blackBars.crop = TRUE;
                for (int id = 0; shader && id < ShaderBuiltinCount; ++id)
                    settings.userShaders.shaders[id].enabled = !std::strcmp(ShaderCatalog[id].file, shader);
                Require(SUCCEEDED(backend.SetSettings(settings)), "chroma shader settings");
                Require(SUCCEEDED(backend.Upload(frame, source.data(), source.size())), "upload chroma picture");
                std::vector<uint8_t> pixels;
                const auto until = GetTickCount64() + 20000;
                do
                    Require(SUCCEEDED(backend.RenderOffscreen(outW, outH, pixels)), "chroma picture");
                while (!backend.BlackBars().measured && GetTickCount64() < until);
                Require(backend.BlackBars().measured, "bars measured");
                Require(SUCCEEDED(backend.RenderOffscreen(outW, outH, pixels)), "cropped chroma picture");
                return pixels;
            };
            const auto plain = draw(nullptr);
            for (const char* shader : {"PixelClipper_RT.glsl", "KrigBilateral.glsl", "CfL_Prediction_RT.glsl"})
            {
                const auto shown = draw(shader);
                double sum = 0;
                for (size_t i = 0; i < shown.size(); ++i)
                    sum += std::abs(shown[i] - plain[i]);
                sum /= double(shown.size()) * .75;
                printf("chroma %s, bars %d,%d, %s: changes %.3f of 255\n", f.name, barX, barY, shader, sum);
                Require(shown != plain, "the shader runs");
                Require(sum < 4, "a chroma shader keeps the colours of a cropped picture");
            }
        }
    puts("PASS chroma shaders with cropped bars");
}

int main(int argc, char** argv)
{
    if (argc == 2 && !std::strcmp(argv[1], "--chroma"))
    {
        TestCroppedChromaShaders();
        return 0;
    }
    if (argc >= 3 && !std::strcmp(argv[1], "--lens-shaders"))
    {
        TestLensShaders(
            std::clamp(std::atoi(argv[2]), 0, 5), argc > 3 ? argv[3] : nullptr, argc > 4 ? std::atoi(argv[4]) : 0);
        return 0;
    }
    if (argc == 3 && !std::strcmp(argv[1], "--lens"))
    {
        // One film (0 to 5) or the rest (6), so that parts can run at once.
        TestLensOptions(std::atoi(argv[2]));
        return 0;
    }
    TestAnamorphic();
    if (argc == 2 && !std::strcmp(argv[1], "--lens"))
    {
        TestLensOptions();
        return 0;
    }
    // The other films take a minute: --lens.
    TestLensOptions(0);
    TestLensOptions(6);
    TestCroppedChromaShaders();
    for (int position : {0, 1, 2})
    {
        PlaceboSettings saved;
        saved.imagePosition = position;
        Require(SUCCEEDED(ValidateSettings(saved)), "valid position");
        Require(SettingsIni::Parse(SettingsIni::Serialize(saved)).imagePosition == position, "INI round trip");
        Require(BackendSettings(saved).imagePosition == position, "backend setting");
        Require(SUCCEEDED(SaveSettings(saved)) && LoadSettings().imagePosition == position, "saved position");
    }
    PlaceboSettings invalid;
    invalid.imagePosition = 3;
    Require(FAILED(ValidateSettings(invalid)), "invalid position rejected");
    Require(SettingsIni::Parse("[FrankyRenderer]\nFormatVersion=1\n").imagePosition == 0, "old INI defaults to center");
    for (int angle : {0, 90, 180, 270})
    {
        pl_rect2df source = {0, 0, 192, 108}, bottom = {0, 20, 192, 128};
        RECT active = {0, 0, 192, 108};
        AlignImageVertically(bottom, source, active, angle, 1, 160);
        Require(bottom.y1 == 160 && bottom.y0 == 52, "rotated bottom alignment");
        AlignImageVertically(bottom, source, active, angle, 2, 160);
        Require(bottom.y0 == 0 && bottom.y1 == 108, "top alignment does not resize");
    }
    {
        // Fill Small Bars Only (issue 120) on a 3440x1440 screen: near ratios
        // fill it, others keep every pixel; the safety margin is hidden too.
        const auto zoom = [](float ratio, float w, float h, float edge = 0)
        { return SmallBarsZoom(std::min(w, h * ratio), std::min(h, w / ratio), w, h, 0, edge); };
        Require(std::abs(zoom(2.35f, 3440, 1440) - 1.0166f) < .001f, "2.35:1 fills 3440x1440");
        Require(std::abs(zoom(2.4f, 3440, 1440) - 1.0047f) < .001f, "2.40:1 fills 3440x1440");
        Require(zoom(2.2f, 3440, 1440) == 1 && zoom(16 / 9.f, 3440, 1440) == 1, "large side bars stay");
        Require(zoom(1.85f, 3840, 2160) > 1.03f && zoom(2.f, 3840, 2160) == 1, "1.85:1 fills a 16:9 screen, 2:1 not");
        Require(zoom(16 / 9.f, 3840, 2160) == 1, "a picture that fits stays as it is");
        Require(zoom(3440 / 1440.f, 3440, 1440, .01f) > 1.01f, "the safety margin is hidden");
        PlaceboSettings saved;
        saved.blackBars.zoom = 2;
        Require(SUCCEEDED(ValidateSettings(saved)), "Fill Small Bars Only is valid");
        Require(SettingsIni::Parse(SettingsIni::Serialize(saved)).blackBars.zoom == 2, "zoom INI round trip");
        saved.blackBars.zoom = 3;
        Require(FAILED(ValidateSettings(saved)), "unknown zoom mode rejected");

        constexpr int w = 640, h = 360, top = 48;
        VideoFrame frame;
        frame.width = frame.stride = w;
        frame.height = h;
        frame.aspectX = 16;
        frame.aspectY = 9;
        frame.color = pl_color_space_bt709;
        std::vector<uint8_t> source(w * h * 3 / 2, 128), pixels;
        std::fill(source.begin(), source.begin() + w * h, uint8_t(16));
        std::fill(source.begin() + w * top, source.begin() + w * (h - top), uint8_t(110));
        // The black pixels at the left, top, right and bottom edge.
        const auto bars = [&](int mode, int outW, int outH)
        {
            PlaceboBackend backend;
            RenderSettings settings;
            settings.peakDetect = settings.colorAdjustment = false;
            settings.blackBars.enabled = settings.blackBars.crop = TRUE;
            settings.blackBars.zoom = mode;
            Require(SUCCEEDED(backend.SetSettings(settings)), "zoom mode settings");
            Require(SUCCEEDED(backend.Upload(frame, source.data(), source.size())), "upload zoom mode video");
            for (const auto until = GetTickCount64() + 5000; !backend.BlackBars().measured && GetTickCount64() < until;)
                Require(SUCCEEDED(backend.RenderOffscreen(outW, outH, pixels)), "zoom mode measuring");
            Require(backend.BlackBars().measured && SUCCEEDED(backend.RenderOffscreen(outW, outH, pixels)),
                    "zoom mode picture");
            const auto lit = [&](int x, int y) { return pixels[(size_t(y) * outW + x) * 4 + 1] > 80; };
            int l = 0, t = 0, r = 0, b = 0;
            while (l < outW / 2 && !lit(l, outH / 2))
                ++l;
            while (r < outW / 2 && !lit(outW - 1 - r, outH / 2))
                ++r;
            while (t < outH / 2 && !lit(outW / 2, t))
                ++t;
            while (b < outH / 2 && !lit(outW / 2, outH - 1 - b))
                ++b;
            printf("zoom mode %d at %dx%d: bars L %d, T %d, R %d, B %d\n", mode, outW, outH, l, t, r, b);
            return std::array<int, 4>{l, t, r, b};
        };
        const std::array<int, 4> none = {};
        Require(bars(0, 1000, 424) != none, "Fit keeps small bars");
        Require(bars(2, 1000, 424) == none, "Fill Small Bars Only hides small bars");
        Require(bars(1, 640, 360)[1] <= 4, "Fill covers a 16:9 screen up to the safety margin");
        Require(bars(2, 640, 360) == bars(0, 640, 360), "Fill Small Bars Only keeps large bars like Fit");
        puts("PASS Fill Small Bars Only");
    }
    for (const bool overTop : {false, true})
    {
        PlaceboBackend scope;
        RenderSettings defaults;
        defaults.peakDetect = defaults.colorAdjustment = false;
        defaults.ditherMethod = 3;
        defaults.statisticsOverBottomBar = false; // inside the picture: never over the encoded bars
        defaults.statisticsOverTopBar = overTop;  // or from the top of the window
        Require(SUCCEEDED(scope.SetSettings(defaults)), "scope playback with regular crop options disabled");
        constexpr int w = 640, h = 360, top = 48, bottom = h - top;
        VideoFrame frame;
        frame.width = frame.stride = w;
        frame.height = h;
        frame.aspectX = 16;
        frame.aspectY = 9;
        frame.color = pl_color_space_bt709;
        std::vector<uint8_t> source(w * h * 3 / 2, 128);
        std::fill(source.begin(), source.begin() + w * h, uint8_t(16));
        std::fill(source.begin() + w * top, source.begin() + w * bottom, uint8_t(110));
        Require(SUCCEEDED(scope.Upload(frame, source.data(), source.size())), "upload letterboxed scope video");
        std::vector<uint8_t> baseline, pixels;
        Require(SUCCEEDED(scope.RenderOffscreen(w, h, baseline)), "scope playback without statistics");
        Require(!scope.BlackBars().measured, "scope analysis is off until statistics appear");
        // The control channel's ratio: measured on request, the picture stays as it is.
        Require(scope.PictureRatio() == 0, "no ratio before it is measured");
        scope.RequestStatistics();
        const auto measureUntil = GetTickCount64() + 5000;
        while (!scope.BlackBars().measured && GetTickCount64() < measureUntil)
            Require(SUCCEEDED(scope.RenderOffscreen(w, h, pixels)), "scope playback while the ratio is measured");
        const double shape = double(w) / (bottom - top);
        printf("ratio %.3f of %.3f\n", scope.PictureRatio(), shape);
        Require(std::abs(scope.PictureRatio() / shape - 1) < .01, "ratio of the picture without its bars");
        Require(pixels == baseline, "measuring the ratio changes no pixel");
        scope.ShowStatistics(true);
        const auto until = GetTickCount64() + 5000;
        bool visible = false;
        do
        {
            Require(SUCCEEDED(scope.RenderOffscreen(w, h, pixels)), "scope playback with statistics");
            if (scope.BlackBars().measured)
            {
                int first = h, last = -1;
                for (int y = 0; y < h; ++y)
                {
                    const auto from = size_t(y) * w * 4;
                    if (!std::equal(pixels.begin() + from, pixels.begin() + from + w * 4, baseline.begin() + from))
                    {
                        first = std::min(first, y);
                        last = y;
                    }
                }
                // The detector uses a small safety margin around the content. Over
                // the black top bar only the text changes pixels.
                visible = (overTop ? first < top / 2 : first >= top - 4 && first < top + 8) && last > top &&
                          last < bottom + 4;
            }
            if (!visible)
                std::this_thread::sleep_for(std::chrono::milliseconds(15));
        } while (!visible && GetTickCount64() < until);
        Require(visible,
                overTop ? "Statistics Over Top Bar: Ctrl+J starts at the top of the window"
                        : "Ctrl+J follows the detected bounds without zooming or drawing over the encoded bars");
        scope.ShowStatistics(false);
        Require(SUCCEEDED(scope.RenderOffscreen(w, h, pixels)) && pixels == baseline,
                "disabling Ctrl+J restores the identical video frame");
        puts("PASS active picture scope statistics");
    }
    {
        // A portrait video: in a wide view Ctrl+J sits in the black bar left
        // of the picture, right against it; in a narrower one it slides in.
        PlaceboBackend portrait;
        RenderSettings defaults;
        defaults.peakDetect = defaults.colorAdjustment = false;
        defaults.ditherMethod = 3;
        Require(SUCCEEDED(portrait.SetSettings(defaults)), "portrait settings");
        constexpr int h = 360;
        VideoFrame frame;
        frame.width = frame.stride = 108;
        frame.height = 192;
        frame.aspectX = 9;
        frame.aspectY = 16;
        frame.color = pl_color_space_bt709;
        std::vector<uint8_t> source(108 * 192 * 3 / 2, 128);
        std::fill(source.begin(), source.begin() + 108 * 192, uint8_t(110));
        Require(SUCCEEDED(portrait.Upload(frame, source.data(), source.size())), "upload portrait video");
        // The picture's left edge and the columns Ctrl+J changes at width w.
        const auto measure = [&](int w, int& left, int& first, int& last)
        {
            std::vector<uint8_t> baseline, pixels;
            portrait.ShowStatistics(false);
            Require(SUCCEEDED(portrait.RenderOffscreen(w, h, baseline)), "portrait without statistics");
            left = w;
            for (int x = 0; x < w && left == w; ++x)
                if (baseline[(size_t(h / 2) * w + x) * 4 + 1] > 20)
                    left = x;
            portrait.ShowStatistics(true);
            first = w, last = -1;
            for (const auto until = GetTickCount64() + 5000; GetTickCount64() < until;)
            {
                Require(SUCCEEDED(portrait.RenderOffscreen(w, h, pixels)), "portrait with statistics");
                first = w, last = -1;
                for (int y = 0; y < h; ++y)
                    for (int x = 0; x < w; ++x)
                        if (memcmp(&pixels[(size_t(y) * w + x) * 4], &baseline[(size_t(y) * w + x) * 4], 4))
                            first = std::min(first, x), last = std::max(last, x);
                if (last >= 0)
                    break;
                std::this_thread::sleep_for(std::chrono::milliseconds(15));
            }
        };
        int left = 0, first = 0, last = 0;
        measure(1400, left, first, last);
        Require(last >= 0 && last < left && left - last < 24,
                "Ctrl+J of a portrait video sits in the black bar left of the picture");
        const int wideLeft = left, wideWidth = last - first;
        measure(500, left, first, last);
        Require(last > left && first < 24 && std::abs((last - first) - wideWidth) < 24 && left < wideLeft,
                "Ctrl+J slides into the picture at its size as the black bar narrows");
        puts("PASS portrait statistics in the left black bar, sliding into the picture");
    }
    PlaceboBackend backend;
    RenderSettings settings;
    settings.peakDetect = settings.colorAdjustment = false;
    settings.ditherMethod = 3;
    settings.imagePosition = 2;
    settings.blackBars.keepSubtitles = TRUE;
    settings.blackBars.delay = 0;
    Require(SUCCEEDED(backend.SetSettings(settings)), "settings");
    VideoFrame frame;
    frame.width = frame.stride = 192;
    frame.height = 108;
    frame.aspectX = 16;
    frame.aspectY = 9;
    frame.color = pl_color_space_bt709;
    std::vector<uint8_t> input(192 * 108 * 3 / 2, 128);
    auto upload = [&](bool caption, bool upper = false)
    {
        std::fill(input.begin(), input.begin() + 192 * 108, uint8_t(16));
        for (int y = 16; y < 92; ++y)
            for (int x = 0; x < 192; ++x)
                input[y * 192 + x] = uint8_t(110);
        if (caption)
            for (int y = 98; y < 104; ++y)
                for (int x = 72; x < 120; ++x)
                    input[y * 192 + x] = uint8_t(235);
        if (upper)
            for (int y = 4; y < 10; ++y)
                for (int x = 72; x < 120; ++x)
                    input[y * 192 + x] = uint8_t(235);
        Require(SUCCEEDED(backend.Upload(frame, input.data(), input.size())), "upload");
    };
    std::vector<uint8_t> pixels;
    // With crop, the player sends its default video frame (touch window from
    // inside) for the output size; other frames are drawn without cropping.
    bool insideFrame = false;
    auto render = [&](int h)
    {
        if (insideFrame)
            backend.SetGeometry(RECT{}, h == 108 ? RECT{0, 0, 192, 108} : RECT{25, 0, 167, h});
        Require(SUCCEEDED(backend.RenderOffscreen(192, h, pixels, false, 8, true)), "GPU render");
    };
    auto green = [&](int x, int y) { return int(pixels[(y * 192 + x) * 4 + 1]); };
    upload(false);
    // The player's zoom fills the scope screen by width, with the encoded
    // letterboxing extending beyond its edges.
    backend.SetGeometry(RECT{}, RECT{0, 0, 192, 108});
    for (int i = 0; i < 20 && !backend.BlackBars().measured; ++i)
    {
        render(80);
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }
    Require(backend.BlackBars().measured, "automatic detection when crop is disabled");
    render(80);
    Require(green(96, 3) > 50, "top alignment removes encoded top bar");
    const auto stablePicture = pixels;
    settings.blackBars.delay = 2;
    Require(SUCCEEDED(backend.SetSettings(settings)), "change detection stability while playing");
    render(80);
    Require(backend.BlackBars().measured && pixels == stablePicture,
            "changing stability preserves measured crop and picture size");
    const int before = green(96, 72);
    upload(true);
    for (int i = 0; i < 15 && !backend.BlackBars().protectingSubtitles; ++i)
    {
        render(80);
        std::this_thread::sleep_for(std::chrono::milliseconds(35));
    }
    Require(backend.BlackBars().protectingSubtitles, "embedded subtitle detected");
    render(80);
    Require(green(96, 72) > before + 80, "original white subtitle pixels overlaid at bottom");
    Require(green(20, 72) < 8, "original black bar covers the movie behind subtitle");
    Require(green(96, 4) > 50 && green(96, 40) > 50, "movie remains shifted and unchanged outside bar");
    // A player can omit blank rows in its source rectangle. Embedded caption
    // protection still needs the full decoded bar, including the bottom margin.
    backend.SetGeometry(RECT{0, 0, 192, 105}, RECT{0, 0, 192, 108});
    render(80);
    Require(green(96, 77) < 8, "player source crop must not remove the subtitle bottom margin");
    insideFrame = true;
    // Cropping must use the movie bounds, not jump when captions appear.
    settings.blackBars.enabled = TRUE;
    Require(SUCCEEDED(backend.SetSettings(settings)), "enable automatic crop");
    for (int i = 0; i < 20; ++i)
    {
        render(80);
        if (backend.BlackBars().measured && backend.BlackBars().protectingSubtitles)
            break;
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }
    render(80);
    Require(green(96, 72) > 180 && green(20, 72) < 8, "caption overlay with automatic crop");
    settings.imagePosition = 0;
    Require(SUCCEEDED(backend.SetSettings(settings)), "centered automatic crop");
    render(80);
    Require(green(96, 72) > 180 && green(96, 77) < 8,
            "centered automatic crop preserves original caption bottom padding");
    // On a 16:9 output the cropped movie leaves room for the original bar.
    // The bar's pixels still have to be rendered into that empty area.
    for (int tvPosition : {0, 1, 2})
    {
        settings.imagePosition = tvPosition;
        Require(SUCCEEDED(backend.SetSettings(settings)), "TV image position");
        render(108);
        Require(green(96, 100) > 180 && green(96, 106) < 8, "16:9 TV preserves captions and original bottom padding");
    }
    settings.imagePosition = 2;
    Require(SUCCEEDED(backend.SetSettings(settings)), "restore top alignment");
    upload(true, true);
    for (int i = 0; i < 18; ++i)
    {
        render(108);
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }
    for (int upperPosition : {0, 1, 2})
    {
        settings.imagePosition = upperPosition;
        Require(SUCCEEDED(backend.SetSettings(settings)), "top and bottom subtitle positions");
        for (int height : {108, 80})
        {
            render(height);
            Require(green(96, 6) > 180 && green(96, 1) < 8,
                    "upper subtitle bar retains original top margin on TV and ultrawide");
            Require(green(96, height - 8) > 180 && green(96, height - 2) < 8,
                    "both subtitle bars remain visible simultaneously");
        }
    }
    upload(true);
    for (int i = 0; i < 18; ++i)
    {
        render(80);
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }
    // HDR output also preserves the movie when compositing its SDR caption bar.
    Require(SUCCEEDED(backend.RenderOffscreen(192, 80, pixels, true, 8, true)), "HDR subtitle composite");
    Require(green(96, 72) > green(20, 72) + 30, "HDR output retains caption contrast");
    upload(false);
    for (int i = 0; i < 18 && backend.BlackBars().protectingSubtitles; ++i)
    {
        render(80);
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }
    render(80);
    Require(!backend.BlackBars().protectingSubtitles && green(20, 72) > 50,
            "bar disappears without waiting for two-second crop stability");
    settings.blackBars.enabled = FALSE;
    settings.blackBars.keepSubtitles = FALSE;
    Require(SUCCEEDED(backend.SetSettings(settings)), "disable subtitle protection");
    insideFrame = false;
    backend.SetGeometry(RECT{}, RECT{0, 0, 192, 108});
    render(80);
    Require(green(20, 72) > 50, "subtitle bar can be disabled");
    // No encoded bars: moving a wide movie in a taller output still works.
    frame.height = 76;
    frame.aspectX = 48;
    frame.aspectY = 19;
    frame.color = pl_color_space_bt709;
    input.assign(192 * 76 * 3 / 2, 128);
    std::fill(input.begin(), input.begin() + 192 * 76, uint8_t(110));
    insideFrame = false;
    backend.SetGeometry(RECT{}, RECT{});
    Require(SUCCEEDED(backend.Upload(frame, input.data(), input.size())), "bar-free upload");
    for (int position : {0, 1, 2})
    {
        settings.imagePosition = position;
        Require(SUCCEEDED(backend.SetSettings(settings)), "bar-free settings");
        render(108);
        Require((green(96, 3) > 50) == (position == 2), "bar-free top edge");
        Require((green(96, 104) > 50) == (position == 1), "bar-free bottom edge");
    }
    {
        // MPC-HC's video frame modes with automatic crop: the player sends the
        // rectangle of the whole 16:9 video; the cropped 32:9 picture follows
        // its mode (touch window from inside or outside, normal size).
        PlaceboBackend framed;
        RenderSettings config;
        config.peakDetect = config.colorAdjustment = false;
        config.ditherMethod = 3;
        config.blackBars.enabled = config.blackBars.crop = TRUE;
        config.blackBars.keepSubtitles = FALSE;
        config.blackBars.delay = 0;
        Require(SUCCEEDED(framed.SetSettings(config)), "video frame settings");
        VideoFrame video = {};
        video.width = video.stride = 192;
        video.height = 108;
        video.aspectX = 16;
        video.aspectY = 9;
        video.color = pl_color_space_bt709;
        std::vector<uint8_t> letterboxed(192 * 108 * 3 / 2, 128);
        std::fill(letterboxed.begin(), letterboxed.begin() + 192 * 108, uint8_t(16));
        for (int y = 27; y < 81; ++y)
            std::fill_n(letterboxed.begin() + y * 192, 192, uint8_t(110));
        Require(SUCCEEDED(framed.Upload(video, letterboxed.data(), letterboxed.size())), "letterboxed upload");
        std::vector<uint8_t> out;
        auto draw = [&](RECT player, int outputHeight = 300)
        {
            framed.SetGeometry(RECT{}, player);
            Require(SUCCEEDED(framed.RenderOffscreen(400, outputHeight, out, false, 8, true)), "video frame render");
        };
        auto picture = [&](int x, int y) { return out[(size_t(y) * 400 + x) * 4 + 1] > 50; };
        // Touch window from inside in a wide 400x150 window: the 16:9 video's
        // rectangle is 267x150; the cropped 32:9 picture fills the width.
        const RECT inside = {67, 0, 334, 150}, outside = {-67, 0, 467, 300}, normal = {104, 96, 296, 204};
        for (int i = 0; i < 20 && !framed.BlackBars().measured; ++i)
        {
            draw(inside, 150);
            std::this_thread::sleep_for(std::chrono::milliseconds(30));
        }
        Require(framed.BlackBars().measured, "letterbox measured");
        draw(inside, 150);
        Require(picture(20, 75) && picture(380, 75) && !picture(200, 10) && !picture(200, 140),
                "touch window from inside crops the bars and fits the picture");
        // Any other video frame draws the whole video into the player's
        // rectangle, encoded bars included, as other renderers do.
        draw(outside);
        Require(picture(6, 150) && picture(393, 150) && picture(200, 80) && picture(200, 220) && !picture(200, 40) &&
                    !picture(200, 260),
                "touch window from outside draws the whole video without cropping");
        draw(normal);
        Require(picture(110, 128) && picture(290, 172) && !picture(200, 115) && !picture(200, 185) &&
                    !picture(95, 150) && !picture(305, 150),
                "normal size draws the video at the player's size");
        // Stretch to window: the whole 4:3 window for a 16:9 video.
        draw(RECT{0, 0, 400, 300});
        Require(picture(6, 150) && picture(393, 150) && picture(200, 80) && picture(200, 220) && !picture(200, 40) &&
                    !picture(200, 260),
                "stretch to window draws the whole video stretched");
        // The whole window in the video's shape is touching from inside: crop.
        draw(RECT{0, 0, 400, 225}, 225);
        Require(picture(200, 112) && !picture(200, 40) && !picture(200, 185),
                "a whole window in the video's shape keeps cropping");
        draw(inside, 150);
        Require(picture(20, 75), "back to touch window from inside crops again");
        // A player sends its rectangle first, then the window size, and the
        // drawing area follows with the next present. In between, the new
        // rectangle does not fit the old area: the decision must stay.
        framed.SetHostWindowSize(400, 150);
        draw(inside, 150);
        framed.SetGeometry(RECT{}, outside);
        Require(SUCCEEDED(framed.RenderOffscreen(400, 150, out, false, 8, true)), "rectangle before window size");
        Require(picture(20, 30), "a new rectangle before its window size keeps cropping");
        framed.SetHostWindowSize(400, 300);
        Require(SUCCEEDED(framed.RenderOffscreen(400, 150, out, false, 8, true)), "window size before the area");
        Require(picture(20, 30), "a drawing area of the old size keeps cropping");
        Require(SUCCEEDED(framed.RenderOffscreen(400, 300, out, false, 8, true)), "area of the new size");
        Require(picture(200, 80) && picture(200, 220) && !picture(200, 40),
                "the new size decides: touch window from outside draws the whole video");
        puts("PASS video frames with Crop Black Bars: inside crops; outside, normal size and stretch use the "
             "player's rectangle");
    }
    if (argc == 2)
        for (int actualPosition : {2, 0, 1})
            for (int outputHeight : {1440, 1080})
            {
                PlaceboBackend full;
                RenderSettings config;
                config.peakDetect = config.colorAdjustment = false;
                config.ditherMethod = 3;
                config.imagePosition = actualPosition;
                config.blackBars.enabled = config.blackBars.crop = config.blackBars.keepSubtitles = TRUE;
                config.blackBars.delay = 0;
                Require(SUCCEEDED(full.SetSettings(config)), "real clip settings");
                VideoFrame video;
                video.width = video.stride = 1920;
                video.height = 1080;
                video.aspectX = 16;
                video.aspectY = 9;
                video.color = pl_color_space_bt709;
                std::vector<uint8_t> decoded(1920 * 1080 * 3 / 2);
                std::ifstream file(argv[1], std::ios::binary);
                file.read(reinterpret_cast<char*>(decoded.data()), decoded.size());
                Require(bool(file), "read decoded real clip");
                Require(SUCCEEDED(full.Upload(video, decoded.data(), decoded.size())), "real clip upload");
                const int outputWidth = outputHeight == 1440 ? 3440 : 1920;
                std::vector<uint8_t> result;
                for (int i = 0; i < 24; ++i)
                {
                    Require(SUCCEEDED(full.RenderOffscreen(outputWidth, outputHeight, result)),
                            "real clip ultrawide render");
                    if (full.BlackBars().measured && full.BlackBars().protectingSubtitles)
                        break;
                    std::this_thread::sleep_for(std::chrono::milliseconds(30));
                }
                Require(full.BlackBars().measured && full.BlackBars().protectingSubtitles, "real clip captions found");
                int lastText = 0;
                for (int y = outputHeight - 190; y < outputHeight; ++y)
                    for (int x = outputWidth / 5; x < outputWidth * 4 / 5; ++x)
                    {
                        const auto* pixel = result.data() + (size_t(y) * outputWidth + x) * 4;
                        if (pixel[0] > 200 && pixel[1] > 200 && pixel[2] > 200)
                            lastText = y;
                    }
                const int margin = outputHeight - 1 - lastText;
                std::printf("Real clip position %d: last caption row %d, margin %d at %dx%d\n",
                            actualPosition,
                            lastText,
                            margin,
                            outputWidth,
                            outputHeight);
                Require(lastText > outputHeight - 120 && margin >= (outputHeight == 1440 ? 60 : 30),
                        "real clip preserves TV and ultrawide caption bottom margins");
            }
    puts(
        "PASS image position: GPU pixels with and without encoded bars, original subtitle bar overlay, disable/reset, rotations, saved settings and INI compatibility");
}
