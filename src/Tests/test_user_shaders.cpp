// Every catalogue shader must load from the shipped folder and parse; the
// RAVU Zoom variants must also render a 2x upscale of a YCbCr frame.
#define NOMINMAX
#include "Renderer/ShaderHooks.h"
#include "Renderer/BackgroundCompile.h"
#include <dxgi.h>
#include <wrl/client.h>
#include "Settings/CustomShaders.h"
#include <libplacebo/d3d11.h>
#include <libplacebo/renderer.h>
#include <libplacebo/shaders/custom.h>
#include <libplacebo/utils/upload.h>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <thread>
#include <vector>

static void Require(bool ok, const char* message)
{
    if (!ok)
        throw std::runtime_error(message);
}

int main()
{
    try
    {
        auto params = pl_d3d11_default_params;
        auto d3d = pl_d3d11_create(nullptr, &params);
        Require(d3d != nullptr, "D3D11 GPU");
        const pl_gpu gpu = d3d->gpu;

        const pl_hook* hooks[ShaderBuiltinCount] = {};
        for (int id = 0; id < ShaderBuiltinCount; ++id)
        {
            const auto source = LoadUserShaderSource(id);
            Require(!source.empty(), ShaderCatalog[id].file);
            hooks[id] = pl_mpv_user_shader_parse(gpu, source.data(), source.size());
            Require(hooks[id] != nullptr, ShaderCatalog[id].file);
        }

        constexpr int w = 960, h = 540;
        std::vector<uint8_t> plane(w * h);
        pl_tex planes[3] = {};
        pl_plane frame_planes[3] = {};
        for (int p = 0; p < 3; ++p)
        {
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                    plane[y * w + x] = uint8_t(p ? 128 + 20 * std::sin(x * .05f)
                                                 : 16 + 219 * (.5f + .5f * std::sin(x * .3f + y * .2f)));
            pl_plane_data data = {};
            data.type = PL_FMT_UNORM;
            data.width = w;
            data.height = h;
            data.pixel_stride = 1;
            data.component_size[0] = 8;
            data.component_map[0] = p;
            data.pixels = plane.data();
            Require(pl_upload_plane(gpu, &frame_planes[p], &planes[p], &data), "upload plane");
        }
        pl_frame image = {};
        image.num_planes = 3;
        for (int p = 0; p < 3; ++p)
            image.planes[p] = frame_planes[p];
        image.repr = pl_color_repr_sdtv;
        image.repr.sys = PL_COLOR_SYSTEM_BT_709;
        image.color = pl_color_space_bt709;

        const pl_fmt format = pl_find_fmt(gpu, PL_FMT_UNORM, 4, 8, 8, PL_FMT_CAP_RENDERABLE);
        Require(format != nullptr, "target format");
        pl_tex_params targetParams = {};
        targetParams.w = w * 2;
        targetParams.h = h * 2;
        targetParams.format = format;
        targetParams.renderable = true;
        targetParams.host_readable = true;
        pl_tex target = pl_tex_create(gpu, &targetParams);
        Require(target != nullptr, "target texture");
        pl_frame out = {};
        out.num_planes = 1;
        out.planes[0].texture = target;
        out.planes[0].components = 4;
        for (int c = 0; c < 4; ++c)
            out.planes[0].component_mapping[c] = c;
        out.repr = pl_color_repr_rgb;
        out.color = pl_color_space_bt709;

        pl_renderer renderer = pl_renderer_create(nullptr, gpu);
        auto download = [&]
        {
            std::vector<uint8_t> pixels(size_t(targetParams.w) * targetParams.h * 4);
            pl_tex_transfer_params read = {};
            read.tex = target;
            read.ptr = pixels.data();
            Require(pl_tex_download(gpu, &read), "download");
            return pixels;
        };
        // Without a hook, for proof that each shader really changes the picture.
        Require(pl_render_image(renderer, &image, &out, &pl_render_default_params), "plain upscale");
        const auto plain = download();
        // A turned or mirrored picture must look like the upright one (issue
        // 114: DPID got a negative target_size and showed its soft guide).
        for (const char* file : {"DPID_RT.glsl", "SSimDownscaler_RT.glsl"})
        {
            int id = 0;
            while (id < ShaderBuiltinCount && strcmp(ShaderCatalog[id].file, file))
                ++id;
            Require(id < ShaderBuiltinCount, "downscaler catalogue entry");
            auto render = pl_render_default_params;
            render.dither_params = nullptr;
            render.hooks = &hooks[id];
            render.num_hooks = 1;
            constexpr int smallW = 480, smallH = 270;
            std::vector<uint8_t> upright;
            for (int turn = 0; turn < 5; ++turn) // 0 to 270 degrees, then mirrored.
            {
                const bool mirrored = turn == 4;
                pl_frame turned = image, area = out;
                turned.rotation = mirrored ? PL_ROTATION_0 : static_cast<pl_rotation>(turn);
                area.crop = {0, 0, float(turn % 2 ? smallH : smallW), float(turn % 2 ? smallW : smallH)};
                if (mirrored)
                    std::swap(area.crop.x0, area.crop.x1);
                Require(pl_render_image(renderer, &turned, &area, &render), file);
                const auto pixels = download();
                if (!turn)
                    upright = pixels;
                double difference = 0;
                for (int y = 0; y < smallH; ++y)
                    for (int x = 0; x < smallW; ++x)
                    {
                        const int left = smallW - 1 - x, up = smallH - 1 - y;
                        const int column[] = {x, up, left, y, left}, row[] = {y, x, up, left, y};
                        const size_t there = (size_t(row[turn]) * targetParams.w + column[turn]) * 4 + 1;
                        const size_t here = (size_t(y) * targetParams.w + x) * 4 + 1;
                        difference += std::abs(int(pixels[there]) - int(upright[here]));
                    }
                difference /= smallW * smallH;
                printf(
                    "%s %s %d: difference %.3f\n", file, mirrored ? "mirrored" : "turned", turn * 90 % 360, difference);
                Require(difference < .5, "shader result depends on the rotation");
            }
        }
        std::vector<std::vector<uint8_t>> results;
        for (const char* file : {"ravu_zoom_ar_r2.glsl", "ravu_zoom_r3.glsl", "ravu_zoom_ar_r3.glsl"})
        {
            int id = 0;
            while (id < ShaderBuiltinCount && strcmp(ShaderCatalog[id].file, file))
                ++id;
            Require(id < ShaderBuiltinCount, "RAVU catalogue entry");
            auto render = pl_render_default_params;
            render.hooks = &hooks[id];
            render.num_hooks = 1;
            Require(pl_render_image(renderer, &image, &out, &render), file);
            pl_gpu_finish(gpu);
            const auto start = std::chrono::steady_clock::now();
            constexpr int frames = 30;
            for (int i = 0; i < frames; ++i)
                Require(pl_render_image(renderer, &image, &out, &render), file);
            pl_gpu_finish(gpu);
            const double ms =
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / frames;
            const auto pixels = download();
            double sum = 0;
            size_t changed = 0;
            for (size_t i = 0; i < pixels.size(); i += 4)
            {
                sum += pixels[i + 1];
                changed += pixels[i + 1] != plain[i + 1];
            }
            Require(sum / (pixels.size() / 4) > 20, "upscaled picture is not empty");
            Require(changed > pixels.size() / 400, "the shader changes the upscaled picture");
            for (const auto& other : results)
                Require(other != pixels, "each RAVU variant gives its own picture");
            results.push_back(pixels);
            printf("%-22s 960x540 -> 1920x1080: %.2f ms per frame, %.1f%% of pixels differ from plain\n",
                   file,
                   ms,
                   100.0 * changed / (pixels.size() / 4));
        }
        {
            // A file from the custom folder loads like a catalogue shader, and
            // a saved value is limited to what the file allows now.
            wchar_t root[80];
            swprintf_s(root, L"Software\\PlaceboRendererTest_shader_%lu", GetCurrentProcessId());
            SetEnvironmentVariableW(L"PLACEBO_RENDERER_TEST_ROOT", root);
            const auto folder = CustomShaders::Folder();
            std::error_code error;
            std::filesystem::remove_all(folder, error);
            std::filesystem::create_directories(folder);
            std::ofstream(folder / L"tint.glsl", std::ios::binary)
                << "//!PARAM amount\n//!TYPE float\n//!MINIMUM 0.0\n//!MAXIMUM 2.0\n0.5\n\n"
                   "//!HOOK MAIN\n//!BIND HOOKED\nvec4 hook() { return HOOKED_tex(HOOKED_pos) * amount; }\n";
            CustomShaders::Refresh();
            int id = ShaderBuiltinCount;
            while (id < ShaderCount && strcmp(ShaderCatalog[id].file, "tint.glsl"))
                ++id;
            Require(id < ShaderCount, "custom shader listed");
            ShaderConfig config;
            config.enabled = 1;
            config.overrides = 1;
            config.values[0] = 9;
            const pl_hook* custom = ParseUserShader(gpu, id, config);
            Require(custom != nullptr, "custom shader parses from its folder");
            Require(custom->num_parameters == 1 && custom->parameters[0].data->f == 2.f,
                    "saved value reaches the shader within the file's limits");
            pl_mpv_user_shader_destroy(&custom);
            // A variant of SSimDownscaler is recognised by its name, and its
            // ANTIRING parameter follows the global anti-ringing strength.
            std::ofstream(folder / L"SSimDownscaler AntiRinging.glsl", std::ios::binary)
                << "//!PARAM ANTIRING\n//!TYPE CONSTANT float\n//!MINIMUM 0.0\n//!MAXIMUM 1.0\n1.0\n\n"
                   "//!HOOK MAIN\n//!BIND HOOKED\nvec4 hook() { return HOOKED_tex(HOOKED_pos) * ANTIRING; }\n";
            CustomShaders::Refresh();
            int variant = ShaderBuiltinCount;
            while (variant < ShaderCount && strcmp(ShaderCatalog[variant].file, "SSimDownscaler AntiRinging.glsl"))
                ++variant;
            Require(variant < ShaderCount && IsSsimDownscaler(ShaderCatalog[variant].file) &&
                        IsSsimDownscaler("SSimDownscaler_RT.glsl") && !IsSsimDownscaler("DPID_RT.glsl"),
                    "SSimDownscaler variants are recognised by name");
            const pl_hook* following = ParseUserShader(gpu, variant, {}, .25f);
            Require(following && following->num_parameters == 1 && following->parameters[0].data->f == .25f,
                    "ANTIRING follows the global anti-ringing strength");
            pl_mpv_user_shader_destroy(&following);
            const pl_hook* unchanged = ParseUserShader(gpu, variant, {});
            Require(unchanged && unchanged->parameters[0].data->f == 1.f, "without a strength the file's value stays");
            pl_mpv_user_shader_destroy(&unchanged);
            // SSimDownscaler's AR switch: on by default, strength from global anti-ringing.
            for (const float ar : {1.f, 0.f})
            {
                ShaderConfig ssim;
                ssim.enabled = 1;
                ssim.overrides = ar ? 0u : 4u;
                ssim.values[2] = ar;
                const pl_hook* built = ParseUserShader(gpu, SsimDownscalerId, ssim, .25f);
                float strength = -1;
                for (int n = 0; built && n < built->num_parameters; ++n)
                    if (!strcmp(built->parameters[n].name, GlobalAntiringParameter))
                        strength = built->parameters[n].data->f;
                Require(built && strength == .25f, "SSimDownscaler parses with its AR switch on and off");
                pl_mpv_user_shader_destroy(&built);
            }
            id = ShaderBuiltinCount;
            while (id < ShaderCount && strcmp(ShaderCatalog[id].file, "tint.glsl"))
                ++id;
            {
                // Shaders missing from the cache compile on background threads
                // (libplacebo patch 0003): a render that needs one returns at
                // once, incomplete, and is complete once the compiler is done.
                // Nothing waits for the compiler.
                int ravu = 0;
                while (ravu < ShaderBuiltinCount && strcmp(ShaderCatalog[ravu].file, "ravu_zoom_ar_r3.glsl"))
                    ++ravu;
                auto cacheParams = pl_cache_default_params;
                pl_cache cache = pl_cache_create(&cacheParams);
                pl_gpu_set_cache(gpu, cache);
                BackgroundCompile::Enable(gpu);
                pl_renderer fresh = pl_renderer_create(nullptr, gpu);
                auto render = pl_render_default_params;
                render.hooks = &hooks[ravu];
                render.num_hooks = 1;
                // Blue noise is made anew for each cache: compare undithered.
                render.dither_params = nullptr;
                double longest = 0;
                int incomplete = 0;
                bool complete = false;
                const auto begin = std::chrono::steady_clock::now();
                const auto since = [](auto start)
                { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count(); };
                while (!complete && since(begin) < 60000)
                {
                    const auto start = std::chrono::steady_clock::now();
                    BackgroundCompile::Render pass(gpu, fresh);
                    const bool drawn = pl_render_image(fresh, &image, &out, &render);
                    complete = !pass.Incomplete();
                    Require(drawn || !complete, "a complete render succeeds");
                    longest = std::max(longest, since(start));
                    incomplete += !complete;
                    if (!complete)
                        std::this_thread::sleep_for(std::chrono::milliseconds(5));
                }
                const double ready = since(begin);
                printf("Background compile: %d incomplete renders, longest %.1f ms, complete after %.0f ms\n",
                       incomplete,
                       longest,
                       ready);
                Require(complete, "the shader is compiled in the background");
                Require(incomplete > 0, "the first render does not wait for the compiler");
                Require(longest < 150, "no render waits for the compiler");
                const auto background = download();
                Require(pl_renderer_get_errors(fresh).errors == PL_RENDER_ERR_NONE,
                        "nothing stays turned off after the missing passes");
                Require(BackgroundCompile::Pending(gpu) == 0, "nothing left to compile");
                puts("PASS a shader missing from the cache compiles in the background, not in the render");

                // A saved image waits for its shaders: compiled in place.
                pl_renderer_destroy(&fresh);
                pl_gpu_set_cache(gpu, nullptr);
                pl_cache_destroy(&cache);
                cache = pl_cache_create(&cacheParams);
                pl_gpu_set_cache(gpu, cache);
                fresh = pl_renderer_create(nullptr, gpu);
                {
                    BackgroundCompile::InPlace inPlace;
                    BackgroundCompile::Render pass(gpu, fresh);
                    Require(pl_render_image(fresh, &image, &out, &render), "render in place");
                    Require(!pass.Incomplete(), "a picture that must be complete is");
                }
                Require(download() == background, "the same picture as compiled in the background");
                puts("PASS a picture that must be complete compiles in place");

                // The player's flow: the full picture waits behind the gate,
                // and a dry run queues every missing shader at once.
                pl_renderer_destroy(&fresh);
                pl_gpu_set_cache(gpu, nullptr);
                pl_cache_destroy(&cache);
                cache = pl_cache_create(&cacheParams);
                pl_gpu_set_cache(gpu, cache);
                // A new compiler: the old one remembers what it compiled.
                pl_d3d11_background_compile(gpu, 0);
                BackgroundCompile::Enable(gpu);
                fresh = pl_renderer_create(nullptr, gpu);
                BackgroundCompile::Gate gate;
                auto draw = [&]() { return pl_render_image(fresh, &image, &out, &render); };
                int tries = 0;
                uint64_t foundByDryRun = 0;
                complete = false;
                const auto gated = std::chrono::steady_clock::now();
                while (!complete && since(gated) < 60000)
                {
                    if (gate.Ready(gpu, fresh, hooks[ravu]->signature, draw))
                    {
                        ++tries;
                        BackgroundCompile::Render pass(gpu, fresh);
                        const bool drawn = draw();
                        complete = !pass.Incomplete();
                        Require(drawn || !complete, "a complete gated render succeeds");
                        if (!complete)
                        {
                            const uint64_t before = pl_d3d11_deferred_passes(gpu);
                            gate.Wait(gpu, fresh, hooks[ravu]->signature, draw);
                            if (tries == 1)
                                foundByDryRun = pl_d3d11_deferred_passes(gpu) - before;
                        }
                    }
                    if (!complete)
                        std::this_thread::sleep_for(std::chrono::milliseconds(5));
                }
                printf(
                    "Gated compile: %d full tries, %llu passes missing in the first dry run, complete after %.0f ms\n",
                    tries,
                    static_cast<unsigned long long>(foundByDryRun),
                    since(gated));
                Require(complete, "the gated picture completes");
                Require(foundByDryRun > 0, "the dry run finds the passes after the missing one");
                Require(tries <= 3, "the full picture is not tried while its shaders compile");
                Require(!gate.Waiting(), "the gate opens once everything is compiled");
                Require(download() == background, "the dry runs leave the same picture");
                Require(pl_renderer_get_errors(fresh).errors == PL_RENDER_ERR_NONE,
                        "nothing stays turned off after the gated renders");
                puts("PASS a missing shader set is queued at once and the full picture waits for it");

                // Several user shaders: a small one runs while a large one
                // still compiles, and the large one joins once it is ready.
                int artcnn = 0;
                while (artcnn < ShaderBuiltinCount && strcmp(ShaderCatalog[artcnn].file, "ArtCNN_C4F16.glsl"))
                    ++artcnn;
                Require(artcnn < ShaderBuiltinCount && hooks[artcnn], "ArtCNN C4F16 parses");
                const pl_hook* quick = ParseUserShader(gpu, id, {});
                Require(quick != nullptr, "the small shader parses");
                pl_renderer_destroy(&fresh);
                pl_gpu_set_cache(gpu, nullptr);
                pl_cache_destroy(&cache);
                cache = pl_cache_create(&cacheParams);
                pl_gpu_set_cache(gpu, cache);
                pl_d3d11_background_compile(gpu, 0);
                BackgroundCompile::Enable(gpu);
                fresh = pl_renderer_create(nullptr, gpu);
                {
                    const pl_hook* both[2] = {hooks[artcnn], quick};
                    const bool optional[2] = {true, true};
                    const uint64_t key = both[0]->signature * 31 + both[1]->signature;
                    auto drawWith = [&](const pl_hook* const* list, int listCount)
                    {
                        render.hooks = list;
                        render.num_hooks = listCount;
                        return pl_render_image(fresh, &image, &out, &render);
                    };
                    auto drawBoth = [&]() { return drawWith(both, 2); };
                    BackgroundCompile::Gate parts;
                    int smallAlone = 0, plain = 0;
                    complete = false;
                    const auto started = std::chrono::steady_clock::now();
                    while (!complete && since(started) < 120000)
                    {
                        if (parts.Ready(gpu, fresh, key, drawBoth))
                        {
                            BackgroundCompile::Render pass(gpu, fresh);
                            const bool drawn = drawBoth();
                            complete = !pass.Incomplete();
                            Require(drawn || !complete, "the full picture succeeds");
                            if (!complete)
                                parts.Wait(gpu, fresh, key, drawBoth);
                        }
                        if (complete)
                            break;
                        std::vector<const pl_hook*> part;
                        if (parts.Part(gpu, fresh, both, 2, optional, drawWith, part))
                        {
                            BackgroundCompile::Render pass(gpu, fresh);
                            const bool drawn = drawWith(part.data(), int(part.size()));
                            if (!pass.Incomplete() && drawn && std::count(part.begin(), part.end(), quick) &&
                                !std::count(part.begin(), part.end(), both[0]))
                            {
                                Require(parts.LeftOut(both[0]->signature) && !parts.LeftOut(quick->signature),
                                        "the large shader is the one left out");
                                ++smallAlone;
                            }
                        }
                        else
                            ++plain;
                        std::this_thread::sleep_for(std::chrono::milliseconds(5));
                    }
                    printf(
                        "Shaders one by one: %d pictures with the small shader alone, %d plain, complete after %.0f ms\n",
                        smallAlone,
                        plain,
                        since(started));
                    Require(complete, "both shaders complete");
                    Require(smallAlone > 0, "the small shader runs while the large one compiles");
                    Require(pl_renderer_get_errors(fresh).errors == PL_RENDER_ERR_NONE,
                            "nothing stays turned off after the partial pictures");
                }
                pl_mpv_user_shader_destroy(&quick);
                render.hooks = &hooks[ravu];
                render.num_hooks = 1;
                puts("PASS a ready shader runs while another still compiles");
                pl_renderer_destroy(&fresh);
                pl_d3d11_background_compile(gpu, 0);
                pl_gpu_set_cache(gpu, nullptr);
                pl_cache_destroy(&cache);
            }
            // A chain from a package runs as one shader.
            std::filesystem::create_directories(folder / L"shaders");
            for (const wchar_t* part : {L"one.glsl", L"two.glsl"})
                std::ofstream(folder / L"shaders" / part, std::ios::binary)
                    << "//!HOOK MAIN\n//!BIND HOOKED\nvec4 hook() { return HOOKED_tex(HOOKED_pos); }\n";
            std::ofstream(folder / L"input.conf", std::ios::binary)
                << "K glsl-shaders set \"~~/shaders/one.glsl;~~/shaders/two.glsl\"; show-text \"Both\"\n";
            CustomShaders::Refresh();
            int chain = ShaderBuiltinCount;
            while (chain < ShaderCount && wcscmp(ShaderCatalog[chain].label, L"Both"))
                ++chain;
            Require(chain < ShaderCount, "package chain listed");
            const pl_hook* joined = ParseUserShader(gpu, chain, {});
            Require(joined != nullptr, "package chain parses as one shader");
            pl_mpv_user_shader_destroy(&joined);
            std::filesystem::remove_all(folder, error);
            CustomShaders::Refresh();
            RegDeleteTreeW(HKEY_CURRENT_USER, root);
        }
        pl_renderer_destroy(&renderer);
        pl_tex_destroy(gpu, &target);
        for (auto& tex : planes)
            pl_tex_destroy(gpu, &tex);
        for (auto& hook : hooks)
            pl_mpv_user_shader_destroy(&hook);
        pl_d3d11_destroy(&d3d);
        printf("PASS user shaders: %d catalogue shaders load and parse; RAVU Zoom R2/R3 variants render\n",
               ShaderBuiltinCount);

        // Stages come from the files; every packaged shader has one.
        const auto find = [](const char* file)
        {
            for (int id = 0; id < ShaderBuiltinCount; id++)
                if (!strcmp(ShaderCatalog[id].file, file))
                    return id;
            throw std::runtime_error(file);
        };
        for (int id = 0; id < ShaderBuiltinCount; id++)
            Require(ShaderStage(id) != ShaderStageUnknown && *ShaderStageLabel(ShaderStage(id)),
                    ShaderCatalog[id].file);
        const int cas = find("AMD_CAS_scl_RT.glsl"), nlmeans = find("nlmeans_luma_RT.glsl"),
                  artcnn = find("ArtCNN_C4F16.glsl"), clarity = find("eq_clarity_RT.glsl"),
                  hdeband = find("hdeband_rgb_RT.glsl"), krig = find("KrigBilateral.glsl"),
                  ssim = find("SSimDownscaler_RT.glsl"), antiring = find("kantiring_ms_RT.glsl"),
                  dehalo = find("FineDehalo_lite_RT.glsl");
        Require(ShaderStage(artcnn) == 1 && ShaderStage(krig) == 2 && ShaderStage(clarity) == 8 &&
                    ShaderStage(ssim) == 12 && ShaderStage(cas) == 13,
                "stages from //!HOOK lines");
        Require(ShaderStageOfSource("//!HOOK MAINPRESUB\n//!HOOK OUTPUT\n") == 8 &&
                    ShaderStageOfSource("//!HOOK  LUMA\r\n") == 1 &&
                    ShaderStageOfSource("no hooks") == ShaderStageUnknown,
                "earliest stage, MAINPRESUB as MAIN, CRLF and missing hooks");

        // Stored order runs sharpening and contrast first; the automatic order
        // puts cleanup, scaling and sharpening of each stage in turn.
        UserShaderSettings chain;
        const int stored[] = {cas, clarity, antiring, ssim, artcnn, hdeband, krig, nlmeans, dehalo};
        int at = 0;
        for (int id : stored)
            chain.shaders[id].enabled = 1;
        std::vector<int> rest;
        for (int id : chain.order)
            if (std::find(std::begin(stored), std::end(stored), id) == std::end(stored))
                rest.push_back(id);
        for (int id : stored)
            chain.order[at++] = id;
        for (int id : rest)
            chain.order[at++] = id;
        const auto manual = ShaderChainOrder(chain, false);
        Require(std::equal(std::begin(chain.order), std::end(chain.order), manual.begin()), "manual order unchanged");
        const auto automatic = ShaderChainOrder(chain, true);
        std::vector<int> running;
        for (int id : automatic)
            if (chain.shaders[id].enabled)
                running.push_back(id);
        const std::vector<int> expected = {nlmeans, dehalo, artcnn, krig, hdeband, clarity, ssim, antiring, cas};
        Require(running == expected, "automatic order: stage, then cleanup, scaling, sharpening");
        for (size_t i = std::size(stored); i < automatic.size(); i++)
            Require(automatic[i] == chain.order[i], "switched-off shaders keep their places");
        Require(ShaderScalesOfSource("//!WIDTH LUMA.w 2 *\n") && ShaderScalesOfSource("//!HEIGHT LUMA.h 4.0 *\r\n") &&
                    ShaderScalesOfSource("//!WIDTH OUTPUT.w\n") && !ShaderScalesOfSource("//!WIDTH HOOKED.w 2 /\n") &&
                    !ShaderScalesOfSource("//!WIDTH MAIN.w\n") && !ShaderScalesOfSource("//!WIDTH HOOKED.w 1 *\n") &&
                    !ShaderScalesOfSource("//!DESC 2x upscale\n"),
                "scalers recognized only from enlarging or output-sized passes");
        // Issue #99: a pass that brings CHROMA to luma size replaces the chroma
        // scaler; helper passes saved elsewhere or hooking LUMA do not.
        const auto chromaPasses = ShaderChromaPassesOfSource("//!HOOK CHROMA\n//!SAVE LOWRES_Y\n//!WIDTH LUMA.w\n"
                                                             "//!DESC helper\nvoid hook(){}\n"
                                                             "//!HOOK CHROMA\r\n//!WIDTH LUMA.w\r\n//!HEIGHT LUMA.h\r\n"
                                                             "//!DESC [K] Upscaling UV\r\nvoid hook(){}\r\n"
                                                             "//!HOOK LUMA\n//!WIDTH LUMA.w\n//!HEIGHT LUMA.h\n"
                                                             "//!DESC luma\nvoid hook(){}\n");
        Require(chromaPasses == std::vector<std::string>{"[K] Upscaling UV"}, "chroma scaling passes recognized");
        for (int id = 0; id < ShaderBuiltinCount; id++)
            Require(ShaderAutoSorted(id), "packaged shaders are placed automatically");
        // Hand-placed shaders (7, 8) keep their positions while the others sort
        // around them.
        const auto fixedChain =
            AutomaticShaderChain({5, 7, 1, 8, 3}, [](int id) { return id; }, [](int id) { return id != 7 && id != 8; });
        Require(fixedChain == std::vector<int>({1, 7, 3, 8, 5}), "hand-placed shaders keep their positions");
        puts("PASS shader stages and automatic chain order");
        return 0;
    }
    catch (const std::exception& e)
    {
        printf("FAIL %s\n", e.what());
        return 1;
    }
}
