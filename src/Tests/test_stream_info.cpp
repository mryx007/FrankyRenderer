// Ctrl+J audio and bitrate text (Renderer/StreamInfo.h).
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <initguid.h>
#include "Renderer/StreamInfo.h"
#include <ks.h>
#include <ksmedia.h>
#include <cstdio>

namespace
{
int failures = 0;

void Expect(const std::wstring& got, const std::wstring& want, const char* what)
{
    if (got == want)
        return;
    std::fwprintf(stderr, L"FAIL %hs: got \"%ls\", want \"%ls\"\n", what, got.c_str(), want.c_str());
    failures++;
}

AM_MEDIA_TYPE Wave(const GUID& subtype, WAVEFORMATEXTENSIBLE& format, bool extensible)
{
    AM_MEDIA_TYPE type = {};
    type.majortype = MEDIATYPE_Audio;
    type.subtype = subtype;
    type.formattype = FORMAT_WaveFormatEx;
    type.pbFormat = reinterpret_cast<BYTE*>(&format);
    type.cbFormat = extensible ? sizeof(WAVEFORMATEXTENSIBLE) : sizeof(WAVEFORMATEX);
    return type;
}

GUID Tag(DWORD tag)
{
    return {tag, 0, 0x10, {0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71}};
}
} // namespace

