// 8-bit, 10-bit and 16-bit float outputs must look the same on the display,
// decoded as Windows shows them (float: sRGB without HDR, scRGB with HDR).
// HDR passthrough compares 10-bit and 16-bit only, 8-bit cannot carry PQ.
// Run via Tests/run_tests.py --output-consistency.
#include "Renderer/Backend.h"
#include "Renderer/SdrWhiteLevel.h"
#include <DirectXPackedVector.h>
#include <dxgi1_6.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
using Microsoft::WRL::ComPtr;

namespace
{
// The scalers reach a few pixels over a patch's edge, the simple one drawn
// while shaders compile does not. Only the middle of a wide patch is measured.
constexpr int PatchWidth = 96, PatchMargin = 40, Height = 96;

struct Patch
{
    const char* name;
    double r, g, b; // encoded in the source's transfer
};

const Patch Patches[] = {{"black", 0, 0, 0},
                         {"grey 5%", .05, .05, .05},
                         {"grey 10%", .1, .1, .1},
                         {"grey 20%", .2, .2, .2},
                         {"grey 35%", .35, .35, .35},
                         {"grey 50%", .5, .5, .5},
                         {"grey 65%", .65, .65, .65},
                         {"grey 80%", .8, .8, .8},
                         {"white", 1, 1, 1},
                         {"red", .7, .1, .1},
                         {"green", .1, .7, .1},
                         {"blue", .1, .1, .7},
                         {"skin", .75, .55, .45}};
constexpr int PatchCount = int(std::size(Patches)), Width = PatchCount * PatchWidth;

double SrgbEncode(double v)
{
    v = std::clamp(v, 0.0, 1.0);
    return v <= 0.0031308 ? 12.92 * v : 1.055 * std::pow(v, 1 / 2.4) - 0.055;
}

double SrgbDecode(double v)
{
    v = std::clamp(v, 0.0, 1.0);
    return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
}

double PqDecode(double e)
{
    const double m1 = 2610.0 / 16384, m2 = 2523.0 / 4096 * 128, c1 = 3424.0 / 4096, c2 = 2413.0 / 4096 * 32,
                 c3 = 2392.0 / 4096 * 32;
    const double p = std::pow(std::clamp(e, 0.0, 1.0), 1 / m2);
    return 10000 * std::pow(std::max(p - c1, 0.0) / (c2 - c3 * p), 1 / m1);
}

struct Rgb
{
    double c[3] = {};
};

struct Output
{
    bool ok = false, hdrOn = false, pq = false;
    DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN;
    float windowsWhite = 0;
    // What the display shows: relative to SDR white (HDR on: nits); with
    // Windows HDR on as CIE XYZ, since PQ outputs use BT.2020 and scRGB BT.709.
    std::array<Rgb, PatchCount> light;
    // Lowest and highest green sample per patch, as stored in the output.
    std::array<double, PatchCount> lowGreen{}, highGreen{};
};

struct Case
{
    std::string name;
    bool hdrSource = false;
    int hdrMode = 2;
    bool dither = false; // the default Blue Noise dithering instead of none
    float layer = -1;    // opacity of a subtitle layer over the whole picture, -1: none
    // SDR source with wide colours, in a BT.2020 matrix; unknown: BT.709.
    pl_color_primaries wide = PL_COLOR_PRIM_UNKNOWN;
    bool greyLayer = false;  // a neutral subtitle layer instead of a brown one
    bool afterOther = false; // the same window showed SDR of the other gamut before
    RenderSettings settings;
};

HWND g_window = nullptr;

std::vector<uint8_t> Picture(bool bt2020)
{
    // NV12, limited range, BT.709 or BT.2020 NCL matrix.
    const double kr = bt2020 ? .2627 : .2126, kb = bt2020 ? .0593 : .0722, kg = 1 - kr - kb;
    std::vector<uint8_t> data(Width * Height * 3 / 2);
    for (int p = 0; p < PatchCount; ++p)
    {
        const auto& c = Patches[p];
        const double y = kr * c.r + kg * c.g + kb * c.b;
        const double cb = (c.b - y) / (2 * (1 - kb)), cr = (c.r - y) / (2 * (1 - kr));
        const auto Y = uint8_t(std::lround(16 + 219 * y)), U = uint8_t(std::lround(128 + 224 * cb)),
                   V = uint8_t(std::lround(128 + 224 * cr));
        for (int row = 0; row < Height; ++row)
            for (int x = p * PatchWidth; x < (p + 1) * PatchWidth; ++x)
                data[row * Width + x] = Y;
        for (int row = 0; row < Height / 2; ++row)
            for (int x = p * PatchWidth / 2; x < (p + 1) * PatchWidth / 2; ++x)
            {
                data[Width * Height + row * Width + 2 * x] = U;
                data[Width * Height + row * Width + 2 * x + 1] = V;
            }
    }
    return data;
}

// What an SDR picture in wide primaries should show with Windows HDR on: its
// own colours, white at Windows' SDR brightness.
Output Faithful(const Case& test, float windowsWhite)
{
    Output out;
    out.ok = out.hdrOn = true;
    out.windowsWhite = windowsWhite;
    const double white = windowsWhite > 0 ? windowsWhite : 203, kr = .2627, kb = .0593, kg = 1 - kr - kb;
    const pl_matrix3x3 toXyz = pl_get_rgb2xyz_matrix(pl_raw_primaries_get(test.wide));
    const auto data = Picture(true);
    for (int p = 0; p < PatchCount; ++p)
    {
        const auto* uv = &data[Width * Height + p * PatchWidth];
        const double y = (data[p * PatchWidth] - 16) / 219.0, cb = (uv[0] - 128) / 224.0, cr = (uv[1] - 128) / 224.0;
        const double red = y + 2 * (1 - kr) * cr, blue = y + 2 * (1 - kb) * cb;
        const double rgb[3] = {red, (y - kr * red - kb * blue) / kg, blue};
        for (int r = 0; r < 3; ++r)
            for (int c = 0; c < 3; ++c)
                out.light[p].c[r] += toXyz.m[r][c] * SrgbDecode(rgb[c]) * white;
    }
    return out;
}

Output Render(const Case& test, int outputFormat)
{
    Output out;
    PlaceboBackend b;
    RenderSettings s = test.settings;
    s.outputFormat = outputFormat;
    s.hdrMode = test.hdrMode;
    s.hdrPassthrough = true;
    s.autoHdr = false;
    s.peakDetect = false;
    s.colorAdjustment = false;
    s.ditherMethod = test.dither ? 0 : 3; // off: exact values to compare
    if (FAILED(b.SetSettings(s)) || FAILED(b.SetWindow(g_window)))
        return out;
    VideoFrame f;
    f.width = Width;
    f.height = Height;
    f.stride = Width;
    f.format = PixelFormat::NV12;
    f.levels = PL_COLOR_LEVELS_LIMITED;
    if (test.hdrSource)
    {
        f.matrix = PL_COLOR_SYSTEM_BT_2020_NC;
        f.color = pl_color_space_hdr10;
        f.color.hdr.max_luma = 1000;
        f.color.hdr.min_luma = .005f;
    }
    else
    {
        f.matrix = test.wide ? PL_COLOR_SYSTEM_BT_2020_NC : PL_COLOR_SYSTEM_BT_709;
        f.color = pl_color_space_bt709;
        if (test.wide)
            f.color.primaries = test.wide;
    }
    if (test.afterOther)
    {
        VideoFrame other = f;
        other.matrix = test.wide ? PL_COLOR_SYSTEM_BT_709 : PL_COLOR_SYSTEM_BT_2020_NC;
        other.color.primaries = test.wide ? PL_COLOR_PRIM_BT_709 : PL_COLOR_PRIM_BT_2020;
        const auto before = Picture(!test.wide);
        for (int i = 0; i < 2; ++i)
            if (FAILED(b.Upload(other, before.data(), before.size())) || FAILED(b.Present()))
                return out;
    }
    const auto data = Picture(test.hdrSource || test.wide);
    if (FAILED(b.Upload(f, data.data(), data.size())))
        return out;
    if (test.layer >= 0)
        b.SetOverlayPainter(
            [&](ID3D11Device*, ID3D11DeviceContext* context, int, int, const RECT&)
            {
                ComPtr<ID3D11RenderTargetView> view;
                context->OMGetRenderTargets(1, &view, nullptr);
                if (!view)
                    return E_FAIL;
                const float a = test.layer; // premultiplied
                const float colour[4] = {
                    .6f * a, (test.greyLayer ? .6f : .4f) * a, (test.greyLayer ? .6f : .2f) * a, a};
                context->ClearRenderTargetView(view.Get(), colour);
                return S_OK;
            });
    pl_color_space target = {};
    b.SetPresentColorProbeForTest([&](const pl_color_space& color) { target = color; });
    std::vector<std::array<double, 3>> raw(PatchCount);
    b.SetPresentProbeForTest(
        [&](ID3D11Texture2D* texture)
        {
            ComPtr<ID3D11Device> device;
            texture->GetDevice(&device);
            ComPtr<ID3D11DeviceContext> context;
            device->GetImmediateContext(&context);
            D3D11_TEXTURE2D_DESC d;
            texture->GetDesc(&d);
            out.format = d.Format;
            d.Usage = D3D11_USAGE_STAGING;
            d.BindFlags = 0;
            d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            d.MiscFlags = 0;
            ComPtr<ID3D11Texture2D> staging;
            if (FAILED(device->CreateTexture2D(&d, nullptr, &staging)))
                return;
            context->CopyResource(staging.Get(), texture);
            D3D11_MAPPED_SUBRESOURCE map = {};
            if (FAILED(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &map)))
                return;
            for (int p = 0; p < PatchCount; ++p)
            {
                double sum[3] = {};
                out.lowGreen[p] = 1e9;
                out.highGreen[p] = -1e9;
                int n = 0;
                for (UINT row = d.Height / 4; row < d.Height * 3 / 4; ++row)
                {
                    const auto* line = static_cast<const uint8_t*>(map.pData) + map.RowPitch * row;
                    for (int x = p * PatchWidth + PatchMargin; x < (p + 1) * PatchWidth - PatchMargin; ++x)
                    {
                        double v[3] = {};
                        if (d.Format == DXGI_FORMAT_R16G16B16A16_FLOAT)
                            for (int i = 0; i < 3; ++i)
                                v[i] = DirectX::PackedVector::XMConvertHalfToFloat(
                                    reinterpret_cast<const uint16_t*>(line)[x * 4 + i]);
                        else if (d.Format == DXGI_FORMAT_R10G10B10A2_UNORM)
                        {
                            const uint32_t word = reinterpret_cast<const uint32_t*>(line)[x];
                            for (int i = 0; i < 3; ++i)
                                v[i] = ((word >> (10 * i)) & 1023) / 1023.0;
                        }
                        else
                        {
                            const bool bgr = d.Format == DXGI_FORMAT_B8G8R8A8_UNORM;
                            for (int i = 0; i < 3; ++i)
                                v[i] = line[x * 4 + (bgr ? 2 - i : i)] / 255.0;
                        }
                        for (int i = 0; i < 3; ++i)
                            sum[i] += v[i];
                        out.lowGreen[p] = std::min(out.lowGreen[p], v[1]);
                        out.highGreen[p] = std::max(out.highGreen[p], v[1]);
                        ++n;
                    }
                }
                for (int i = 0; i < 3; ++i)
                    raw[p][i] = n ? sum[i] / n : 0;
            }
            context->Unmap(staging.Get(), 0);
            ComPtr<IDXGIDevice> dxgi;
            ComPtr<IDXGIAdapter> adapter;
            device.As(&dxgi);
            dxgi->GetAdapter(&adapter);
            const HMONITOR monitor = MonitorFromWindow(g_window, MONITOR_DEFAULTTONEAREST);
            ComPtr<IDXGIOutput> output;
            for (UINT i = 0; SUCCEEDED(adapter->EnumOutputs(i, &output)); ++i, output.Reset())
            {
                ComPtr<IDXGIOutput6> output6;
                DXGI_OUTPUT_DESC1 desc = {};
                if (SUCCEEDED(output.As(&output6)) && SUCCEEDED(output6->GetDesc1(&desc)) && desc.Monitor == monitor)
                {
                    out.hdrOn = desc.ColorSpace == DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020;
                    out.windowsWhite = SdrWhiteLevel::Nits(desc.DeviceName);
                }
            }
        });
    // The swapchain takes a new signal format with the second frame.
    if (FAILED(b.Present()) || FAILED(b.Present()) || out.format == DXGI_FORMAT_UNKNOWN)
        return out;
    const bool fp16 = out.format == DXGI_FORMAT_R16G16B16A16_FLOAT;
    if (GetEnvironmentVariableW(L"OUTPUT_CONSISTENCY_TRACE", nullptr, 0))
        printf("      [%s, format %d: target transfer %d primaries %d]\n",
               test.name.c_str(),
               int(out.format),
               int(target.transfer),
               int(target.primaries));
    // Wide SDR is rendered as sRGB in BT.2020 first; its HDR output is PQ.
    out.pq = !fp16 && (target.transfer == PL_COLOR_TRC_PQ ||
                       (out.hdrOn && test.wide && target.primaries == PL_COLOR_PRIM_BT_2020));
    const bool limited = !fp16 && test.settings.outputLevels == 2;
    const double white = out.windowsWhite > 0 ? out.windowsWhite : 203;
    for (int p = 0; p < PatchCount; ++p)
        for (int i = 0; i < 3; ++i)
        {
            double v = raw[p][i];
            if (limited)
                v = (v * (out.format == DXGI_FORMAT_R10G10B10A2_UNORM ? 1023 : 255) -
                     (out.format == DXGI_FORMAT_R10G10B10A2_UNORM ? 64 : 16)) /
                    (out.format == DXGI_FORMAT_R10G10B10A2_UNORM ? 876 : 219);
            double light;
            if (!out.hdrOn)
                // The display decodes every signal alike; Windows encodes linear float as sRGB.
                light = fp16 ? std::clamp(v, 0.0, 1.0) : SrgbDecode(v);
            else if (fp16)
                light = v * 80;
            else if (out.pq)
                light = PqDecode(v);
            else
                light = SrgbDecode(v) * white;
            out.light[p].c[i] = light;
        }
    if (out.hdrOn)
    {
        // Windows reads PQ in the output's primaries, SDR and scRGB as BT.709.
        const auto primaries = out.pq ? target.primaries : PL_COLOR_PRIM_BT_709;
        const pl_matrix3x3 toXyz = pl_get_rgb2xyz_matrix(pl_raw_primaries_get(primaries));
        for (auto& rgb : out.light)
        {
            Rgb xyz;
            for (int r = 0; r < 3; ++r)
                for (int c = 0; c < 3; ++c)
                    xyz.c[r] += toXyz.m[r][c] * rgb.c[c];
            rgb = xyz;
        }
    }
    out.ok = true;
    return out;
}

