#define NOMINMAX
#include "Renderer/StatisticsBitmap.h"
#include "Renderer/ImagePosition.h"
#include "Renderer/ClockStatistics.h"
#include "Renderer/StatisticsGamma.h"
#include <libplacebo/d3d11.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>

static void Check(bool ok, const char* message)
{
    if (!ok)
    {
        printf("FAIL %s\n", message);
        exit(1);
    }
}

// The Clock row: deviation of the audio clock and the repeats or drops it causes.
static void CheckClock()
{
    using namespace ClockStatistics;
    // An audio clock 0.01 % fast that advances in 1 ms steps, read 30 times a
    // second with some jitter: the fit finds the deviation.
    RateFit fit;
    for (int i = 0; i <= 30 * 60; ++i)
    {
        const double seconds = 100 + i / 30.0 + (i % 7) * 0.0003;
        fit.Add(seconds, 5 + std::floor((seconds - 100) * (1 + 1e-4) / 0.001) * 0.001);
    }
    Check(std::abs(fit.Deviation() - 1e-4) < 2e-6 && fit.Span() > 59, "clock deviation measured");
    fit.Add(500, 2000); // another clock
    Check(fit.Span() == 0, "a jump starts the measurement over");
    // A 50 ms step of the clock in the middle (a flush or resynchronisation)
    // must not tilt the result: the measurement starts over after it.
    RateFit stepped;
    for (int i = 0; i <= 30 * 120; ++i)
    {
        const double seconds = i / 30.0, step = seconds >= 60 ? 0.05 : 0;
        stepped.Add(seconds, std::floor((seconds * (1 + 1e-5) + step) / 0.001) * 0.001);
    }
    Check(std::abs(stepped.Deviation() - 1e-5) < 2e-6 && stepped.Span() < 61, "a 50 ms step does not tilt the fit");

    RefreshFit display;
    for (int i = 0; i <= 24 * 20; ++i)
        display.Add(10 + i / 23.9999, 1000 + i, 24);
    Check(std::abs(display.Hz() - 23.9999) < 1e-6, "display refresh rate measured");

    Input in;
    in.clockSpan = 1;
    in.displayHz = in.nominalHz = in.fps = 24;
    Check(Text(in) == L"measuring…", "measuring at first");
    in.clockSpan = 60;
    in.deviation = 1e-5;
    Check(Text(in) == L"+0.0010 % · 1 drop every 1.2 h", "fast clock drops frames");
    in.deviation = 0;
    in.fps = 23.976;
    Check(Text(in) == L"+0.0000 % · 1 repeat every 41.7 s", "23.976 fps on 24 Hz");
    in.displayHz = in.nominalHz = 60;
    in.fps = 24;
    in.deviation = -2e-6;
    Check(Text(in) == L"-0.0002 % · 1 repeat every 2.3 h", "3:2 cadence on 60 Hz");
    in.displayHz = in.nominalHz = 144;
    in.fps = 30;
    Check(Text(in) == L"-0.0002 % · uneven cadence", "uneven cadence");
    in.smoothMotion = true;
    in.deviation = 1e-5;
    Check(Text(in) == L"+0.0010 % · 1 drop every 11.6 min", "Smooth Motion with a fast clock");
    in.deviation = -1e-8;
    Check(Text(in) == L"-0.0000 % · less than 1 repeat in 10 h", "very rare repeats");
    puts("PASS statistics clock: deviation fit, restart on jumps, display rate, measuring, drops and repeats with "
         "and without Smooth Motion, 3:2 and uneven cadence");
}

