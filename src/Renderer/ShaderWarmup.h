#pragma once
#include <windows.h>
#include <libplacebo/cache.h>
#include <libplacebo/d3d11.h>
#include <libplacebo/options.h>
#include <libplacebo/renderer.h>
#include <libplacebo/shaders/custom.h>
#include "Renderer/RtxScaling.h"
#include "Renderer/ShaderHooks.h"
#include "Renderer/Trace.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

// Large shaders take minutes to compile, and libplacebo compiles inside the
// render that first uses them. A worker compiles a shader on its own D3D11
// device instead, so playback goes on without it; the result reaches the
// playing device through the shader cache.
// The shader text depends on everything around it (render parameters such as
// debanding and frame mixing, the plane formats, the shader's own parameter
// values), so the worker renders the playing setup: otherwise the playing
// device compiles the shader again once it becomes active (ArtCNN: 15 s).
// A colour representation can point to Dolby Vision metadata owned by the
// picture. The worker uses it long after that picture is gone, so a job keeps
// its own copy and points the representation there (libplacebo read freed
// metadata otherwise and stopped on an assertion).
inline void KeepDoviMetadata(pl_color_repr& repr, std::shared_ptr<const pl_dovi_metadata>& owned)
{
    owned = repr.dovi ? std::make_shared<const pl_dovi_metadata>(*repr.dovi) : nullptr;
    repr.dovi = owned.get();
}

struct ShaderWarmupPlane
{
    std::string format;
    int width = 0, height = 0, components = 0;
    int mapping[4] = {};
};

struct ShaderWarmupJob
{
    std::atomic<int> state{0}; // 0 running, 1 done, 2 failed
    int id = 0;
    ShaderConfig config = {};
    float antiring = -1;
    // The playing setup: render parameters (pl_options_save, hooks left out;
    // empty: libplacebo defaults), source planes and the output format.
    std::string options;
    std::vector<ShaderWarmupPlane> planes;
    pl_color_repr sourceRepr = pl_color_repr_sdtv, targetRepr = pl_color_repr_rgb;
    // Owners of the Dolby Vision metadata the representations point to (KeepDoviMetadata).
    std::shared_ptr<const pl_dovi_metadata> sourceDovi, targetDovi;
    pl_color_space sourceColor = pl_color_space_bt709, targetColor = pl_color_space_srgb;
    std::string targetFormat = "rgba8";
    int targetComponents = 4, targetMapping[4] = {0, 1, 2, 3};
    int screenWidth = 0, screenHeight = 0; // full screen on this monitor
    bool mix = false;                      // Smooth Motion blends frames

    // With RTX Video, its conversion pass before the driver, where shaders
    // that work before scaling run (issue #51): the source picture, the
    // prepared picture; the pass's parameters follow from `options`
    // (RtxScaling::ConversionParams). No target planes: none.
    struct Conversion
    {
        std::vector<ShaderWarmupPlane> sources, targets;
        pl_color_repr sourceRepr = pl_color_repr_sdtv, targetRepr = pl_color_repr_rgb;
        std::shared_ptr<const pl_dovi_metadata> sourceDovi, targetDovi;
        pl_color_space sourceColor = pl_color_space_bt709, targetColor = pl_color_space_bt709;
        pl_rect2df sourceCrop = {}, targetCrop = {};
        pl_field field = PL_FIELD_NONE;
        // The pass also scales (RTX Video HDR alone, issue #78).
        bool scaled = false;
    } conversion;

    // In: the playing device's cache, so known shaders load at once.
    // Out, once done: the same cache with the new shader.
    std::vector<uint8_t> cache;
    LUID adapter = {};
    // The playing device's level: compiled shaders depend on it, and a
    // player's own device (PotPlayer) may run below the highest level.
    D3D_FEATURE_LEVEL featureLevel = D3D_FEATURE_LEVEL(0);
    HWND notify = nullptr;
    HMODULE module = nullptr;
    uint64_t key = 0; // WarmupKey, marked in the cache once done
};

