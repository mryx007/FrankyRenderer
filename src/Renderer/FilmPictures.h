#pragma once
// Inverse telecine on stored pictures: measures how the fields of an arriving
// frame fit together (FieldMatch.h, on the CPU at reduced width) and weaves a
// film picture from the fields of two frames on the GPU.
#include "Renderer/FieldMatch.h"
#include "Renderer/FilmCadence.h"
#include <libplacebo/dispatch.h>
#include <libplacebo/shaders/custom.h>
#include <cstdio>
#include <vector>

class FilmPictures
{
    pl_gpu gpu = nullptr;
    pl_dispatch dispatch = nullptr;
    pl_tex target = nullptr;
    FieldMatch match;
    std::vector<uint8_t> current, previous;
    uint64_t currentId = 0;
    int width = 0, height = 0;

    bool Draw(pl_tex output, const pl_shader_desc* textures, int count, const char* body)
    {
        pl_shader sh = pl_dispatch_begin(dispatch);
        pl_custom_shader custom = {};
        custom.description = "Inverse telecine";
        custom.input = PL_SHADER_SIG_NONE;
        custom.output = PL_SHADER_SIG_COLOR;
        custom.body = body;
        custom.descriptors = textures;
        custom.num_descriptors = count;
        if (!pl_shader_custom(sh, &custom))
        {
            pl_dispatch_abort(dispatch, &sh);
            return false;
        }
        pl_dispatch_params params = {};
        params.shader = &sh;
        params.target = output;
        return pl_dispatch_finish(dispatch, &params);
    }

    static pl_shader_desc Texture(const char* name, pl_tex texture, pl_tex_sample_mode mode)
    {
        pl_shader_desc out = {};
        out.desc.name = name;
        out.desc.type = PL_DESC_SAMPLED_TEX;
        out.binding.object = texture;
        out.binding.address_mode = PL_TEX_ADDRESS_CLAMP;
        out.binding.sample_mode = mode;
        return out;
    }

    void Use(pl_log log, pl_gpu value)
    {
        if (gpu == value && dispatch)
            return;
        Reset();
        gpu = value;
        dispatch = pl_dispatch_create(log, gpu);
    }

  public:
    ~FilmPictures()
    {
        Reset();
    }

    void Reset()
    {
        if (gpu)
            pl_tex_destroy(gpu, &target);
        pl_dispatch_destroy(&dispatch);
        gpu = nullptr;
        currentId = 0;
        width = height = 0;
    }

    static bool Usable(const pl_frame& frame, int w, int h)
    {
        if (w < 64 || h < 64 || h > 1200 || h & 1 || frame.enhancement_layer || !frame.num_planes)
            return false;
        for (int i = 0; i < frame.num_planes; i++)
            if (!frame.planes[i].texture || frame.planes[i].flipped || !frame.planes[i].texture->params.sampleable)
                return false;
        return true;
    }

    // Reads the luma of a new frame and compares it with the frame before it,
    // the last one measured; false for the first frame.
    bool Measure(pl_log log,
                 pl_gpu device,
                 const pl_frame& frame,
                 int w,
                 int h,
                 uint64_t id,
                 uint64_t before,
                 bool top,
                 FilmCadence::Measure& out)
    {
        if (!Usable(frame, w, h))
            return false;
        Use(log, device);
        const pl_tex source = frame.planes[0].texture;
        const int outW = std::min(w, 480) & ~15;
        if (!target || width != outW || height != h)
        {
            pl_tex_params params = {};
            params.w = outW;
            params.h = h;
            params.format = pl_find_fmt(
                gpu,
                PL_FMT_UNORM,
                1,
                8,
                8,
                static_cast<pl_fmt_caps>(PL_FMT_CAP_RENDERABLE | PL_FMT_CAP_HOST_READABLE | PL_FMT_CAP_SAMPLEABLE));
            params.renderable = params.host_readable = true;
            if (!params.format || !pl_tex_recreate(gpu, &target, &params))
                return false;
            width = outW;
            height = h;
            match.Resize(width, height);
            current.assign(size_t(width) * height, 0);
            previous = current;
            currentId = 0;
        }
        auto repr = frame.repr;
        const float scale = pl_color_repr_normalize(&repr);
        const bool linear = source->params.format->caps & PL_FMT_CAP_LINEAR;
        const auto texture = Texture("luma", source, linear ? PL_TEX_SAMPLE_LINEAR : PL_TEX_SAMPLE_NEAREST);
        // Only narrower: every row stays the row of its field.
        char body[512];
        sprintf_s(body,
                  "float sum = 0.0;"
                  "for (int i = 0; i < 4; i++)"
                  " sum += texture(luma, vec2((gl_FragCoord.x - 0.375 + 0.25 * float(i)) * %.9f,"
                  " gl_FragCoord.y * %.9f)).r;"
                  "color = vec4(sum * %.9f, 0.0, 0.0, 1.0);",
                  double(w) / width / source->params.w,
                  1.0 / source->params.h,
                  scale / 4.0);
        if (!Draw(target, &texture, 1, body))
            return false;
        std::swap(current, previous);
        const uint64_t last = std::exchange(currentId, id);
        pl_tex_transfer_params download = {};
        download.tex = target;
        download.ptr = current.data();
        download.row_pitch = width;
        if (!pl_tex_download(gpu, &download))
        {
            currentId = 0;
            return false;
        }
        if (!last || last != before)
            return false;
        const FieldMatch::Picture now{current.data(), width}, then{previous.data(), width};
        out.current = match.CombedScore(now, now);
        out.previous = top ? match.CombedScore(now, then) : match.CombedScore(then, now);
        out.first = match.FieldChange(now, then, top).area;
        out.second = match.FieldChange(now, then, !top).area;
        return true;
    }

    // Even rows from one frame, odd rows from the other, into new textures.
    bool Weave(pl_log log, pl_gpu device, const pl_frame& even, const pl_frame& odd, pl_tex (&planes)[4])
    {
        if (even.num_planes != odd.num_planes || even.num_planes > 4)
            return false;
        Use(log, device);
        for (int i = 0; i < even.num_planes; i++)
        {
            const pl_tex a = even.planes[i].texture, b = odd.planes[i].texture;
            if (!a || !b || a->params.w != b->params.w || a->params.h != b->params.h ||
                !(a->params.format->caps & PL_FMT_CAP_RENDERABLE))
                return false;
            pl_tex_params params = {};
            params.w = a->params.w;
            params.h = a->params.h;
            params.format = a->params.format;
            params.renderable = params.sampleable = true;
            if (!pl_tex_recreate(gpu, &planes[i], &params))
                return false;
            const pl_shader_desc textures[] = {Texture("evenRows", a, PL_TEX_SAMPLE_NEAREST),
                                               Texture("oddRows", b, PL_TEX_SAMPLE_NEAREST)};
            if (!Draw(planes[i],
                      textures,
                      2,
                      "ivec2 at = ivec2(gl_FragCoord.xy);"
                      "color = (at.y & 1) == 0 ? texelFetch(evenRows, at, 0) : texelFetch(oddRows, at, 0);"))
                return false;
        }
        return true;
    }
};
