#pragma once
#include "Settings/AmbientBorderSettings.h"
#include <libplacebo/colorspace.h>
#include <libplacebo/dispatch.h>
#include <libplacebo/gpu.h>
#include <libplacebo/renderer.h>
#include <libplacebo/shaders/colorspace.h>
#include <libplacebo/shaders/custom.h>
#include <libplacebo/shaders/sampling.h>
#include <algorithm>
#include <cmath>

// Fills letterbox/pillarbox borders outside target.crop with soft ambient light
// derived from the post-color-mapped video frame without altering video pixels.
class AmbientBorder
{
    static constexpr int DownsampleSize = 128;
    static constexpr int BlurSize = 64;
    static constexpr int WideSize = 32;

    pl_hook hook = {};
    pl_gpu gpu = nullptr;
    pl_tex d1 = nullptr, d2 = nullptr, bh = nullptr, blur = nullptr, wh = nullptr, wide = nullptr;

    AmbientBorderSettings settings = {};
    pl_frame target = {};
    int rotation = 0;
    float clearColor[4] = {0.f, 0.f, 0.f, 1.f};
    bool active = false;
    bool failed = false;

    pl_tex CreateBuffer(int size, pl_fmt fmt)
    {
        pl_tex_params tp = {};
        tp.w = size;
        tp.h = size;
        tp.format = fmt;
        tp.renderable = true;
        tp.sampleable = true;
        return pl_tex_create(gpu, &tp);
    }

    bool EnsureResources()
    {
        if (failed || !gpu)
            return false;
        if (d1 && d2 && bh && blur && wh && wide)
            return true;
        const auto caps = static_cast<pl_fmt_caps>(PL_FMT_CAP_RENDERABLE | PL_FMT_CAP_SAMPLEABLE | PL_FMT_CAP_LINEAR);
        pl_fmt fmt = pl_find_fmt(gpu, PL_FMT_FLOAT, 4, 16, 16, caps);
        if (!fmt)
            fmt = pl_find_fmt(gpu, PL_FMT_FLOAT, 4, 32, 32, caps);
        if (!fmt)
            fmt = pl_find_fmt(gpu, PL_FMT_UNORM, 4, 8, 8, caps);
        if (!fmt)
            return false;
        d1 = CreateBuffer(DownsampleSize, fmt);
        d2 = CreateBuffer(BlurSize, fmt);
        bh = CreateBuffer(BlurSize, fmt);
        blur = CreateBuffer(BlurSize, fmt);
        wh = CreateBuffer(WideSize, fmt);
        wide = CreateBuffer(WideSize, fmt);
        return d1 && d2 && bh && blur && wh && wide;
    }

