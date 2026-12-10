#pragma once
// Ctrl+J "Load": the player process's share of the CPU and of the GPU engines,
// from the same Windows sources as Task Manager. CPU time comes from
// GetProcessTimes; GPU use from the graphics kernel's per-process engine
// counters ("GPU Engine \ Utilization Percentage", read through PDH).
// Measured on a background thread only while the statistics are shown.
#include <windows.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cwchar>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#pragma comment(lib, "pdh.lib")

namespace LoadMeter
{
// Percent of all logical processors used by the process between two samples.
inline double CpuPercent(uint64_t processDelta100ns, uint64_t wallDelta100ns, unsigned processors)
{
    if (!wallDelta100ns || !processors)
        return -1;
    return std::clamp(100.0 * double(processDelta100ns) / (double(wallDelta100ns) * processors), 0.0, 100.0);
}

struct Gpu
{
    // -1: no engine of that type used by the process.
    double threeD = -1, decode = -1, processing = -1;
    bool valid = false;
};

// Instances look like "pid_1234_luid_0x00000000_0x0000D1A3_phys_0_eng_0_engtype_3D".
// Engines of one type on one adapter add up; of several adapters the busiest counts.
inline Gpu Aggregate(const std::vector<std::pair<std::wstring, double>>& instances, DWORD pid)
{
    Gpu gpu;
    const std::wstring prefix = L"pid_" + std::to_wstring(pid) + L"_";
    std::map<std::wstring, double> sums; // "luid|engtype"
    for (const auto& [name, value] : instances)
    {
        if (name.compare(0, prefix.size(), prefix) != 0)
            continue;
        const auto luid = name.find(L"luid_"), phys = name.find(L"_phys_"), type = name.find(L"engtype_");
        if (luid == std::wstring::npos || phys == std::wstring::npos || type == std::wstring::npos)
            continue;
        gpu.valid = true;
        sums[name.substr(luid, phys - luid) + L"|" + name.substr(type + 8)] += value;
    }
    for (const auto& [key, sum] : sums)
    {
        const auto type = key.substr(key.find(L'|') + 1);
        double* target = type == L"3D"                ? &gpu.threeD
                         : type == L"VideoDecode"     ? &gpu.decode
                         : type == L"VideoProcessing" ? &gpu.processing
                                                      : nullptr;
        if (target)
            *target = std::max(*target, std::min(sum, 100.0));
    }
    return gpu;
}

struct Sample
{
    double cpu = -1;
    Gpu gpu;
};

// Samples in a row without hardware decoder work before frames from CPU
// memory count as software decoding (a copy-back decoder keeps it busy).
inline constexpr int SoftwareAfter = 3;

// "CPU 0.4% · GPU 18% · decode 10%"; empty before the first full sample.
// software: the decoder engine stays idle while frames arrive in CPU memory.
inline std::wstring Text(const Sample& s, bool software = false)
{
    std::wstring text;
    wchar_t part[48];
    const auto add = [&](const wchar_t* label, double value)
    {
        if (value < 0)
            return;
        // Whole percent; one decimal only below 1%, which on many cores is
        // where the player often is.
        swprintf_s(
            part, value < 0.95 ? L"%s%s %.1f%%" : L"%s%s %.0f%%", text.empty() ? L"" : L" \u00b7 ", label, value);
        text += part;
    };
    add(L"CPU", s.cpu);
    if (s.gpu.valid)
    {
        add(L"GPU", std::max(s.gpu.threeD, 0.0));
        if (software)
            text += L" \u00b7 decode off (software)";
        else
            add(L"decode", s.gpu.decode);
        add(L"video processing", s.gpu.processing);
    }
    return text;
}

class Meter
{
    std::mutex lock;
    std::condition_variable wake;
    std::thread worker;
    bool active = false, stopping = false;
    Sample latest;
    bool measured = false;
    int decodeIdle = 0;       // samples in a row with the decoder engine idle
    bool decoderSeen = false; // copy-back decoding: idle in a pause is no software decoding

