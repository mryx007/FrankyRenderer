// Every way to the display must show the light the source asks for, from near
// black to the highlights: HDR10, HLG and Dolby Vision to SDR and to HDR, with
// each display gamma, output format, ICC profile and 3D LUT, and SDR with and
// without gamma processing. Other tests compare our own paths with each other
// or start at bright values, which hid issue #129.
// Run via Tests/run_tests.py --light-levels.
#include "Renderer/Backend.h"
#include <dxgi1_6.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <string>
using Microsoft::WRL::ComPtr;

static int g_failed = 0;

static void Require(bool ok, const char* text)
{
    if (!ok)
    {
        printf("FAIL %s\n", text);
        exit(1);
    }
}

static double NitsToPq(double nits)
{
    const double y = std::pow(nits / 10000, 2610. / 16384);
    return std::pow((3424. / 4096 + 2413. / 128 * y) / (1 + 2392. / 128 * y), 2523. / 32);
}

static double PqToNits(double e)
{
    const double p = std::pow(e, 32 / 2523.);
    return 10000 * std::pow(std::max(p - 3424. / 4096, 0.) / (2413. / 128 - 2392. / 128 * p), 16384 / 2610.);
}

// HLG on a 1000-nit display, system gamma 1.2.
static constexpr double HlgA = .17883277, HlgB = .28466892, HlgC = .55991073;

static double NitsToHlg(double nits)
{
    const double e = std::pow(nits / 1000, 1 / 1.2);
    return e <= 1 / 12. ? std::sqrt(3 * e) : HlgA * std::log(12 * e - HlgB) + HlgC;
}

static double HlgToNits(double v)
{
    return 1000 * std::pow(v <= .5 ? v * v / 3 : (std::exp((v - HlgC) / HlgA) + HlgB) / 12, 1.2);
}

static double SrgbEncode(double l)
{
    return l <= .0031308 ? 12.92 * l : 1.055 * std::pow(l, 1 / 2.4) - .055;
}

static double SrgbDecode(double v)
{
    return v <= .04045 ? v / 12.92 : std::pow((v + .055) / 1.055, 2.4);
}

static double Half(uint16_t h)
{
    const int exponent = (h >> 10) & 31, mantissa = h & 1023;
    const double v = exponent ? std::ldexp(1024. + mantissa, exponent - 25) : std::ldexp(double(mantissa), -24);
    return h & 0x8000 ? -v : v;
}

static constexpr int Patches = 16;
using Levels = std::array<double, Patches>;
static constexpr Levels Nits = {0, .01, .02, .05, .1, .2, .5, 1, 2, 5, 10, 20, 50, 100, 400, 1000};
// BT.2390 leaves light below its knee alone; at 150 nits it starts above 20.
static constexpr int BelowKnee = 12;
static constexpr double Peak = 150;

enum class Source
{
    Hdr10,
    Hlg,
    DolbyVision,
    Sdr
};

// A row of grey patches. Returns the light they ask for (SDR: their signal).
static Levels Upload(PlaceboBackend& backend, Source source, float filmBlack = .0001f)
{
    VideoFrame f;
    f.width = f.height = 64;
    f.stride = 128;
    f.format = PixelFormat::P010;
    f.matrix = source == Source::Sdr ? PL_COLOR_SYSTEM_BT_709 : PL_COLOR_SYSTEM_BT_2020_NC;
    f.color = source == Source::Sdr   ? pl_color_space_bt709
              : source == Source::Hlg ? pl_color_space_bt2020_hlg
                                      : pl_color_space_hdr10;
    if (source == Source::Hdr10 || source == Source::DolbyVision)
    {
        f.color.hdr.max_luma = 1000;
        f.color.hdr.min_luma = filmBlack;
    }
    if (source == Source::DolbyVision)
    {
        // The matrices of a Profile 8.1 film and no reshaping.
        auto dovi = std::make_shared<pl_dovi_metadata>();
        static constexpr float Ycc[3][3] = {{9574, 0, 13802}, {9574, -1540, -5348}, {9574, 17610, 0}},
                               Lms[3][3] = {{7222, 8771, 390}, {2654, 12430, 1300}, {0, 422, 15962}},
                               Offset[3] = {.0625f, .5f, .5f};
        for (int i = 0; i < 3; i++)
        {
            for (int k = 0; k < 3; k++)
            {
                dovi->nonlinear.m[i][k] = Ycc[i][k] / 8192;
                dovi->linear.m[i][k] = Lms[i][k] / 16384;
            }
            dovi->nonlinear_offset[i] = Offset[i];
            dovi->comp[i].num_pivots = 2;
            dovi->comp[i].pivots[1] = 1;
            dovi->comp[i].poly_coeffs[0][1] = 1;
        }
        f.dovi = dovi;
        f.matrix = PL_COLOR_SYSTEM_DOLBYVISION;
    }
    Levels wanted;
    std::vector<uint16_t> data(64 * 64 * 3 / 2, 512 << 6);
    for (int x = 0; x < 64; x++)
    {
        const double nits = Nits[x / 4];
        const double signal = source == Source::Sdr   ? std::pow(nits / 1000, 1 / 2.4)
                              : source == Source::Hlg ? NitsToHlg(nits)
                                                      : NitsToPq(nits);
        const int code = int(std::lround(64 + 876 * signal));
        const double stored = (code - 64) / 876.;
        wanted[x / 4] = source == Source::Sdr ? stored : source == Source::Hlg ? HlgToNits(stored) : PqToNits(stored);
        for (int y = 0; y < 64; y++)
            data[y * 64 + x] = uint16_t(code << 6);
    }
    Require(SUCCEEDED(backend.Upload(f, reinterpret_cast<uint8_t*>(data.data()), data.size() * 2)), "source");
    return wanted;
}