    bool RunBoxDownsample(pl_dispatch dispatch, pl_tex srcTex, pl_tex dstTex)
    {
        const pl_fmt vaFmt = pl_find_vertex_fmt(gpu, PL_FMT_FLOAT, 2);
        if (!vaFmt)
            return false;
        static constexpr float quad[4][2] = {{0.f, 0.f}, {1.f, 0.f}, {0.f, 1.f}, {1.f, 1.f}};
        pl_shader_va uv = {};
        uv.attr.name = "uv";
        uv.attr.fmt = vaFmt;
        for (int i = 0; i < 4; ++i)
            uv.data[i] = quad[i];

        pl_shader_desc texDesc = {};
        texDesc.desc.name = "src_tex";
        texDesc.desc.type = PL_DESC_SAMPLED_TEX;
        texDesc.binding.object = srcTex;
        texDesc.binding.address_mode = PL_TEX_ADDRESS_CLAMP;
        texDesc.binding.sample_mode = PL_TEX_SAMPLE_LINEAR;

        const float pt[2] = {1.f / float(srcTex->params.w), 1.f / float(srcTex->params.h)};
        const float uvMin[2] = {pt[0] * 0.5f, pt[1] * 0.5f};
        const float uvMax[2] = {1.f - uvMin[0], 1.f - uvMin[1]};
        pl_shader_var vars[3] = {
            {pl_var_vec2("src_pt"), pt, true},
            {pl_var_vec2("uv_min"), uvMin, true},
            {pl_var_vec2("uv_max"), uvMax, true},
        };

        pl_shader sh = pl_dispatch_begin(dispatch);
        pl_custom_shader custom = {};
        custom.description = "Ambient border downsample";
        custom.input = PL_SHADER_SIG_NONE;
        custom.output = PL_SHADER_SIG_COLOR;
        custom.descriptors = &texDesc;
        custom.num_descriptors = 1;
        custom.variables = vars;
        custom.num_variables = 3;
        custom.vertex_attribs = &uv;
        custom.num_vertex_attribs = 1;
        custom.body = R"GLSL(
            vec2 o = src_pt * 0.5;
            vec3 c0 = texture(src_tex, clamp(uv + vec2(-o.x, -o.y), uv_min, uv_max)).rgb;
            vec3 c1 = texture(src_tex, clamp(uv + vec2( o.x, -o.y), uv_min, uv_max)).rgb;
            vec3 c2 = texture(src_tex, clamp(uv + vec2(-o.x,  o.y), uv_min, uv_max)).rgb;
            vec3 c3 = texture(src_tex, clamp(uv + vec2( o.x,  o.y), uv_min, uv_max)).rgb;
            color = vec4((c0 + c1 + c2 + c3) * 0.25, 1.0);
        )GLSL";
        if (!pl_shader_custom(sh, &custom))
        {
            pl_dispatch_abort(dispatch, &sh);
            return false;
        }
        pl_dispatch_params dp = {};
        dp.shader = &sh;
        dp.target = dstTex;
        return pl_dispatch_finish(dispatch, &dp);
    }

    bool RunBlur(pl_dispatch dispatch,
                 pl_tex srcTex,
                 pl_tex dstTex,
                 bool wideTap,
                 float stepX,
                 float stepY,
                 float sigma,
                 const char* desc)
    {
        const pl_fmt vaFmt = pl_find_vertex_fmt(gpu, PL_FMT_FLOAT, 2);
        if (!vaFmt)
            return false;
        static constexpr float quad[4][2] = {{0.f, 0.f}, {1.f, 0.f}, {0.f, 1.f}, {1.f, 1.f}};
        pl_shader_va uv = {};
        uv.attr.name = "uv";
        uv.attr.fmt = vaFmt;
        for (int i = 0; i < 4; ++i)
            uv.data[i] = quad[i];

        pl_shader_desc texDesc = {};
        texDesc.desc.name = "src_tex";
        texDesc.desc.type = PL_DESC_SAMPLED_TEX;
        texDesc.binding.object = srcTex;
        texDesc.binding.address_mode = PL_TEX_ADDRESS_CLAMP;
        texDesc.binding.sample_mode = PL_TEX_SAMPLE_LINEAR;

        const float step[2] = {stepX, stepY};
        const float uvMin[2] = {0.5f / float(srcTex->params.w), 0.5f / float(srcTex->params.h)};
        const float uvMax[2] = {1.f - uvMin[0], 1.f - uvMin[1]};
        const float inv2s2 = 1.f / (2.f * sigma * sigma);
        pl_shader_var vars[4] = {
            {pl_var_vec2("step_uv"), step, true},
            {pl_var_vec2("uv_min"), uvMin, true},
            {pl_var_vec2("uv_max"), uvMax, true},
            {pl_var_float("inv_2s2"), &inv2s2, true},
        };

        pl_shader sh = pl_dispatch_begin(dispatch);
        pl_custom_shader custom = {};
        custom.description = desc;
        custom.input = PL_SHADER_SIG_NONE;
        custom.output = PL_SHADER_SIG_COLOR;
        custom.descriptors = &texDesc;
        custom.num_descriptors = 1;
        custom.variables = vars;
        custom.num_variables = 4;
        custom.vertex_attribs = &uv;
        custom.num_vertex_attribs = 1;
        custom.body = wideTap ? R"GLSL(
            vec3 sum = vec3(0.0);
            float wsum = 0.0;
            for (int i = -7; i <= 7; i++) {
                float fi = float(i);
                float w = exp(-(fi * fi) * inv_2s2);
                vec2 p = clamp(uv + step_uv * fi, uv_min, uv_max);
                sum += texture(src_tex, p).rgb * w;
                wsum += w;
            }
            color = vec4(sum / max(wsum, 1e-6), 1.0);
        )GLSL"
                              : R"GLSL(
            vec3 sum = vec3(0.0);
            float wsum = 0.0;
            for (int i = -8; i <= 8; i++) {
                float fi = float(i);
                float w = exp(-(fi * fi) * inv_2s2);
                vec2 p = clamp(uv + step_uv * fi, uv_min, uv_max);
                sum += texture(src_tex, p).rgb * w;
                wsum += w;
            }
            color = vec4(sum / max(wsum, 1e-6), 1.0);
        )GLSL";
        if (!pl_shader_custom(sh, &custom))
        {
            pl_dispatch_abort(dispatch, &sh);
            return false;
        }
        pl_dispatch_params dp = {};
        dp.shader = &sh;
        dp.target = dstTex;
        return pl_dispatch_finish(dispatch, &dp);
    }

    bool RenderBorders(const pl_hook_params* p)
    {
        if (!p || !p->tex || !p->dispatch || !target.num_planes || !target.planes[0].texture)
            return false;
        if (!EnsureResources())
            return false;
        pl_dispatch dispatch = p->dispatch;

        pl_color_space color = target.color;
        pl_color_space_infer(&color);

        // Pass 1: sample post-color-mapped video with edge inset, decode levels, and linearize.
        pl_rect2df srcRect = p->rect;
        const float inset = std::clamp(settings.edgeInset, 0.f, 0.08f);
        const float dx = (srcRect.x1 - srcRect.x0) * inset;
        const float dy = (srcRect.y1 - srcRect.y0) * inset;
        srcRect.x0 += dx;
        srcRect.x1 -= dx;
        srcRect.y0 += dy;
        srcRect.y1 -= dy;

        const bool transposed = (rotation % 180) != 0;
        const bool flippedX = transposed ? (p->dst_rect.y1 < p->dst_rect.y0) : (p->dst_rect.x1 < p->dst_rect.x0);
        const bool flippedY = transposed ? (p->dst_rect.x1 < p->dst_rect.x0) : (p->dst_rect.y1 < p->dst_rect.y0);
        if (flippedX)
            std::swap(srcRect.x0, srcRect.x1);
        if (flippedY)
            std::swap(srcRect.y0, srcRect.y1);

        {
            pl_shader sh = pl_dispatch_begin(dispatch);
            pl_sample_src src = {};
            src.tex = p->tex;
            src.rect = srcRect;
            src.components = p->components;
            src.new_w = d1->params.w;
            src.new_h = d1->params.h;
            if (!pl_shader_sample_bilinear(sh, &src))
            {
                pl_dispatch_abort(dispatch, &sh);
                return false;
            }
            pl_color_repr decRepr = target.repr;
            pl_color_repr_normalize(&decRepr);
            decRepr.alpha = PL_ALPHA_NONE;
            pl_color_decode_args decodeArgs = {};
            decodeArgs.repr = &decRepr;
            decodeArgs.primaries = color.primaries;
            pl_shader_decode_color_ex(sh, &decodeArgs);
            pl_shader_linearize(sh, &color);

            pl_custom_shader clampPass = {};
            clampPass.description = "Ambient border linearize";
            clampPass.input = clampPass.output = PL_SHADER_SIG_COLOR;
            clampPass.body = "color = vec4(max(color.rgb, vec3(0.0)), 1.0);";
            if (!pl_shader_custom(sh, &clampPass))
            {
                pl_dispatch_abort(dispatch, &sh);
                return false;
            }
            pl_dispatch_params dp = {};
            dp.shader = &sh;
            dp.target = d1;
            if (!pl_dispatch_finish(dispatch, &dp))
                return false;
        }

        // Pass 2: 128 -> 64 linear-light box downsample.
        if (!RunBoxDownsample(dispatch, d1, d2))
            return false;

        // Passes 3-6: near (64x64) and wide (32x32) separable Gaussian blurs.
        const float nearSigma = std::max(1.0f, settings.blur * 3.5f);
        const float wideSigma = std::max(1.5f, settings.blur * 4.5f);
        if (!RunBlur(dispatch, d2, bh, false, 1.f / float(BlurSize), 0.f, nearSigma, "Ambient border blur H"))
            return false;
        if (!RunBlur(dispatch, bh, blur, false, 0.f, 1.f / float(BlurSize), nearSigma, "Ambient border blur V"))
            return false;
        if (!RunBlur(dispatch, blur, wh, true, 2.f / float(BlurSize), 0.f, wideSigma, "Ambient border wide blur H"))
            return false;
        if (!RunBlur(dispatch, wh, wide, true, 0.f, 1.f / float(WideSize), wideSigma, "Ambient border wide blur V"))
            return false;

        // Pass 7: draw ambient glow onto the target texture before libplacebo writes the video rect.
        const pl_plane& outPlane = target.planes[0];
        pl_tex outTex = outPlane.texture;
        const pl_fmt vaFmt = pl_find_vertex_fmt(gpu, PL_FMT_FLOAT, 2);
        if (!vaFmt)
            return false;

        static constexpr float quadNormal[4][2] = {{0.f, 0.f}, {1.f, 0.f}, {0.f, 1.f}, {1.f, 1.f}};
        static constexpr float quadFlipped[4][2] = {{0.f, 1.f}, {1.f, 1.f}, {0.f, 0.f}, {1.f, 0.f}};
        const auto& quad = outPlane.flipped ? quadFlipped : quadNormal;
        pl_shader_va uv = {};
        uv.attr.name = "uv";
        uv.attr.fmt = vaFmt;
        for (int i = 0; i < 4; ++i)
            uv.data[i] = quad[i];

        pl_shader_desc texDescs[2] = {};
        texDescs[0].desc.name = "near_tex";
        texDescs[0].desc.type = PL_DESC_SAMPLED_TEX;
        texDescs[0].binding.object = blur;
        texDescs[0].binding.address_mode = PL_TEX_ADDRESS_CLAMP;
        texDescs[0].binding.sample_mode = PL_TEX_SAMPLE_LINEAR;
        texDescs[1].desc.name = "far_tex";
        texDescs[1].desc.type = PL_DESC_SAMPLED_TEX;
        texDescs[1].binding.object = wide;
        texDescs[1].binding.address_mode = PL_TEX_ADDRESS_CLAMP;
        texDescs[1].binding.sample_mode = PL_TEX_SAMPLE_LINEAR;

        const float outW = float(outTex->params.w);
        const float outH = float(outTex->params.h);
        const float rx0 = std::round(std::clamp(std::min(target.crop.x0, target.crop.x1), 0.f, outW));
        const float ry0 = std::round(std::clamp(std::min(target.crop.y0, target.crop.y1), 0.f, outH));
        const float rx1 = std::round(std::clamp(std::max(target.crop.x0, target.crop.x1), 0.f, outW));
        const float ry1 = std::round(std::clamp(std::max(target.crop.y0, target.crop.y1), 0.f, outH));

        const float vidMin[2] = {rx0, ry0};
        const float vidSize[2] = {std::max(rx1 - rx0, 1.f), std::max(ry1 - ry0, 1.f)};
        const float outSize[2] = {outW, outH};
        const auto xyz = pl_get_rgb2xyz_matrix(pl_raw_primaries_get(color.primaries));
        const float lumaW[3] = {xyz.m[1][0], xyz.m[1][1], xyz.m[1][2]};
        const float intensity = settings.intensity;
        const float saturation = settings.saturation;
        const float falloff = settings.falloff;

        pl_shader_var vars[7] = {
            {pl_var_vec2("vid_min"), vidMin, true},
            {pl_var_vec2("vid_size"), vidSize, true},
            {pl_var_vec2("out_size"), outSize, true},
            {pl_var_vec3("luma_w"), lumaW, true},
            {pl_var_float("intensity"), &intensity, true},
            {pl_var_float("saturation"), &saturation, true},
            {pl_var_float("falloff"), &falloff, true},
        };

        pl_shader sh = pl_dispatch_begin(dispatch);
        pl_custom_shader composite = {};
        composite.description = "Ambient border composite";
        composite.input = PL_SHADER_SIG_NONE;
        composite.output = PL_SHADER_SIG_COLOR;
        composite.descriptors = texDescs;
        composite.num_descriptors = 2;
        composite.variables = vars;
        composite.num_variables = 7;
        composite.vertex_attribs = &uv;
        composite.num_vertex_attribs = 1;
        composite.body = R"GLSL(
            vec2 px = uv * out_size;
            vec2 vid_uv = (px - vid_min) / vid_size;
            vec2 edge_uv = clamp(vid_uv, vec2(0.0), vec2(1.0));
            vec2 dir = vid_uv - edge_uv;
            vec2 vid_half = vid_size * 0.5;
            vec2 vid_center = vid_min + vid_half;
            float dist_px = length(max(abs(px - vid_center) - vid_half, vec2(0.0)));
            float dist_norm = clamp(dist_px / max(min(out_size.x, out_size.y) * 0.5, 1.0), 0.0, 2.0);

            vec3 near_glow = texture(near_tex, clamp(edge_uv, vec2(0.5 / 64.0), vec2(1.0 - 0.5 / 64.0))).rgb;
            vec3 far_glow = texture(far_tex, clamp(edge_uv - dir * 0.15, vec2(0.5 / 32.0), vec2(1.0 - 0.5 / 32.0))).rgb;
            float spread = smoothstep(0.0, 0.45, dist_norm);
            vec3 amb = mix(near_glow, far_glow, spread);

            float luma = dot(amb, luma_w);
            amb = max(mix(vec3(luma), amb, saturation), vec3(0.0));

            float atten = exp(-dist_norm * falloff * 3.0);
            color = vec4(max(amb * intensity * atten, vec3(0.0)), 1.0);
        )GLSL";
        if (!pl_shader_custom(sh, &composite))
        {
            pl_dispatch_abort(dispatch, &sh);
            return false;
        }

        pl_shader_delinearize(sh, &color);
        pl_color_repr encRepr = target.repr;
        pl_color_repr_normalize(&encRepr);
        encRepr.alpha = PL_ALPHA_NONE;
        pl_color_encode_args encodeArgs = {};
        encodeArgs.repr = &encRepr;
        encodeArgs.primaries = color.primaries;
        pl_shader_encode_color_ex(sh, &encodeArgs);

        float ditherAmp = 0.f;
        const pl_fmt outFmt = outTex->params.format;
        if (outFmt && outFmt->type == PL_FMT_UNORM)
        {
            const int depth = target.repr.bits.color_depth ? target.repr.bits.color_depth : outFmt->component_depth[0];
            if (depth >= 4 && depth < 16)
                ditherAmp = 0.5f / float((1u << depth) - 1u);
        }
        if (ditherAmp > 0.f)
        {
            pl_shader_var ditherVar = {pl_var_float("dither_amp"), &ditherAmp, true};
            pl_custom_shader ditherPass = {};
            ditherPass.description = "Ambient border dither";
            ditherPass.input = ditherPass.output = PL_SHADER_SIG_COLOR;
            ditherPass.variables = &ditherVar;
            ditherPass.num_variables = 1;
            ditherPass.body = R"GLSL(
                float n = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5;
                color.rgb = clamp(color.rgb + vec3(n * dither_amp), vec3(0.0), vec3(1.0));
            )GLSL";
            if (!pl_shader_custom(sh, &ditherPass))
            {
                pl_dispatch_abort(dispatch, &sh);
                return false;
            }
        }

        pl_dispatch_params dp = {};
        dp.shader = &sh;
        dp.target = outTex;
        return pl_dispatch_finish(dispatch, &dp);
    }

    static pl_hook_res Run(void* priv, const pl_hook_params* p)
    {
        auto* self = static_cast<AmbientBorder*>(priv);
        if (self->active && !self->RenderBorders(p) && self->gpu && self->target.num_planes)
        {
            self->failed = true;
            pl_frame_clear_rgba(self->gpu, &self->target, self->clearColor);
        }
        return pl_hook_res{}; // Observation only; video pixels stay untouched.
    }

  public:
    AmbientBorder()
    {
        hook.stages = PL_HOOK_OUTPUT;
        hook.input = PL_HOOK_SIG_TEX;
        hook.priv = this;
        hook.signature = 0x414d4249454e5442ULL;
        hook.hook = Run;
    }

    ~AmbientBorder()
    {
        Reset();
    }

    void Reset()
    {
        if (gpu)
        {
            pl_tex_destroy(gpu, &d1);
            pl_tex_destroy(gpu, &d2);
            pl_tex_destroy(gpu, &bh);
            pl_tex_destroy(gpu, &blur);
            pl_tex_destroy(gpu, &wh);
            pl_tex_destroy(gpu, &wide);
        }
        gpu = nullptr;
        active = false;
        failed = false;
    }

    static bool HasBorders(const pl_frame& frame)
    {
        if (!frame.num_planes || !frame.planes[0].texture)
            return false;
        const float w = float(frame.planes[0].texture->params.w);
        const float h = float(frame.planes[0].texture->params.h);
        if (w <= 0.f || h <= 0.f)
            return false;
        const float x0 = std::min(frame.crop.x0, frame.crop.x1);
        const float y0 = std::min(frame.crop.y0, frame.crop.y1);
        const float x1 = std::max(frame.crop.x0, frame.crop.x1);
        const float y1 = std::max(frame.crop.y0, frame.crop.y1);
        if (x1 <= x0 || y1 <= y0)
            return false;
        return std::round(std::clamp(x0, 0.f, w)) > 0.f || std::round(std::clamp(y0, 0.f, h)) > 0.f ||
               std::round(std::clamp(x1, 0.f, w)) < w || std::round(std::clamp(y1, 0.f, h)) < h;
    }

    bool Begin(pl_gpu renderGpu,
               const AmbientBorderSettings& config,
               const pl_frame& outTarget,
               int videoRotation,
               const pl_render_params& params)
    {
        if (gpu && gpu != renderGpu)
            Reset();
        active = false;
        if (!config.enabled)
        {
            if (gpu)
                Reset();
            return false;
        }
        if (failed || !renderGpu || !HasBorders(outTarget))
            return false;
        gpu = renderGpu;
        settings = config;
        target = outTarget;
        rotation = videoRotation;
        clearColor[0] = params.background_color[0];
        clearColor[1] = params.background_color[1];
        clearColor[2] = params.background_color[2];
        clearColor[3] = 1.f - params.background_transparency;
        active = true;
        return true;
    }

    const pl_hook* Hook() const
    {
        return &hook;
    }
};
