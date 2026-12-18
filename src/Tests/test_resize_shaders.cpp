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
#include <cmath>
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

    // Issue #99: a chroma shader (CfL Prediction) brings the chroma to luma
    // size, so libplacebo's chroma upscaler does not run.
    {
        HWND window = CreateWindowExW(
            0, wc.lpszClassName, L"Chroma shader", WS_POPUP, 0, 0, 1920, 1080, nullptr, nullptr, wc.hInstance, nullptr);
        Check(window != nullptr, "hidden test window");
        int cfl = 0;
        while (cfl < ShaderCount && strcmp(ShaderCatalog[cfl].file, "CfL_Prediction_RT.glsl"))
            ++cfl;
        Check(cfl < ShaderCount, "CfL Prediction listed");
        VideoFrame f;
        f.width = 1920;
        f.height = 1080;
        f.stride = 1920;
        f.format = PixelFormat::NV12;
        f.color = pl_color_space_bt709;
        std::vector<uint8_t> data(1920 * 1080 * 3 / 2, 128);
        for (size_t i = 0; i < 1920 * 1080; i++)
            data[i] = uint8_t(16 + i * 13 % 219);
        const auto chroma = [&](bool shader)
        {
            PlaceboBackend b;
            RenderSettings s;
            s.userShaders.shaders[cfl].enabled = shader;
            Check(SUCCEEDED(b.SetSettings(s)), "settings");
            Check(SUCCEEDED(b.SetWindow(window)), "window");
            Check(b.EnsureDevice() != nullptr, "device");
            b.ShowStatistics(true);
            std::wstring text;
            for (int i = 0; i < 300; i++)
            {
                Check(SUCCEEDED(b.Upload(f, data.data(), data.size())), "upload");
                Check(SUCCEEDED(b.Present()), "present");
                text = b.StatisticsSnapshot();
                if (i > 30 && text.find(L"(preparing)") == text.npos && (!shader || text.find(L"CfL") != text.npos))
                    break;
                Sleep(20);
            }
            b.SetWindow(nullptr);
            const auto at = text.find(L"Chroma\t");
            const auto line = at == text.npos ? std::wstring() : text.substr(at, text.find(L'\n', at) - at);
            printf("1080p NV12, CfL Prediction %s: %ls\n", shader ? "on" : "off", line.c_str());
            return line;
        };
        const auto with = chroma(true);
        Check(with.find(L"Upscaler: skipped (done by shader)") != with.npos, "chroma shader: chroma scaler skipped");
        const auto without = chroma(false);
        Check(without.find(L"Upscaler: ") != without.npos && without.find(L"skipped") == without.npos,
              "without the shader the chroma scaler runs");
        DestroyWindow(window);
    }
    puts("PASS Ctrl+J shows the chroma scaler skipped behind a chroma shader (issue #99)");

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

    // Black bar crop: 1280x720 with 36-row bars, cropped to 1280x648 and
    // shown at 2845x1440. RAVU Zoom scales the whole picture, bars included,
    // so its output must be larger than the window for the crop to fill it
    // (libplacebo patch 0004); else the main scaler ran again afterwards.
    // A bright cross must still land where the crop puts it. The second case
    // crops through black bar detection in a 1312-row player window: the
    // file's 16:9 makes the shown part a fraction wider than the picture
    // (-0.1..1280.1) and the grown output is rounded to whole pixels.
    struct CropCase
    {
        int windowW, windowH;
        bool detect; // black bar detection crops (else the crop is given)
        RECT target;
        double crossX, crossY; // x0 + 640 * w / 1280, (360 - 36) * h / 648
    };

    for (const CropCase& c : {CropCase{3440, 1440, false, {297, 0, 3142, 1440}, 1719.5, 720},
                              CropCase{3440, 1312, true, {554, 0, 2886, 1312}, 1719.5, 656}})
    {
        int ravu = 0;
        while (ravu < ShaderCount && strcmp(ShaderCatalog[ravu].file, "ravu_zoom_ar_r2.glsl"))
            ++ravu;
        HWND window = CreateWindowExW(0,
                                      wc.lpszClassName,
                                      L"Black bar crop",
                                      WS_POPUP,
                                      0,
                                      0,
                                      c.windowW,
                                      c.windowH,
                                      nullptr,
                                      nullptr,
                                      wc.hInstance,
                                      nullptr);
        Check(window != nullptr, "hidden test window");
        PlaceboBackend b;
        RenderSettings s;
        s.userShaders.shaders[ravu].enabled = 1;
        if (c.detect)
        {
            s.blackBars.enabled = s.blackBars.crop = TRUE;
            s.blackBars.delay = 0;
        }
        Check(SUCCEEDED(b.SetSettings(s)), "settings");
        Check(SUCCEEDED(b.SetWindow(window)), "window");
        Check(b.EnsureDevice() != nullptr, "device");
        b.ShowStatistics(true);
        // The player's rectangle for the whole 16:9 picture, or the crop itself
        b.SetGeometry(c.detect ? RECT{0, 0, 1280, 720} : RECT{0, 36, 1280, 684}, c.target);
        VideoFrame f;
        f.width = 1280;
        f.height = 720;
        f.stride = 1280;
        f.format = PixelFormat::NV12;
        f.color = pl_color_space_bt709;
        f.aspectX = 16;
        f.aspectY = 9;
        std::vector<uint8_t> data(1280 * 720 * 3 / 2, 128);
        for (int y = 0; y < 720; y++)
            for (int x = 0; x < 1280; x++)
                data[size_t(y) * 1280 + x] = y < 36 || y >= 684                               ? 16
                                             : (y >= 358 && y < 362) || (x >= 638 && x < 642) ? 235
                                                                                              : 110;
        std::vector<int> column(c.windowH), row(c.windowW);
        b.SetPresentProbeForTest(
            [&](ID3D11Texture2D* texture)
            {
                ComPtr<ID3D11Device> device;
                texture->GetDevice(&device);
                ComPtr<ID3D11DeviceContext> context;
                device->GetImmediateContext(&context);
                D3D11_TEXTURE2D_DESC d;
                texture->GetDesc(&d);
                if (d.Width != UINT(c.windowW) || d.Height != UINT(c.windowH))
                    return;
                d.Usage = D3D11_USAGE_STAGING;
                d.BindFlags = 0;
                d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
                d.MiscFlags = 0;
                ComPtr<ID3D11Texture2D> staging;
                Check(SUCCEEDED(device->CreateTexture2D(&d, nullptr, &staging)), "capture texture");
                context->CopyResource(staging.Get(), texture);
                D3D11_MAPPED_SUBRESOURCE map = {};
                Check(SUCCEEDED(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &map)), "capture pixels");
                const bool ten = d.Format == DXGI_FORMAT_R10G10B10A2_UNORM;
                const auto green = [&](UINT x, UINT y)
                {
                    const auto px = reinterpret_cast<const uint32_t*>(static_cast<const uint8_t*>(map.pData) +
                                                                      size_t(y) * map.RowPitch)[x];
                    return ten ? int(px >> 10 & 1023) : int(px >> 8 & 255) * 4;
                };
                for (UINT y = 0; y < UINT(c.windowH); y++)
                    column[y] = green(1100, y);
                for (UINT x = 0; x < UINT(c.windowW); x++)
                    row[x] = green(x, 300);
                context->Unmap(staging.Get(), 0);
            });
        std::wstring text;
        for (int i = 0; i < 300; i++)
        {
            Check(SUCCEEDED(b.Upload(f, data.data(), data.size())), "upload");
            Check(SUCCEEDED(b.Present()), "present");
            text = b.StatisticsSnapshot();
            if (i > 30 && text.find(L"(preparing)") == text.npos && text.find(L"RAVU") != text.npos &&
                (!c.detect || text.find(L"crop on") != text.npos))
                break;
            Sleep(20);
        }
        b.ShowStatistics(false);
        for (int i = 0; i < 5; i++)
        {
            Check(SUCCEEDED(b.Upload(f, data.data(), data.size())), "upload");
            Check(SUCCEEDED(b.Present()), "present");
            Sleep(20);
        }
        b.SetPresentProbeForTest({});
        const auto at = text.find(L"Image\t");
        const auto line = at == text.npos ? std::wstring() : text.substr(at, text.find(L'\n', at) - at);
        const auto shaders = text.find(L"Shaders\t");
        const auto list =
            shaders == text.npos ? std::wstring() : text.substr(shaders, text.find(L'\n', shaders) - shaders);
        // Centre of the bright lines (rows 358..361, columns 638..641)
        const auto centre = [](const std::vector<int>& v)
        {
            const int peak = *std::max_element(v.begin(), v.end());
            double sum = 0, weight = 0;
            for (size_t i = 0; i < v.size(); i++)
                if (v[i] > peak * 3 / 4)
                    sum += double(i), weight++;
            return weight ? sum / weight : -1.;
        };
        const double y = centre(column), x = centre(row);
        printf("1280x720 cropped 36..684 (%s) in %dx%d: %ls | %ls | cross at %.1f, %.1f\n",
               c.detect ? "black bar detection" : "given",
               c.windowW,
               c.windowH,
               line.c_str(),
               list.c_str(),
               x,
               y);
        Check(list.find(L"(off at this size)") == list.npos, "RAVU Zoom ran");
        Check(line.find(L"Upscaler: skipped (done by shader)") != line.npos,
              "RAVU Zoom fills the cropped output; no scaler after it");
        Check(std::abs(y - c.crossY) < 2.5 && std::abs(x - c.crossX) < 2.5, "the crop lands where it should");
        b.SetWindow(nullptr);
        DestroyWindow(window);
    }
    puts("PASS black bar crop: RAVU Zoom output needs no scaler after it");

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
