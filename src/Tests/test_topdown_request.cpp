// Issue #64: bottom-up RGB is requested top-down from the upstream filter
// with the media type on a buffer. A filter that takes that buffer, switches
// and then drops it (a flush while seeking or pausing) writes top-down from
// then on, without a type on the samples; the renderer must still know.
// Run through Tests/run_tests.py --topdown-request (it uses test settings).
#include "Renderer/Filter.h"
#include <wrl/client.h>
#include <cstdio>
#include <cstdlib>
#include <vector>
using Microsoft::WRL::ComPtr;
HINSTANCE g_hInst = nullptr;

namespace
{
constexpr int Size = 64, Tall = 96;

void Check(HRESULT hr, const char* what)
{
    if (FAILED(hr))
    {
        printf("FAIL %s %08lx\n", what, hr);
        exit(1);
    }
}

void Require(bool ok, const char* what)
{
    Check(ok ? S_OK : E_FAIL, what);
}

CMediaType RgbType(int height)
{
    VIDEOINFOHEADER info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = Size;
    info.bmiHeader.biHeight = height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    info.bmiHeader.biSizeImage = Size * std::abs(height) * 4;
    info.AvgTimePerFrame = 400000;
    CMediaType type;
    type.SetType(&MEDIATYPE_Video);
    type.SetSubtype(&MEDIASUBTYPE_RGB32);
    type.SetFormatType(&FORMAT_VideoInfo);
    type.SetFormat(reinterpret_cast<BYTE*>(&info), sizeof(info));
    type.SetSampleSize(info.bmiHeader.biSizeImage);
    return type;
}

// A decoder such as DirectVobSub's upstream: bottom-up RGB32, accepts the
// top-down variant and follows a type handed over with a buffer.
class Source final : public CBaseFilter
{
    CCritSec lock;

  public:
    class Output final : public CBaseOutputPin
    {
      public:
        bool topDown = false;
        // Drop the buffer that brings the new type instead of delivering it.
        bool dropTyped = false;
        int typed = 0;
        // Rows of the picture now; a reconnect may make it taller (DirectVobSub
        // extending the picture to 4:3).
        int height = Size;
        // Answer the top-down request with S_FALSE, as DirectVobSub does.
        bool refuseTopDown = false;
        // Like DirectVobSub extending to 4:3: refuse top-down only at the
        // old size, and write the top row first even under a positive height
        // until a buffer brings the top-down type (issue 64).
        bool likeVobSub = false;

        Output(Source* source, CCritSec* lock, HRESULT* hr)
            : CBaseOutputPin(NAME("Top-down test output"), source, lock, hr, L"Output")
        {
        }

        HRESULT CheckMediaType(const CMediaType* mt) override
        {
            const auto* info = mt && mt->formattype == FORMAT_VideoInfo && mt->pbFormat
                                   ? reinterpret_cast<const VIDEOINFOHEADER*>(mt->pbFormat)
                                   : nullptr;
            if (!info || mt->subtype != MEDIASUBTYPE_RGB32 || info->bmiHeader.biWidth != Size ||
                (std::abs(info->bmiHeader.biHeight) != Size && std::abs(info->bmiHeader.biHeight) != Tall))
                return VFW_E_TYPE_NOT_ACCEPTED;
            if (likeVobSub && info->bmiHeader.biHeight == -Size)
                return S_FALSE;
            return refuseTopDown && info->bmiHeader.biHeight < 0 ? S_FALSE : S_OK;
        }

        HRESULT GetMediaType(int index, CMediaType* mt) override
        {
            if (index < 0)
                return E_INVALIDARG;
            if (index)
                return VFW_S_NO_MORE_ITEMS;
            *mt = RgbType(Size);
            return S_OK;
        }

        HRESULT DecideBufferSize(IMemAllocator* allocator, ALLOCATOR_PROPERTIES* props) override
        {
            props->cBuffers = 3;
            props->cbBuffer = Size * Tall * 4;
            props->cbAlign = 1;
            ALLOCATOR_PROPERTIES actual{};
            return allocator->SetProperties(props, &actual);
        }

        // Takes a buffer; a type on it switches the row order, as
        // CBaseVideoFilter and LAV Video do.
        ComPtr<IMediaSample> Buffer()
        {
            ComPtr<IMediaSample> sample;
            Check(GetDeliveryBuffer(&sample, nullptr, nullptr, 0), "video buffer");
            AM_MEDIA_TYPE* changed = nullptr;
            if (sample->GetMediaType(&changed) == S_OK && changed)
            {
                CMediaType type(*changed);
                DeleteMediaType(changed);
                topDown = reinterpret_cast<const VIDEOINFOHEADER*>(type.pbFormat)->bmiHeader.biHeight < 0;
                SetMediaType(&type);
                ++typed;
            }
            return sample;
        }

        // Top half red, bottom half blue, in the row order now in use.
        void Send(int index)
        {
            auto sample = Buffer();
            if (dropTyped && typed == 1)
            {
                dropTyped = false;
                sample.Reset(); // flushed, never delivered
                sample = Buffer();
            }
            BYTE* data = nullptr;
            Check(sample->GetPointer(&data), "video data");
            for (int row = 0; row < height; ++row)
            {
                const int line = topDown || likeVobSub ? row : height - 1 - row;
                const bool top = line < height / 2;
                for (int x = 0; x < Size; ++x)
                {
                    BYTE* pixel = data + (row * Size + x) * 4;
                    pixel[0] = top ? 0 : 200; // blue
                    pixel[1] = 0;
                    pixel[2] = top ? 200 : 0; // red
                    pixel[3] = 255;
                }
            }
            REFERENCE_TIME start = index * 400000LL, stop = start + 400000;
            sample->SetTime(&start, &stop);
            sample->SetSyncPoint(TRUE);
            sample->SetActualDataLength(Size * height * 4);
            Check(Deliver(sample.Get()), "video sample");
        }
    } output;

