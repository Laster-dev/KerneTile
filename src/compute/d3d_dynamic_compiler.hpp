#pragma once

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3dcompiler.h>

namespace kernetile::compute {

// 运行时动态加载 d3dcompiler_47.dll，避免未预编译 DXBC 构建在 Win7 等系统启动期缺失 DLL 报错
inline HRESULT dynamic_d3d_compile(
    LPCVOID pSrcData,
    SIZE_T SrcDataSize,
    LPCSTR pSourceName,
    const D3D_SHADER_MACRO* pDefines,
    ID3DInclude* pInclude,
    LPCSTR pEntrypoint,
    LPCSTR pTarget,
    UINT Flags1,
    UINT Flags2,
    ID3DBlob** ppCode,
    ID3DBlob** ppErrorMsgs) noexcept
{
    static pD3DCompile s_compile = []() noexcept -> pD3DCompile {
        HMODULE mod = LoadLibraryW(L"d3dcompiler_47.dll");
        if (!mod) mod = LoadLibraryW(L"d3dcompiler_46.dll");
        if (!mod) mod = LoadLibraryW(L"d3dcompiler_43.dll");
        return mod ? reinterpret_cast<pD3DCompile>(GetProcAddress(mod, "D3DCompile")) : nullptr;
    }();
    if (!s_compile) {
        return HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND);
    }
    return s_compile(pSrcData, SrcDataSize, pSourceName, pDefines, pInclude,
                     pEntrypoint, pTarget, Flags1, Flags2, ppCode, ppErrorMsgs);
}

} // namespace kernetile::compute
#endif