int main()
{
    // E-AC-3 5.1 at 640 kb/s, as LAV Splitter offers it.
    {
        static constexpr GUID ddplus = {0xa7fb87af, 0x2d02, 0x42fb, {0xa4, 0xd4, 0x05, 0xcd, 0x93, 0x84, 0x3b, 0xdd}};
        WAVEFORMATEXTENSIBLE f = {};
        f.Format.wFormatTag = 0x2000;
        f.Format.nChannels = 6;
        f.Format.nSamplesPerSec = 48000;
        f.Format.nAvgBytesPerSec = 80000;
        Expect(StreamInfo::AudioFormatText(Wave(ddplus, f, false)),
               L"Dolby Digital Plus (E-AC-3) · 48 kHz · 5.1 · 640 kb/s",
               "E-AC-3");
    }
    // Decoded float stereo (extensible), the usual LAV Audio output.
    {
        WAVEFORMATEXTENSIBLE f = {};
        f.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
        f.Format.nChannels = 2;
        f.Format.nSamplesPerSec = 48000;
        f.Format.wBitsPerSample = 32;
        f.Format.nAvgBytesPerSec = 48000 * 8;
        f.Samples.wValidBitsPerSample = 32;
        f.dwChannelMask = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT;
        f.SubFormat = Tag(WAVE_FORMAT_IEEE_FLOAT);
        Expect(StreamInfo::AudioFormatText(Wave(Tag(WAVE_FORMAT_IEEE_FLOAT), f, true)),
               L"PCM float · 48 kHz · 2.0",
               "float stereo");
    }
    // 24-bit integer 7.1 at 44.1 kHz.
    {
        WAVEFORMATEXTENSIBLE f = {};
        f.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
        f.Format.nChannels = 8;
        f.Format.nSamplesPerSec = 44100;
        f.Format.wBitsPerSample = 32;
        f.Samples.wValidBitsPerSample = 24;
        f.dwChannelMask = KSAUDIO_SPEAKER_7POINT1_SURROUND;
        f.SubFormat = Tag(WAVE_FORMAT_PCM);
        Expect(StreamInfo::AudioFormatText(Wave(Tag(WAVE_FORMAT_PCM), f, true)),
               L"PCM 24 bit · 44.1 kHz · 7.1",
               "PCM 7.1");
    }
    // Passthrough to the receiver: no channel count or bitrate of the carrier.
    {
        WAVEFORMATEXTENSIBLE f = {};
        f.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
        f.Format.nChannels = 8;
        f.Format.nSamplesPerSec = 192000;
        f.Format.wBitsPerSample = 16;
        f.Format.nAvgBytesPerSec = 192000 * 16;
        f.SubFormat = {0x0c, 0x0cea, 0x0010, {0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71}};
        Expect(StreamInfo::AudioFormatText(Wave(Tag(WAVE_FORMAT_PCM), f, true)),
               L"Bitstream Dolby TrueHD · 192 kHz",
               "TrueHD bitstream");
        WAVEFORMATEXTENSIBLE ac3 = {};
        ac3.Format.wFormatTag = 0x0092;
        ac3.Format.nChannels = 2;
        ac3.Format.nSamplesPerSec = 48000;
        Expect(StreamInfo::AudioFormatText(Wave(Tag(WAVE_FORMAT_PCM), ac3, false)),
               L"Bitstream Dolby Digital (AC-3) · 48 kHz",
               "AC-3 SPDIF");
    }
    // TrueHD 7.1 as LAV Splitter offers it: the stated rate is the decoded
    // 24-bit PCM size, not the track's, so no bitrate is shown. AC-3 keeps its.
    {
        static constexpr GUID truehd = {0xeb27cec4, 0x163e, 0x4ca3, {0x8b, 0x74, 0x8e, 0x25, 0xf9, 0x1b, 0x51, 0x7e}};
        static constexpr GUID ac3 = {0xe06d802c, 0xdb46, 0x11cf, {0xb4, 0xd1, 0x00, 0x80, 0x5f, 0x6c, 0xbb, 0xea}};
        WAVEFORMATEXTENSIBLE f = {};
        f.Format.wFormatTag = 0x2000;
        f.Format.nChannels = 8;
        f.Format.nSamplesPerSec = 48000;
        f.Format.wBitsPerSample = 24;
        f.Format.nAvgBytesPerSec = 1152000;
        Expect(StreamInfo::AudioFormatText(Wave(truehd, f, false)), L"Dolby TrueHD · 48 kHz · 7.1", "TrueHD");
        f.Format.nChannels = 6;
        f.Format.wBitsPerSample = 0;
        f.Format.nAvgBytesPerSec = 80000;
        Expect(StreamInfo::AudioFormatText(Wave(ac3, f, false)),
               L"Dolby Digital (AC-3) · 48 kHz · 5.1 · 640 kb/s",
               "AC-3 640 kb/s");
    }
    // AAC mono without a channel mask; an unknown four-character code.
    {
        WAVEFORMATEXTENSIBLE f = {};
        f.Format.wFormatTag = 0x00FF;
        f.Format.nChannels = 1;
        f.Format.nSamplesPerSec = 24000;
        f.Format.nAvgBytesPerSec = 8000;
        Expect(StreamInfo::AudioFormatText(Wave(Tag(0x00FF), f, false)), L"AAC · 24 kHz · mono · 64 kb/s", "AAC");
        AM_MEDIA_TYPE type = {};
        type.majortype = MEDIATYPE_Audio;
        type.subtype = Tag(0x575A5958); // "XYZW"
        Expect(StreamInfo::AudioFormatText(type), L"XYZW", "fourcc");
    }
    // LAV Splitter's own subtypes for FLAC and Blu-ray PCM.
    {
        static constexpr GUID flac = {0x1541c5c0, 0xcddf, 0x477d, {0xbc, 0x0a, 0x86, 0xf8, 0xae, 0x7f, 0x83, 0x54}};
        static constexpr GUID bluray = {0x949f97fd, 0x56f6, 0x4527, {0xb4, 0xae, 0xdd, 0xeb, 0x37, 0x5a, 0xb8, 0x0f}};
        WAVEFORMATEXTENSIBLE f = {};
        f.Format.wFormatTag = WAVE_FORMAT_PCM;
        f.Format.nChannels = 6;
        f.Format.nSamplesPerSec = 48000;
        f.Format.wBitsPerSample = 24;
        Expect(StreamInfo::AudioFormatText(Wave(bluray, f, false)), L"PCM (Blu-ray) 24 bit · 48 kHz · 5.1", "LPCM");
        f.Format.wFormatTag = 0xF1AC;
        f.Format.nChannels = 2;
        f.Format.nSamplesPerSec = 96000;
        f.Format.nAvgBytesPerSec = 0;
        Expect(StreamInfo::AudioFormatText(Wave(flac, f, false)), L"FLAC · 96 kHz · 2.0", "FLAC");
    }
    Expect(StreamInfo::ChannelLayout(6, 0), L"5.1", "6 channels");
    Expect(StreamInfo::ChannelLayout(3, 0), L"3 ch", "3 channels");
    Expect(StreamInfo::Rate(23'410'000), L"23.4 Mb/s", "Mb/s");
    Expect(StreamInfo::Rate(640'000), L"640 kb/s", "kb/s");
    // A splitter's stated video bitrate.
    {
        VIDEOINFOHEADER2 vih = {};
        vih.dwBitRate = 23'410'000;
        AM_MEDIA_TYPE type = {};
        type.formattype = FORMAT_VideoInfo2;
        type.pbFormat = reinterpret_cast<BYTE*>(&vih);
        type.cbFormat = sizeof(vih);
        if (StreamInfo::VideoBitrate(type) != 23'410'000)
        {
            std::fprintf(stderr, "FAIL video bitrate\n");
            failures++;
        }
    }
    if (failures)
        return 1;
    std::printf("PASS stream info text\n");
    return 0;
}