    void Run()
    {
        PDH_HQUERY query = nullptr;
        PDH_HCOUNTER counter = nullptr;
        if (PdhOpenQueryW(nullptr, 0, &query) == ERROR_SUCCESS &&
            PdhAddEnglishCounterW(query, L"\\GPU Engine(*)\\Utilization Percentage", 0, &counter) != ERROR_SUCCESS)
            counter = nullptr;
        SYSTEM_INFO info = {};
        GetSystemInfo(&info);
        const DWORD pid = GetCurrentProcessId();
        uint64_t lastProcess = 0, lastWall = 0;
        bool primed = false;
        std::vector<BYTE> buffer;
        std::unique_lock guard(lock);
        while (!stopping)
        {
            if (!active)
            {
                primed = false;
                wake.wait(guard, [&] { return stopping || active; });
                continue;
            }
            guard.unlock();
            FILETIME created, exited, kernel, user, now;
            GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user);
            GetSystemTimeAsFileTime(&now);
            const auto value = [](const FILETIME& t) { return (uint64_t(t.dwHighDateTime) << 32) | t.dwLowDateTime; };
            const uint64_t process = value(kernel) + value(user), wall = value(now);
            Sample sample;
            if (primed)
                sample.cpu = CpuPercent(process - lastProcess, wall - lastWall, info.dwNumberOfProcessors);
            lastProcess = process;
            lastWall = wall;
            if (counter && PdhCollectQueryData(query) == ERROR_SUCCESS && primed)
            {
                DWORD size = 0, count = 0;
                if (PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &size, &count, nullptr) ==
                    PDH_MORE_DATA)
                {
                    buffer.resize(size);
                    auto* items = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(buffer.data());
                    if (PdhGetFormattedCounterArrayW(
                            counter, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &size, &count, items) == ERROR_SUCCESS)
                    {
                        std::vector<std::pair<std::wstring, double>> instances;
                        instances.reserve(count);
                        for (DWORD i = 0; i < count; i++)
                            if (items[i].FmtValue.CStatus == PDH_CSTATUS_VALID_DATA ||
                                items[i].FmtValue.CStatus == PDH_CSTATUS_NEW_DATA)
                                instances.emplace_back(items[i].szName, items[i].FmtValue.doubleValue);
                        sample.gpu = Aggregate(instances, pid);
                    }
                }
            }
            const bool first = !primed;
            primed = true;
            guard.lock();
            if (!first)
            {
                latest = sample;
                measured = true;
                decodeIdle = sample.gpu.valid && sample.gpu.decode < 0.05 ? decodeIdle + 1 : 0;
                decoderSeen = decoderSeen || sample.gpu.decode >= 0.05;
            }
            // A rate needs two samples; the first comes quickly.
            wake.wait_for(guard, std::chrono::milliseconds(first ? 250 : 1000), [&] { return stopping || !active; });
        }
        guard.unlock();
        if (query)
            PdhCloseQuery(query);
    }

  public:
    Meter() : worker([this] { Run(); }) {}

    ~Meter()
    {
        {
            std::lock_guard guard(lock);
            stopping = true;
        }
        wake.notify_all();
        worker.join();
    }

    Meter(const Meter&) = delete;
    Meter& operator=(const Meter&) = delete;

    // Measures only while the statistics are shown; starts afresh each time.
    void SetActive(bool on)
    {
        {
            std::lock_guard guard(lock);
            if (active == on)
                return;
            active = on;
            if (!on)
            {
                measured = false;
                decodeIdle = 0;
                decoderSeen = false;
            }
        }
        wake.notify_all();
    }

    // cpuFrames: the pictures arrive in CPU memory (Ctrl+J "Transfer").
    std::wstring Latest(bool cpuFrames = false)
    {
        std::lock_guard guard(lock);
        return measured ? Text(latest, cpuFrames && !decoderSeen && decodeIdle >= SoftwareAfter) : std::wstring();
    }
};
} // namespace LoadMeter
