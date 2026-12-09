#pragma once

#include <libplacebo/d3d11.h>
#include <libplacebo/renderer.h>

#include <algorithm>
#include <chrono>
#include <string>
#include <thread>
#include <vector>

// Shaders missing from the cache are compiled on background threads (libplacebo
// patch 0003) while playback goes on: a render that needs one is incomplete,
// and a simpler picture is drawn until it is ready. Only the picture's own
// renders do this; anything else compiles in place as before.
namespace BackgroundCompile
{
inline void Enable(pl_gpu gpu)
{
    const unsigned cores = std::max(1u, std::thread::hardware_concurrency());
    pl_d3d11_background_compile(gpu, int(std::clamp(cores / 4, 1u, 4u)));
    pl_d3d11_compile_in_place(gpu, true);
}

inline int Pending(pl_gpu gpu)
{
    return pl_d3d11_pending_compiles(gpu);
}

inline thread_local int inPlace = 0;

// libplacebo's messages from this thread during a Render: a try that meets a
// shader still compiling fails with a chain of errors ("Failed dispatching
// intermediate pass", "incompatible signature") that only say so. They are
// dropped when the render was incomplete and passed on otherwise.
struct LogLine
{
    void* log;
    int level;
    std::string message;
};
inline thread_local std::vector<LogLine>* heldLog = nullptr;
// Where held messages go when nothing holds them any more (the backend's log).
inline void (*passLog)(void* log, int level, const char* message) = nullptr;

// For the log callback: true when the message is held back for now.
inline bool Hold(void* log, int level, const char* message)
{
    if (!heldLog)
        return false;
    heldLog->push_back({log, level, message});
    return true;
}

// A picture that must be complete (a saved image) waits for its shaders.
struct InPlace
{
    InPlace()
    {
        ++inPlace;
    }

    ~InPlace()
    {
        --inPlace;
    }

    InPlace(const InPlace&) = delete;
    InPlace& operator=(const InPlace&) = delete;
};

// One render that leaves missing shaders to the background threads.
class Render
{
  public:
    Render(pl_gpu gpu, pl_renderer renderer)
        : gpu(gpu), renderer(renderer), background(!inPlace), deferred(pl_d3d11_deferred_passes(gpu))
    {
        if (!background)
            return;
        const pl_render_errors errors = pl_renderer_get_errors(renderer);
        before = errors.errors;
        hooks.assign(errors.disabled_hooks, errors.disabled_hooks + errors.num_disabled_hooks);
        pl_d3d11_compile_in_place(gpu, false);
        outer = heldLog;
        heldLog = &held;
    }

    ~Render()
    {
        if (!background)
            return;
        pl_d3d11_compile_in_place(gpu, true);
        heldLog = outer;
        for (const auto& line : held)
            if (!Hold(line.log, line.level, line.message.c_str()) && passLog)
                passLog(line.log, line.level, line.message.c_str());
    }

    Render(const Render&) = delete;
    Render& operator=(const Render&) = delete;

    // True when a shader was still compiling, so the picture is incomplete.
    // Then forgets what libplacebo turned off for the missing passes and the
    // frames it kept from this render.
    bool Incomplete()
    {
        if (!background || pl_d3d11_deferred_passes(gpu) == deferred)
            return false;
        held.clear();
        const pl_render_errors now = pl_renderer_get_errors(renderer);
        std::vector<uint64_t> added;
        for (int i = 0; i < now.num_disabled_hooks; i++)
            if (std::find(hooks.begin(), hooks.end(), now.disabled_hooks[i]) == hooks.end())
                added.push_back(now.disabled_hooks[i]);
        pl_render_errors fresh = {};
        fresh.errors = pl_render_error(now.errors & ~before & ~PL_RENDER_ERR_HOOKS);
        if (!added.empty())
        {
            fresh.errors = pl_render_error(fresh.errors | PL_RENDER_ERR_HOOKS);
            fresh.disabled_hooks = added.data();
            fresh.num_disabled_hooks = int(added.size());
        }
        if (fresh.errors)
            pl_renderer_reset_errors(renderer, &fresh);
        pl_renderer_flush_cache(renderer);
        deferred = pl_d3d11_deferred_passes(gpu);
        return true;
    }