// Once a warm-up went through, the shader cache holds everything it compiles.
// At the next start with the same setup the cache alone suffices; the worker
// would only render its large pictures again, beside playback that has just
// started (a present then waited 240 ms: about 50 repeated refreshes). The key
// covers what the shader text depends on: the shader file and parameters, the
// render parameters, the planes and formats, and the renderer build: the
// cache only follows libplacebo's own library, which a renderer update keeps.
inline uint64_t WarmupKey(const ShaderWarmupJob& job, const std::string& build)
{
    uint64_t hash = 0xcbf29ce484222325ULL;
    const auto bytes = [&](const void* data, size_t size)
    {
        for (size_t i = 0; i < size; i++)
            hash = (hash ^ static_cast<const uint8_t*>(data)[i]) * 0x100000001b3ULL;
    };
    const auto value = [&](auto v) { bytes(&v, sizeof(v)); };
    const auto text = [&](const std::string& s)
    {
        value(s.size());
        bytes(s.data(), s.size());
    };
    const auto planes = [&](const std::vector<ShaderWarmupPlane>& list)
    {
        value(list.size());
        for (const auto& p : list)
        {
            text(p.format);
            value(p.width);
            value(p.height);
            value(p.components);
            bytes(p.mapping, sizeof(p.mapping));
        }
    };
    const auto repr = [&](const pl_color_repr& r)
    {
        value(r.sys);
        value(r.levels);
        value(r.alpha);
        value(r.bits.sample_depth);
        value(r.bits.color_depth);
        value(r.bits.bit_shift);
    };
    // Primaries and transfer; the HDR levels of a file do not change the shader.
    const auto color = [&](const pl_color_space& c)
    {
        value(c.primaries);
        value(c.transfer);
    };
    const auto rect = [&](const pl_rect2df& r)
    {
        value(r.x0);
        value(r.y0);
        value(r.x1);
        value(r.y1);
    };
    text(build);
    value(job.id);
    text(LoadUserShaderSource(job.id));
    value(job.config.enabled);
    value(job.config.overrides);
    bytes(job.config.values, sizeof(job.config.values));
    value(job.antiring);
    text(job.options);
    planes(job.planes);
    repr(job.sourceRepr);
    color(job.sourceColor);
    repr(job.targetRepr);
    color(job.targetColor);
    text(job.targetFormat);
    value(job.targetComponents);
    bytes(job.targetMapping, sizeof(job.targetMapping));
    value(job.screenWidth);
    value(job.screenHeight);
    value(job.mix);
    planes(job.conversion.sources);
    planes(job.conversion.targets);
    repr(job.conversion.sourceRepr);
    repr(job.conversion.targetRepr);
    color(job.conversion.sourceColor);
    color(job.conversion.targetColor);
    rect(job.conversion.sourceCrop);
    rect(job.conversion.targetCrop);
    value(job.conversion.field);
    value(job.conversion.scaled);
    value(job.featureLevel);
    return hash ? hash : 1;
}

// The mark is a tiny object in the shader cache itself, so it goes away with
// the cache (a new libplacebo, a deleted cache folder).
inline uint64_t WarmupMarkKey(uint64_t key)
{
    return key ^ 0x5741524d55504f4bULL; // "WARMUPOK"
}

inline bool WarmupMarked(pl_cache cache, uint64_t key)
{
    pl_cache_obj object = {};
    object.key = WarmupMarkKey(key);
    if (!cache || !key || !pl_cache_get(cache, &object))
        return false;
    pl_cache_set(cache, &object); // get takes it out
    return true;
}

inline void MarkWarmup(pl_cache cache, uint64_t key)
{
    if (!cache || !key)
        return;
    static const uint8_t done = 1;
    pl_cache_obj object = {};
    object.key = WarmupMarkKey(key);
    object.data = const_cast<uint8_t*>(&done);
    object.size = sizeof(done);
    pl_cache_set(cache, &object); // copies the data
}

// A plain 8-bit 4:2:0 BT.709 video of the given size, for a job without a
// playing setup.
inline void DescribeWarmupVideo(ShaderWarmupJob& job, int width, int height)
{
    job.planes = {{"r8", width, height, 1, {PL_CHANNEL_Y}},
                  {"rg8", (width + 1) / 2, (height + 1) / 2, 2, {PL_CHANNEL_CB, PL_CHANNEL_CR}}};
    job.sourceRepr = pl_color_repr_sdtv;
    job.sourceRepr.sys = PL_COLOR_SYSTEM_BT_709;
    job.sourceColor = pl_color_space_bt709;
}