static void Report(const std::string& name, const Levels& got, const Levels& wanted, bool ok)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", name.c_str());
    if (ok)
        return;
    g_failed++;
    for (const auto& [title, values] : {std::pair{"  wanted", &wanted}, std::pair{"  shown ", &got}})
    {
        printf("%s", title);
        for (double v : *values)
            printf(" %8.3f", v);
        printf("\n");
    }
}

// SDR output in a real window.
class Window
{
  public:
    Window()
    {
        WNDCLASSW wc = {};
        wc.lpfnWndProc = DefWindowProcW;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = L"FrankyLightLevelsTest";
        RegisterClassW(&wc);
        window = CreateWindowExW(
            0, wc.lpszClassName, L"Light levels test", WS_POPUP, 0, 0, 64, 64, nullptr, nullptr, wc.hInstance, nullptr);
        Require(window != nullptr, "hidden test window");
        Require(SUCCEEDED(backend.SetWindow(window)), "window");
        backend.SetPresentProbeForTest([this](ID3D11Texture2D* texture) { Read(texture); });
    }

    // The signal of each patch, 0..1 as the display receives it.
    Levels Signal(const RenderSettings& settings)
    {
        limited = settings.outputLevels == 2;
        Require(SUCCEEDED(backend.SetSettings(settings)), "settings");
        for (int i = 0; i < 3; i++)
            Require(SUCCEEDED(backend.Present()), "present");
        return signal;
    }

    PlaceboBackend backend;
    bool windowsHdr = false;
    double step = 1 / 1023.;

  private:
    void Read(ID3D11Texture2D* texture)
    {
        ComPtr<ID3D11Device> device;
        texture->GetDevice(&device);
        ComPtr<ID3D11DeviceContext> context;
        device->GetImmediateContext(&context);
        D3D11_TEXTURE2D_DESC d;
        texture->GetDesc(&d);
        d.Usage = D3D11_USAGE_STAGING;
        d.BindFlags = d.MiscFlags = 0;
        d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        ComPtr<ID3D11Texture2D> staging;
        Require(SUCCEEDED(device->CreateTexture2D(&d, nullptr, &staging)), "capture texture");
        context->CopyResource(staging.Get(), texture);
        D3D11_MAPPED_SUBRESOURCE map = {};
        Require(SUCCEEDED(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &map)), "capture pixels");
        const bool ten = d.Format == DXGI_FORMAT_R10G10B10A2_UNORM, real = d.Format == DXGI_FORMAT_R16G16B16A16_FLOAT;
        step = ten || real ? 1 / 1023. : 1 / 255.;
        for (int i = 0; i < Patches; i++)
        {
            double total = 0;
            for (int y = 8; y < 56; y++)
                for (int x = i * 4 + 1; x < i * 4 + 3; x++)
                {
                    const auto* row = static_cast<const uint8_t*>(map.pData) + y * size_t(map.RowPitch);
                    total += ten    ? ((reinterpret_cast<const uint32_t*>(row)[x] >> 10) & 1023) / 1023.
                             : real ? std::max(Half(reinterpret_cast<const uint16_t*>(row)[x * 4 + 1]), 0.)
                                    : row[x * 4 + 1] / 255.;
                }
            signal[i] = total / (48 * 2);
            if (limited)
                signal[i] = ten ? (signal[i] * 1023 - 64) / 876 : (signal[i] * 255 - 16) / 219;
        }
        context->Unmap(staging.Get(), 0);
        // Float is linear light. With Windows HDR on its white is Windows' SDR
        // brightness (checked by --fp16-present); the last patch is white.
        const double white = real && signal[Patches - 1] > 1.01 ? signal[Patches - 1] : 1;
        for (double& v : signal)
            v = real ? SrgbEncode(v / white) : v;
        ComPtr<IDXGIDevice> dxgi;
        ComPtr<IDXGIAdapter> adapter;
        ComPtr<IDXGIOutput> output;
        ComPtr<IDXGIOutput6> output6;
        DXGI_OUTPUT_DESC1 desc = {};
        if (SUCCEEDED(device.As(&dxgi)) && SUCCEEDED(dxgi->GetAdapter(&adapter)))
            for (UINT n = 0; SUCCEEDED(adapter->EnumOutputs(n, &output)); n++)
                if (SUCCEEDED(output.As(&output6)) && SUCCEEDED(output6->GetDesc1(&desc)) &&
                    desc.Monitor == MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST))
                    windowsHdr = desc.ColorSpace == DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020;
    }

    HWND window = nullptr;
    bool limited = false;
    Levels signal = {};
};