int Compare(const Case& test, const char* nameA, const Output& a, const char* nameB, const Output& b)
{
    // Light relative to white: 1 % of the value plus 0.2 % of white (8-bit steps, dither).
    const double white = !a.hdrOn ? 1 : (a.windowsWhite > 0 ? a.windowsWhite : 203);
    int failed = 0;
    std::string details;
    for (int p = 0; p < PatchCount; ++p)
        for (int i = 0; i < 3; ++i)
        {
            const double x = a.light[p].c[i], y = b.light[p].c[i];
            if (std::abs(x - y) > .01 * std::max(x, y) + .002 * white)
            {
                char line[200];
                sprintf_s(line,
                          "      %-9s %c: %s %.4f, %s %.4f (%+.1f %%)\n",
                          Patches[p].name,
                          a.hdrOn ? "XYZ"[i] : "RGB"[i],
                          nameA,
                          x,
                          nameB,
                          y,
                          x > 0 ? (y / x - 1) * 100 : 0.0);
                if (failed < 6)
                    details += line;
                ++failed;
            }
        }
    printf("%s %-44s %s vs %s%s\n", failed ? "FAIL" : "PASS", test.name.c_str(), nameA, nameB, failed ? ":" : "");
    if (failed)
        printf("%s", details.c_str());
    return failed ? 1 : 0;
}
} // namespace