// The warm-up's description of RTX's conversion pass (RtxScaling::DescribeConversion);
// empty when a source plane is unknown.
inline ShaderWarmupJob::Conversion DescribeWarmupConversion(const RtxScaling::Conversion& conversion)
{
    ShaderWarmupJob::Conversion described;
    bool complete = true;
    const auto& source = conversion.picture;
    for (int i = 0; i < source.num_planes && i < 4; i++)
    {
        const auto& plane = source.planes[i];
        if (!plane.texture)
        {
            complete = false;
            break;
        }
        ShaderWarmupPlane p;
        p.format = plane.texture->params.format->name;
        p.width = plane.texture->params.w;
        p.height = plane.texture->params.h;
        p.components = plane.components;
        for (int c = 0; c < 4; c++)
            p.mapping[c] = plane.component_mapping[c];
        described.sources.push_back(p);
    }
    const auto& prepared = conversion.prepared;
    for (int i = 0; complete && i < prepared.num_planes && i < 2; i++)
    {
        ShaderWarmupPlane p;
        p.format = conversion.formats[i] ? conversion.formats[i] : "";
        p.width = conversion.widths[i];
        p.height = conversion.heights[i];
        p.components = prepared.planes[i].components;
        for (int c = 0; c < 4; c++)
            p.mapping[c] = prepared.planes[i].component_mapping[c];
        described.targets.push_back(p);
    }
    described.sourceRepr = source.repr;
    KeepDoviMetadata(described.sourceRepr, described.sourceDovi);
    described.sourceColor = source.color;
    described.sourceCrop = source.crop;
    described.field = source.field;
    described.targetRepr = prepared.repr;
    KeepDoviMetadata(described.targetRepr, described.targetDovi);
    described.targetColor = prepared.color;
    described.targetCrop = prepared.crop;
    described.scaled = conversion.scaled;
    if (described.scaled && complete && !described.targets.empty())
    {
        // A pass that scales is warmed up at its own sizes (WarmUpConversion),
        // not at this window's: a new window size or crop starts no new job.
        // The target planes keep only their subsampling, as divisors.
        const int w0 = std::max(described.targets[0].width, 1), h0 = std::max(described.targets[0].height, 1);
        for (auto& p : described.targets)
        {
            p.width = std::max(1, int(std::lround(double(w0) / std::max(p.width, 1))));
            p.height = std::max(1, int(std::lround(double(h0) / std::max(p.height, 1))));
        }
        described.sourceCrop = {0, 0, float(described.sources[0].width), float(described.sources[0].height)};
        described.targetCrop = {};
    }
    if (!complete)
        described = {};
    return described;
}

