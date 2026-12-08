#pragma once

#include <libplacebo/d3d11.h>
#include <libplacebo/renderer.h>

#include <algorithm>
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
    }

    ~Render()
    {
        if (background)
            pl_d3d11_compile_in_place(gpu, true);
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
};
} // namespace BackgroundCompile