// The Gamma row: source gamma and what the display gets.
static void CheckGamma()
{
    using namespace StatisticsGamma;
    Output sdr;
    sdr.transfer = PL_COLOR_TRC_SRGB;
    Check(Text(PL_COLOR_TRC_BT_1886, sdr) == L"source BT.1886 → output sRGB", "SDR converted to the output");
    sdr.unchanged = true;
    Check(Text(PL_COLOR_TRC_BT_1886, sdr) == L"source BT.1886 → output unchanged", "SDR without gamma settings");
    auto processed = sdr;
    processed.sdrGamma = 240;
    processed.displayGamma = 235;
    Check(Text(PL_COLOR_TRC_BT_1886, processed) == L"source BT.1886 → output shown as 2.40 on display 2.35",
          "SDR gamma processing shows the chosen gammas");
    processed.displayGamma = 0;
    Check(Text(PL_COLOR_TRC_BT_1886, processed) == L"source BT.1886 → output shown as 2.40 on display sRGB",
          "automatic display");
    auto toneMapped = sdr;
    toneMapped.transfer = PL_COLOR_TRC_BT_1886;
    toneMapped.displayGamma = 1;
    toneMapped.displayContrast = 1000;
    Check(Text(PL_COLOR_TRC_PQ, toneMapped) == L"source PQ → output BT.1886 (1000:1)", "HDR to BT.1886 with contrast");
    toneMapped.displayContrast = 0;
    Check(Text(PL_COLOR_TRC_HLG, toneMapped) == L"source HLG → output BT.1886 (infinite contrast)", "HLG to BT.1886");
    // Issue #129: Auto is 2.2, and Display Contrast counts for every gamma.
    toneMapped.transfer = PL_COLOR_TRC_GAMMA22;
    toneMapped.displayGamma = 0;
    Check(Text(PL_COLOR_TRC_PQ, toneMapped) == L"source PQ → output 2.20", "HDR to an automatic display");
    toneMapped.displayGamma = 235;
    toneMapped.displayContrast = 3000;
    Check(Text(PL_COLOR_TRC_PQ, toneMapped) == L"source PQ → output 2.35 (3000:1)", "contrast with a pure gamma");
    Output hdr;
    hdr.transfer = PL_COLOR_TRC_PQ;
    hdr.hdr = true;
    Check(Text(PL_COLOR_TRC_PQ, hdr) == L"source PQ → output PQ (HDR)", "HDR output");
    Output linear;
    linear.transfer = PL_COLOR_TRC_LINEAR;
    Check(Text(PL_COLOR_TRC_BT_1886, linear) == L"source BT.1886 → output linear", "16-bit float output");
    auto icc = processed;
    icc.icc = true;
    Check(Text(PL_COLOR_TRC_PQ, icc) == L"source PQ → output ICC profile", "ICC profile");
    Check(Text(PL_COLOR_TRC_UNKNOWN, sdr) == L"source unknown → output unchanged", "unknown source");
    auto unused = sdr;
    unused.displayGamma = 245;
    Check(Text(PL_COLOR_TRC_BT_1886, unused) == L"source BT.1886 → output unchanged (Display Gamma 2.45 not used)",
          "SDR says the display gamma is not used");
    puts("PASS statistics gamma: SDR unchanged and processed, exact display gamma, BT.1886 contrast, HDR and "
         "linear output, ICC, unknown source");
}

static std::optional<StatisticsRasterizer::Image> Wait(StatisticsRasterizer& raster, int viewWidth)
{
    const auto until = GetTickCount64() + 3000;
    while (GetTickCount64() < until)
    {
        auto image = raster.Take();
        if (image && image->viewWidth == viewWidth)
            return image;
        Sleep(1);
    }
    return {};
}

static unsigned notifications = 0;

static LRESULT CALLBACK WindowProcedure(HWND window, UINT message, WPARAM w, LPARAM l)
{
    if (message == StatisticsRasterizer::ReadyMessage)
    {
        ++notifications;
        return 0;
    }
    return DefWindowProcW(window, message, w, l);
}