    explicit Source(HRESULT* hr)
        : CBaseFilter(NAME("Top-down test source"), nullptr, &lock, CLSID_NULL), output(this, &lock, hr)
    {
    }

    int GetPinCount() override
    {
        return 1;
    }

    CBasePin* GetPin(int index) override
    {
        return index == 0 ? &output : nullptr;
    }
};

// Plays a few pictures and reports whether red is shown on top.
// reconnect: 0 none, 1 while paused to a taller bottom-up picture, 2 to a
// taller top-down one (DirectVobSub extending 1080 to 1440 before playback).
bool RedOnTop(bool dropTyped, int& typed, int reconnect = 0)
{
    HRESULT hr = S_OK;
    auto renderer = new Renderer(nullptr, &hr);
    Check(hr, "renderer");
    ComPtr<IBaseFilter> filter;
    Check(renderer->QueryInterface(IID_PPV_ARGS(&filter)), "renderer interface");
    auto source = new Source(&hr);
    Check(hr, "source");
    ComPtr<IBaseFilter> sourceRef;
    Check(source->QueryInterface(IID_PPV_ARGS(&sourceRef)), "source interface");
    source->output.dropTyped = dropTyped;
    source->output.refuseTopDown = reconnect == 1 || reconnect == 2;
    source->output.likeVobSub = reconnect == 3;
    ComPtr<IGraphBuilder> graph;
    Check(CoCreateInstance(CLSID_FilterGraph, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&graph)), "graph");
    Check(graph->AddFilter(sourceRef.Get(), L"Source"), "add source");
    Check(graph->AddFilter(filter.Get(), L"Renderer"), "add renderer");
    const CMediaType bottomUp = RgbType(Size);
    Check(graph->ConnectDirect(&source->output, renderer->GetPin(0), &bottomUp), "connection");
    HWND host = CreateWindowExW(
        0, L"STATIC", L"Top-down test", WS_OVERLAPPEDWINDOW, 0, 0, 256, 256, nullptr, nullptr, nullptr, nullptr);
    Require(host != nullptr, "owner window");
    ComPtr<IVideoWindow> video;
    Check(filter.As(&video), "video window");
    Check(video->put_Owner(reinterpret_cast<OAHWND>(host)), "video owner");
    ComPtr<IMediaControl> playback;
    Check(graph.As(&playback), "playback");
    if (reconnect)
    {
        Check(playback->Pause(), "pause");
        // 3: DirectVobSub's case, a positive height for rows written top first.
        const CMediaType taller = RgbType(reconnect == 2 ? -Tall : Tall);
        Check(renderer->GetPin(0)->ReceiveConnection(&source->output, &taller), "reconnect while paused");
        Check(source->output.SetMediaType(&taller), "source takes the taller type");
        source->output.height = Tall;
        source->output.topDown = reconnect == 2;
    }
    Check(playback->Run(), "run");
    for (int i = 0; i < 8; ++i)
    {
        source->output.Send(i);
        Sleep(30);
    }
    Sleep(300);
    ComPtr<IBasicVideo> basic;
    Check(filter.As(&basic), "basic video");
    long bytes = 0;
    Check(basic->GetCurrentImage(&bytes, nullptr), "image size");
    std::vector<BYTE> image(bytes);
    Check(basic->GetCurrentImage(&bytes, reinterpret_cast<long*>(image.data())), "image");
    const auto* header = reinterpret_cast<const BITMAPINFOHEADER*>(image.data());
    const auto* pixels = image.data() + header->biSize;
    // The DIB may be top-down (negative height) or bottom-up.
    const int topRow = header->biHeight < 0 ? 8 : std::abs(header->biHeight) - 1 - 8;
    const BYTE* top = pixels + (topRow * header->biWidth + header->biWidth / 2) * 4;
    typed = source->output.typed;
    const bool red = top[2] > 100 && top[0] < 60;
    printf("  drop=%d reconnect=%d %ldx%ld typed buffers=%d source writes %s, top pixel B=%u R=%u\n",
           dropTyped,
           reconnect,
           header->biWidth,
           std::abs(header->biHeight),
           typed,
           source->output.topDown ? "top-down" : "bottom-up",
           top[0],
           top[2]);
    Check(playback->Stop(), "stop");
    video->put_Owner(0);
    DestroyWindow(host);
    return red;
}
} // namespace

int main()
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    Check(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED), "COM");
    int typed = 0;
    Require(RedOnTop(false, typed), "a filter that follows the top-down request shows upright");
    Require(typed >= 1, "the renderer asks for top-down RGB");
    puts("PASS top-down request followed: picture upright");
    Require(RedOnTop(true, typed), "the top-down buffer dropped by a flush: picture still upright");
    puts("PASS top-down buffer dropped by a flush: picture upright");
    Require(RedOnTop(false, typed, 1), "reconnect while paused to a taller bottom-up picture: upright");
    puts("PASS reconnect while paused, bottom-up: picture upright");
    Require(RedOnTop(false, typed, 2), "reconnect while paused to a taller top-down picture: upright");
    puts("PASS reconnect while paused, top-down: picture upright");
    Require(RedOnTop(false, typed, 3), "DirectVobSub refuses top-down at the old size, reconnects taller: upright");
    Require(typed >= 1, "the renderer asks for top-down again after the reconnect");
    puts("PASS top-down asked again after a reconnect (DirectVobSub extending to 4:3): picture upright");
    return 0;
}
