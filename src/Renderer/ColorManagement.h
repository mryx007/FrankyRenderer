#pragma once
#include "Renderer/Backend.h"
#include <libplacebo/shaders/icc.h>
#include <libplacebo/shaders/lut.h>

struct ColorAssets
{
    pl_icc_object icc = nullptr;
    pl_custom_lut* lut = nullptr;
    pl_custom_lut* hdrLut = nullptr; // for HDR output

    ~ColorAssets()
    {
        pl_icc_close(&icc);
        pl_lut_free(&lut);
        pl_lut_free(&hdrLut);
    }
};

HRESULT PrepareColorAssets(const RenderSettings&, std::shared_ptr<ColorAssets>&);