int main()
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    CheckGamma();
    CheckClock();
    // DirectWrite keeps a few GDI objects once it is loaded; draw once first so
    // only what each drawing leaves behind is counted.
    {
        StatisticsRasterizer warm;
        Check(warm.Submit(L"warm up", 640, 360) && Wait(warm, 640).has_value(), "first drawing");
    }
    const DWORD before = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    WNDCLASSW wc = {};
    wc.lpfnWndProc = WindowProcedure;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"FrankyStatisticsTest";
    RegisterClassW(&wc);
    HWND window =
        CreateWindowExW(0, wc.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, wc.hInstance, nullptr);
    Check(window != nullptr, "notification window");
    {
        StatisticsRasterizer raster;
        Check(raster.Submit(L"display 120 Hz\nwhite text", 1280, 1080, window), "queue actual GDI text");
        auto image = Wait(raster, 1280);
        Check(image.has_value(), "background rasterization completed");
        Check(image->width <= 1264 && image->height <= 1080 &&
                  image->pixels.size() == size_t(image->width) * image->height * 4,
              "bounded image dimensions");
        Check(image->pixels[0] == 0 && image->pixels[3] == 150, "unchanged translucent background");
        bool glyph = false;
        for (size_t i = 0; i < image->pixels.size(); i += 4)
            if (image->pixels[i] > 200 && image->pixels[i + 3] > 200)
                glyph = true;
        Check(glyph, "white antialiased glyph pixels");
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
            DispatchMessageW(&msg);
        Check(notifications > 0, "completion wakes a paused window");
        // The automatic size is 1/45 of the view height, at most 24 pixels,
        // and shrinks only when the view is too small.
        Check(raster.Submit(L"display 120 Hz\nwhite text", 3840, 2160), "automatic size");
        const auto automatic = Wait(raster, 3840);
        Check(automatic && automatic->fontHeight == 24, "automatic text size is at most 24 pixels");
        std::wstring tall;
        for (int i = 0; i < 20; i++)
            tall += L"line\n";
        Check(raster.Submit(tall, 801, 300), "tall text in a small view");
        const auto shrunk = Wait(raster, 801);
        Check(shrunk && shrunk->fontHeight == 10 && shrunk->height <= 300, "the text shrinks to fit the view");
        // Statistics Over Bottom Bar: the size follows the picture (900 px,
        // 20 px), the view reaching over the bar gives the rows room. Inside
        // the picture alone the same text has to shrink.
        std::wstring rows;
        for (int i = 0; i < 40; i++)
            rows += L"row\tvalue\n";
        Check(raster.Submit(rows, 802, 1200, nullptr, 900), "over the bottom bar");
        const auto bar = Wait(raster, 802);
        Check(bar && bar->fontHeight == 20 && bar->height > 900 && bar->height <= 1200,
              "the text reaches over the black bar at its picture size");
        Check(raster.Submit(rows, 803, 900), "inside the picture");
        const auto inside = Wait(raster, 803);
        Check(inside && inside->fontHeight < 20 && inside->height <= 900, "inside the picture the text shrinks");
        std::wstring large;
        for (int i = 0; i < 2000; i++)
            large += L"obsolete statistics\n";
        Check(raster.Submit(large, 3840, 2160), "queue old viewport");
        raster.Reset();
        Check(raster.Submit(L"latest", 320, 200), "queue after reset");
        image = Wait(raster, 320);
        Check(image && image->viewHeight == 200, "reset rejects stale worker results");
        for (int i = 0; i < 100; i++)
            Check(raster.Submit(L"replaced", 800 + i, 600), "replace pending work");
        Check(raster.Submit(L"latest", 777, 480), "latest request");
        Check(Wait(raster, 777).has_value(), "latest request survives queue coalescing");
        // Changing numbers must not make the box jitter: it keeps its largest
        // size for the same view and starts over after a reset.
        Check(raster.Submit(L"render 12.34ms (GPU) - 148% of 8.33ms, over budget\nline", 1000, 600), "wide text");
        const auto wide = Wait(raster, 1000);
        Check(raster.Submit(L"render 1.2ms", 1000, 600), "narrow text");
        const auto narrow = Wait(raster, 1000);
        Check(wide && narrow && narrow->width == wide->width && narrow->height == wide->height,
              "box keeps its size while the text gets shorter");
        raster.Reset();
        Check(raster.Submit(L"render 1.2ms", 1000, 600), "narrow text after reset");
        const auto fresh = Wait(raster, 1000);
        Check(fresh && fresh->width < wide->width, "box starts over after a reset");
        // Markup: headings and rows draw in their own colours, values can be
        // white, yellow or red; the overlay texture is RGB.
        Check(raster.Submit(L"\x01Performance\nDrops\t0 dropped\nRender\t\x02r120% of 8 ms", 1100, 600), "markup text");
        const auto colors = Wait(raster, 1100);
        Check(colors.has_value(), "markup rasterized");
        bool white = false, red = false, blue = false;
        for (size_t i = 0; i < colors->pixels.size(); i += 4)
        {
            const int r = colors->pixels[i], g = colors->pixels[i + 1], b = colors->pixels[i + 2];
            white |= r > 220 && g > 220 && b > 220;
            red |= r > 180 && r > g + 50 && r > b + 50;
            blue |= b > 200 && b > r + 60;
        }
        Check(white && red && blue, "white and red values and a blue heading in RGB order");
        raster.Stop();
        Check(!raster.Submit(L"stopped", 1280, 1080), "no work after shutdown");
    }
    {
        const pl_rect2df source = {0, 0, 1920, 1080};
        const pl_rect2df zoomed = {0, -60, 1920, 1020};
        const RECT scope = {0, 140, 1920, 940};
        const auto mapped = MapVideoContent(source, zoomed, scope, 0, false);
        Check(std::abs(mapped.y0 - 80) < .01f && std::abs(mapped.y1 - 880) < .01f,
              "OSD bounds exclude encoded bars in the player's zoomed destination");
        const auto alreadyCropped = MapVideoContent({0, 140, 1920, 940}, {0, 0, 1920, 800}, scope, 0, false);
        Check(alreadyCropped.y0 == 0 && alreadyCropped.y1 == 800, "the encoded bars are never removed twice");
        const auto rotated = MapVideoContent({0, 0, 100, 100}, {0, 0, 100, 100}, {10, 20, 60, 70}, 90, true);
        Check(std::abs(rotated.x0 - 30) < .01f && std::abs(rotated.x1 - 80) < .01f &&
                  std::abs(rotated.y0 - 40) < .01f && std::abs(rotated.y1 - 90) < .01f,
              "the overlay follows the same clockwise rotation and source mirroring as the video");
        bool back = true;
        for (int degrees : {0, 90, 180, 270})
            for (bool mirrored : {false, true})
            {
                const pl_rect2df part = {10, 20, 90, 80}, place = {5, 7, 205, 127};
                const auto spot = MapVideoContent(part, place, {30, 40, 32, 42}, degrees, mirrored);
                const auto point =
                    MapToSource(part, place, (spot.x0 + spot.x1) / 2, (spot.y0 + spot.y1) / 2, degrees, mirrored);
                back = back && std::abs(point.first - 31) < .01f && std::abs(point.second - 41) < .01f;
            }
        Check(back, "a point in the window leads back to its point in the picture, turned and mirrored");

        StatisticsRasterizer fitted{true};
        std::wstring lines = L"\x01"
                             L"First section";
        for (int i = 0; i < 8; ++i)
            lines += L"\n\x02rA longer bright row";
        const int viewWidth = 100, viewHeight = 75;
        Check(fitted.Submit(lines, viewWidth, viewHeight), "queue a full overlay for narrow scope bounds");
        const auto image = Wait(fitted, viewWidth);
        Check(image && image->width <= viewWidth - 16 && image->height <= viewHeight, "complete layout fits the area");
        int redRows = 0;
        bool inRed = false;
        for (int y = 0; y < image->height; ++y)
        {
            bool red = false;
            for (int x = 0; x < image->width; ++x)
            {
                const auto p = (size_t(y) * image->width + x) * 4;
                red |= image->pixels[p] > 45 && image->pixels[p] > image->pixels[p + 1] + 15;
            }
            redRows += red && !inRed;
            inRed = red;
        }
        Check(redRows == 8, "none of the eight rows are clipped when the regular font cannot fit");
    }
    // Statistics in the video area: start at the top of the picture, move up
    // into the top bar only as far as needed, never above the window.
    Check(OverlayTop(140, 940, 500) == 140, "box starts at the top of the picture");
    Check(OverlayTop(140, 940, 900) == 40, "taller box moves up so it ends with the picture");
    Check(OverlayTop(140, 640, 900) == 0, "box never leaves the window");
    puts("PASS worker pixels, paused notification, reset, bounded queue and shutdown, overlay placement");
    auto params = pl_d3d11_default_params;
    auto d3d = pl_d3d11_create(nullptr, &params);
    Check(d3d != nullptr, "D3D11 device");
    {
        StatisticsBitmap bitmap;
        auto update = [&](int w, int h)
        {
            const auto until = GetTickCount64() + 3000;
            while (GetTickCount64() < until)
            {
                if (bitmap.Update(d3d->gpu, L"statistics", w, h))
                    return true;
                Sleep(1);
            }
            return false;
        };
        Check(update(3840, 2160), "actual GPU upload of completed image");
        pl_overlay overlay = {};
        pl_overlay_part part = {};
        bitmap.Describe(overlay, part);
        Check(overlay.tex && overlay.tex->params.w == int(part.src.x1) && part.dst.x0 == 0,
              "GPU texture dimensions and left margin");
        Check(!bitmap.Update(d3d->gpu, L"statistics", 640, 360), "old viewport is not displayed after resize");
        Check(update(640, 360), "replacement viewport uploaded");
        {
            // Statistics while the window is resized (issue 54): the previous
            // image stays until the new one is ready, made smaller to fit.
            Check(bitmap.Update(d3d->gpu, L"statistics", 1280, 720, nullptr, true) && !bitmap.DrawnFor(1280, 720),
                  "previous statistics stay while a larger view is drawn");
            bitmap.Describe(overlay, part);
            Check(part.dst.x1 - part.dst.x0 == part.src.x1 && part.dst.y1 - part.dst.y0 == part.src.y1,
                  "previous statistics keep their size when they fit");
            Check(bitmap.Update(d3d->gpu, L"statistics", 40, 20, nullptr, true) && !bitmap.DrawnFor(40, 20),
                  "previous statistics stay while a smaller view is drawn");
            bitmap.Describe(overlay, part);
            const float shownW = part.dst.x1 - part.dst.x0, shownH = part.dst.y1 - part.dst.y0;
            Check(shownW > 0 && shownW <= 24.01f && shownH > 0 && shownH <= 20.01f &&
                      std::abs(shownW / shownH - part.src.x1 / part.src.y1) < .01f,
                  "previous statistics shrink evenly to fit the smaller view");
            const auto until = GetTickCount64() + 3000;
            while (!bitmap.DrawnFor(40, 20) && GetTickCount64() < until)
            {
                bitmap.Update(d3d->gpu, L"statistics", 40, 20, nullptr, true);
                Sleep(1);
            }
            Check(bitmap.DrawnFor(40, 20), "statistics for the new view replace the previous ones");
            puts("PASS statistics stay visible while the window is resized");
        }
        bitmap.Reset();
        Check(update(1280, 720), "GPU reset supports another image");
    }
    pl_d3d11_destroy(&d3d);
    DestroyWindow(window);
    const DWORD after = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    Check(after <= before, "no GDI handles leaked");
    puts("PASS D3D11 upload, resize, device reset and GDI cleanup");
}