// A small matrix profile: BT.709 primaries and one pure gamma.
static void WriteProfile(const std::filesystem::path& path, double gamma)
{
    std::string body, table;
    const auto number = [](uint32_t v)
    {
        std::string s;
        for (int shift = 24; shift >= 0; shift -= 8)
            s += char(v >> shift);
        return s;
    };
    const auto fixed = [&](double v) { return number(uint32_t(int32_t(std::lround(v * 65536)))); };
    const std::string zero4(4, '\0');
    const auto xyz = [&](double x, double y, double z) { return "XYZ " + zero4 + fixed(x) + fixed(y) + fixed(z); };
    const std::string curve = "curv" + zero4 + number(1) + number(uint32_t(std::lround(gamma * 256)) << 16);
    const std::string text = "desc" + zero4 + number(5) + "test" + std::string(1 + 11 + 67 + 1, '\0');
    const std::pair<const char*, std::string> tags[] = {{"desc", text},
                                                        {"cprt", "text" + zero4 + "test" + zero4},
                                                        {"wtpt", xyz(.9642, 1, .8249)},
                                                        {"rXYZ", xyz(.4361, .2225, .0139)},
                                                        {"gXYZ", xyz(.3851, .7169, .0971)},
                                                        {"bXYZ", xyz(.1431, .0606, .7141)},
                                                        {"rTRC", curve},
                                                        {"gTRC", curve},
                                                        {"bTRC", curve}};
    const size_t start = 128 + 4 + 12 * std::size(tags);
    table = number(uint32_t(std::size(tags)));
    for (const auto& [name, data] : tags)
    {
        table += name + number(uint32_t(start + body.size())) + number(uint32_t(data.size()));
        body += data + std::string((4 - data.size() % 4) % 4, '\0');
    }
    std::string header = number(uint32_t(start + body.size())) + zero4 + number(0x02100000) + "mntrRGB XYZ " +
                         std::string(12, '\0') + "acsp" + std::string(28, '\0') + fixed(.9642) + fixed(1) +
                         fixed(.8249);
    header.resize(128);
    std::ofstream(path, std::ios::binary) << header << table << body;
}

static void WriteIdentityLut(const std::filesystem::path& path)
{
    std::ofstream out(path);
    out << "LUT_3D_SIZE 2\n";
    for (int i = 0; i < 8; i++)
        out << (i & 1) << ' ' << (i >> 1 & 1) << ' ' << (i >> 2 & 1) << '\n';
}