int main()
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    WNDCLASSW wc = {};
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"FrankyOutputConsistencyTest";
    RegisterClassW(&wc);
    g_window = CreateWindowExW(0,
                               wc.lpszClassName,
                               L"Output consistency",
                               WS_POPUP,
                               0,
                               0,
                               Width,
                               Height,
                               nullptr,
                               nullptr,
                               wc.hInstance,
                               nullptr);
    if (!g_window)
        return 1;

    std::vector<Case> cases;
    auto add = [&](const std::string& name, bool hdr, int mode, auto change)
    {
        Case c;
        c.name = name;
        c.hdrSource = hdr;
        c.hdrMode = mode;
        change(c.settings);
        cases.push_back(c);
    };
    for (bool hdr : {false, true})
    {
        const std::string source = hdr ? "HDR10 tone mapped to SDR" : "SDR";
        add(source, hdr, 2, [](RenderSettings&) {});
        add(source + ", Display Gamma BT.1886", hdr, 2, [](RenderSettings& s) { s.displayGammaCurve = 1; });
        add(source + ", Display Gamma 2.40", hdr, 2, [](RenderSettings& s) { s.displayGammaCurve = 240; });
        add(source + ", Display Gamut P3", hdr, 2, [](RenderSettings& s) { s.displayPrimaries = 5; });
        add(source + ", RGB Levels TV", hdr, 2, [](RenderSettings& s) { s.outputLevels = 2; });
        add(source + ", RGB Levels PC", hdr, 2, [](RenderSettings& s) { s.outputLevels = 1; });
        if (!hdr)
            add(source + ", SDR Gamma Processing 2.40", hdr, 2, [](RenderSettings& s) { s.sdrGammaCurve = 240; });
    }
    add("HDR10 passthrough", true, 1, [](RenderSettings&) {});
    add("HDR10 tone mapped to display peak", true, 3, [](RenderSettings&) {});

    int failures = 0, skipped = 0;
    bool reported = false;
    for (const auto& test : cases)
    {
        const auto eight = Render(test, 1), ten = Render(test, 2), sixteen = Render(test, 3);
        if (!eight.ok || !ten.ok || !sixteen.ok)
        {
            printf("FAIL %-44s could not render\n", test.name.c_str());
            ++failures;
            continue;
        }
        if (!reported)
        {
            reported = true;
            printf("Windows HDR %s", ten.hdrOn ? "on" : "off");
            if (ten.hdrOn)
                printf(", SDR content brightness %.0f nits", ten.windowsWhite);
            puts("");
        }
        // HDR output only exists with Windows HDR on.
        if (test.hdrMode != 2 && !ten.hdrOn)
        {
            printf("SKIP %-44s needs Windows HDR on\n", test.name.c_str());
            ++skipped;
            continue;
        }
        if (!ten.pq)
            failures += Compare(test, "10-bit", ten, "8-bit", eight);
        failures += Compare(test, "10-bit", ten, "16-bit", sixteen);
    }

    // SDR in BT.2020 or P3 keeps its colours with Windows HDR on (issue 127).
    for (const bool p3 : {false, true})
        for (const int change : {0, 1, 2, 3, 4})
        {
            if (p3 && change)
                break;
            Case wide;
            wide.name = std::string("SDR in ") + (p3 ? "P3" : "BT.2020");
            wide.wide = p3 ? PL_COLOR_PRIM_DISPLAY_P3 : PL_COLOR_PRIM_BT_2020;
            if (change == 1)
                wide.name += ", RGB Levels TV", wide.settings.outputLevels = 2;
            if (change == 2)
                wide.name += ", Display Gamut P3", wide.settings.displayPrimaries = 5;
            if (change == 3)
                wide.name += ", SDR Gamma Processing 2.40", wide.settings.sdrGammaCurve = 240;
            if (change == 4)
                wide.name += ", dithered", wide.dither = true;
            const auto eight = Render(wide, 1), ten = Render(wide, 2), sixteen = Render(wide, 3);
            if (!eight.ok || !ten.ok || !sixteen.ok)
            {
                printf("FAIL %-44s could not render\n", wide.name.c_str());
                ++failures;
                continue;
            }
            failures += Compare(wide, "10-bit", ten, "8-bit", eight);
            failures += Compare(wide, "10-bit", ten, "16-bit", sixteen);
            if (ten.hdrOn && change != 3)
                failures += Compare(wide, "source", Faithful(wide, ten.windowsWhite), "10-bit", ten);
            else if (!ten.hdrOn && !change)
            {
                printf("SKIP %-44s colours of the source need Windows HDR on\n", wide.name.c_str());
                ++skipped;
            }
        }
    // The next file switches the output back and forth.
    for (const auto primaries : {PL_COLOR_PRIM_UNKNOWN, PL_COLOR_PRIM_BT_2020})
        for (const int format : {1, 2, 3})
        {
            Case fresh;
            fresh.wide = primaries;
            fresh.name = std::string(primaries ? "BT.2020 after BT.709 SDR, " : "BT.709 after BT.2020 SDR, ") +
                         (format == 1   ? "8-bit"
                          : format == 2 ? "10-bit"
                                        : "16-bit");
            Case next = fresh;
            next.afterOther = true;
            const auto a = Render(fresh, format), b = Render(next, format);
            if (a.ok && b.ok && a.format == b.format)
                failures += Compare(next, "new window", a, "same window", b);
            else
            {
                printf("FAIL %-44s formats %d and %d\n", next.name.c_str(), int(a.format), int(b.format));
                ++failures;
            }
        }
    // Subtitles over it look as over any other SDR video.
    for (const float layer : {.5f, 1.f})
        for (const int format : {2, 3})
        {
            if (layer < 1 && format == 3)
                break;
            Case normal, wide;
            normal.layer = wide.layer = layer;
            // Colours blend slightly differently in another gamut, grey must not.
            normal.greyLayer = wide.greyLayer = layer < 1;
            wide.wide = PL_COLOR_PRIM_BT_2020;
            wide.name = "Subtitles on BT.2020 SDR, " + std::to_string(int(layer * 100)) + " % opaque, " +
                        (format == 2 ? "10-bit" : "16-bit");
            auto a = Render(normal, format), b = Render(wide, format);
            // Half transparent, only the grey patches have the same picture below.
            for (int p = 0; p < PatchCount; ++p)
                if (layer < 1 && (Patches[p].r != Patches[p].g || Patches[p].g != Patches[p].b))
                    a.light[p] = b.light[p] = {};
            if (a.ok && b.ok)
                failures += Compare(wide, "over BT.709", a, "over BT.2020", b);
            else
            {
                printf("FAIL %-44s could not render\n", wide.name.c_str());
                ++failures;
            }
        }

    // A subtitle layer must look the same with TV and PC levels: its transparent
    // parts once raised black from 16 to 32 (issue 121).
    for (float layer : {0.f, .5f, 1.f})
        for (int format : {1, 2})
        {
            Case pc, tv;
            pc.name = tv.name = "Subtitle layer " + std::to_string(int(layer * 100)) + " % opaque, " +
                                (format == 1 ? "8-bit" : "10-bit");
            pc.layer = tv.layer = layer;
            pc.settings.outputLevels = 1;
            tv.settings.outputLevels = 2;
            const auto a = Render(pc, format), b = Render(tv, format);
            if (a.ok && b.ok)
                failures += Compare(tv, "PC levels", a, "TV levels", b);
            else
            {
                printf("FAIL %-44s could not render\n", tv.name.c_str());
                ++failures;
            }
        }

    // Auto follows the bits Windows sends to the display (SDR only): on an
    // 8-bit display it renders and dithers 8-bit, otherwise it keeps 10-bit.
    {
        Case sdr;
        sdr.name = "SDR";
        for (int bits : {8, 10})
        {
            SetEnvironmentVariableW(L"PLACEBO_TEST_DISPLAY_BITS", bits == 8 ? L"8" : L"10");
            const auto automatic = Render(sdr, 0);
            SetEnvironmentVariableW(L"PLACEBO_TEST_DISPLAY_BITS", nullptr);
            if (!automatic.ok)
            {
                printf("FAIL Auto on a %d-bit display: could not render\n", bits);
                ++failures;
                continue;
            }
            if (automatic.hdrOn)
            {
                printf("SKIP Auto on a %d-bit display                   needs Windows HDR off\n", bits);
                ++skipped;
                continue;
            }
            const bool eightBit =
                automatic.format == DXGI_FORMAT_R8G8B8A8_UNORM || automatic.format == DXGI_FORMAT_B8G8R8A8_UNORM;
            const bool expected = bits == 8 ? eightBit : automatic.format == DXGI_FORMAT_R10G10B10A2_UNORM;
            printf("%s Auto on a %d-bit display picks a %s output\n",
                   expected ? "PASS" : "FAIL",
                   bits,
                   eightBit                                            ? "8-bit"
                   : automatic.format == DXGI_FORMAT_R10G10B10A2_UNORM ? "10-bit"
                                                                       : "other");
            failures += expected ? 0 : 1;
            if (expected && bits == 8)
                failures += Compare(sdr, "8-bit", Render(sdr, 1), "Auto", automatic);
        }
    }
    // 16-bit float with Dither Target Bit Depth Auto dithers to the depth the
    // display receives: a 50 % grey (between two codes) mixes the two
    // neighbouring codes once Windows encodes it, instead of one value.
    for (int bits : {8, 10})
    {
        Case sdr;
        sdr.name = "SDR";
        SetEnvironmentVariableW(L"PLACEBO_TEST_DISPLAY_BITS", bits == 8 ? L"8" : L"10");
        sdr.dither = true;
        const auto fp16 = Render(sdr, 3);
        SetEnvironmentVariableW(L"PLACEBO_TEST_DISPLAY_BITS", nullptr);
        if (!fp16.ok || fp16.hdrOn)
        {
            printf("SKIP 16-bit dithering on a %d-bit display        needs Windows HDR off\n", bits);
            ++skipped;
            continue;
        }
        // Every grey lands on whole codes of that depth, and greys between
        // two codes mix both (a grey already on a code has nothing to dither).
        const double scale = bits == 8 ? 255 : 1023;
        bool onCodes = true;
        int mixedPatches = 0;
        for (int p = 0; p < PatchCount; ++p)
        {
            if (strncmp(Patches[p].name, "grey", 4))
                continue;
            const double low = SrgbEncode(fp16.lowGreen[p]) * scale, high = SrgbEncode(fp16.highGreen[p]) * scale;
            // Half floats keep about a quarter code at 10 bits; Windows rounds to the nearest code.
            const double slack = bits == 8 ? .05 : .3;
            onCodes = onCodes && std::abs(low - std::round(low)) < slack && std::abs(high - std::round(high)) < slack;
            mixedPatches += std::round(high) - std::round(low) == 1;
        }
        const bool mixed = mixedPatches > 0;
        printf("%s 16-bit dithering on a %d-bit display: greys on whole codes %s, %d grey(s) mixing two codes\n",
               onCodes && mixed ? "PASS" : "FAIL",
               bits,
               onCodes ? "yes" : "no",
               mixedPatches);
        failures += onCodes && mixed ? 0 : 1;
    }
    // HDR 3D LUT (issue 92): it changes the Windows HDR output, 10-bit and
    // 16-bit alike, and leaves SDR output alone. The test LUT inverts red.
    {
        wchar_t folder[MAX_PATH];
        GetTempPathW(MAX_PATH, folder);
        const std::wstring path = std::wstring(folder) + L"franky_hdr_lut_test.cube";
        if (FILE* cube = nullptr; !_wfopen_s(&cube, path.c_str(), L"wb") && cube)
        {
            fputs("LUT_3D_SIZE 2\n", cube);
            for (int b = 0; b < 2; ++b)
                for (int g = 0; g < 2; ++g)
                    for (int r = 0; r < 2; ++r)
                        fprintf(cube, "%d %d %d\n", 1 - r, g, b);
            fclose(cube);
        }
        const auto change = [](const Output& a, const Output& b)
        {
            double most = 0;
            for (int p = 0; p < PatchCount; ++p)
                for (int i = 0; i < 3; ++i)
                    most = std::max(
                        most, std::abs(a.light[p].c[i] - b.light[p].c[i]) / std::max(1.0, std::abs(a.light[p].c[i])));
            return most;
        };
        for (const bool hdrOutput : {true, false})
        {
            Case plain;
            plain.name = hdrOutput ? "HDR10 passthrough" : "SDR";
            plain.hdrSource = hdrOutput;
            plain.hdrMode = hdrOutput ? 1 : 2;
            Case lut = plain;
            lut.settings.hdrLutEnabled = true;
            lut.settings.hdrLutPath = path;
            for (const int format : {2, 3})
            {
                const auto without = Render(plain, format), with = Render(lut, format);
                const char* depth = format == 2 ? "10-bit" : "16-bit";
                if (!without.ok || !with.ok)
                {
                    printf("FAIL HDR 3D LUT, %s %s: could not render\n", plain.name.c_str(), depth);
                    ++failures;
                    continue;
                }
                if (hdrOutput && !without.hdrOn)
                {
                    printf("SKIP HDR 3D LUT on HDR output                needs Windows HDR on\n");
                    ++skipped;
                    break;
                }
                const double changed = change(without, with);
                const bool expected = hdrOutput ? changed > .1 : changed < 1e-6;
                printf("%s HDR 3D LUT, %s %s: %s (largest change %.3f)\n",
                       expected ? "PASS" : "FAIL",
                       plain.name.c_str(),
                       depth,
                       hdrOutput ? "applied" : "left alone",
                       changed);
                failures += expected ? 0 : 1;
            }
        }
        DeleteFileW(path.c_str());
    }
    DestroyWindow(g_window);
    printf(
        "%s output consistency: %d difference(s), %d case(s) skipped\n", failures ? "FAIL" : "PASS", failures, skipped);
    return failures ? 1 : 0;
}