// Renders RTX's conversion pass with the shader, as playback does once the
// shader runs before the driver.
inline bool WarmUpConversion(pl_gpu gpu, pl_renderer renderer, const pl_hook* hook, const ShaderWarmupJob& job)
{
    const auto& c = job.conversion;
    if (c.sources.empty() || c.sources.size() > 4 || c.targets.empty() || c.targets.size() > 4)
        return false;
    // The playing options, from which RtxScaling derives the pass's own.
    pl_options options = pl_options_alloc(nullptr);
    bool ok = options && (job.options.empty() || pl_options_load(options, job.options.c_str()));
    std::vector<pl_tex> textures;
    pl_frame source = {}, target = {};
    const auto planes = [&](const std::vector<ShaderWarmupPlane>& from, pl_frame& frame, bool render)
    {
        for (size_t i = 0; ok && i < from.size(); i++)
        {
            const auto& p = from[i];
            pl_tex_params tp = {};
            tp.w = std::max(p.width, 1);
            tp.h = std::max(p.height, 1);
            tp.format = pl_find_named_fmt(gpu, p.format.c_str());
            tp.sampleable = true;
            tp.renderable = render;
            tp.blit_dst = render;
            pl_tex tex = tp.format ? pl_tex_create(gpu, &tp) : nullptr;
            ok = tex != nullptr;
            textures.push_back(tex);
            frame.planes[i].texture = tex;
            frame.planes[i].components = p.components;
            for (int n = 0; n < 4; n++)
                frame.planes[i].component_mapping[n] = p.mapping[n];
        }
        frame.num_planes = int(from.size());
    };
    planes(c.sources, source, false);
    source.repr = c.sourceRepr;
    source.color = c.sourceColor;
    source.crop = c.sourceCrop;
    source.field = c.field;
    target.repr = c.targetRepr;
    target.color = c.targetColor;
    pl_color_map_params mapping;
    pl_render_params render = {};
    if (ok)
    {
        // As in playback: dynamic constants only when the pass scales.
        render = RtxScaling::ConversionParams(
            job.options.empty() ? pl_render_default_params : options->params, mapping, c.scaled);
        render.hooks = &hook;
        render.num_hooks = 1;
    }
    if (ok && !c.scaled)
    {
        planes(c.targets, target, true);
        target.crop = c.targetCrop;
        ok = ok && pl_render_image(renderer, &source, &target, &render);
        pl_gpu_finish(gpu);
    }
    else if (ok)
    {
        // The pass scales to the output size (issue #78): as the main pass's
        // warm-up, full screen on this monitor (where enlarging shaders switch
        // on, //!WHEN), then twice and three times the size, each with the
        // whole picture and with black bars cropped. The picture lies in the
        // corner of a larger input, as in playback.
        const float w = pl_rect_w(c.sourceCrop), h = pl_rect_h(c.sourceCrop);
        const bool screen = job.screenWidth > 0 && job.screenHeight > 0;
        for (const double scale : {0.0, 2.0, 3.2})
            for (const bool cropped : {false, true})
            {
                if (!ok)
                    break;
                const pl_rect2df crop = {
                    0, cropped ? std::round(h * .02f) : 0, w, cropped ? h - std::round(h * .015f) : h};
                source.crop = crop;
                const float cw = pl_rect_w(crop), ch = pl_rect_h(crop);
                const double enlarge =
                    scale > 0 || !screen ? std::max(scale, 2.0) : std::min(job.screenWidth / cw, job.screenHeight / ch);
                const int pictureW = std::clamp(int(std::lround(cw * enlarge)), 16, 8192),
                          pictureH = std::clamp(int(std::lround(ch * enlarge)), 16, 8192);
                const int fullW = std::max(job.screenWidth, pictureW), fullH = std::max(job.screenHeight, pictureH);
                std::vector<ShaderWarmupPlane> sized = c.targets;
                for (auto& p : sized)
                {
                    p.width = (fullW + p.width - 1) / p.width;
                    p.height = (fullH + p.height - 1) / p.height;
                }
                const size_t first = textures.size();
                target.num_planes = 0;
                planes(sized, target, true);
                target.crop = {0, 0, float(pictureW), float(pictureH)};
                ok = ok && pl_render_image(renderer, &source, &target, &render);
                pl_gpu_finish(gpu);
                for (size_t i = first; i < textures.size(); i++)
                    pl_tex_destroy(gpu, &textures[i]);
                textures.resize(first);
            }
    }
    if (!ok)
        Trace("Shader warm-up: RTX conversion pass failed");
    for (auto& tex : textures)
        pl_tex_destroy(gpu, &tex);
    pl_options_free(&options);
    return ok;
}