  private:
    pl_gpu gpu;
    pl_renderer renderer;
    bool background;
    uint64_t deferred;
    pl_render_error before = PL_RENDER_ERR_NONE;
    std::vector<uint64_t> hooks;
    std::vector<LogLine> held;
    std::vector<LogLine>* outer = nullptr;
};

// Keeps one renderer from trying its full picture while that picture's
// shaders compile: a try runs every pass that is ready before it reaches the
// missing one, and then the plain picture is drawn as well, so each frame
// would cost more than the finished picture. A dry run queues every missing
// shader at once, so they compile side by side; the full picture is tried
// again once nothing is compiling and a dry run finds nothing missing.
class Gate
{
  public:
    // True when the full picture may be drawn now. `key` names the shaders
    // asked for: a different set is tried at once.
    template <class Draw> bool Ready(pl_gpu gpu, pl_renderer renderer, uint64_t key, Draw&& draw)
    {
        if (!waiting || key != waitingKey)
            return waiting = false, true;
        if (Pending(gpu) || Discover(gpu, renderer, draw))
            return false;
        waiting = false;
        return true;
    }

    // After an incomplete picture: queues everything else it is missing.
    template <class Draw> void Wait(pl_gpu gpu, pl_renderer renderer, uint64_t key, Draw&& draw)
    {
        waiting = true;
        waitingKey = key;
        Discover(gpu, renderer, draw);
        Recheck();
    }

    bool Waiting() const
    {
        return waiting;
    }

    // While the full picture waits: the part of it that is ready. Optional
    // hooks (user shaders) whose passes are all compiled run; the others are
    // left out until they are. Looked at again when a compile finished, at
    // most four times a second, as each look is a few dry runs. Fills `part`
    // with the hooks to draw and returns true, or false for the plain picture.
    template <class DrawWith>
    bool Part(pl_gpu gpu,
              pl_renderer renderer,
              const pl_hook* const* hooks,
              int count,
              const bool* optional,
              DrawWith&& drawWith,
              std::vector<const pl_hook*>& part)
    {
        const int pending = Pending(gpu);
        const uint64_t now = uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(
                                          std::chrono::steady_clock::now().time_since_epoch())
                                          .count());
        if (pending != lookedAtPending && now - lookedAt >= 250)
        {
            lookedAt = now;
            lookedAtPending = pending;
            left.clear();
            std::vector<const pl_hook*> alone;
            for (int i = 0; i < count; i++)
            {
                if (!optional[i])
                    continue;
                alone.clear();
                for (int j = 0; j < count; j++)
                    if (!optional[j] || j == i)
                        alone.push_back(hooks[j]);
                if (Discover(gpu, renderer, [&]() { return drawWith(alone.data(), int(alone.size())); }))
                    left.push_back(hooks[i]->signature);
            }
            Build(hooks, count, optional, part);
            // Together they can need passes of their own (the scaler after them).
            partReady = !Discover(gpu, renderer, [&]() { return drawWith(part.data(), int(part.size())); });
        }
        Build(hooks, count, optional, part);
        return partReady;
    }

    // The part could not be drawn after all: look again on the next frame.
    void Recheck()
    {
        lookedAt = 0;
        lookedAtPending = -1;
        partReady = false;
    }

    // True when Part left this hook out (still compiling).
    bool LeftOut(uint64_t signature) const
    {
        return std::find(left.begin(), left.end(), signature) != left.end();
    }

  private:
    void Build(const pl_hook* const* hooks, int count, const bool* optional, std::vector<const pl_hook*>& part) const
    {
        part.clear();
        for (int i = 0; i < count; i++)
            if (!optional[i] || !LeftOut(hooks[i]->signature))
                part.push_back(hooks[i]);
    }

    // A dry run: creates every pass of the picture and draws nothing.
    // True when a shader was missing (now queued).
    template <class Draw> static bool Discover(pl_gpu gpu, pl_renderer renderer, Draw&& draw)
    {
        Render render(gpu, renderer);
        pl_d3d11_discover_passes(gpu, true);
        draw();
        pl_d3d11_discover_passes(gpu, false);
        const bool missing = render.Incomplete();
        // Frames kept from the dry run hold nothing.
        if (!missing)
            pl_renderer_flush_cache(renderer);
        return missing;
    }

    bool waiting = false;
    uint64_t waitingKey = 0;
    uint64_t lookedAt = 0;
    int lookedAtPending = -1;
    bool partReady = false;
    std::vector<uint64_t> left; // signatures of the optional hooks left out
};
} // namespace BackgroundCompile
