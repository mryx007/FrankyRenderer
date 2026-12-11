// Ctrl+J "Load" row (Renderer/LoadMeter.h): CPU share, GPU engine counters.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "Renderer/LoadMeter.h"
#include <cstdio>

namespace
{
int failures = 0;

void Expect(bool ok, const char* what)
{
    if (!ok)
    {
        std::printf("FAIL %s\n", what);
        failures++;
    }
}

void Expect(const std::wstring& got, const std::wstring& want, const char* what)
{
    if (got != want)
    {
        std::wprintf(L"FAIL %hs: got \"%ls\", want \"%ls\"\n", what, got.c_str(), want.c_str());
        failures++;
    }
}
} // namespace

int main()
{
    // 240 ms of CPU time in 250 ms on 16 logical processors: 6%.
    Expect(std::abs(LoadMeter::CpuPercent(2'400'000, 2'500'000, 16) - 6) < 1e-9, "CPU share");
    Expect(LoadMeter::CpuPercent(1, 0, 16) < 0, "no time passed");
    Expect(LoadMeter::CpuPercent(10'000'000, 1'000'000, 4) == 100, "CPU clamped");

    const std::wstring a = L"pid_42_luid_0x00000000_0x0000D1A3_phys_0_eng_";
    const std::wstring b = L"pid_42_luid_0x00000000_0x0000E000_phys_0_eng_";
    const std::vector<std::pair<std::wstring, double>> engines = {
        {a + L"0_engtype_3D", 12},
        {a + L"1_engtype_3D", 6}, // a second 3D engine on the same GPU adds up
        {a + L"4_engtype_VideoDecode", 9.6},
        {a + L"5_engtype_Copy", 3}, // not shown
        {b + L"0_engtype_3D", 4},   // integrated GPU: the busier adapter counts
        {L"pid_420_luid_0x00000000_0x0000D1A3_phys_0_eng_0_engtype_3D", 80}, // another process
        {L"pid_7_luid_0x00000000_0x0000D1A3_phys_0_eng_0_engtype_3D", 50},
    };
    const auto gpu = LoadMeter::Aggregate(engines, 42);
    Expect(gpu.valid && gpu.threeD == 18 && std::abs(gpu.decode - 9.6) < 1e-9 && gpu.processing < 0, "own engines");
    Expect(!LoadMeter::Aggregate(engines, 43).valid, "process without GPU work");
    Expect(LoadMeter::Aggregate({{a + L"0_engtype_3D", 70}, {a + L"1_engtype_3D", 60}}, 42).threeD == 100,
           "GPU clamped");

    LoadMeter::Sample sample;
    sample.cpu = 6.2;
    sample.gpu = gpu;
    Expect(LoadMeter::Text(sample), L"CPU 6% \u00b7 GPU 18% \u00b7 decode 10%", "text");
    sample.gpu.decode = -1;
    sample.cpu = .4;
    sample.gpu.processing = 4;
    Expect(LoadMeter::Text(sample), L"CPU 0.4% \u00b7 GPU 18% \u00b7 video processing 4%", "RTX Video text");
    Expect(LoadMeter::Text(LoadMeter::Sample{}), L"", "nothing measured yet");
    sample.gpu.decode = 0;
    sample.gpu.processing = -1;
    Expect(LoadMeter::Text(sample, true), L"CPU 0.4% \u00b7 GPU 18% \u00b7 decode off (software)", "software decoding");
    Expect(LoadMeter::Text(sample), L"CPU 0.4% \u00b7 GPU 18% \u00b7 decode 0.0%", "decoder idle, GPU frames");

    // The live meter: nothing while hidden, a CPU value soon after it is shown.
    {
        LoadMeter::Meter meter;
        Sleep(400);
        Expect(meter.Latest().empty(), "idle while hidden");
        meter.SetActive(true);
        std::wstring text;
        for (int i = 0; i < 40 && text.empty(); i++)
        {
            Sleep(100);
            text = meter.Latest();
        }
        std::wprintf(L"live: %ls\n", text.c_str());
        Expect(text.rfind(L"CPU ", 0) == 0, "live CPU value");
        meter.SetActive(false);
        Expect(meter.Latest().empty(), "cleared when hidden");
    }

    if (failures)
        return 1;
    std::puts("PASS load meter: CPU share, GPU engines per process, text, live sampling");
    return 0;
}