inline bool WarmUpShader(ShaderWarmupJob& job)
{
    if (job.planes.empty() || job.planes.size() > 4)
        return false;
    auto cacheParams = pl_cache_default_params;
    cacheParams.max_object_size = 16 * 1024 * 1024;
    cacheParams.max_total_size = 64 * 1024 * 1024;
    pl_cache cache = pl_cache_create(&cacheParams);
    if (!cache)
        return false;
    if (!job.cache.empty())
        pl_cache_load(cache, job.cache.data(), job.cache.size());
    auto params = pl_d3d11_default_params;
    params.adapter_luid = job.adapter;
    if (job.featureLevel)
        params.min_feature_level = params.max_feature_level = job.featureLevel;
    pl_d3d11 d3d = pl_d3d11_create(nullptr, &params);
    // Playback comes first: the GPU runs this device's work only when the
    // playing device leaves room.
    if (d3d)
    {
        IDXGIDevice* dxgi = nullptr;
        if (SUCCEEDED(d3d->device->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void**>(&dxgi))))
        {
            dxgi->SetGPUThreadPriority(-7);
            dxgi->Release();
        }
    }
    bool ok = false;
    if (!d3d)
        Trace("Shader warm-up: no D3D11 device");
    if (d3d)
    {
        const pl_gpu gpu = d3d->gpu;
        pl_gpu_set_cache(gpu, cache);
        const pl_hook* hook = ParseUserShader(gpu, job.id, job.config, job.antiring);
        pl_options options = pl_options_alloc(nullptr);
        pl_renderer renderer = pl_renderer_create(nullptr, gpu);
        std::vector<pl_tex> textures;
        pl_frame input = {};
        // Smaller copies of the playing sizes: the passes and their shader
        // text follow the ratios (sizes are runtime values), while full-size
        // renders up to 8K kept the GPU from the playing device for up to a
        // second. Halved while every plane divides evenly and the picture
        // stays at least 960 wide.
        int shrink = 1;
        for (;;)
        {
            const int next = shrink * 2;
            bool even = job.planes[0].width / next >= 960;
            for (const auto& p : job.planes)
                even = even && p.width % next == 0 && p.height % next == 0;
            if (!even)
                break;
            shrink = next;
        }
        bool ready =
            hook && options && renderer && (job.options.empty() || pl_options_load(options, job.options.c_str()));
        for (size_t i = 0; ready && i < job.planes.size(); i++)
        {
            const auto& p = job.planes[i];
            pl_tex_params tp = {};
            tp.w = std::max(p.width / shrink, 1);
            tp.h = std::max(p.height / shrink, 1);
            tp.format = pl_find_named_fmt(gpu, p.format.c_str());
            tp.sampleable = true;
            pl_tex tex = tp.format ? pl_tex_create(gpu, &tp) : nullptr;
            ready = tex != nullptr;
            textures.push_back(tex);
            input.planes[i].texture = tex;
            input.planes[i].components = p.components;
            for (int c = 0; c < 4; c++)
                input.planes[i].component_mapping[c] = p.mapping[c];
        }
        input.num_planes = int(job.planes.size());
        input.repr = job.sourceRepr;
        input.color = job.sourceColor;
        ok = ready;
        if (ready)
        {
            pl_render_params render = job.options.empty() ? pl_render_default_params : options->params;
            // As in playback: sizes are runtime values (dynamic constants),
            // which changes the shader text and so the cache key.
            render.dynamic_constants = true;
            render.hooks = &hook;
            render.num_hooks = 1;
            const float w = float(job.planes[0].width), h = float(job.planes[0].height);
            // Full screen on this monitor first (where enlarging shaders switch
            // on, //!WHEN; black bars where the shapes differ), then twice and
            // three times the size; each with the whole picture and with black
            // bars cropped, which arranges the passes otherwise.
            const bool screen = job.screenWidth > 0 && job.screenHeight > 0;
            uint64_t signature = 1;
            for (const double scale : {0.0, 2.0, 3.2})
                for (const bool cropped : {false, true})
                {
                    // Sizes as in playback, then divided exactly: the same ratios.
                    const pl_rect2df crop = {
                        0, cropped ? std::round(h * .02f) : 0, w, cropped ? h - std::round(h * .015f) : h};
                    input.crop = {crop.x0 / shrink, crop.y0 / shrink, crop.x1 / shrink, crop.y1 / shrink};
                    const float cw = pl_rect_w(crop), ch = pl_rect_h(crop);
                    const double enlarge = scale > 0 || !screen ? std::max(scale, 2.0)
                                                                : std::min(job.screenWidth / cw, job.screenHeight / ch);
                    const int pictureW = std::clamp(int(std::lround(cw * enlarge)), 16, 8192),
                              pictureH = std::clamp(int(std::lround(ch * enlarge)), 16, 8192);
                    pl_tex_params tp = {};
                    const int fullW = scale > 0 || !screen ? pictureW : std::max(job.screenWidth, pictureW);
                    const int fullH = scale > 0 || !screen ? pictureH : std::max(job.screenHeight, pictureH);
                    tp.w = (fullW + shrink - 1) / shrink;
                    tp.h = (fullH + shrink - 1) / shrink;
                    tp.format = pl_find_named_fmt(gpu, job.targetFormat.c_str());
                    tp.renderable = true;
                    tp.blit_dst = true;
                    pl_tex target = tp.format ? pl_tex_create(gpu, &tp) : nullptr;
                    pl_frame output = {};
                    output.num_planes = 1;
                    output.planes[0].texture = target;
                    output.planes[0].components = job.targetComponents;
                    for (int c = 0; c < 4; c++)
                        output.planes[0].component_mapping[c] = job.targetMapping[c];
                    output.repr = job.targetRepr;
                    output.color = job.targetColor;
                    const float left = float(fullW - pictureW) / 2 / shrink, top = float(fullH - pictureH) / 2 / shrink;
                    output.crop = {left, top, left + float(pictureW) / shrink, top + float(pictureH) / shrink};
                    bool drawn = false;
                    if (target && job.mix)
                    {
                        // Two frames blended, as Smooth Motion between frames.
                        const pl_frame* frames[2] = {&input, &input};
                        const uint64_t signatures[2] = {signature, signature + 1};
                        const double timestamps[2] = {-.8, .2};
                        pl_frame_mix mix = {};
                        mix.num_frames = 2;
                        mix.frames = frames;
                        mix.signatures = signatures;
                        mix.timestamps = timestamps;
                        mix.vsync_duration = .4;
                        drawn = pl_render_image_mix(renderer, &mix, &output, &render);
                    }
                    else if (target)
                        drawn = pl_render_image(renderer, &input, &output, &render);
                    signature += 2;
                    pl_gpu_finish(gpu);
                    if (!drawn)
                        Trace("Shader warm-up render %dx%d failed", tp.w, tp.h);
                    ok = drawn && ok;
                    pl_tex_destroy(gpu, &target);
                }
            // With RTX Video a shader that works before scaling runs in its
            // conversion pass instead. A failure there leaves the rest.
            constexpr unsigned beforeScaling = PL_HOOK_SIGMOID - 1;
            if (ok && hook->stages && !(hook->stages & ~beforeScaling) && !job.conversion.targets.empty())
                WarmUpConversion(gpu, renderer, hook, job);
        }
        else
            Trace("Shader warm-up: setup failed (hook %d, renderer %d, options %d)",
                  hook != nullptr,
                  renderer != nullptr,
                  options != nullptr);
        pl_renderer_destroy(&renderer);
        pl_options_free(&options);
        pl_mpv_user_shader_destroy(&hook);
        for (auto& tex : textures)
            pl_tex_destroy(gpu, &tex);
        pl_gpu_set_cache(gpu, nullptr);
        pl_d3d11_destroy(&d3d);
    }
    if (ok)
    {
        const size_t size = pl_cache_save(cache, nullptr, 0);
        job.cache.resize(size);
        ok = size && pl_cache_save(cache, job.cache.data(), size) == size;
    }
    pl_cache_destroy(&cache);
    return ok;
}