int main()
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    const auto folder =
        std::filesystem::temp_directory_path() / (L"FrankyLight" + std::to_wstring(GetCurrentProcessId()));
    std::filesystem::create_directories(folder);
    WriteProfile(folder / L"22.icc", 2.2);
    WriteProfile(folder / L"24.icc", 2.4);
    WriteIdentityLut(folder / L"same.cube");

    RenderSettings base;
    base.hdrMode = 2;
    base.outputFormat = 2;
    base.ditherMethod = 3;
    base.peakDetect = false;
    base.sdrNits = float(Peak);
    base.toneMapping = "bt2390";
    using Change = std::function<void(RenderSettings&)>;
    const auto changed = [&](const Change& change)
    {
        auto s = base;
        if (change)
            change(s);
        return s;
    };
    Window sdr;

    // HDR to SDR. The display decodes with this gamma; 0 is true sRGB.
    const auto toSdr = [&](const std::string& name, Source source, double display, const Change& change, float black)
    {
        const Levels wanted = Upload(sdr.backend, source, black);
        const Levels signal = sdr.Signal(changed(change));
        Levels light;
        bool ok = signal[0] < .5 * sdr.step;
        for (int i = 0; i < Patches; i++)
        {
            light[i] = Peak * (display ? std::pow(std::max(signal[i], 0.), display) : SrgbDecode(signal[i]));
            const double want = std::min(wanted[i] / Peak, 1.);
            const double code = display ? std::pow(want, 1 / display) : SrgbEncode(want);
            if (i < BelowKnee && std::abs(signal[i] - code) > 1.6 * sdr.step)
                ok = false;
            if (i && light[i] < light[i - 1])
                ok = false;
        }
        ok = ok && light[Patches - 1] > .98 * Peak;
        Report(name, light, wanted, ok);
    };
    Upload(sdr.backend, Source::Hdr10);
    sdr.Signal(base);
    // Windows decodes an SDR window as sRGB while its HDR is on.
    const double automatic = sdr.windowsHdr ? 0 : 2.2;
    printf("Windows HDR on this display: %s\n", sdr.windowsHdr ? "on" : "off");
    const std::pair<const char*, Source> films[] = {
        {"HDR10", Source::Hdr10}, {"HLG", Source::Hlg}, {"Dolby Vision", Source::DolbyVision}};
    for (const auto& [film, source] : films)
        for (const float black : {.0001f, .005f, .05f})
        {
            if (source == Source::Hlg && black != .0001f)
                continue; // HLG carries no mastering black
            char name[96];
            sprintf_s(name, "%s to SDR, Display Gamma Auto, film black %g nits", film, black);
            toSdr(name, source, automatic, nullptr, black);
        }
    const auto films10 = [&](const char* name, double display, const Change& change)
    { toSdr(std::string("HDR10 to SDR, ") + name, Source::Hdr10, display, change, .005f); };
    films10("sRGB display", 0, [](RenderSettings& s) { s.displayGammaCurve = 2; });
    films10("BT.1886, infinite contrast", 2.4, [](RenderSettings& s) { s.displayGammaCurve = 1; });
    for (int gamma = 180; gamma <= 280; gamma += 5)
        films10(("display " + std::to_string(gamma)).c_str(),
                gamma / 100.,
                [gamma](RenderSettings& s) { s.displayGammaCurve = gamma; });
    films10("8 bit", automatic, [](RenderSettings& s) { s.outputFormat = 1; });
    films10("16-bit float", automatic, [](RenderSettings& s) { s.outputFormat = 3; });
    films10("TV levels", automatic, [](RenderSettings& s) { s.outputLevels = 2; });
    films10("Display P3", automatic, [](RenderSettings& s) { s.displayPrimaries = 5; });
    films10("deband", automatic, [](RenderSettings& s) { s.deband = true; });
    films10("Smooth Motion", automatic, [](RenderSettings& s) { s.smoothMotion = true; });
    for (int gamma : {22, 24})
        films10(("ICC profile 2." + std::to_string(gamma % 10)).c_str(),
                gamma / 10.,
                [&](RenderSettings& s)
                {
                    s.iccEnabled = true;
                    s.iccPath = folder / (std::to_wstring(gamma) + L".icc");
                });
    films10("3D LUT without effect",
            automatic,
            [&](RenderSettings& s)
            {
                s.lutEnabled = true;
                s.lutPath = folder / L"same.cube";
            });

    // Display Contrast: the film's black lands on the display's, for every
    // gamma alike; BT.1886 has its own black handling and is left out.
    {
        std::array<Levels, 3> light;
        Upload(sdr.backend, Source::Hdr10, .005f);
        int n = 0;
        for (int gamma : {0, 220, 240})
        {
            auto s = base;
            s.displayGammaCurve = gamma;
            s.displayContrast = 1000;
            const auto signal = sdr.Signal(s);
            const double display = gamma ? gamma / 100. : automatic;
            for (int i = 0; i < Patches; i++)
                light[n][i] = Peak * (display ? std::pow(signal[i], display) : SrgbDecode(signal[i]));
            n++;
        }
        bool ok = light[1][3] > .12 && light[1][3] < .3 && light[1][0] < .001;
        for (int i = 0; i < Patches; i++)
            for (int k : {0, 2})
                ok = ok && std::abs(light[k][i] - light[1][i]) < .03 + .03 * light[1][i];
        Report("Display Contrast 1000:1 raises shadows alike for every gamma", light[0], light[1], ok);
    }

    // SDR: the signal passes unchanged, or shows the chosen gamma.
    const auto sdrSignal = [&](const std::string& name, const Change& change, const std::function<double(double)>& want)
    {
        Levels wanted = Upload(sdr.backend, Source::Sdr);
        const auto signal = sdr.Signal(changed(change));
        bool ok = true;
        for (int i = 0; i < Patches; i++)
        {
            wanted[i] = want(wanted[i]);
            ok = ok && std::abs(signal[i] - wanted[i]) < 1.6 * sdr.step;
        }
        Report("SDR, " + name, signal, wanted, ok);
    };
    const auto same = [](double v) { return v; };
    sdrSignal("10 bit", nullptr, same);
    sdrSignal("8 bit", [](RenderSettings& s) { s.outputFormat = 1; }, same);
    sdrSignal("16-bit float", [](RenderSettings& s) { s.outputFormat = 3; }, same);
    sdrSignal("TV levels", [](RenderSettings& s) { s.outputLevels = 2; }, same);
    for (int display : {0, 1, 2, 220, 235, 240})
        for (int look : {220, 240, 255})
        {
            const double gamma = display == 1 ? 2.4 : display >= 180 ? display / 100. : display ? 0 : automatic;
            sdrSignal(
                "look " + std::to_string(look) + " on display " + std::to_string(display),
                [=](RenderSettings& s)
                {
                    s.displayGammaCurve = display;
                    s.sdrGammaCurve = look;
                },
                [=](double v)
                {
                    const double light = std::pow(v, look / 100.);
                    return gamma ? std::pow(light, 1 / gamma) : SrgbEncode(light);
                });
        }

    // HDR output, read as an HDR10 display does: rendered without a display,
    // and in the real window when Windows HDR is on.
    for (const bool real : {false, true})
        for (const auto& [film, source] : films)
            for (const float black : {.0001f, .005f, .05f})
                for (const float peak : {0.f, 400.f, 1000.f})
                {
                    if (source == Source::Hlg && (black != .0001f || peak == 400))
                        continue; // HLG adapts its gamma to the display's peak
                    char name[96];
                    sprintf_s(name,
                              "%s to HDR%s, %s %.0f, film black %g nits",
                              film,
                              real ? " window" : "",
                              peak ? "display peak" : "passthrough",
                              peak,
                              black);
                    if (real && !sdr.windowsHdr)
                    {
                        printf("SKIP %s: needs Windows HDR on\n", name);
                        continue;
                    }
                    auto s = base;
                    s.hdrMode = peak ? 3 : 1;
                    s.hdrPassthrough = true;
                    s.hdrNits = peak;
                    s.windowsHdrToggle = 1; // no direct NVIDIA output
                    Levels wanted, signal;
                    if (real)
                    {
                        wanted = Upload(sdr.backend, source, black);
                        signal = sdr.Signal(s);
                    }
                    else
                    {
                        PlaceboBackend backend;
                        Require(SUCCEEDED(backend.SetSettings(s)), "settings");
                        wanted = Upload(backend, source, black);
                        std::vector<uint8_t> out;
                        Require(SUCCEEDED(backend.RenderOffscreen(64, 64, out, true, 16)), "HDR10 output");
                        for (int i = 0; i < Patches; i++)
                            signal[i] =
                                reinterpret_cast<const uint16_t*>(out.data())[(32 * 64 + i * 4 + 2) * 4 + 1] / 65535.;
                    }
                    Levels light;
                    bool ok = true;
                    for (int i = 0; i < Patches; i++)
                    {
                        light[i] = PqToNits(signal[i]);
                        // Tone mapping may bend the steps around the film's black.
                        const bool exact = Nits[i] >= (peak ? 4 * black : 0) && (peak != 400 || Nits[i] <= 50);
                        if (exact && std::abs(signal[i] - NitsToPq(wanted[i])) > 1.6 / 1023)
                            ok = false;
                    }
                    Report(name, light, wanted, ok);
                }

    std::error_code ignored;
    std::filesystem::remove_all(folder, ignored);
    if (g_failed)
        printf("%d light level cases FAILED\n", g_failed);
    return g_failed != 0;
}
