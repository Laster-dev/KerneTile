#pragma once

#include "kernetile/core/log.hpp"
#include "kernetile/hal/hal_types.hpp"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>
#include <array>
#include <string>

namespace kernetile::hal::d3d12 {

using Microsoft::WRL::ComPtr;

// In upload order: primitives, indices, tiles, clips, waveform samples.
struct ComputeInputBinding {
    UINT root_slot;
    UINT shader_register;
};
inline constexpr std::array<ComputeInputBinding, 5> kComputeInputs{{
    {0, 0}, {1, 1}, {2, 2}, {3, 3}, {7, 8}
}};

// 运行时动态加载 d3d12.dll / dxgi.dll 入口，避免 Win7/无 D3D12 环境启动期直接缺失 DLL/入口点报错
struct D3D12DynamicApi {
    using FnCreateDevice = HRESULT(WINAPI*)(IUnknown*, D3D_FEATURE_LEVEL, REFIID, void**);
    using FnSerializeRootSignature = HRESULT(WINAPI*)(
        const D3D12_ROOT_SIGNATURE_DESC*, D3D_ROOT_SIGNATURE_VERSION, ID3DBlob**, ID3DBlob**);
    using FnGetDebugInterface = HRESULT(WINAPI*)(REFIID, void**);
    using FnCreateDXGIFactory2 = HRESULT(WINAPI*)(UINT, REFIID, void**);
    using FnCreateDXGIFactory1 = HRESULT(WINAPI*)(REFIID, void**);

    HMODULE d3d12_mod{nullptr};
    HMODULE dxgi_mod{nullptr};
    FnCreateDevice create_device{nullptr};
    FnSerializeRootSignature serialize_root_signature{nullptr};
    FnGetDebugInterface get_debug_interface{nullptr};
    FnCreateDXGIFactory2 create_dxgi_factory2{nullptr};
    FnCreateDXGIFactory1 create_dxgi_factory1{nullptr};

    D3D12DynamicApi() noexcept {
        d3d12_mod = LoadLibraryW(L"d3d12.dll");
        dxgi_mod = LoadLibraryW(L"dxgi.dll");
        if (d3d12_mod) {
            create_device = reinterpret_cast<FnCreateDevice>(
                GetProcAddress(d3d12_mod, "D3D12CreateDevice"));
            serialize_root_signature = reinterpret_cast<FnSerializeRootSignature>(
                GetProcAddress(d3d12_mod, "D3D12SerializeRootSignature"));
            get_debug_interface = reinterpret_cast<FnGetDebugInterface>(
                GetProcAddress(d3d12_mod, "D3D12GetDebugInterface"));
        }
        if (dxgi_mod) {
            create_dxgi_factory2 = reinterpret_cast<FnCreateDXGIFactory2>(
                GetProcAddress(dxgi_mod, "CreateDXGIFactory2"));
            create_dxgi_factory1 = reinterpret_cast<FnCreateDXGIFactory1>(
                GetProcAddress(dxgi_mod, "CreateDXGIFactory1"));
        }
    }

    [[nodiscard]] bool available() const noexcept {
        return create_device != nullptr &&
               serialize_root_signature != nullptr &&
               (create_dxgi_factory2 != nullptr || create_dxgi_factory1 != nullptr);
    }
};

inline const D3D12DynamicApi& d3d12_api() noexcept {
    static const D3D12DynamicApi s_api;
    return s_api;
}

inline bool throw_if_failed(HRESULT hr, const char* msg = "") noexcept {
    if (FAILED(hr)) {
        KT_LOG_ERR("D3D12: %s (HRESULT 0x%08lX)", msg ? msg : "", static_cast<unsigned long>(hr));
        return false;
    }
    return true;
}

inline DXGI_FORMAT to_dxgi_format(TextureFormat format) noexcept {
    switch (format) {
        case TextureFormat::R8_UNORM:        return DXGI_FORMAT_R8_UNORM;
        case TextureFormat::RGBA8_UNORM:     return DXGI_FORMAT_R8G8B8A8_UNORM;
        case TextureFormat::RGBA16_FLOAT:    return DXGI_FORMAT_R16G16B16A16_FLOAT;
        default:                             return DXGI_FORMAT_UNKNOWN;
    }
}

inline D3D12_RESOURCE_STATES to_d3d12_resource_states(ResourceState state) noexcept {
    switch (state) {
        case ResourceState::Common:              return D3D12_RESOURCE_STATE_COMMON;
        case ResourceState::UnorderedAccess:     return D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
        case ResourceState::PixelShaderResource: return D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        case ResourceState::CopySrc:             return D3D12_RESOURCE_STATE_COPY_SOURCE;
        case ResourceState::CopyDst:             return D3D12_RESOURCE_STATE_COPY_DEST;
        case ResourceState::ComputeShaderResource: return D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
        case ResourceState::Present:             return D3D12_RESOURCE_STATE_PRESENT;
        default:                                 return D3D12_RESOURCE_STATE_COMMON;
    }
}

} // namespace kernetile::hal::d3d12
