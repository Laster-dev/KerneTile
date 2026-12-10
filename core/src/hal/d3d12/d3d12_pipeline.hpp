#pragma once

#include "kernetile/hal/hal.hpp"
#include "d3d12_common.hpp"
#include <cstdio>
#include <vector>

namespace kernetile::hal::d3d12 {

class D3D12ComputePipeline final : public ComputePipeline {
public:
    D3D12ComputePipeline(
        ID3D12Device* device,
        ID3D12RootSignature* root_sig,
        std::span<const uint8_t> bytecode,
        uint64_t adapter_cache_key = 0)
        : m_root_signature(root_sig)
    {
        D3D12_COMPUTE_PIPELINE_STATE_DESC desc{};
        desc.pRootSignature = root_sig;
        desc.CS.pShaderBytecode = bytecode.data();
        desc.CS.BytecodeLength = bytecode.size();

        std::wstring cache_path;
        std::vector<uint8_t> cached_blob;
        if (adapter_cache_key != 0 && !bytecode.empty()) {
            cache_path = build_pso_cache_path(adapter_cache_key, bytecode);
            if (!cache_path.empty() && read_cache_file(cache_path, cached_blob)) {
                desc.CachedPSO.pCachedBlob = cached_blob.data();
                desc.CachedPSO.CachedBlobSizeInBytes = cached_blob.size();
            }
        }

        HRESULT hr = device->CreateComputePipelineState(&desc, IID_PPV_ARGS(&m_pso));
        bool need_save = cached_blob.empty();
        if (FAILED(hr) && desc.CachedPSO.pCachedBlob != nullptr) {
            // 驱动升级或缓存损坏导致 CachedPSO 失效时静默回退重新编译并刷新缓存
            desc.CachedPSO.pCachedBlob = nullptr;
            desc.CachedPSO.CachedBlobSizeInBytes = 0;
            hr = device->CreateComputePipelineState(&desc, IID_PPV_ARGS(&m_pso));
            need_save = true;
        }

        if (!throw_if_failed(hr, "CreateComputePipelineState failed")) {
            return;
        }

        if (need_save && m_pso && !cache_path.empty()) {
            ComPtr<ID3DBlob> blob;
            if (SUCCEEDED(m_pso->GetCachedBlob(&blob)) && blob &&
                blob->GetBufferPointer() && blob->GetBufferSize() > 0 &&
                blob->GetBufferSize() <= 8u * 1024u * 1024u) {
                write_cache_file(cache_path, blob->GetBufferPointer(), blob->GetBufferSize());
            }
        }
    }

    [[nodiscard]] ID3D12PipelineState* get_native_pso() const noexcept {
        return m_pso.Get();
    }

    [[nodiscard]] ID3D12RootSignature* get_root_signature() const noexcept {
        return m_root_signature.Get();
    }

private:
    static uint64_t fnv1a_64(std::span<const uint8_t> data) noexcept {
        uint64_t h = 14695981039346656037ull;
        for (uint8_t b : data) {
            h ^= static_cast<uint64_t>(b);
            h *= 1099511628211ull;
        }
        return h;
    }

    static std::wstring build_pso_cache_path(uint64_t adapter_key, std::span<const uint8_t> bytecode) {
        wchar_t local_app_data[MAX_PATH]{};
        const DWORD len = GetEnvironmentVariableW(L"LOCALAPPDATA", local_app_data, MAX_PATH);
        if (len == 0 || len >= MAX_PATH - 64) return {};

        std::wstring dir(local_app_data, len);
        dir += L"\\KerneTile";
        CreateDirectoryW(dir.c_str(), nullptr);
        dir += L"\\pso_cache";
        CreateDirectoryW(dir.c_str(), nullptr);

        wchar_t fname[64]{};
        const uint64_t bc_hash = fnv1a_64(bytecode);
        std::swprintf(fname, 64, L"\\cs_%016llx_%016llx.pso",
                      static_cast<unsigned long long>(adapter_key),
                      static_cast<unsigned long long>(bc_hash));
        dir += fname;
        return dir;
    }

    static bool read_cache_file(const std::wstring& path, std::vector<uint8_t>& out) {
        HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                               OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE) return false;
        LARGE_INTEGER sz{};
        if (!GetFileSizeEx(h, &sz) || sz.QuadPart <= 0 || sz.QuadPart > 8ll * 1024ll * 1024ll) {
            CloseHandle(h);
            return false;
        }
        out.resize(static_cast<size_t>(sz.QuadPart));
        DWORD read_bytes = 0;
        const BOOL ok = ReadFile(h, out.data(), static_cast<DWORD>(out.size()), &read_bytes, nullptr);
        CloseHandle(h);
        if (!ok || read_bytes != out.size()) {
            out.clear();
            return false;
        }
        return true;
    }

    static void write_cache_file(const std::wstring& path, const void* data, size_t size) {
        const std::wstring tmp_path = path + L".tmp";
        HANDLE h = CreateFileW(tmp_path.c_str(), GENERIC_WRITE, 0, nullptr,
                               CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE) return;
        DWORD written = 0;
        const BOOL ok = WriteFile(h, data, static_cast<DWORD>(size), &written, nullptr);
        CloseHandle(h);
        if (ok && written == size) {
            MoveFileExW(tmp_path.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING);
        } else {
            DeleteFileW(tmp_path.c_str());
        }
    }

    ComPtr<ID3D12PipelineState> m_pso;
    ComPtr<ID3D12RootSignature> m_root_signature;
};

} // namespace kernetile::hal::d3d12
