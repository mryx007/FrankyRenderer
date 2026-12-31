// Reading ahead (DolbyVision/PacketAhead.h) from a source that stalls, as a
// sleeping disk or a busy network drive does (issue 118).
#include <windows.h>
extern "C"
{
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
}
#include "DolbyVision/PacketAhead.h"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <stdexcept>

static void Require(bool good, const char* message)
{
    if (!good)
        throw std::runtime_error(message);
}

using Clock = std::chrono::steady_clock;

static int Since(Clock::time_point from)
{
    return int(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - from).count());
}

// A film in memory; reading stands still once at stallAt.
struct SlowFile
{
    static constexpr int Count = 250, Size = 4096;
    std::vector<uint8_t> bytes;
    int64_t at = 0, stallAt = -1;
    int stallMs = 0;
    std::atomic<bool> stalled{false};

    static std::vector<uint8_t> Element(uint32_t id, const std::vector<uint8_t>& body)
    {
        std::vector<uint8_t> out;
        for (int shift = 24; shift >= 0; shift -= 8)
            if (id >> shift)
                out.push_back(uint8_t(id >> shift));
        out.push_back(0x10); // four bytes of size
        for (int shift = 16; shift >= 0; shift -= 8)
            out.push_back(uint8_t(body.size() >> shift));
        out.insert(out.end(), body.begin(), body.end());
        return out;
    }

    static std::vector<uint8_t> Text(const char* text)
    {
        return {text, text + strlen(text)};
    }

    static std::vector<uint8_t> Join(std::initializer_list<std::vector<uint8_t>> parts)
    {
        std::vector<uint8_t> out;
        for (const auto& part : parts)
            out.insert(out.end(), part.begin(), part.end());
        return out;
    }

    // Matroska: clusters of ten pictures, 40 ms and Size bytes each.
    SlowFile()
    {
        auto segment =
            Join({Element(0x1549A966, Element(0x2AD7B1, {0x0F, 0x42, 0x40})),
                  Element(0x1654AE6B,
                          Element(0xAE,
                                  Join({Element(0xD7, {1}),
                                        Element(0x73C5, {1}),
                                        Element(0x83, {1}),
                                        Element(0x86, Text("V_MPEGH/ISO/HEVC")),
                                        Element(0xE0, Join({Element(0xB0, {64}), Element(0xBA, {64})}))})))});
        for (int first = 0; first < Count; first += 10)
        {
            const int ms = first * 40;
            auto cluster = Element(0xE7, {uint8_t(ms >> 8), uint8_t(ms)});
            for (int i = 0; i < 10; ++i)
            {
                std::vector<uint8_t> block(4 + Size, uint8_t(first + i));
                block[0] = 0x81;
                block[1] = uint8_t(i * 40 >> 8);
                block[2] = uint8_t(i * 40);
                block[3] = i ? 0 : 0x80; // the first one is a keyframe
                cluster = Join({cluster, Element(0xA3, block)});
            }
            segment = Join({segment, Element(0x1F43B675, cluster)});
        }
        bytes = Join({Element(0x1A45DFA3, Element(0x4282, Text("matroska"))), Element(0x18538067, segment)});
    }

    static int Read(void* self, uint8_t* out, int size)
    {
        auto& f = *static_cast<SlowFile*>(self);
        if (f.stallAt >= 0 && f.at >= f.stallAt)
        {
            f.stallAt = -1;
            f.stalled = true;
            Sleep(f.stallMs);
        }
        const auto count = (std::min)(int64_t(size), int64_t(f.bytes.size()) - f.at);
        if (count <= 0)
            return AVERROR_EOF;
        memcpy(out, f.bytes.data() + f.at, size_t(count));
        f.at += count;
        return int(count);
    }

    static int64_t Seek(void* self, int64_t offset, int whence)
    {
        auto& f = *static_cast<SlowFile*>(self);
        if (whence & AVSEEK_SIZE)
            return int64_t(f.bytes.size());
        return f.at = whence == SEEK_CUR   ? f.at + offset
                      : whence == SEEK_END ? int64_t(f.bytes.size()) + offset
                                           : offset;
    }
};

