// Issue #49: playback in a window smaller than the video, then full screen,
// player panels and nearby sizes (a window dragged a little, other panels).
// With dynamic constants sizes are runtime values: only a new scaling ratio
// step of a polar (EWA) scaler or a new black bar layout compiles shaders
// (once, into the disk cache); a nearby size and a size seen before must not
// wait for a shader compile. Without a shader cache on disk (test settings)
// every run starts cold.
// Run through Tests/run_tests.py --resize-shaders (it uses test settings).
#include "Renderer/Backend.h"
#include "Renderer/MediaFormat.h"
#include <wrl/client.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>
using Microsoft::WRL::ComPtr;

namespace
{
void Check(bool ok, const char* text)
{
    if (!ok)
    {
        printf("FAIL %s\n", text);
        exit(1);
    }
}

double Now()
{
    LARGE_INTEGER f, c;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return double(c.QuadPart) * 1000 / f.QuadPart;
}
} // namespace

int main()
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    WNDCLASSW wc = {};
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"FrankyResizeShadersTest";
    RegisterClassW(&wc);
    double worst = 0;
    for (int preset : {1, 2})
    {
        HWND window = CreateWindowExW(
            0, wc.lpszClassName, L"Resize shaders", WS_POPUP, 0, 0, 1280, 720, nullptr, nullptr, wc.hInstance, nullptr);
        Check(window != nullptr, "hidden test window");
        PlaceboBackend b;
        RenderSettings s;
        if (preset == 2)
        {
            // High Quality: polar upscaler and debanding
            ScalingSettings scaling;
            strcpy_s(scaling.filters[0].filter, "ewa_lanczossharp");
            strcpy_s(scaling.filters[2].filter, "ewa_lanczossharp");
            s.scaling = scaling;
            s.deband = true;
        }
        Check(SUCCEEDED(b.SetSettings(s)), "settings");
        Check(SUCCEEDED(b.SetWindow(window)), "window");
        ID3D11Device* device = b.EnsureDevice();
        Check(device != nullptr, "device");
        ComPtr<ID3D11DeviceContext> context;
        device->GetImmediateContext(&context);
        D3D11_QUERY_DESC qd = {D3D11_QUERY_EVENT, 0};
        ComPtr<ID3D11Query> done;
        device->CreateQuery(&qd, &done);
        auto present = [&]
        {
            const double start = Now();
            Check(SUCCEEDED(b.Present()), "present");
            context->End(done.Get());
            BOOL flag;
            while (context->GetData(done.Get(), &flag, sizeof(flag), 0) == S_FALSE)
                ;
            return Now() - start;
        };
        VideoFrame f;
        f.width = 1920;
        f.height = 1080;
        f.stride = 1920;
        f.format = PixelFormat::NV12;
        f.color = pl_color_space_bt709;
        std::vector<uint8_t> data(1920 * 1080 * 3 / 2, 128);
        for (size_t i = 0; i < 1920 * 1080; i++)
            data[i] = uint8_t(16 + i * 7 % 219);
        // Playback in the window (the video is scaled down) for a second.
        for (int i = 0; i < 25; i++)
        {
            Check(SUCCEEDED(b.Upload(f, data.data(), data.size())), "upload");
            present();
            Sleep(40);
        }

        // The first full screen and the first black bars (player panels) may
        // compile; the nearby sizes stay within the same ratio steps.
        const struct
        {
            int w, h;
            bool first;
        } sizes[] = {{2400, 1350, true},
                     {2380, 1339, false},
                     {2420, 1361, false},
                     {2400, 1300, true},
                     {2400, 1290, false},
                     {2400, 1350, false},
                     {1280, 720, false},
                     {2400, 1300, false}};

        for (const auto& size : sizes)
        {
            SetWindowPos(window, nullptr, 0, 0, size.w, size.h, SWP_NOZORDER | SWP_NOACTIVATE);
            Check(SUCCEEDED(b.Upload(f, data.data(), data.size())), "upload");
            const double first = present();
            printf("%s: %dx%d first picture %.1f ms%s\n",
                   preset == 1 ? "Default" : "High Quality",
                   size.w,
                   size.h,
                   first,
                   size.first ? " (new)" : "");
            if (!size.first)
                worst = std::max(worst, first);
            for (int i = 0; i < 5; i++)
            {
                Sleep(40);
                Check(SUCCEEDED(b.Upload(f, data.data(), data.size())), "upload");
                present();
            }
        }
        b.SetWindow(nullptr);
        DestroyWindow(window);
    }
    // A shader compile takes several hundred milliseconds; a refresh or two is fine.
    Check(worst < 100, "nearby and known sizes wait for no shader compile");
    puts("PASS nearby and known window sizes without shader compile stalls");

    // Issue #62: with a 2x shader Ctrl+J names the scaler that really runs on
    // the shader's output, not the one the source size alone would need.
    {
        HWND window = CreateWindowExW(
            0, wc.lpszClassName, L"Shader scaling", WS_POPUP, 0, 0, 1280, 720, nullptr, nullptr, wc.hInstance, nullptr);
        Check(window != nullptr, "hidden test window");
        int fsrcnnx = 0;
        while (fsrcnnx < ShaderCount && strcmp(ShaderCatalog[fsrcnnx].file, "FSRCNNX_x2_8_0_4_1.glsl"))
            ++fsrcnnx;
        Check(fsrcnnx < ShaderCount, "FSRCNNX listed");
        PlaceboBackend b;
        RenderSettings s;
        s.userShaders.shaders[fsrcnnx].enabled = 1;
        Check(SUCCEEDED(b.SetSettings(s)), "settings");
        Check(SUCCEEDED(b.SetWindow(window)), "window");
        Check(b.EnsureDevice() != nullptr, "device");
        b.ShowStatistics(true);
        VideoFrame f;
        f.width = 1920;
        f.height = 1080;
        f.stride = 1920;
        f.format = PixelFormat::NV12;
        f.color = pl_color_space_bt709;
        std::vector<uint8_t> data(1920 * 1080 * 3 / 2, 128);
        for (size_t i = 0; i < 1920 * 1080; i++)
            data[i] = uint8_t(16 + i * 13 % 219);
        const auto show = [&](int w, int h)
        {
            SetWindowPos(window, nullptr, 0, 0, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
            std::wstring text;
            // The shader compiles in the background first, then runs.
            for (int i = 0; i < 300; i++)
            {
                Check(SUCCEEDED(b.Upload(f, data.data(), data.size())), "upload");
                Check(SUCCEEDED(b.Present()), "present");
                text = b.StatisticsSnapshot();
                if (i > 30 && text.find(L"(preparing)") == text.npos && text.find(L"FSRCNNX") != text.npos)
                    break;
                Sleep(20);
            }
            const auto at = text.find(L"Image\t");
            const auto line = at == text.npos ? std::wstring() : text.substr(at, text.find(L'\n', at) - at);
            const auto shaders = text.find(L"Shaders\t");
            const auto list =
                shaders == text.npos ? std::wstring() : text.substr(shaders, text.find(L'\n', shaders) - shaders);
            printf("1080p in %dx%d: %ls | %ls\n", w, h, line.c_str(), list.c_str());
            return std::pair{line, list};
        };
        auto [exact, exactShaders] = show(3840, 2160);
        Check(exact.find(L"Upscaler: skipped (done by shader)") != exact.npos,
              "shader output at the window size: scaler skipped");
        Check(exactShaders.find(L"(off at this size)") == exactShaders.npos, "the shader ran");
        auto [over, overShaders] = show(2560, 1440);
        Check(over.find(L"Downscaler: ") != over.npos && over.find(L"skipped") == over.npos,
              "shader output above the window size: downscaler");
        auto [little, littleShaders] = show(2048, 1152);
        Check(little.find(L"Upscaler: ") != little.npos && little.find(L"skipped") == little.npos,
              "small enlargement: upscaler");
        Check(littleShaders.find(L"FSRCNNX 2x (off at this size)") != littleShaders.npos,
              "below 1.2x the shader does not run");
        b.SetWindow(nullptr);
        DestroyWindow(window);
    }
    puts("PASS Ctrl+J names the scaler that runs after a scaling shader");

    // Issue #79: 1440x1080 from LAV in rows of 1472 (our 64-byte row
    // request), pillarboxed in 4K. RAVU Zoom writes the output size; with the
    // padding in the picture its output was too narrow and the main scaler
    // stretched it afterwards.
    {
        VIDEOINFOHEADER2 info = {};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = 1472;
        info.bmiHeader.biHeight = 1080;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 12;
        info.bmiHeader.biCompression = MAKEFOURCC('N', 'V', '1', '2');
        info.rcSource = info.rcTarget = {0, 0, 1440, 1080};
        info.dwPictAspectRatioX = 4;
        info.dwPictAspectRatioY = 3;
        AM_MEDIA_TYPE type = {};
        type.majortype = MEDIATYPE_Video;
        type.subtype = MEDIASUBTYPE_NV12;
        type.formattype = FORMAT_VideoInfo2;
        type.cbFormat = sizeof(info);
        type.pbFormat = reinterpret_cast<BYTE*>(&info);
        MediaFormat format;
        Check(SUCCEEDED(ParseFormat(type, format)) && format.frame.stride == 1472, "padded LAV type");
        int ravu = 0;
        while (ravu < ShaderCount && strcmp(ShaderCatalog[ravu].file, "ravu_zoom_ar_r2.glsl"))
            ++ravu;
        Check(ravu < ShaderCount, "RAVU Zoom AR listed");
        HWND window = CreateWindowExW(
            0, wc.lpszClassName, L"Padded rows", WS_POPUP, 0, 0, 3840, 2160, nullptr, nullptr, wc.hInstance, nullptr);
        Check(window != nullptr, "hidden test window");
        PlaceboBackend b;
        RenderSettings s;
        s.userShaders.shaders[ravu].enabled = 1;
        Check(SUCCEEDED(b.SetSettings(s)), "settings");
        Check(SUCCEEDED(b.SetWindow(window)), "window");
        Check(b.EnsureDevice() != nullptr, "device");
        b.ShowStatistics(true);
        b.SetGeometry(format.source, RECT{480, 0, 3360, 2160});
        VideoFrame f = format.frame;
        f.color = pl_color_space_bt709;
        std::vector<uint8_t> data(size_t(f.stride) * 1080 * 3 / 2, 128);
        for (size_t i = 0; i < size_t(f.stride) * 1080; i++)
            data[i] = uint8_t(16 + i * 13 % 219);
        std::wstring text;
        for (int i = 0; i < 300; i++)
        {
            Check(SUCCEEDED(b.Upload(f, data.data(), data.size())), "upload");
            Check(SUCCEEDED(b.Present()), "present");
            text = b.StatisticsSnapshot();
            if (i > 30 && text.find(L"(preparing)") == text.npos && text.find(L"RAVU") != text.npos)
                break;
            Sleep(20);
        }
        const auto at = text.find(L"Image\t");
        const auto line = at == text.npos ? std::wstring() : text.substr(at, text.find(L'\n', at) - at);
        printf("1440x1080 in rows of 1472, RAVU Zoom to 2880x2160: %ls\n", line.c_str());
        Check(line.find(L"Upscaler: skipped (done by shader)") != line.npos,
              "RAVU Zoom fills the output; no scaler after it");
        b.SetWindow(nullptr);
        DestroyWindow(window);
    }
    puts("PASS padded rows: RAVU Zoom output needs no scaler after it (issue #79)");

    // Issue #78: Windows HDR switched off in a small window, where enlarging
    // shaders are off (//!WHEN), then full screen: ArtCNN for the new output
    // and size compiles in the background while the picture goes on plainly;
    // compiled on the playing thread it froze the picture for seconds.
    // Measured against the same steps without the shader.
    {
        int artcnn = 0;
        while (artcnn < ShaderCount && strcmp(ShaderCatalog[artcnn].file, "ArtCNN_C4F16.glsl"))
            ++artcnn;
        Check(artcnn < ShaderCount, "ArtCNN listed");
        const int screenW = GetSystemMetrics(SM_CXSCREEN), screenH = GetSystemMetrics(SM_CYSCREEN);
        double stalls[2] = {};
        for (const bool shader : {false, true})
        {
            HWND window = CreateWindowExW(0,
                                          wc.lpszClassName,
                                          L"Output change",
                                          WS_POPUP,
                                          0,
                                          0,
                                          1280,
                                          720,
                                          nullptr,
                                          nullptr,
                                          wc.hInstance,
                                          nullptr);
            Check(window != nullptr, "hidden test window");
            PlaceboBackend b;
            RenderSettings s;
            s.userShaders.shaders[artcnn].enabled = shader;
            s.rtxHdr = true;
            Check(SUCCEEDED(b.SetSettings(s)), "settings");
            b.SetDisplayHdrState(1, true);
            Check(SUCCEEDED(b.SetWindow(window)), "window");
            ID3D11Device* device = b.EnsureDevice();
            Check(device != nullptr, "device");
            b.ShowStatistics(true);
            ComPtr<ID3D11DeviceContext> context;
            device->GetImmediateContext(&context);
            D3D11_QUERY_DESC qd = {D3D11_QUERY_EVENT, 0};
            ComPtr<ID3D11Query> done;
            device->CreateQuery(&qd, &done);
            VideoFrame f;
            f.width = 1920;
            f.height = 1080;
            f.stride = 1920;
            f.format = PixelFormat::NV12;
            f.color = pl_color_space_bt709;
            std::vector<uint8_t> data(1920 * 1080 * 3 / 2, 128);
            for (size_t i = 0; i < 1920 * 1080; i++)
                data[i] = uint8_t(16 + i * 11 % 219);
            auto present = [&]
            {
                Check(SUCCEEDED(b.Upload(f, data.data(), data.size())), "upload");
                const double start = Now();
                Check(SUCCEEDED(b.Present()), "present");
                context->End(done.Get());
                BOOL flag;
                while (context->GetData(done.Get(), &flag, sizeof(flag), 0) == S_FALSE)
                    ;
                return Now() - start;
            };
            // Playback in the window until the shaders are compiled.
            std::wstring text;
            const auto settle = [&]
            {
                for (int i = 0; i < 1500; i++)
                {
                    present();
                    text = b.StatisticsSnapshot();
                    if (i > 30 && text.find(L"(preparing)") == text.npos)
                        break;
                    Sleep(20);
                }
            };
            settle();
            const auto at = text.find(L"RTX Video\t");
            const std::wstring rtxRow = at == text.npos ? L"-" : text.substr(at, text.find(L'\n', at) - at);
            // Windows HDR off in the window, then full screen.
            b.SetDisplayHdrState(0, true);
            settle();
            SetWindowPos(window, nullptr, 0, 0, screenW, screenH, SWP_NOZORDER | SWP_NOACTIVATE);
            // The picture goes on plainly until ArtCNN is compiled.
            double worst = 0;
            int plain = 0;
            for (int i = 0; i < 3000; i++)
            {
                worst = std::max(worst, present());
                text = b.StatisticsSnapshot();
                const bool preparing = text.find(L"(preparing)") != text.npos;
                plain += preparing;
                if (!preparing && i >= 15)
                    break;
                Sleep(20);
            }
            Check(!shader || (text.find(L"ArtCNN") != text.npos && text.find(L"(off at this size)") == text.npos &&
                              text.find(L"(preparing)") == text.npos),
                  "ArtCNN runs at full screen");
            stalls[shader] = worst;
            // A try that met a shader still compiling is no error (issue #82
            // log: "incompatible signature" at each new size).
            const auto error = b.LastError();
            if (!error.empty())
                printf("libplacebo error: %s\n", error.c_str());
            Check(error.empty(), "renders that wait for a compiling shader log no error");
            printf("Windows HDR off in a window, then full screen %dx%d %s: longest picture %.1f ms, %d plain "
                   "pictures while compiling (before: %ls)\n",
                   screenW,
                   screenH,
                   shader ? "with ArtCNN" : "without shaders",
                   worst,
                   plain,
                   rtxRow.c_str());
            b.SetWindow(nullptr);
            DestroyWindow(window);
        }
        // ArtCNN compiled on the playing thread added seconds.
        Check(stalls[1] < stalls[0] + 250, "full screen after a new output compiles no shader during playback");
    }
    puts("PASS a new output compiles the shaders in the background");
    return 0;
}
