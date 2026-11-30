#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "ui_compute.hpp"
#include "kernetile/renderer.hpp"
#include "kernetile/core/log.hpp"

#include <d3d9.h>
#include <wrl/client.h>

#include <cstdint>
#include <memory>

namespace kernetile::compute {
namespace {

using Microsoft::WRL::ComPtr;

class ExternalD3D9Backend final : public Backend {
public:
    explicit ExternalD3D9Backend(const ExternalD3D9Target& target) {
        if (!target.device) return;
        m_device = static_cast<IDirect3DDevice9*>(target.device);
        m_ready = (m_device != nullptr);
    }

    ~ExternalD3D9Backend() override {
        invalidate_device_objects();
    }

    bool ready() const noexcept override { return m_ready; }
    bool submit(const Frame&) override { return false; }

    void invalidate_device_objects() override {
        m_texture.Reset();
        m_state_block.Reset();
        m_tex_w = 0;
        m_tex_h = 0;
        m_needs_upload = true;
    }

    bool submit_external_d3d9(uint32_t width, uint32_t height, const uint8_t* rgba8_pixels,
                              bool dirty_updated, const ExternalD3D9DrawParams& params) override {
        if (!m_ready || !m_device || width == 0 || height == 0 || !rgba8_pixels) return false;

        if (!m_texture || m_tex_w != width || m_tex_h != height) {
            m_texture.Reset();
            HRESULT hr = m_device->CreateTexture(
                width, height, 1, D3DUSAGE_DYNAMIC, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &m_texture, nullptr);
            if (FAILED(hr) || !m_texture) {
                KT_LOG_ERR("D3D9: CreateTexture failed (0x%08lX)", static_cast<unsigned long>(hr));
                return false;
            }
            m_tex_w = width;
            m_tex_h = height;
            m_needs_upload = true;
        }

        if (dirty_updated || m_needs_upload) {
            D3DLOCKED_RECT locked{};
            if (FAILED(m_texture->LockRect(0, &locked, nullptr, D3DLOCK_DISCARD))) {
                return false;
            }
            for (uint32_t y = 0; y < height; ++y) {
                const uint8_t* src = rgba8_pixels + static_cast<size_t>(y) * width * 4u;
                auto* dst = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(locked.pBits) + static_cast<size_t>(y) * locked.Pitch);
                for (uint32_t x = 0; x < width; ++x) {
                    const uint32_t r = src[x * 4u + 0u];
                    const uint32_t g = src[x * 4u + 1u];
                    const uint32_t b = src[x * 4u + 2u];
                    const uint32_t a = src[x * 4u + 3u];
                    dst[x] = (a << 24u) | (r << 16u) | (g << 8u) | b;
                }
            }
            m_texture->UnlockRect(0);
            m_needs_upload = false;
        }

        if (params.save_and_restore_state) {
            if (!m_state_block) {
                m_device->CreateStateBlock(D3DSBT_ALL, &m_state_block);
            }
            if (m_state_block) {
                m_state_block->Capture();
            }
        }

        D3DVIEWPORT9 vp{0, 0, width, height, 0.0f, 1.0f};
        m_device->SetViewport(&vp);
        m_device->SetPixelShader(nullptr);
        m_device->SetVertexShader(nullptr);

        m_device->SetRenderState(D3DRS_ZENABLE, FALSE);
        m_device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
        m_device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        m_device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
        m_device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        m_device->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE, TRUE);
        m_device->SetRenderState(D3DRS_SRCBLENDALPHA, D3DBLEND_ONE);
        m_device->SetRenderState(D3DRS_DESTBLENDALPHA, D3DBLEND_INVSRCALPHA);
        m_device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        m_device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
        m_device->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
        m_device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
        m_device->SetRenderState(D3DRS_LIGHTING, FALSE);
        m_device->SetRenderState(D3DRS_FOGENABLE, FALSE);
        m_device->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
        m_device->SetRenderState(D3DRS_COLORWRITEENABLE, 0x0Fu);

        m_device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
        m_device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        m_device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
        m_device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        m_device->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
        m_device->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
        m_device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
        m_device->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);

        m_device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
        m_device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
        m_device->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
        m_device->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);

        m_device->SetTexture(0, m_texture.Get());
        m_device->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1);

        struct OverlayVertex {
            float x, y, z, rhw;
            float u, v;
        };
        // D3D9 屏幕空间半像素偏移 (-0.5f)，确保纹素与像素 1:1 精确对齐
        const float w = static_cast<float>(width);
        const float h = static_cast<float>(height);
        const OverlayVertex verts[4] = {
            { -0.5f,     -0.5f,     0.0f, 1.0f, 0.0f, 0.0f },
            { w - 0.5f,  -0.5f,     0.0f, 1.0f, 1.0f, 0.0f },
            { -0.5f,     h - 0.5f,  0.0f, 1.0f, 0.0f, 1.0f },
            { w - 0.5f,  h - 0.5f,  0.0f, 1.0f, 1.0f, 1.0f },
        };
        m_device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, verts, sizeof(OverlayVertex));

        if (params.save_and_restore_state && m_state_block) {
            m_state_block->Apply();
        }
        return true;
    }

private:
    ComPtr<IDirect3DDevice9> m_device;
    ComPtr<IDirect3DTexture9> m_texture;
    ComPtr<IDirect3DStateBlock9> m_state_block;
    uint32_t m_tex_w{0};
    uint32_t m_tex_h{0};
    bool m_needs_upload{true};
    bool m_ready{false};
};

} // namespace

std::unique_ptr<Backend> create_external_d3d9(const ExternalD3D9Target& target) {
    if (!target.device) return nullptr;
    auto backend = std::make_unique<ExternalD3D9Backend>(target);
    return backend->ready() ? std::move(backend) : nullptr;
}

} // namespace kernetile::compute