struct Opened
{
    SlowFile file;
    std::atomic<bool> cancelled{false};
    PacketAhead ahead{&cancelled};
    AVIOContext* io = nullptr;
    AVFormatContext* input = nullptr;
    AVPacket* packet = av_packet_alloc();

    Opened()
    {
        io = avio_alloc_context(
            static_cast<uint8_t*>(av_malloc(4096)), 4096, 0, &file, SlowFile::Read, nullptr, SlowFile::Seek);
        input = avformat_alloc_context();
        input->pb = io;
        input->interrupt_callback = ahead.Interrupt();
        Require(avformat_open_input(&input, nullptr, nullptr, nullptr) >= 0, "open the film in memory");
        ahead.Open(input, 0);
    }

    ~Opened()
    {
        ahead.Close();
        av_packet_free(&packet);
        avformat_close_input(&input);
        av_freep(&io->buffer);
        avio_context_free(&io);
    }
};

static void StallIsHidden()
{
    Opened o;
    o.file.stallAt = 500000;
    o.file.stallMs = 400;
    int64_t bytes = 0, last = -1;
    int longest = 0, result = 0;
    while (true)
    {
        const auto from = Clock::now();
        result = o.ahead.Read(o.packet);
        // The first call starts the thread.
        if (bytes)
            longest = (std::max)(longest, Since(from));
        if (result < 0)
            break;
        Require(o.packet->pts > last, "packets in order");
        last = o.packet->pts;
        bytes += o.packet->size;
        Sleep(8); // pictures shown one after the other
    }
    Require(result == AVERROR_EOF && bytes == int64_t(SlowFile::Count) * SlowFile::Size,
            "every packet once, then the end");
    Require(o.file.stalled, "the source stood still");
    printf("  stall 400 ms, longest wait %d ms\n", longest);
    Require(longest < 150, "a stall must not reach the reader's caller");
}

static void SeekStartsAnew()
{
    Opened o;
    Require(o.ahead.Read(o.packet) == 0 && o.packet->pts == 0, "first packet");
    for (int64_t target : {8000, 1200, 0})
    {
        o.ahead.Stop();
        Require(av_seek_frame(o.input, 0, target, AVSEEK_FLAG_BACKWARD) >= 0, "seek");
        Require(o.ahead.Read(o.packet) == 0, "packet after a seek");
        Require(o.packet->pts <= target && o.packet->pts > target - 400, "no packet from before the seek");
    }
    // The end is reported again and again, and a seek leaves it.
    while (o.ahead.Read(o.packet) == 0)
        ;
    Require(o.ahead.Read(o.packet) == AVERROR_EOF, "the end stays the end");
    o.ahead.Stop();
    Require(av_seek_frame(o.input, 0, 0, AVSEEK_FLAG_BACKWARD) >= 0 && o.ahead.Read(o.packet) == 0,
            "seek from the end");
}

static void CancelReturnsAtOnce()
{
    Opened o;
    o.file.stallAt = 0;
    o.file.stallMs = 600;
    std::thread player(
        [&]
        {
            while (!o.file.stalled)
                Sleep(1);
            o.cancelled = true;
        });
    const auto from = Clock::now();
    int result = 0;
    while ((result = o.ahead.Read(o.packet)) == 0)
        ;
    const int waited = Since(from);
    player.join();
    Require(result == AVERROR_EXIT && waited < 300, "cancelling does not wait for the source");
    // After the player's seek the packets go on where they were.
    o.cancelled = false;
    Require(o.ahead.Read(o.packet) == 0, "reading goes on after a cancel");
}

int main()
{
    try
    {
        StallIsHidden();
        SeekStartsAnew();
        CancelReturnsAtOnce();
        for (int i = 0; i < 50; ++i)
        {
            Opened o; // closed while the thread reads
            Require(o.ahead.Read(o.packet) == 0, "packet before closing");
        }
        puts("PASS reading ahead: stalls hidden, seek, cancel and close");
        return 0;
    }
    catch (const std::exception& error)
    {
        printf("FAIL %s\n", error.what());
        return 1;
    }
}
