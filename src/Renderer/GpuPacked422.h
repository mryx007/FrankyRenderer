#pragma once
#include <d3d11_1.h>
#include <d3d10.h>
#include <libplacebo/d3d11.h>
#include <wrl/client.h>
#include "build/Unpack422.h"

// Pure GPU channel unpacking. Keeps the original luma depth and 4:2:2 chroma.
class GpuPacked422
{
    Microsoft::WRL::ComPtr<ID3D11ComputeShader> shader;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> input;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> targets[2];
    Microsoft::WRL::ComPtr<ID3D11UnorderedAccessView> views[2];

  public:
    bool HasFrame() const
    {
        return input.Get() != nullptr;
    }

    void ResetFrame()
    {
        input.Reset();
        for (auto& v : views)
            v.Reset();
        for (auto& t : targets)
            t.Reset();
    }

    void Reset()
    {
        ResetFrame();
        shader.Reset();
    }

    HRESULT Run(pl_d3d11 d, ID3D11DeviceContext* context, ID3D11Texture2D* source, DXGI_FORMAT format, pl_tex* planes)
    {
        using Microsoft::WRL::ComPtr;
        HRESULT hr = S_OK;
        if (!shader)
        {
            hr = d->device->CreateComputeShader(Unpack422, sizeof(Unpack422), nullptr, &shader);
            if (FAILED(hr))
                return hr;
        }
        D3D11_TEXTURE2D_DESC desc;
        source->GetDesc(&desc);
        const bool eight = format == DXGI_FORMAT_YUY2;
        if (!input)
        {
            D3D11_SHADER_RESOURCE_VIEW_DESC srv = {};
            srv.Format = eight ? DXGI_FORMAT_R8G8B8A8_UNORM : DXGI_FORMAT_R16G16B16A16_UNORM;
            srv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
            srv.Texture2D.MipLevels = 1;
            hr = d->device->CreateShaderResourceView(source, &srv, &input);
            if (FAILED(hr))
                return hr;
            for (int i = 0; i < 2; i++)
            {
                D3D11_TEXTURE2D_DESC output = {};
                output.Width = desc.Width / (i ? 2 : 1);
                output.Height = desc.Height;
                output.MipLevels = output.ArraySize = 1;
                output.SampleDesc.Count = 1;
                output.Format = eight ? (i ? DXGI_FORMAT_R8G8_UNORM : DXGI_FORMAT_R8_UNORM)
                                      : (i ? DXGI_FORMAT_R16G16_UNORM : DXGI_FORMAT_R16_UNORM);
                output.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
                hr = d->device->CreateTexture2D(&output, nullptr, &targets[i]);
                if (FAILED(hr))
                    return hr;
                hr = d->device->CreateUnorderedAccessView(targets[i].Get(), nullptr, &views[i]);
                if (FAILED(hr))
                    return hr;
                pl_d3d11_wrap_params wrap = {};
                wrap.tex = targets[i].Get();
                planes[i] = pl_d3d11_wrap(d->gpu, &wrap);
                if (!planes[i])
                    return E_FAIL;
            }
        }
        ComPtr<ID3D10Multithread> protection;
        hr = d->device->QueryInterface(IID_PPV_ARGS(&protection));
        if (FAILED(hr))
            return hr;
        // Saving, dispatch and restoring must be atomic with respect to a decoder
        // using the same immediate context, not merely protected per D3D call.
        // Only the slots changed here are saved: SwapDeviceContextState would
        // make RTSS treat the renderer as Direct3D 10 and hide its display.
        protection->Enter();
        ComPtr<ID3D11ComputeShader> previousShader;
        ID3D11ShaderResourceView* previousInput = nullptr;
        ID3D11UnorderedAccessView* previousOutputs[2] = {};
        context->CSGetShader(&previousShader, nullptr, nullptr);
        context->CSGetShaderResources(0, 1, &previousInput);
        context->CSGetUnorderedAccessViews(0, 2, previousOutputs);
        auto srv = input.Get();
        ID3D11UnorderedAccessView* outputs[] = {views[0].Get(), views[1].Get()};
        context->CSSetShader(shader.Get(), nullptr, 0);
        context->CSSetShaderResources(0, 1, &srv);
        context->CSSetUnorderedAccessViews(0, 2, outputs, nullptr);
        context->Dispatch((desc.Width / 2 + 15) / 16, (desc.Height + 15) / 16, 1);
        // Unbind first so the results can be sampled even if nothing was bound.
        srv = nullptr;
        outputs[0] = outputs[1] = nullptr;
        context->CSSetShaderResources(0, 1, &srv);
        context->CSSetUnorderedAccessViews(0, 2, outputs, nullptr);
        context->CSSetShader(previousShader.Get(), nullptr, 0);
        context->CSSetShaderResources(0, 1, &previousInput);
        context->CSSetUnorderedAccessViews(0, 2, previousOutputs, nullptr);
        protection->Leave();
        if (previousInput)
            previousInput->Release();
        for (auto output : previousOutputs)
            if (output)
                output->Release();
        return S_OK;
    }
};
