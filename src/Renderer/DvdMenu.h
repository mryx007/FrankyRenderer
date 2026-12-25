#pragma once
#include <windows.h>
#include <dshow.h>
#include <process.h>
#include <wrl/client.h>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>

// The DVD Navigator of a graph, and whether the disc shows a menu.
class DvdMenu
{
    struct Watch
    {
        std::mutex lock;
        std::condition_variable wake;
        bool stopped = false;
        std::shared_ptr<std::atomic<bool>> menu;
        Microsoft::WRL::ComPtr<IDvdInfo2> disc;
        HMODULE module = nullptr;
    };

    const std::shared_ptr<std::atomic<bool>> menu = std::make_shared<std::atomic<bool>>(false);
    std::shared_ptr<Watch> watch;
    std::mutex lock;
    std::atomic<bool> playing = false;

    static unsigned __stdcall Run(void* parameter)
    {
        auto* start = static_cast<std::shared_ptr<Watch>*>(parameter);
        auto own = std::move(*start);
        delete start;
        const HMODULE module = own->module;
        const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        for (;;)
        {
            DVD_DOMAIN domain = DVD_DOMAIN_Stop;
            const bool open = SUCCEEDED(own->disc->GetCurrentDomain(&domain)) &&
                              (domain == DVD_DOMAIN_VideoManagerMenu || domain == DVD_DOMAIN_VideoTitleSetMenu);
            std::unique_lock guard(own->lock);
            if (own->stopped)
                break;
            *own->menu = open;
            if (own->wake.wait_for(guard, std::chrono::milliseconds(100), [&] { return own->stopped; }))
                break;
        }
        own->disc.Reset();
        own.reset();
        if (SUCCEEDED(com))
            CoUninitialize();
        FreeLibraryAndExitThread(module, 0);
    }

    void StopLocked()
    {
        if (watch)
        {
            {
                std::lock_guard guard(watch->lock);
                watch->stopped = true;
            }
            watch->wake.notify_all();
            watch.reset();
        }
        *menu = false;
    }

  public:
    ~DvdMenu()
    {
        Stop();
    }

    static Microsoft::WRL::ComPtr<IDvdInfo2> Find(IFilterGraph* graph)
    {
        Microsoft::WRL::ComPtr<IDvdInfo2> disc;
        Microsoft::WRL::ComPtr<IEnumFilters> filters;
        Microsoft::WRL::ComPtr<IBaseFilter> filter;
        if (graph && SUCCEEDED(graph->EnumFilters(&filters)))
            while (!disc && filters->Next(1, filter.ReleaseAndGetAddressOf(), nullptr) == S_OK)
                filter.As(&disc);
        return disc;
    }

    void Detect(IFilterGraph* graph)
    {
        playing = Find(graph) != nullptr;
    }

    // Asks on a thread of its own, which nothing waits for: the Navigator
    // can hold its lock while it waits for the renderer.
    void Start(IFilterGraph* graph)
    {
        auto disc = Find(graph);
        playing = disc != nullptr;
        std::lock_guard guard(lock);
        StopLocked();
        if (!disc)
            return;
        auto next = std::make_shared<Watch>();
        next->menu = menu;
        next->disc = std::move(disc);
        // Keep this DLL loaded until the thread has returned.
        if (!GetModuleHandleExW(
                GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&DvdMenu::Run), &next->module))
            return;
        auto* start = new std::shared_ptr<Watch>(next);
        const auto thread = _beginthreadex(nullptr, 0, Run, start, 0, nullptr);
        if (!thread)
        {
            delete start;
            FreeLibrary(next->module);
            return;
        }
        CloseHandle(reinterpret_cast<HANDLE>(thread));
        watch = std::move(next);
    }

    void Stop()
    {
        std::lock_guard guard(lock);
        StopLocked();
    }

    // A DVD is played, menu or not.
    bool Playing() const
    {
        return playing;
    }

    bool Open() const
    {
        return *menu;
    }
};