inline DWORD WINAPI ShaderWarmupThread(void* parameter)
{
    auto* handed = static_cast<std::shared_ptr<ShaderWarmupJob>*>(parameter);
    std::shared_ptr<ShaderWarmupJob> job = std::move(*handed);
    delete handed;
    bool ok = false;
    try
    {
        ok = WarmUpShader(*job);
    }
    catch (...)
    {
    }
    job->state = ok ? 1 : 2;
    if (job->notify)
        PostMessageW(job->notify, WM_PAINT, 0, 0); // a paused video shows the shader now
    const HMODULE module = job->module;
    job.reset();
    // The renderer may already be gone; this thread keeps its DLL loaded.
    FreeLibraryAndExitThread(module, 0);
}

// Starts the worker; on failure the job is marked failed and the shader then
// compiles during playback as before.
inline void StartShaderWarmup(const std::shared_ptr<ShaderWarmupJob>& job)
{
    if (!GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&ShaderWarmupThread), &job->module))
    {
        job->state = 2;
        return;
    }
    auto* handed = new std::shared_ptr<ShaderWarmupJob>(job);
    if (HANDLE thread = CreateThread(nullptr, 0, ShaderWarmupThread, handed, 0, nullptr))
    {
        CloseHandle(thread);
        return;
    }
    delete handed;
    FreeLibrary(job->module);
    job->state = 2;
}
