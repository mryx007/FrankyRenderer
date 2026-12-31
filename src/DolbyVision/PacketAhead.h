#pragma once
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <new>
#include <thread>
#include <vector>

// Reads the packets of one stream ahead on its own thread, so that a short
// stall of a disk or network drive does not hold up the picture on screen.
class PacketAhead
{
    static constexpr size_t MaxPackets = 96, MaxBytes = 32 << 20;

    const std::atomic<bool>* cancelled;
    AVFormatContext* input = nullptr;
    int stream = -1;
    std::atomic<bool> leaving{false}, ahead{false};
    std::mutex lock;
    std::condition_variable changed;
    std::deque<AVPacket*> packets;
    size_t bytes = 0;
    int result = 0; // why reading ended, once negative
    bool stop = false;
    std::thread worker;

    // Reading ahead goes on while the player seeks or pauses; only the
    // reader's own calls end when the player cancels.
    static int Interrupted(void* self)
    {
        const auto& s = *static_cast<const PacketAhead*>(self);
        return s.leaving || (!s.ahead && s.cancelled && *s.cancelled);
    }

    void Work()
    {
        AVPacket* packet = nullptr;
        int status = 0;
        while (status >= 0)
        {
            {
                std::unique_lock guard(lock);
                changed.wait(guard, [&] { return stop || (packets.size() < MaxPackets && bytes < MaxBytes); });
                if (stop)
                    break;
            }
            if (!packet && !(packet = av_packet_alloc()))
            {
                status = AVERROR(ENOMEM);
                break;
            }
            status = av_read_frame(input, packet);
            if (status < 0)
                break;
            if (packet->stream_index != stream)
            {
                av_packet_unref(packet);
                continue;
            }
            std::lock_guard guard(lock);
            try
            {
                packets.push_back(packet);
                bytes += size_t(packet->size);
                packet = nullptr;
            }
            catch (const std::bad_alloc&)
            {
                status = AVERROR(ENOMEM);
            }
            changed.notify_all();
        }
        av_packet_free(&packet);
        std::lock_guard guard(lock);
        result = status;
        changed.notify_all();
    }

  public:
    explicit PacketAhead(const std::atomic<bool>* cancel) : cancelled(cancel) {}

    PacketAhead(const PacketAhead&) = delete;
    PacketAhead& operator=(const PacketAhead&) = delete;

    ~PacketAhead()
    {
        Close();
    }

    AVIOInterruptCB Interrupt()
    {
        return {Interrupted, this};
    }

    void Open(AVFormatContext* context, int index)
    {
        input = context;
        stream = index;
    }

    // Ends the thread; the file may be used directly until the next Read.
    void Stop()
    {
        if (worker.joinable())
        {
            {
                std::lock_guard guard(lock);
                stop = true;
            }
            changed.notify_all();
            worker.join();
        }
        for (auto& packet : packets)
            av_packet_free(&packet);
        packets.clear();
        bytes = 0;
        result = 0;
        stop = ahead = false;
    }

    // Before the file is closed.
    void Close()
    {
        leaving = true;
        Stop();
    }

    // The next packet of the stream, or an FFmpeg error (also AVERROR_EOF).
    int Read(AVPacket* out)
    {
        if (!worker.joinable())
        {
            ahead = true;
            worker = std::thread([this] { Work(); });
        }
        std::unique_lock guard(lock);
        while (packets.empty() && result >= 0)
        {
            if (cancelled && *cancelled)
                return AVERROR_EXIT;
            changed.wait_for(guard, std::chrono::milliseconds(10));
        }
        if (packets.empty())
            return result;
        auto* packet = packets.front();
        packets.pop_front();
        bytes -= size_t(packet->size);
        changed.notify_all();
        guard.unlock();
        av_packet_unref(out);
        av_packet_move_ref(out, packet);
        av_packet_free(&packet);
        return 0;
    }
};

inline LONGLONG StartOf(const AVStream* stream)
{
    return stream->start_time == AV_NOPTS_VALUE
               ? 0
               : av_rescale_q(stream->start_time, stream->time_base, AVRational{1, 10000000});
}

// What a player's splitter may take off the times of a layer, most likely
// first (issue 118). In a file: the start of the picture, of the file (earlier
// when the sound begins first), of the layer (LAV with two tracks in MKV) or
// nothing. In a Blu-ray clip: its IN time; with only one clip LAV adds the
// sound's lead or takes the start of the file. The layers' tracks can also lie
// a fraction of a picture apart.
inline std::vector<LONGLONG>
PossibleOrigins(const AVFormatContext* input, const AVStream* picture, const AVStream* layer, LONGLONG clipIn = -1)
{
    std::vector<LONGLONG> origins;
    const auto add = [&](LONGLONG value)
    {
        if (std::find(origins.begin(), origins.end(), value) == origins.end())
            origins.push_back(value);
    };
    const LONGLONG start = StartOf(picture);
    const LONGLONG file = input->start_time == AV_NOPTS_VALUE ? start : input->start_time * 10;
    if (clipIn >= 0)
    {
        add(clipIn);
        add(clipIn + start - file);
        add(clipIn + clipIn - file);
        add(file);
    }
    else
    {
        add(start);
        add(file);
        add(StartOf(layer));
        if (llabs(file) < 10000000)
            add(0);
    }
    const auto rate = picture->avg_frame_rate;
    const LONGLONG duration = rate.num > 0 && rate.den > 0 ? av_rescale(10000000, rate.den, rate.num) : 400000;
    LONGLONG apart = (StartOf(layer) - start) % duration;
    if (llabs(apart) > duration / 2)
        apart += apart < 0 ? duration : -duration;
    if (llabs(apart) > 5000)
        for (size_t i = 0, count = origins.size(); i < count; ++i)
            add(origins[i] + apart);
    return origins;
}

// Opens a file with the times LAV Splitter sees: MP4 edit lists as they are.
inline int OpenLikeSplitter(AVFormatContext** input, const char* path, AVDictionary** options)
{
    const int set = av_dict_set(options, "advanced_editlist", "0", 0);
    return set < 0 ? set : avformat_open_input(input, path, nullptr, options);
}
