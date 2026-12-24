#pragma once
// Ctrl+J audio and bitrate rows: what the audio track is in the file, what the
// audio renderer receives, and the video/file bitrate. Read from the filter
// graph at stream start only (app thread, no renderer locks taken here).
#include <dshow.h>
#include <mmreg.h>
#include <dvdmedia.h>
#include <wrl/client.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace StreamInfo
{
// Audio codec name from a wave format tag, or empty when unknown.
inline std::wstring AudioTagName(DWORD tag)
{
    switch (tag)
    {
    case WAVE_FORMAT_PCM:
        return L"PCM";
    case WAVE_FORMAT_IEEE_FLOAT:
        return L"PCM float";
    case 0x0050:
        return L"MPEG Audio";
    case 0x0055:
        return L"MP3";
    case 0x00FF:
    case 0x1610:
    case 0x1602:
    case 0x706D:
    case 0x4134504D: // 'MP4A'
    case 0x6134706D: // 'mp4a'
        return L"AAC";
    case 0x2000:
        return L"Dolby Digital (AC-3)";
    case 0x2001:
        return L"DTS";
    case 0xF1AC:
    case 0x43614C66: // 'fLaC'
        return L"FLAC";
    case 0x566F:
    case 0x674F:
    case 0x6750:
    case 0x6751:
        return L"Vorbis";
    case 0x704F:
    case 0x7375704F: // 'Opus'
    case 0x5355504F: // 'OPUS'
        return L"Opus";
    case 0x0161:
    case 0x0162:
    case 0x0163:
        return L"WMA";
    case 0x0092:
        return L"Bitstream Dolby Digital (AC-3)";
    case 0x6C61:
    case 0x63616C61: // 'alac'
    case 0x43414C41: // 'ALAC'
        return L"ALAC";
    default:
        return {};
    }
}

inline bool IsBaseGuid(const GUID& g)
{
    static constexpr GUID base = {0, 0, 0x10, {0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71}};
    return g.Data2 == base.Data2 && g.Data3 == base.Data3 && !std::memcmp(g.Data4, base.Data4, 8);
}

// Codec name of an audio media type: Dolby/DTS subtypes first, then the
// format tag (WAVEFORMATEXTENSIBLE names its real format in SubFormat).
inline std::wstring AudioCodec(const AM_MEDIA_TYPE& type)
{
    // MEDIASUBTYPE_DOLBY_AC3, _DOLBY_DDPLUS, _DOLBY_TRUEHD, _DTS, _DTS_HD, _MPEG2_AUDIO.
    static constexpr GUID ac3 = {0xe06d802c, 0xdb46, 0x11cf, {0xb4, 0xd1, 0x00, 0x80, 0x5f, 0x6c, 0xbb, 0xea}};
    static constexpr GUID ddplus = {0xa7fb87af, 0x2d02, 0x42fb, {0xa4, 0xd4, 0x05, 0xcd, 0x93, 0x84, 0x3b, 0xdd}};
    static constexpr GUID truehd = {0xeb27cec4, 0x163e, 0x4ca3, {0x8b, 0x74, 0x8e, 0x25, 0xf9, 0x1b, 0x51, 0x7e}};
    static constexpr GUID dts = {0xe06d8033, 0xdb46, 0x11cf, {0xb4, 0xd1, 0x00, 0x80, 0x5f, 0x6c, 0xbb, 0xea}};
    static constexpr GUID dtshd = {0xa2e58eb7, 0x0fa9, 0x48bb, {0xa4, 0x0c, 0xfa, 0x0e, 0x15, 0x6d, 0x06, 0x45}};
    static constexpr GUID mpeg2 = {0xe06d802b, 0xdb46, 0x11cf, {0xb4, 0xd1, 0x00, 0x80, 0x5f, 0x6c, 0xbb, 0xea}};
    if (type.subtype == ac3)
        return L"Dolby Digital (AC-3)";
    if (type.subtype == ddplus)
        return L"Dolby Digital Plus (E-AC-3)";
    if (type.subtype == truehd)
        return L"Dolby TrueHD";
    if (type.subtype == dts)
        return L"DTS";
    if (type.subtype == dtshd)
        return L"DTS-HD";
    if (type.subtype == mpeg2)
        return L"MPEG Audio";
    // LAV Splitter's own subtypes: MEDIASUBTYPE_FLAC_FRAMED, _Vorbis2,
    // _HDMV_LPCM_AUDIO (Blu-ray) and _DVD_LPCM_AUDIO.
    static constexpr GUID flac = {0x1541c5c0, 0xcddf, 0x477d, {0xbc, 0x0a, 0x86, 0xf8, 0xae, 0x7f, 0x83, 0x54}};
    static constexpr GUID vorbis = {0x8d2fd10b, 0x5841, 0x4a6b, {0x89, 0x05, 0x58, 0x8f, 0xec, 0x1a, 0xde, 0xd9}};
    static constexpr GUID bluray = {0x949f97fd, 0x56f6, 0x4527, {0xb4, 0xae, 0xdd, 0xeb, 0x37, 0x5a, 0xb8, 0x0f}};
    static constexpr GUID dvd = {0xe06d8032, 0xdb46, 0x11cf, {0xb4, 0xd1, 0x00, 0x80, 0x5f, 0x6c, 0xbb, 0xea}};
    if (type.subtype == flac)
        return L"FLAC";
    if (type.subtype == vorbis)
        return L"Vorbis";
    if (type.subtype == bluray)
        return L"PCM (Blu-ray)";
    if (type.subtype == dvd)
        return L"PCM (DVD)";
    if (type.formattype == FORMAT_WaveFormatEx && type.pbFormat && type.cbFormat >= sizeof(WAVEFORMATEX))
    {
        const auto& wave = *reinterpret_cast<const WAVEFORMATEX*>(type.pbFormat);
        if (wave.wFormatTag == WAVE_FORMAT_EXTENSIBLE && type.cbFormat >= sizeof(WAVEFORMATEXTENSIBLE))
        {
            const GUID& sub = reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(type.pbFormat)->SubFormat;
            // IEC 61937 passthrough: KSDATAFORMAT_SUBTYPE_IEC61937_* share Data2 0x0cea.
            if (sub.Data2 == 0x0cea)
                switch (sub.Data1)
                {
                case 0x0a:
                    return L"Bitstream Dolby Digital Plus (E-AC-3)";
                case 0x0c:
                    return L"Bitstream Dolby TrueHD";
                case 0x08:
                    return L"Bitstream DTS";
                case 0x0b:
                    return L"Bitstream DTS-HD";
                default:
                    return L"Bitstream";
                }
            if (IsBaseGuid(sub))
                if (auto name = AudioTagName(sub.Data1); !name.empty())
                    return name;
        }
        else if (auto name = AudioTagName(wave.wFormatTag); !name.empty())
            return name;
    }
    if (IsBaseGuid(type.subtype))
    {
        if (auto name = AudioTagName(type.subtype.Data1); !name.empty())
            return name;
        // An unknown four-character code is still more useful than nothing.
        wchar_t code[5] = {};
        for (int i = 0; i < 4; i++)
        {
            const unsigned c = (type.subtype.Data1 >> (8 * i)) & 255;
            if (c < 32 || c > 126)
                return L"Audio";
            code[i] = wchar_t(c);
        }
        return code;
    }
    return L"Audio";
}

// "5.1", "2.0", "mono" from the channel count and, where known, the mask.
inline std::wstring ChannelLayout(unsigned channels, DWORD mask)
{
    if (channels == 1)
        return L"mono";
    const bool lfe = mask ? (mask & 0x8) != 0 /* SPEAKER_LOW_FREQUENCY */ : channels == 6 || channels == 8;
    if (channels == 2 && !lfe)
        return L"2.0";
    if (lfe && channels >= 3)
        return std::to_wstring(channels - 1) + L".1";
    return std::to_wstring(channels) + L" ch";
}

inline std::wstring Rate(double bitsPerSecond)
{
    wchar_t text[32];
    if (bitsPerSecond >= 1e6)
        swprintf_s(text, L"%.1f Mb/s", bitsPerSecond / 1e6);
    else
        swprintf_s(text, L"%.0f kb/s", bitsPerSecond / 1e3);
    return text;
}

// "Dolby Digital Plus (E-AC-3) · 48 kHz · 5.1 · 640 kb/s" or "PCM float · 48 kHz · 2.0".
inline std::wstring AudioFormatText(const AM_MEDIA_TYPE& type)
{
    std::wstring text = AudioCodec(type);
    if (type.formattype != FORMAT_WaveFormatEx || !type.pbFormat || type.cbFormat < sizeof(WAVEFORMATEX))
        return text;
    const auto& wave = *reinterpret_cast<const WAVEFORMATEX*>(type.pbFormat);
    const bool extensible = wave.wFormatTag == WAVE_FORMAT_EXTENSIBLE && type.cbFormat >= sizeof(WAVEFORMATEXTENSIBLE);
    const auto* ext = extensible ? reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(type.pbFormat) : nullptr;
    const bool pcm = text.rfind(L"PCM", 0) == 0;
    if (pcm)
    {
        const unsigned bits =
            ext && ext->Samples.wValidBitsPerSample ? ext->Samples.wValidBitsPerSample : wave.wBitsPerSample;
        if (bits && !(text == L"PCM float" && bits == 32))
            text += L" " + std::to_wstring(bits) + L" bit";
    }
    constexpr wchar_t dot[] = L" · ";
    if (wave.nSamplesPerSec)
    {
        wchar_t rate[16];
        if (wave.nSamplesPerSec % 1000)
            swprintf_s(rate, L"%.1f kHz", wave.nSamplesPerSec / 1000.);
        else
            swprintf_s(rate, L"%u kHz", unsigned(wave.nSamplesPerSec / 1000));
        text += dot + std::wstring(rate);
    }
    // Bitstream packs the coded audio into a stereo PCM frame; its channel
    // count says nothing about the track.
    if (wave.nChannels && text.rfind(L"Bitstream", 0) != 0)
        text += dot + ChannelLayout(wave.nChannels, ext ? ext->dwChannelMask : 0);
    // Splitters state lossless tracks (TrueHD, DTS-HD MA) at the size of the
    // decoded PCM (48 kHz 24 bit 7.1: 9.2 Mb/s), not their real bitrate.
    const bool decodedSize =
        wave.nAvgBytesPerSec == DWORD(uint64_t(wave.nSamplesPerSec) * wave.nChannels * wave.wBitsPerSample / 8);
    if (!pcm && text.rfind(L"Bitstream", 0) != 0 && wave.nAvgBytesPerSec > 0 && !decodedSize)
        text += dot + Rate(wave.nAvgBytesPerSec * 8.);
    return text;
}

// The bitrate a splitter states for a video stream, 0 when it gives none.
inline DWORD VideoBitrate(const AM_MEDIA_TYPE& type)
{
    if (!type.pbFormat)
        return 0;
    if ((type.formattype == FORMAT_VideoInfo || type.formattype == FORMAT_MPEGVideo) &&
        type.cbFormat >= sizeof(VIDEOINFOHEADER))
        return reinterpret_cast<const VIDEOINFOHEADER*>(type.pbFormat)->dwBitRate;
    if ((type.formattype == FORMAT_VideoInfo2 || type.formattype == FORMAT_MPEG2Video) &&
        type.cbFormat >= sizeof(VIDEOINFOHEADER2))
        return reinterpret_cast<const VIDEOINFOHEADER2*>(type.pbFormat)->dwBitRate;
    return 0;
}

struct MediaType
{
    AM_MEDIA_TYPE type = {};
    bool valid = false;
    MediaType() = default;
    MediaType(const MediaType&) = delete;
    MediaType& operator=(const MediaType&) = delete;

    ~MediaType()
    {
        if (type.pbFormat)
            CoTaskMemFree(type.pbFormat);
        if (type.pUnk)
            type.pUnk->Release();
    }

    bool Read(IPin* pin)
    {
        valid = pin && SUCCEEDED(pin->ConnectionMediaType(&type));
        return valid;
    }
};

inline bool SameType(const AM_MEDIA_TYPE& a, const AM_MEDIA_TYPE& b)
{
    return a.majortype == b.majortype && a.subtype == b.subtype && a.formattype == b.formattype &&
           a.cbFormat == b.cbFormat && (!a.cbFormat || !std::memcmp(a.pbFormat, b.pbFormat, a.cbFormat));
}

// Connected input pins of a filter whose connection carries `major`.
inline std::vector<Microsoft::WRL::ComPtr<IPin>> ConnectedInputs(IBaseFilter* filter, const GUID& major)
{
    std::vector<Microsoft::WRL::ComPtr<IPin>> result;
    Microsoft::WRL::ComPtr<IEnumPins> pins;
    if (!filter || FAILED(filter->EnumPins(&pins)))
        return result;
    for (int count = 0; count < 128; count++)
    {
        Microsoft::WRL::ComPtr<IPin> pin, peer;
        if (pins->Next(1, &pin, nullptr) != S_OK)
            break;
        PIN_DIRECTION direction;
        if (FAILED(pin->QueryDirection(&direction)) || direction != PINDIR_INPUT || FAILED(pin->ConnectedTo(&peer)))
            continue;
        MediaType type;
        if (type.Read(pin.Get()) && type.type.majortype == major)
            result.push_back(pin);
    }
    return result;
}

inline bool HasOutputPin(IBaseFilter* filter)
{
    Microsoft::WRL::ComPtr<IEnumPins> pins;
    if (!filter || FAILED(filter->EnumPins(&pins)))
        return false;
    for (int count = 0; count < 128; count++)
    {
        Microsoft::WRL::ComPtr<IPin> pin;
        if (pins->Next(1, &pin, nullptr) != S_OK)
            return false;
        PIN_DIRECTION direction;
        if (SUCCEEDED(pin->QueryDirection(&direction)) && direction == PINDIR_OUTPUT)
            return true;
    }
    return false;
}

inline Microsoft::WRL::ComPtr<IBaseFilter> PeerFilter(IPin* pin)
{
    Microsoft::WRL::ComPtr<IPin> peer;
    Microsoft::WRL::ComPtr<IBaseFilter> filter;
    PIN_INFO info = {};
    if (pin && SUCCEEDED(pin->ConnectedTo(&peer)) && SUCCEEDED(peer->QueryPinInfo(&info)) && info.pFilter)
        filter.Attach(info.pFilter);
    return filter;
}

// A switcher (MPC-HC's audio switcher) keeps every track connected; the one
// it plays is the enabled stream whose media type matches an input.
inline Microsoft::WRL::ComPtr<IPin> ActiveInput(IBaseFilter* filter,
                                                const std::vector<Microsoft::WRL::ComPtr<IPin>>& inputs)
{
    if (inputs.size() == 1)
        return inputs[0];
    Microsoft::WRL::ComPtr<IAMStreamSelect> select;
    DWORD streams = 0;
    if (SUCCEEDED(filter->QueryInterface(IID_PPV_ARGS(&select))) && SUCCEEDED(select->Count(&streams)))
        for (DWORD i = 0; i < streams && i < 256; i++)
        {
            AM_MEDIA_TYPE* type = nullptr;
            DWORD flags = 0;
            if (FAILED(select->Info(i, &type, &flags, nullptr, nullptr, nullptr, nullptr, nullptr)) || !type)
                continue;
            Microsoft::WRL::ComPtr<IPin> match;
            if (flags & (AMSTREAMSELECTINFO_ENABLED | AMSTREAMSELECTINFO_EXCLUSIVE))
                for (const auto& pin : inputs)
                {
                    MediaType connected;
                    if (connected.Read(pin.Get()) && SameType(connected.type, *type))
                    {
                        match = pin;
                        break;
                    }
                }
            if (type->pbFormat)
                CoTaskMemFree(type->pbFormat);
            if (type->pUnk)
                type->pUnk->Release();
            CoTaskMemFree(type);
            if (match)
                return match;
        }
    return inputs.empty() ? nullptr : inputs[0];
}

struct Audio
{
    std::wstring input, output;
};

// The first audio renderer (audio input, no output pins) and the path up to
// the decoder: output is what the renderer receives, input the first coded
// format upstream (the splitter's stream).
inline Audio ReadAudio(IFilterGraph* graph)
{
    Audio audio;
    Microsoft::WRL::ComPtr<IEnumFilters> filters;
    if (!graph || FAILED(graph->EnumFilters(&filters)))
        return audio;
    Microsoft::WRL::ComPtr<IBaseFilter> filter, renderer;
    std::vector<Microsoft::WRL::ComPtr<IPin>> rendererInputs;
    for (int count = 0; count < 256 && filters->Next(1, filter.ReleaseAndGetAddressOf(), nullptr) == S_OK; count++)
    {
        auto inputs = ConnectedInputs(filter.Get(), MEDIATYPE_Audio);
        if (!inputs.empty() && !HasOutputPin(filter.Get()))
        {
            renderer = filter;
            rendererInputs = std::move(inputs);
            break;
        }
    }
    if (!renderer)
        return audio;
    auto pin = ActiveInput(renderer.Get(), rendererInputs);
    MediaType rendered;
    if (!rendered.Read(pin.Get()))
        return audio;
    audio.output = AudioFormatText(rendered.type);
    audio.input = audio.output;
    for (int hop = 0; hop < 16 && pin; hop++)
    {
        auto upstream = PeerFilter(pin.Get());
        const auto inputs = ConnectedInputs(upstream.Get(), MEDIATYPE_Audio);
        if (inputs.empty())
            break;
        pin = ActiveInput(upstream.Get(), inputs);
        MediaType type;
        if (type.Read(pin.Get()))
            audio.input = AudioFormatText(type.type);
    }
    return audio;
}

// The bitrate the splitter states for the video stream: the most upstream
// video connection on the path to the renderer that carries one.
inline DWORD ReadVideoBitrate(IPin* rendererInputPeer)
{
    DWORD bitrate = 0;
    auto filter = Microsoft::WRL::ComPtr<IBaseFilter>();
    PIN_INFO info = {};
    if (rendererInputPeer && SUCCEEDED(rendererInputPeer->QueryPinInfo(&info)) && info.pFilter)
        filter.Attach(info.pFilter);
    for (int hop = 0; hop < 16 && filter; hop++)
    {
        const auto inputs = ConnectedInputs(filter.Get(), MEDIATYPE_Video);
        if (inputs.size() != 1)
            break;
        MediaType type;
        if (type.Read(inputs[0].Get()))
            if (const DWORD rate = VideoBitrate(type.type))
                bitrate = rate;
        filter = PeerFilter(inputs[0].Get());
    }
    return bitrate;
}

// The length of the file in 100 ns, 0 when it is unknown (live streams).
inline LONGLONG FileDuration(IPin* rendererInputPeer)
{
    Microsoft::WRL::ComPtr<IMediaSeeking> seeking;
    LONGLONG duration = 0;
    if (!rendererInputPeer || FAILED(rendererInputPeer->QueryInterface(IID_PPV_ARGS(&seeking))) ||
        FAILED(seeking->GetDuration(&duration)) || duration <= 0)
        return 0;
    return duration;
}

// File size over playing time, 0 for streams and unknown lengths.
inline double FileBitrate(const std::wstring& path, IPin* rendererInputPeer)
{
    if (path.empty() || path.find(L"://") != std::wstring::npos)
        return 0;
    WIN32_FILE_ATTRIBUTE_DATA data = {};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data))
        return 0;
    const double bytes = double((uint64_t(data.nFileSizeHigh) << 32) | data.nFileSizeLow);
    const LONGLONG duration = FileDuration(rendererInputPeer);
    if (duration <= 10'000'000)
        return 0;
    return bytes * 8 / (duration / 1e7);
}
} // namespace StreamInfo
