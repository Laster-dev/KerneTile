#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "ui_compute.hpp"
#include "scroll_rows.hpp"
#include "kernetile/renderer.hpp"
#include "kernetile/core/log.hpp"
#include "kernetile/tile/tile_grid.hpp"

#if defined(KT_PRECOMPILED_DXBC)
#include "ui_compute_cs50_dxbc.hpp"
#include "ui_compute_fast_cs50_dxbc.hpp"
#include "ui_compute_solid_cs50_dxbc.hpp"
#include "ui_scroll_update_cs50_dxbc.hpp"
#include "ui_overlay_vs_dxbc.hpp"
#include "ui_overlay_ps_dxbc.hpp"
#else
#include "ui_compute_shader.hpp"
#include "ui_overlay_blit_shader.hpp"
#include "d3d_dynamic_compiler.hpp"
#endif

#include <d3d11.h>
#include <dxgi1_6.h>
#include <dcomp.h>
#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace kernetile::compute {
namespace {

using Microsoft::WRL::ComPtr;

bool check_hr(HRESULT hr, const char* msg) noexcept {
    if (FAILED(hr)) {
        KT_LOG_ERR("D3D11: %s (HRESULT 0x%08lX)", msg ? msg : "", static_cast<unsigned long>(hr));
        return false;
    }
    return true;
}

struct D3D11DynamicApi {
    using FnCreateDXGIFactory1 = HRESULT(WINAPI*)(REFIID, void**);

    HMODULE d3d11_mod{nullptr};
    HMODULE dxgi_mod{nullptr};
    PFN_D3D11_CREATE_DEVICE create_device{nullptr};
    FnCreateDXGIFactory1 create_dxgi_factory1{nullptr};

    D3D11DynamicApi() noexcept {
        d3d11_mod = LoadLibraryW(L"d3d11.dll");
        if (d3d11_mod) {
            create_device = reinterpret_cast<PFN_D3D11_CREATE_DEVICE>(
                GetProcAddress(d3d11_mod, "D3D11CreateDevice"));
        }
        dxgi_mod = LoadLibraryW(L"dxgi.dll");
        if (dxgi_mod) {
            create_dxgi_factory1 = reinterpret_cast<FnCreateDXGIFactory1>(
                GetProcAddress(dxgi_mod, "CreateDXGIFactory1"));
        }
    }
};

const D3D11DynamicApi& d3d11_api() noexcept {
    static const D3D11DynamicApi s_api;
    return s_api;
}

struct SharedD3D11Device {
    std::mutex ctx_mutex;
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> ctx;
    ComPtr<IDXGIFactory1> factory1;
    ComPtr<IDXGIFactory2> factory2;
    ComPtr<ID3D11ComputeShader> shared_cs;
    ComPtr<ID3D11ComputeShader> shared_cs_fast;
    ComPtr<ID3D11ComputeShader> shared_cs_solid;
    ComPtr<ID3D11ComputeShader> scroll_cs;
    bool scroll_cs_unavailable{false};
    bool prefer_warp{false};
};

bool ensure_shared_compute_shader(SharedD3D11Device& shared) {
    std::lock_guard<std::mutex> lock(shared.ctx_mutex);
    if (shared.shared_cs) return true;
    if (!shared.device) return false;
    const void* cs_ptr = nullptr;
    size_t cs_len = 0;
    const void* fast_ptr = nullptr;
    size_t fast_len = 0;
    const void* solid_ptr = nullptr;
    size_t solid_len = 0;
#if defined(KT_PRECOMPILED_DXBC)
    cs_ptr = ui_compute_cs50_dxbc;
    cs_len = sizeof(ui_compute_cs50_dxbc);
    fast_ptr = ui_compute_fast_cs50_dxbc;
    fast_len = sizeof(ui_compute_fast_cs50_dxbc);
    solid_ptr = ui_compute_solid_cs50_dxbc;
    solid_len = sizeof(ui_compute_solid_cs50_dxbc);
#else
    ComPtr<ID3DBlob> cs_blob, fast_blob, solid_blob, err_blob;
    if (!check_hr(dynamic_d3d_compile(shader_source, sizeof(shader_source) - 1, "ui_compute_d3d12.hlsl",
                             nullptr, nullptr, "compose", "cs_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0,
                             &cs_blob, &err_blob), "Compile D3D11 CS failed")) {
        return false;
    }
    cs_ptr = cs_blob->GetBufferPointer();
    cs_len = cs_blob->GetBufferSize();
    if (SUCCEEDED(dynamic_d3d_compile(shader_source, sizeof(shader_source) - 1, "ui_compute_d3d12.hlsl",
                             nullptr, nullptr, "compose_fast", "cs_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0,
                             &fast_blob, &err_blob)) && fast_blob) {
        fast_ptr = fast_blob->GetBufferPointer();
        fast_len = fast_blob->GetBufferSize();
    }
    if (SUCCEEDED(dynamic_d3d_compile(shader_source, sizeof(shader_source) - 1, "ui_compute_d3d12.hlsl",
                             nullptr, nullptr, "compose_solid", "cs_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0,
                             &solid_blob, &err_blob)) && solid_blob) {
        solid_ptr = solid_blob->GetBufferPointer();
        solid_len = solid_blob->GetBufferSize();
    }
#endif
    if (!check_hr(shared.device->CreateComputeShader(cs_ptr, cs_len, nullptr, &shared.shared_cs),
                  "CreateComputeShader failed")) {
        return false;
    }
    if (fast_ptr && fast_len > 0) {
        (void)shared.device->CreateComputeShader(fast_ptr, fast_len, nullptr, &shared.shared_cs_fast);
    }
    if (solid_ptr && solid_len > 0) {
        (void)shared.device->CreateComputeShader(solid_ptr, solid_len, nullptr, &shared.shared_cs_solid);
    }
    return true;
}

std::shared_ptr<SharedD3D11Device> acquire_shared_d3d11_device(bool prefer_warp, void* target_window = nullptr) {
    static std::mutex s_dev_mutex;
    static std::weak_ptr<SharedD3D11Device> s_cache;

    std::lock_guard<std::mutex> lock(s_dev_mutex);
    if (auto existing = s_cache.lock()) {
        if (existing->device && existing->ctx && existing->prefer_warp == prefer_warp &&
            SUCCEEDED(existing->device->GetDeviceRemovedReason())) {
            return existing;
        }
    }

    const auto& api = d3d11_api();
    if (!api.create_device) {
        KT_LOG_ERR("D3D11: d3d11.dll not available");
        return nullptr;
    }

    auto shared = std::make_shared<SharedD3D11Device>();
    shared->prefer_warp = prefer_warp;

    const D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0 };
    auto try_create_on_adapter = [&](IDXGIAdapter* adapter, D3D_DRIVER_TYPE dt) -> bool {
        D3D_FEATURE_LEVEL out_level{};
        HRESULT hr = api.create_device(adapter, dt, nullptr, 0,
                                       levels, 2, D3D11_SDK_VERSION,
                                       &shared->device, &out_level, &shared->ctx);
        if (FAILED(hr)) {
            hr = api.create_device(adapter, dt, nullptr, 0,
                                   &levels[1], 1, D3D11_SDK_VERSION,
                                   &shared->device, &out_level, &shared->ctx);
        }
        if (SUCCEEDED(hr) && shared->device && shared->ctx) {
            return true;
        }
        shared->device.Reset();
        shared->ctx.Reset();
        return false;
    };

    bool created = false;
    if (!prefer_warp && api.create_dxgi_factory1) {
        ComPtr<IDXGIFactory1> probe_factory;
        if (SUCCEEDED(api.create_dxgi_factory1(IID_PPV_ARGS(&probe_factory))) && probe_factory) {
            // 优先匹配窗口所在显示器直连的物理 GPU 适配器，避免双显卡笔记本冷启动唤醒休眠独显
            HMONITOR target_mon = target_window
                ? MonitorFromWindow(static_cast<HWND>(target_window), MONITOR_DEFAULTTONEAREST)
                : nullptr;
            if (target_mon) {
                ComPtr<IDXGIAdapter1> cand;
                for (UINT i = 0; probe_factory->EnumAdapters1(i, &cand) != DXGI_ERROR_NOT_FOUND; ++i) {
                    DXGI_ADAPTER_DESC1 desc{};
                    cand->GetDesc1(&desc);
                    if ((desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) == 0) {
                        bool owns_monitor = false;
                        ComPtr<IDXGIOutput> output;
                        for (UINT j = 0; cand->EnumOutputs(j, &output) != DXGI_ERROR_NOT_FOUND; ++j) {
                            DXGI_OUTPUT_DESC out_desc{};
                            if (SUCCEEDED(output->GetDesc(&out_desc)) && out_desc.Monitor == target_mon) {
                                owns_monitor = true;
                                output.Reset();
                                break;
                            }
                            output.Reset();
                        }
                        if (owns_monitor && try_create_on_adapter(cand.Get(), D3D_DRIVER_TYPE_UNKNOWN)) {
                            created = true;
                            break;
                        }
                    }
                    cand.Reset();
                }
            }
            // 回退：优先选择低功耗 GPU（核显），避免远程桌面/无输出匹配时唤醒休眠独显
            if (!created) {
                ComPtr<IDXGIFactory6> factory6;
                if (SUCCEEDED(probe_factory.As(&factory6)) && factory6) {
                    ComPtr<IDXGIAdapter1> cand;
                    for (UINT i = 0;
                         factory6->EnumAdapterByGpuPreference(
                             i, DXGI_GPU_PREFERENCE_MINIMUM_POWER, IID_PPV_ARGS(&cand)) != DXGI_ERROR_NOT_FOUND;
                         ++i) {
                        DXGI_ADAPTER_DESC1 desc{};
                        cand->GetDesc1(&desc);
                        if ((desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) == 0 &&
                            try_create_on_adapter(cand.Get(), D3D_DRIVER_TYPE_UNKNOWN)) {
                            created = true;
                            break;
                        }
                        cand.Reset();
                    }
                }
            }
        }
    }

    if (!created) {
        const std::array<D3D_DRIVER_TYPE, 2> order = prefer_warp
            ? std::array<D3D_DRIVER_TYPE, 2>{D3D_DRIVER_TYPE_WARP, D3D_DRIVER_TYPE_HARDWARE}
            : std::array<D3D_DRIVER_TYPE, 2>{D3D_DRIVER_TYPE_HARDWARE, D3D_DRIVER_TYPE_WARP};
        for (D3D_DRIVER_TYPE dt : order) {
            if (try_create_on_adapter(nullptr, dt)) {
                created = true;
                break;
            }
        }
    }

    if (!created || !shared->device || !shared->ctx) {
        KT_LOG_ERR("D3D11: D3D11CreateDevice failed");
        return nullptr;
    }

    ComPtr<IDXGIDevice1> dxgi_dev1;
    if (SUCCEEDED(shared->device.As(&dxgi_dev1)) && dxgi_dev1) {
        dxgi_dev1->SetMaximumFrameLatency(3);
    }

    ComPtr<IDXGIDevice> dxgi_dev;
    ComPtr<IDXGIAdapter> adapter;
    if (SUCCEEDED(shared->device.As(&dxgi_dev)) && dxgi_dev &&
        SUCCEEDED(dxgi_dev->GetAdapter(&adapter)) && adapter) {
        adapter->GetParent(IID_PPV_ARGS(&shared->factory2));
        if (shared->factory2) {
            shared->factory1 = shared->factory2;
        } else {
            adapter->GetParent(IID_PPV_ARGS(&shared->factory1));
        }
    }
    if (!shared->factory1) {
        KT_LOG_ERR("D3D11: failed to acquire IDXGIFactory1");
        return nullptr;
    }

    s_cache = shared;
    return shared;
}

// 后台异步预热槽：在窗口创建时与 UI 树构建 / DirectWrite 初始化并行加载 d3d11.dll、创建设备与编译 CS
struct D3D11PrewarmState {
    std::mutex mutex;
    std::condition_variable cv;
    bool started{false};
    bool finished{false};
    bool prefer_warp{false};
    std::shared_ptr<SharedD3D11Device> device;
};

const std::shared_ptr<D3D11PrewarmState>& d3d11_prewarm_state() {
    static auto s_state = std::make_shared<D3D11PrewarmState>();
    return s_state;
}

std::shared_ptr<SharedD3D11Device> take_prewarmed_d3d11_device(bool prefer_warp, void* window) {
    const auto& st = d3d11_prewarm_state();
    std::unique_lock<std::mutex> lock(st->mutex);
    if (st->started && st->prefer_warp == prefer_warp) {
        st->cv.wait(lock, [&]() { return st->finished; });
        if (st->device && st->device->device && st->device->ctx &&
            SUCCEEDED(st->device->device->GetDeviceRemovedReason())) {
            return std::move(st->device);
        }
    }
    lock.unlock();
    return acquire_shared_d3d11_device(prefer_warp, window);
}

class D3D11Backend final : public Backend {
public:
    explicit D3D11Backend(void* window, bool prefer_warp, bool transparent_swapchain = false)
        : m_hwnd(static_cast<HWND>(window)), m_external(false), m_transparent_swapchain(transparent_swapchain) {
        if (!m_hwnd || !IsWindow(m_hwnd)) return;
        m_shared = take_prewarmed_d3d11_device(prefer_warp, window);
        if (!m_shared) return;
        m_device = m_shared->device;
        m_ctx = m_shared->ctx;
        std::lock_guard<std::mutex> lock(m_shared->ctx_mutex);
        m_ready = init_pipelines(false);
    }

    explicit D3D11Backend(const ExternalD3D11Target& target) : m_external(true) {
        if (!target.device) return;
        m_device = static_cast<ID3D11Device*>(target.device);
        if (target.device_context) {
            m_ctx = static_cast<ID3D11DeviceContext*>(target.device_context);
        } else {
            m_device->GetImmediateContext(&m_ctx);
        }
        if (!m_ctx) return;
        m_ready = init_pipelines(true);
    }

    ~D3D11Backend() override {
        invalidate_device_objects();
        m_swapchain1.Reset();
        m_swapchain.Reset();
    }

    bool ready() const noexcept override { return m_ready; }
    bool supports_scroll_blit() const noexcept override {
        return !m_external && m_presented_once && !m_output_needs_clear;
    }

    bool submit(const Frame& frame) override {
        if (m_external || !m_ready || !m_shared || !m_device || !m_ctx || !m_hwnd ||
            frame.width == 0 || frame.height == 0) {
            return false;
        }
        std::lock_guard<std::mutex> lock(m_shared->ctx_mutex);
        if (FAILED(m_device->GetDeviceRemovedReason())) {
            m_ready = false;
            return false;
        }
        if (!ensure_swapchain(frame.width, frame.height)) return false;
        if (!ensure_output_textures(frame)) return false;

        const bool has_scroll = frame.scroll_blit.valid || !frame.chart_scroll_blits.empty();
        if (frame.tiles.empty() && !has_scroll && !m_output_needs_clear && m_presented_once) {
            return true;
        }

        if (m_rows.offset) {
            // 缩小时可能复用原分配。视口外的行也可能被后续搬移引用。
            if (m_rows.right > frame.width || m_rows.bottom > frame.height) {
                flatten_scroll_rows();
            } else if (!has_scroll && frame.tiles.size() == tile::TileGrid(frame.width, frame.height).get_total_tiles()) {
                m_rows = {};
            }
        }
        if (has_scroll && !frame.full_frame && !m_output_needs_clear && m_presented_once) {
            // 搬移区已从提交列表中剔除。不能分配备用纹理时让渲染器全量重试。
            if (!m_scroll_scratch && !create_rw_tex(m_output_w, m_output_h, m_scroll_scratch,
                                                     m_scroll_uav, m_scroll_srv)) {
                reset_scroll_scratch();
                return false;
            }
            if (!rotate_rows(frame)) {
                flatten_scroll_rows();
                if (frame.scroll_blit.valid) perform_gpu_scroll_blit(frame.scroll_blit);
                for (const auto& op : frame.chart_scroll_blits) perform_gpu_scroll_blit(op);
            }
        }

        const bool gpu_prof = gpu_profile_enabled();
        GpuProfSlot* prof_slot = nullptr;
        if (gpu_prof) {
            poll_gpu_profile_queries();
            prof_slot = begin_gpu_profile_slot(frame);
        }

        if (!frame.tiles.empty()) {
            if (!compose(frame)) {
                if (prof_slot) end_gpu_profile_slot_abort(*prof_slot);
                return false;
            }
            m_output_needs_clear = false;
        } else if (m_output_needs_clear && m_output_uav) {
            const float zeros[4]{0.0f, 0.0f, 0.0f, 0.0f};
            m_ctx->ClearUnorderedAccessViewFloat(m_output_uav.Get(), zeros);
            m_output_needs_clear = false;
        }

        if (prof_slot && prof_slot->q_after_compose) {
            m_ctx->End(prof_slot->q_after_compose.Get());
        }

        ComPtr<ID3D11Texture2D> back_buffer;
        if (!check_hr(m_swapchain->GetBuffer(0, IID_PPV_ARGS(&back_buffer)), "SwapChain GetBuffer failed") ||
            !back_buffer) {
            if (prof_slot) end_gpu_profile_slot_abort(*prof_slot);
            return false;
        }

        copy_output(back_buffer.Get(), frame.width, frame.height);
        back_buffer.Reset();

        if (prof_slot) {
            end_gpu_profile_slot(*prof_slot);
        }

        // 使用 FLIP_DISCARD + Present(0, 0)，避免 FLIP_SEQUENTIAL + Present1 在 Win11 DWM / Intel UHD 下触发合成队列阻塞卡顿
        const HRESULT hr = m_swapchain->Present(0, 0);
        if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) {
            m_ready = false;
            return false;
        }
        if (SUCCEEDED(hr)) {
            m_presented_once = true;
        }

        // 延迟至第 12 帧稳定后再调用 IDXGIDevice3::Trim()，避免第 1 帧 Present 后立即刷新驱逐驱动池拖慢冷启动
        if (!m_trimmed_after_init) {
            if (++m_frames_since_init >= 12u) {
                m_trimmed_after_init = true;
                trim_dxgi_memory();
            }
        } else if (m_pending_trim) {
            m_pending_trim = false;
            trim_dxgi_memory();
        }
        return SUCCEEDED(hr);
    }

    void invalidate_device_objects() override {
        m_rtv_cache.clear();
        for (auto& s : m_prof_slots) {
            s.q_disjoint.Reset();
            s.q_start.Reset();
            s.q_after_compose.Reset();
            s.q_end.Reset();
            s.in_flight = false;
        }
        m_scene.Reset(); m_scene_uav.Reset(); m_scene_srv.Reset();
        m_blur_a.Reset(); m_blur_a_uav.Reset(); m_blur_a_srv.Reset();
        m_blur_b.Reset(); m_blur_b_uav.Reset(); m_blur_b_srv.Reset();
        m_output.Reset(); m_output_uav.Reset(); m_output_srv.Reset();
        reset_scroll_scratch();
        m_atlas.Reset(); m_atlas_srv.Reset(); m_atlas_w = m_atlas_h = 0;
        m_color_atlas.Reset(); m_color_atlas_srv.Reset(); m_color_atlas_w = m_color_atlas_h = 0;
        m_full_copy_frames = 2u;
        m_has_prev_dirty_rect = false;
        m_presented_once = false;
    }

    bool submit_external_d3d11(const Frame& frame, const ExternalD3D11DrawParams& params) override {
        if (!m_ready || !m_device || !m_ctx || frame.width == 0 || frame.height == 0) return false;

        StateBackup backup;
        if (params.save_and_restore_state) {
            capture_state(backup);
        }

        ComPtr<ID3D11RenderTargetView> target_rtv = resolve_target_rtv(params, backup);
        if (!target_rtv) {
            if (params.save_and_restore_state) restore_state(backup);
            return false;
        }

        if (!ensure_output_textures(frame)) {
            if (params.save_and_restore_state) restore_state(backup);
            return false;
        }

        if (!frame.tiles.empty()) {
            if (!compose(frame)) {
                if (params.save_and_restore_state) restore_state(backup);
                return false;
            }
            m_output_needs_clear = false;
        } else if (m_output_needs_clear && m_output_uav) {
            const float zeros[4]{0.0f, 0.0f, 0.0f, 0.0f};
            m_ctx->ClearUnorderedAccessViewFloat(m_output_uav.Get(), zeros);
            m_output_needs_clear = false;
        }

        overlay_blit(frame.width, frame.height, target_rtv.Get());

        if (params.save_and_restore_state) {
            restore_state(backup);
        }
        return true;
    }

private:
    struct StructuredBuf {
        ComPtr<ID3D11Buffer> buffer;
        ComPtr<ID3D11ShaderResourceView> srv;
        size_t capacity_bytes{0};
    };

    struct CachedRtv {
        ComPtr<ID3D11Texture2D> tex;
        ComPtr<ID3D11RenderTargetView> rtv;
    };

    struct StateBackup {
        UINT scissor_count{D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE};
        UINT viewport_count{D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE};
        D3D11_RECT scissors[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE]{};
        D3D11_VIEWPORT viewports[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE]{};
        ComPtr<ID3D11RasterizerState> rs;
        ComPtr<ID3D11BlendState> blend;
        FLOAT blend_factor[4]{};
        UINT sample_mask{0xFFFFFFFFu};
        ComPtr<ID3D11DepthStencilState> depth;
        UINT stencil_ref{0};
        ComPtr<ID3D11RenderTargetView> rtvs[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT];
        ComPtr<ID3D11DepthStencilView> dsv;
        ComPtr<ID3D11InputLayout> input_layout;
        D3D11_PRIMITIVE_TOPOLOGY topology{D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED};
        ComPtr<ID3D11VertexShader> vs;
        ComPtr<ID3D11PixelShader> ps;
        ComPtr<ID3D11ComputeShader> cs;
        ComPtr<ID3D11ClassInstance> vs_inst[256];
        ComPtr<ID3D11ClassInstance> ps_inst[256];
        ComPtr<ID3D11ClassInstance> cs_inst[256];
        UINT vs_inst_cnt{256}, ps_inst_cnt{256}, cs_inst_cnt{256};
        ComPtr<ID3D11ShaderResourceView> ps_srv0;
        ComPtr<ID3D11Buffer> ps_cb0;
        ComPtr<ID3D11ShaderResourceView> cs_srvs[8];
        ComPtr<ID3D11UnorderedAccessView> cs_uav0;
        ComPtr<ID3D11Buffer> cs_cb0;
        ComPtr<ID3D11SamplerState> cs_smp0;
    };

    void capture_state(StateBackup& s) {
        m_ctx->RSGetScissorRects(&s.scissor_count, s.scissors);
        m_ctx->RSGetViewports(&s.viewport_count, s.viewports);
        m_ctx->RSGetState(&s.rs);
        m_ctx->OMGetBlendState(&s.blend, s.blend_factor, &s.sample_mask);
        m_ctx->OMGetDepthStencilState(&s.depth, &s.stencil_ref);
        ID3D11RenderTargetView* raw_rtvs[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT]{};
        m_ctx->OMGetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, raw_rtvs, &s.dsv);
        for (UINT i = 0; i < D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT; ++i) {
            s.rtvs[i].Attach(raw_rtvs[i]);
        }
        m_ctx->IAGetInputLayout(&s.input_layout);
        m_ctx->IAGetPrimitiveTopology(&s.topology);
        ID3D11ClassInstance* vs_i[256]{};
        ID3D11ClassInstance* ps_i[256]{};
        ID3D11ClassInstance* cs_i[256]{};
        m_ctx->VSGetShader(&s.vs, vs_i, &s.vs_inst_cnt);
        m_ctx->PSGetShader(&s.ps, ps_i, &s.ps_inst_cnt);
        m_ctx->CSGetShader(&s.cs, cs_i, &s.cs_inst_cnt);
        for (UINT i = 0; i < s.vs_inst_cnt && i < 256; ++i) s.vs_inst[i].Attach(vs_i[i]);
        for (UINT i = 0; i < s.ps_inst_cnt && i < 256; ++i) s.ps_inst[i].Attach(ps_i[i]);
        for (UINT i = 0; i < s.cs_inst_cnt && i < 256; ++i) s.cs_inst[i].Attach(cs_i[i]);
        m_ctx->PSGetShaderResources(0, 1, &s.ps_srv0);
        m_ctx->PSGetConstantBuffers(0, 1, &s.ps_cb0);
        ID3D11ShaderResourceView* cs_s[8]{};
        m_ctx->CSGetShaderResources(0, 8, cs_s);
        for (UINT i = 0; i < 8; ++i) s.cs_srvs[i].Attach(cs_s[i]);
        m_ctx->CSGetUnorderedAccessViews(0, 1, &s.cs_uav0);
        m_ctx->CSGetConstantBuffers(0, 1, &s.cs_cb0);
        m_ctx->CSGetSamplers(0, 1, &s.cs_smp0);
    }

    void restore_state(StateBackup& s) {
        ID3D11UnorderedAccessView* null_uav = nullptr;
        m_ctx->CSSetUnorderedAccessViews(0, 1, &null_uav, nullptr);
        ID3D11ShaderResourceView* null_srv = nullptr;
        m_ctx->PSSetShaderResources(0, 1, &null_srv);

        m_ctx->RSSetScissorRects(s.scissor_count, s.scissors);
        m_ctx->RSSetViewports(s.viewport_count, s.viewports);
        m_ctx->RSSetState(s.rs.Get());
        m_ctx->OMSetBlendState(s.blend.Get(), s.blend_factor, s.sample_mask);
        m_ctx->OMSetDepthStencilState(s.depth.Get(), s.stencil_ref);
        ID3D11RenderTargetView* raw_rtvs[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT]{};
        for (UINT i = 0; i < D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT; ++i) {
            raw_rtvs[i] = s.rtvs[i].Get();
        }
        m_ctx->OMSetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, raw_rtvs, s.dsv.Get());
        m_ctx->IASetInputLayout(s.input_layout.Get());
        m_ctx->IASetPrimitiveTopology(s.topology);
        ID3D11ClassInstance* vs_i[256]{};
        ID3D11ClassInstance* ps_i[256]{};
        ID3D11ClassInstance* cs_i[256]{};
        for (UINT i = 0; i < s.vs_inst_cnt && i < 256; ++i) vs_i[i] = s.vs_inst[i].Get();
        for (UINT i = 0; i < s.ps_inst_cnt && i < 256; ++i) ps_i[i] = s.ps_inst[i].Get();
        for (UINT i = 0; i < s.cs_inst_cnt && i < 256; ++i) cs_i[i] = s.cs_inst[i].Get();
        m_ctx->VSSetShader(s.vs.Get(), vs_i, s.vs_inst_cnt);
        m_ctx->PSSetShader(s.ps.Get(), ps_i, s.ps_inst_cnt);
        m_ctx->CSSetShader(s.cs.Get(), cs_i, s.cs_inst_cnt);
        ID3D11ShaderResourceView* ps0 = s.ps_srv0.Get();
        m_ctx->PSSetShaderResources(0, 1, &ps0);
        ID3D11Buffer* pcb0 = s.ps_cb0.Get();
        m_ctx->PSSetConstantBuffers(0, 1, &pcb0);
        ID3D11ShaderResourceView* cs_s[8]{};
        for (UINT i = 0; i < 8; ++i) cs_s[i] = s.cs_srvs[i].Get();
        m_ctx->CSSetShaderResources(0, 8, cs_s);
        ID3D11UnorderedAccessView* cu0 = s.cs_uav0.Get();
        m_ctx->CSSetUnorderedAccessViews(0, 1, &cu0, nullptr);
        ID3D11Buffer* ccb0 = s.cs_cb0.Get();
        m_ctx->CSSetConstantBuffers(0, 1, &ccb0);
        ID3D11SamplerState* csmp0 = s.cs_smp0.Get();
        m_ctx->CSSetSamplers(0, 1, &csmp0);
    }

    ComPtr<ID3D11RenderTargetView> resolve_target_rtv(const ExternalD3D11DrawParams& params, const StateBackup& backup) {
        if (params.rtv) {
            return ComPtr<ID3D11RenderTargetView>(static_cast<ID3D11RenderTargetView*>(params.rtv));
        }
        if (params.back_buffer) {
            auto* tex = static_cast<ID3D11Texture2D*>(params.back_buffer);
            for (const auto& entry : m_rtv_cache) {
                if (entry.tex.Get() == tex) return entry.rtv;
            }
            if (m_rtv_cache.size() >= 8) {
                m_rtv_cache.clear();
        for (auto& s : m_prof_slots) {
            s.q_disjoint.Reset();
            s.q_start.Reset();
            s.q_after_compose.Reset();
            s.q_end.Reset();
            s.in_flight = false;
        }
            }
            ComPtr<ID3D11RenderTargetView> created;
            if (!check_hr(m_device->CreateRenderTargetView(tex, nullptr, &created), "CreateRenderTargetView (D3D11 overlay) failed")) {
                return nullptr;
            }
            m_rtv_cache.push_back(CachedRtv{ComPtr<ID3D11Texture2D>(tex), created});
            return created;
        }
        if (params.save_and_restore_state) {
            return backup.rtvs[0];
        }
        ComPtr<ID3D11RenderTargetView> cur;
        m_ctx->OMGetRenderTargets(1, &cur, nullptr);
        return cur;
    }

    void trim_dxgi_memory() noexcept {
        ComPtr<IDXGIDevice3> dxgi3;
        if (m_device && SUCCEEDED(m_device.As(&dxgi3)) && dxgi3) {
            dxgi3->Trim();
        }
    }

    void copy_output(ID3D11Texture2D* dst, uint32_t width, uint32_t height) {
        const auto copy = [&](uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1, uint32_t dst_y) {
            const D3D11_BOX box{x0, y0, 0, x1, y1, 1};
            m_ctx->CopySubresourceRegion(dst, 0, x0, dst_y, 0, m_output.Get(), 0, &box);
        };
        if (m_rows.offset) {
            m_rows.copy_linear(width, height, copy);
        } else if (m_output_w == width && m_output_h == height) {
            m_ctx->CopyResource(dst, m_output.Get());
        } else {
            copy(0, 0, width, height, 0);
        }
    }

    void swap_output_textures() {
        m_output.Swap(m_scroll_scratch);
        m_output_uav.Swap(m_scroll_uav);
        m_output_srv.Swap(m_scroll_srv);
    }

    void flatten_scroll_rows() {
        if (!m_rows.offset) return;
        copy_output(m_scroll_scratch.Get(), m_output_w, m_output_h);
        swap_output_textures();
        m_rows = {};
    }

    // submit 已持有共享上下文锁。首次大区域滚动时才创建，可选着色器失败则沿用纹理搬移。
    bool ensure_scroll_shader() {
        if (m_shared->scroll_cs) return true;
        if (m_shared->scroll_cs_unavailable) return false;
#if defined(KT_PRECOMPILED_DXBC)
        const void* code = ui_scroll_update_cs50_dxbc;
        const size_t size = sizeof(ui_scroll_update_cs50_dxbc);
#else
        ComPtr<ID3DBlob> blob, errors;
        if (FAILED(dynamic_d3d_compile(shader_source, sizeof(shader_source) - 1, "ui_compute_d3d12.hlsl",
                                       nullptr, nullptr, "update_scroll_tiles", "cs_5_0",
                                       D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &blob, &errors)) || !blob) {
            m_shared->scroll_cs_unavailable = true;
            return false;
        }
        const void* code = blob->GetBufferPointer();
        const size_t size = blob->GetBufferSize();
#endif
        m_shared->scroll_cs_unavailable = FAILED(m_device->CreateComputeShader(code, size, nullptr, &m_shared->scroll_cs));
        return !m_shared->scroll_cs_unavailable;
    }

    bool rotate_rows(const Frame& frame) {
        const auto& op = frame.scroll_blit;
        if (!op.valid || !frame.chart_scroll_blits.empty() || op.dx_px || !op.dy_px ||
            op.vx0 >= op.vx1 || op.vy0 >= op.vy1 || op.vx1 > frame.width || op.vy1 > frame.height) {
            return false;
        }
        const uint32_t shift = static_cast<uint32_t>(std::abs(int64_t{op.dy_px}));
        const uint32_t height = op.vy1 - op.vy0;
        // 仅在搬移达到可见区的 2/3 时摊销补绘写回及分段复制的开销。
        if (shift >= height) return false;
        const uint64_t moved = uint64_t{op.vx1 - op.vx0} * (height - shift);
        if (moved * 3 < uint64_t{frame.width} * frame.height * 2) return false;
        if (!ensure_scroll_shader()) return false;

        auto& r = m_rows;
        if (r.left != op.vx0 || r.top != op.vy0 || r.right != op.vx1 || r.bottom != op.vy1) {
            flatten_scroll_rows();
            r = {op.vx0, op.vy0, op.vx1, op.vy1, 0};
        }
        r.advance(shift, op.dy_px > 0,
            [&](uint32_t y, uint32_t row, uint32_t count) {
                const D3D11_BOX box{r.left, row, 0, r.right, row + count, 1};
                m_ctx->CopySubresourceRegion(m_scroll_scratch.Get(), 0, r.left, y, 0, m_output.Get(), 0, &box);
            },
            [&](uint32_t y, uint32_t row, uint32_t count) {
                const D3D11_BOX box{r.left, y, 0, r.right, y + count, 1};
                m_ctx->CopySubresourceRegion(m_output.Get(), 0, r.left, row, 0, m_scroll_scratch.Get(), 0, &box);
            });
        return true;
    }

    void reset_scroll_scratch() {
        m_rows = {};
        m_scroll_scratch.Reset();
        m_scroll_uav.Reset();
        m_scroll_srv.Reset();
    }

    void perform_gpu_scroll_blit(const ScrollBlitOp& op) {
        if (!op.valid) return;
        const uint32_t vx0 = std::min(op.vx0, m_output_w);
        const uint32_t vx1 = std::min(op.vx1, m_output_w);
        const uint32_t vy0 = std::min(op.vy0, m_output_h);
        const uint32_t vy1 = std::min(op.vy1, m_output_h);
        const uint32_t shift_x = static_cast<uint32_t>(std::abs(int64_t{op.dx_px}));
        const uint32_t shift_y = static_cast<uint32_t>(std::abs(int64_t{op.dy_px}));
        if (vx1 <= vx0 || vy1 <= vy0) return;
        const bool do_x = shift_x > 0u && shift_x < (vx1 - vx0);
        const bool do_y = shift_y > 0u && shift_y < (vy1 - vy0);
        if (!do_x && !do_y) return;

        const uint32_t dx = do_x ? shift_x : 0u;
        const uint32_t dy = do_x ? 0u : shift_y;
        const uint32_t width = vx1 - vx0 - dx;
        const uint32_t height = vy1 - vy0 - dy;
        const uint32_t sx = vx0 + (op.dx_px < 0 ? dx : 0u);
        const uint32_t sy = vy0 + (op.dy_px < 0 ? dy : 0u);
        const uint32_t x = vx0 + (op.dx_px > 0 ? dx : 0u);
        const uint32_t y = vy0 + (op.dy_px > 0 ? dy : 0u);
        const D3D11_BOX src{sx, sy, 0u, sx + width, sy + height, 1u};
        m_ctx->CopySubresourceRegion(m_scroll_scratch.Get(), 0, x, y, 0, m_output.Get(), 0, &src);

        // 将搬移面积与整张纹理（含对齐区域）比较。达到 2/3 才交换，为额外复制指令留出余量。
        const bool swap_outputs = uint64_t{width} * height * 3 >= uint64_t{m_output_w} * m_output_h * 2;
        if (!swap_outputs) {
            const D3D11_BOX dst{x, y, 0u, x + width, y + height, 1u};
            m_ctx->CopySubresourceRegion(m_output.Get(), 0, x, y, 0, m_scroll_scratch.Get(), 0, &dst);
            return;
        }

        // 目标区外未必全是脏瓦片，保留原像素（含露出边），使后续图表搬移也能读到完整结果。
        const auto preserve = [&](uint32_t left, uint32_t top, uint32_t right, uint32_t bottom) {
            if (left >= right || top >= bottom) return;
            const D3D11_BOX box{left, top, 0u, right, bottom, 1u};
            m_ctx->CopySubresourceRegion(m_scroll_scratch.Get(), 0, left, top, 0, m_output.Get(), 0, &box);
        };
        preserve(0, 0, m_output_w, y);
        preserve(0, y + height, m_output_w, m_output_h);
        preserve(0, y, x, y + height);
        preserve(x + width, y, m_output_w, y + height);
        swap_output_textures();
    }

    bool ensure_swapchain(uint32_t width, uint32_t height) {
        if (!m_shared || !m_hwnd) return false;
        if (!m_swapchain) {
            m_swapchain1.Reset();
            m_supports_dirty_present = false;
            m_full_copy_frames = 2u;
            m_has_prev_dirty_rect = false;
            m_presented_once = false;
            if (m_shared->factory2) {
                DXGI_SWAP_CHAIN_DESC1 sd{};
                sd.Width = width;
                sd.Height = height;
                sd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
                sd.SampleDesc.Count = 1;
                sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
                sd.BufferCount = 3;
                sd.Scaling = DXGI_SCALING_NONE;
                sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
                sd.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
                ComPtr<IDXGISwapChain1> sc1;
                HRESULT hr = E_FAIL;
                if (m_transparent_swapchain) {
                    using DCompCreateDeviceFn = HRESULT(WINAPI*)(IDXGIDevice*, REFIID, void**);
                    static HMODULE s_dcomp_mod = LoadLibraryW(L"dcomp.dll");
                    static auto s_dcomp_create = s_dcomp_mod
                        ? reinterpret_cast<DCompCreateDeviceFn>(GetProcAddress(s_dcomp_mod, "DCompositionCreateDevice"))
                        : nullptr;
                    if (s_dcomp_create && SUCCEEDED(s_dcomp_create(nullptr, IID_PPV_ARGS(&m_dcomp_device))) && m_dcomp_device) {
                        sd.Scaling = DXGI_SCALING_STRETCH;
                        sd.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
                        hr = m_shared->factory2->CreateSwapChainForComposition(
                            m_device.Get(), &sd, nullptr, &sc1);
                        if (SUCCEEDED(hr) && sc1 &&
                            SUCCEEDED(m_dcomp_device->CreateTargetForHwnd(m_hwnd, TRUE, &m_dcomp_target)) &&
                            SUCCEEDED(m_dcomp_device->CreateVisual(&m_dcomp_visual)) &&
                            SUCCEEDED(m_dcomp_visual->SetContent(sc1.Get())) &&
                            SUCCEEDED(m_dcomp_target->SetRoot(m_dcomp_visual.Get())) &&
                            SUCCEEDED(m_dcomp_device->Commit())) {
                            // DirectComposition 透明交换链绑定成功
                        } else {
                            sc1.Reset();
                            m_dcomp_visual.Reset();
                            m_dcomp_target.Reset();
                            m_dcomp_device.Reset();
                            hr = E_FAIL;
                        }
                    }
                }
                if (FAILED(hr)) {
                    sd.Scaling = DXGI_SCALING_NONE;
                    sd.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
                    sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
                    hr = m_shared->factory2->CreateSwapChainForHwnd(
                        m_device.Get(), m_hwnd, &sd, nullptr, nullptr, &sc1);
                    if (FAILED(hr)) {
                        sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
                        sd.Scaling = DXGI_SCALING_STRETCH;
                        hr = m_shared->factory2->CreateSwapChainForHwnd(
                            m_device.Get(), m_hwnd, &sd, nullptr, nullptr, &sc1);
                    }
                }
                if (SUCCEEDED(hr) && sc1) {
                    m_swapchain1 = sc1;
                    m_swapchain = sc1;
                    m_supports_dirty_present = false;
                }
            }
            if (!m_swapchain && m_shared->factory1) {
                DXGI_SWAP_CHAIN_DESC sd{};
                sd.BufferCount = 2;
                sd.BufferDesc.Width = width;
                sd.BufferDesc.Height = height;
                sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
                sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
                sd.OutputWindow = m_hwnd;
                sd.SampleDesc.Count = 1;
                sd.Windowed = TRUE;
                sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
                if (!check_hr(m_shared->factory1->CreateSwapChain(m_device.Get(), &sd, &m_swapchain),
                              "CreateSwapChain failed")) {
                    return false;
                }
            }
            if (!m_swapchain) return false;
            if (m_shared->factory1) {
                m_shared->factory1->MakeWindowAssociation(m_hwnd, DXGI_MWA_NO_ALT_ENTER);
            }
            m_sc_w = width;
            m_sc_h = height;
            return true;
        }
        if (m_sc_w != width || m_sc_h != height) {
            m_ctx->ClearState();
            m_ctx->Flush();
            if (!check_hr(m_swapchain->ResizeBuffers(0, width, height, DXGI_FORMAT_R8G8B8A8_UNORM, 0),
                          "SwapChain ResizeBuffers failed")) {
                return false;
            }
            m_sc_w = width;
            m_sc_h = height;
            m_pending_trim = true;
            m_full_copy_frames = 2u;
            m_has_prev_dirty_rect = false;
            m_presented_once = false;
        }
        return true;
    }

    bool init_pipelines(bool need_overlay) {
        if (m_shared && m_shared->shared_cs) {
            m_cs = m_shared->shared_cs;
            m_cs_fast = m_shared->shared_cs_fast;
            m_cs_solid = m_shared->shared_cs_solid;
        } else {
            const void* cs_ptr = nullptr;
            size_t cs_len = 0;
            const void* fast_ptr = nullptr;
            size_t fast_len = 0;
            const void* solid_ptr = nullptr;
            size_t solid_len = 0;
#if defined(KT_PRECOMPILED_DXBC)
            cs_ptr = ui_compute_cs50_dxbc; cs_len = sizeof(ui_compute_cs50_dxbc);
            fast_ptr = ui_compute_fast_cs50_dxbc; fast_len = sizeof(ui_compute_fast_cs50_dxbc);
            solid_ptr = ui_compute_solid_cs50_dxbc; solid_len = sizeof(ui_compute_solid_cs50_dxbc);
#else
            ComPtr<ID3DBlob> cs_blob, fast_blob, solid_blob, err_blob;
            if (!check_hr(dynamic_d3d_compile(shader_source, sizeof(shader_source) - 1, "ui_compute_d3d12.hlsl",
                                     nullptr, nullptr, "compose", "cs_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0,
                                     &cs_blob, &err_blob), "Compile D3D11 CS failed")) return false;
            cs_ptr = cs_blob->GetBufferPointer(); cs_len = cs_blob->GetBufferSize();
            if (SUCCEEDED(dynamic_d3d_compile(shader_source, sizeof(shader_source) - 1, "ui_compute_d3d12.hlsl",
                                     nullptr, nullptr, "compose_fast", "cs_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0,
                                     &fast_blob, &err_blob)) && fast_blob) {
                fast_ptr = fast_blob->GetBufferPointer(); fast_len = fast_blob->GetBufferSize();
            }
            if (SUCCEEDED(dynamic_d3d_compile(shader_source, sizeof(shader_source) - 1, "ui_compute_d3d12.hlsl",
                                     nullptr, nullptr, "compose_solid", "cs_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0,
                                     &solid_blob, &err_blob)) && solid_blob) {
                solid_ptr = solid_blob->GetBufferPointer(); solid_len = solid_blob->GetBufferSize();
            }
#endif
            if (!check_hr(m_device->CreateComputeShader(cs_ptr, cs_len, nullptr, &m_cs), "CreateComputeShader failed")) return false;
            if (fast_ptr && fast_len > 0) {
                (void)m_device->CreateComputeShader(fast_ptr, fast_len, nullptr, &m_cs_fast);
            }
            if (solid_ptr && solid_len > 0) {
                (void)m_device->CreateComputeShader(solid_ptr, solid_len, nullptr, &m_cs_solid);
            }
            if (m_shared) {
                m_shared->shared_cs = m_cs;
                m_shared->shared_cs_fast = m_cs_fast;
                m_shared->shared_cs_solid = m_cs_solid;
            }
        }

        auto make_cb = [&](UINT bytes, ComPtr<ID3D11Buffer>& out) {
            D3D11_BUFFER_DESC bd{};
            bd.ByteWidth = bytes;
            bd.Usage = D3D11_USAGE_DYNAMIC;
            bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
            bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
            return check_hr(m_device->CreateBuffer(&bd, nullptr, &out), "CreateBuffer CB failed");
        };
        if (!make_cb(96, m_frame_cb)) return false;

        D3D11_SAMPLER_DESC sd{};
        sd.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
        sd.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.MaxLOD = D3D11_FLOAT32_MAX;
        if (!check_hr(m_device->CreateSamplerState(&sd, &m_sampler), "CreateSamplerState failed")) return false;

        if (!need_overlay) return true;

        const void* vs_ptr = nullptr;
        size_t vs_len = 0;
        const void* ps_ptr = nullptr;
        size_t ps_len = 0;
#if defined(KT_PRECOMPILED_DXBC)
        vs_ptr = ui_overlay_vs_dxbc;   vs_len = sizeof(ui_overlay_vs_dxbc);
        ps_ptr = ui_overlay_ps_dxbc;   ps_len = sizeof(ui_overlay_ps_dxbc);
#else
        ComPtr<ID3DBlob> vs_blob, ps_blob, err_blob;
        if (!check_hr(dynamic_d3d_compile(overlay_blit_shader_source, sizeof(overlay_blit_shader_source) - 1,
                                 "ui_overlay_blit_d3d12.hlsl", nullptr, nullptr, "vs_overlay", "vs_5_0",
                                 D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &vs_blob, &err_blob), "Compile D3D11 VS failed")) return false;
        if (!check_hr(dynamic_d3d_compile(overlay_blit_shader_source, sizeof(overlay_blit_shader_source) - 1,
                                 "ui_overlay_blit_d3d12.hlsl", nullptr, nullptr, "ps_overlay", "ps_5_0",
                                 D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &ps_blob, &err_blob), "Compile D3D11 PS failed")) return false;
        vs_ptr = vs_blob->GetBufferPointer(); vs_len = vs_blob->GetBufferSize();
        ps_ptr = ps_blob->GetBufferPointer(); ps_len = ps_blob->GetBufferSize();
#endif
        if (!check_hr(m_device->CreateVertexShader(vs_ptr, vs_len, nullptr, &m_vs), "CreateVertexShader failed")) return false;
        if (!check_hr(m_device->CreatePixelShader(ps_ptr, ps_len, nullptr, &m_ps), "CreatePixelShader failed")) return false;
        if (!make_cb(16, m_overlay_cb)) return false;

        D3D11_BLEND_DESC blend{};
        auto& rt0 = blend.RenderTarget[0];
        rt0.BlendEnable = TRUE;
        rt0.SrcBlend = D3D11_BLEND_ONE;
        rt0.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
        rt0.BlendOp = D3D11_BLEND_OP_ADD;
        rt0.SrcBlendAlpha = D3D11_BLEND_ONE;
        rt0.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
        rt0.BlendOpAlpha = D3D11_BLEND_OP_ADD;
        rt0.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        if (!check_hr(m_device->CreateBlendState(&blend, &m_blend_state), "CreateBlendState failed")) return false;

        D3D11_RASTERIZER_DESC rs{};
        rs.FillMode = D3D11_FILL_SOLID;
        rs.CullMode = D3D11_CULL_NONE;
        rs.DepthClipEnable = TRUE;
        if (!check_hr(m_device->CreateRasterizerState(&rs, &m_raster_state), "CreateRasterizerState failed")) return false;

        D3D11_DEPTH_STENCIL_DESC ds{};
        ds.DepthEnable = FALSE;
        ds.StencilEnable = FALSE;
        return check_hr(m_device->CreateDepthStencilState(&ds, &m_depth_state), "CreateDepthStencilState failed");
    }

    bool create_rw_tex(uint32_t w, uint32_t h, ComPtr<ID3D11Texture2D>& tex,
                       ComPtr<ID3D11UnorderedAccessView>& uav, ComPtr<ID3D11ShaderResourceView>& srv) {
        tex.Reset(); uav.Reset(); srv.Reset();
        D3D11_TEXTURE2D_DESC td{};
        td.Width = w;
        td.Height = h;
        td.MipLevels = 1;
        td.ArraySize = 1;
        td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_UNORDERED_ACCESS | D3D11_BIND_SHADER_RESOURCE;
        if (!check_hr(m_device->CreateTexture2D(&td, nullptr, &tex), "CreateTexture2D RW failed")) return false;
        if (!check_hr(m_device->CreateUnorderedAccessView(tex.Get(), nullptr, &uav), "CreateUAV failed")) return false;
        return check_hr(m_device->CreateShaderResourceView(tex.Get(), nullptr, &srv), "CreateSRV failed");
    }

    bool ensure_output_textures(const Frame& frame) {
        const uint32_t cap_w = ((frame.width + 255u) / 256u) * 256u;
        const uint32_t cap_h = ((frame.height + 255u) / 256u) * 256u;
        const bool need_grow = !m_output || m_output_w < frame.width || m_output_h < frame.height;
        const bool need_shrink = m_output && (uint64_t(m_output_w) * m_output_h > uint64_t(cap_w) * cap_h * 2ull);
        if (need_grow || need_shrink) {
            if (!create_rw_tex(cap_w, cap_h, m_output, m_output_uav, m_output_srv)) return false;
            m_output_w = cap_w;
            m_output_h = cap_h;
            m_output_needs_clear = true;
            m_full_copy_frames = 2u;
            m_has_prev_dirty_rect = false;
            m_presented_once = false;
            reset_scroll_scratch();
            m_scene.Reset(); m_scene_uav.Reset(); m_scene_srv.Reset();
        }
        const uint32_t bw = std::max(1u, (frame.width + 3u) / 4u);
        const uint32_t bh = std::max(1u, (frame.height + 3u) / 4u);
        if (m_blur_a && (m_blur_w != bw || m_blur_h != bh)) {
            m_blur_a.Reset(); m_blur_a_uav.Reset(); m_blur_a_srv.Reset();
            m_blur_b.Reset(); m_blur_b_uav.Reset(); m_blur_b_srv.Reset();
            m_blur_w = m_blur_h = 0;
        }
        return true;
    }

    bool upload_structured(StructuredBuf& sb, size_t stride, std::span<const std::byte> data) {
        const size_t needed = std::max(stride, data.size());
        if (!sb.buffer || sb.capacity_bytes < needed) {
            // D3D11 强制要求 StructuredBuffer 的 ByteWidth 必须严格是 StructureByteStride 的整数倍
            const size_t elem_count = std::max<size_t>(64u, (needed + stride - 1u) / stride);
            const size_t alloc = elem_count * stride;
            sb.buffer.Reset();
            sb.srv.Reset();
            D3D11_BUFFER_DESC bd{};
            bd.ByteWidth = static_cast<UINT>(alloc);
            bd.Usage = D3D11_USAGE_DYNAMIC;
            bd.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
            bd.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
            bd.StructureByteStride = static_cast<UINT>(stride);
            if (!check_hr(m_device->CreateBuffer(&bd, nullptr, &sb.buffer), "Create StructuredBuffer failed")) return false;
            D3D11_SHADER_RESOURCE_VIEW_DESC sd{};
            sd.Format = DXGI_FORMAT_UNKNOWN;
            sd.ViewDimension = D3D11_SRV_DIMENSION_BUFFEREX;
            sd.BufferEx.NumElements = static_cast<UINT>(alloc / stride);
            if (!check_hr(m_device->CreateShaderResourceView(sb.buffer.Get(), &sd, &sb.srv), "Create Structured SRV failed")) return false;
            sb.capacity_bytes = alloc;
        }
        if (!data.empty()) {
            D3D11_MAPPED_SUBRESOURCE mapped{};
            if (!check_hr(m_ctx->Map(sb.buffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped), "Map StructuredBuffer failed")) return false;
            std::memcpy(mapped.pData, data.data(), data.size());
            m_ctx->Unmap(sb.buffer.Get(), 0);
        }
        return true;
    }

    bool update_frame_cb(const std::array<uint32_t, 24>& params) {
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(m_ctx->Map(m_frame_cb.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return false;
        std::memcpy(mapped.pData, params.data(), sizeof(params));
        m_ctx->Unmap(m_frame_cb.Get(), 0);
        return true;
    }

    bool compose(const Frame& frame) {
        // 1D 波形高度缓冲：仅在内容签名变化时上传，滚动帧零数据上传
        if (frame.waveform_hash != m_waveform_hash || !m_waveform_buf.srv) {
            std::span<const std::byte> wf_bytes(
                reinterpret_cast<const std::byte*>(frame.waveform_data.data()),
                frame.waveform_data.size() * sizeof(float));
            if (!upload_structured(m_waveform_buf, sizeof(float), wf_bytes)) return false;
            m_waveform_hash = frame.waveform_hash;
        }
        const bool recreate_atlas = !m_atlas || m_atlas_w != frame.atlas_width || m_atlas_h != frame.atlas_height;
        if (recreate_atlas) {
            m_atlas.Reset(); m_atlas_srv.Reset();
            D3D11_TEXTURE2D_DESC td{};
            td.Width = frame.atlas_width;
            td.Height = frame.atlas_height;
            td.MipLevels = 1;
            td.ArraySize = 1;
            td.Format = DXGI_FORMAT_R8_UNORM;
            td.SampleDesc.Count = 1;
            td.Usage = D3D11_USAGE_DEFAULT;
            td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            if (!check_hr(m_device->CreateTexture2D(&td, nullptr, &m_atlas), "Create atlas failed")) return false;
            if (!check_hr(m_device->CreateShaderResourceView(m_atlas.Get(), nullptr, &m_atlas_srv), "Create atlas SRV failed")) return false;
            m_atlas_w = frame.atlas_width;
            m_atlas_h = frame.atlas_height;
        }

        using DirtyRect = std::remove_cvref_t<decltype(frame.atlas_updates)>::value_type;
        std::vector<DirtyRect> full_rect;
        std::span<const DirtyRect> rects = frame.atlas_updates;
        if (recreate_atlas && frame.atlas_width > 0 && frame.atlas_height > 0 && !frame.atlas.empty()) {
            full_rect.push_back(DirtyRect{0, 0, frame.atlas_width, frame.atlas_height});
            rects = full_rect;
        }
        for (const auto& r : rects) {
            if (r.w == 0 || r.h == 0) continue;
            D3D11_BOX box{r.x, r.y, 0u, r.x + r.w, r.y + r.h, 1u};
            m_ctx->UpdateSubresource(m_atlas.Get(), 0, &box,
                                     frame.atlas.data() + size_t(r.y) * frame.atlas_width + r.x,
                                     frame.atlas_width, 0);
        }

        const bool has_color = (frame.color_atlas_width > 0 && frame.color_atlas_height > 0 && !frame.color_atlas.empty());
        if (has_color) {
            const uint32_t cw = frame.color_atlas_width;
            const uint32_t ch = frame.color_atlas_height;
            const bool recreate_color = !m_color_atlas || m_color_atlas_w != cw || m_color_atlas_h != ch;
            if (recreate_color) {
                m_color_atlas.Reset(); m_color_atlas_srv.Reset();
                D3D11_TEXTURE2D_DESC td{};
                td.Width = cw;
                td.Height = ch;
                td.MipLevels = 1;
                td.ArraySize = 1;
                td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
                td.SampleDesc.Count = 1;
                td.Usage = D3D11_USAGE_DEFAULT;
                td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
                if (!check_hr(m_device->CreateTexture2D(&td, nullptr, &m_color_atlas), "Create color atlas failed")) return false;
                if (!check_hr(m_device->CreateShaderResourceView(m_color_atlas.Get(), nullptr, &m_color_atlas_srv), "Create color atlas SRV failed")) return false;
                m_color_atlas_w = cw;
                m_color_atlas_h = ch;
            }
            std::vector<DirtyRect> full_c;
            std::span<const DirtyRect> crects = frame.color_atlas_updates;
            if (recreate_color) {
                full_c.push_back(DirtyRect{0, 0, cw, ch});
                crects = full_c;
            }
            for (const auto& r : crects) {
                if (r.w == 0 || r.h == 0) continue;
                D3D11_BOX box{r.x, r.y, 0u, r.x + r.w, r.y + r.h, 1u};
                m_ctx->UpdateSubresource(m_color_atlas.Get(), 0, &box,
                                         frame.color_atlas.data() + (size_t(r.y) * cw + r.x) * 4u,
                                         cw * 4u, 0);
            }
        }

        bool clips_changed = !m_clip_buf.buffer ||
                             m_last_clips_cache.size() != frame.clips.size() ||
                             (!frame.clips.empty() &&
                              std::memcmp(m_last_clips_cache.data(), frame.clips.data(),
                                          frame.clips.size() * sizeof(core::ClipRect)) != 0);

        uint32_t backdrop_split = 0xFFFFFFFFu;
        uint32_t heavy_reason = 0u;
        const uint32_t prim_count = static_cast<uint32_t>(frame.primitives.size());
        m_prim_tiers.resize(prim_count);
        for (uint32_t i = 0; i < prim_count; ++i) {
            const auto& p = frame.primitives[i];
            const uint16_t fl = p.flags;
            uint8_t tier = 0u;
            if ((fl & static_cast<uint16_t>(core::PrimitiveFlags::IsBackdropFilter)) != 0) {
                if (backdrop_split == 0xFFFFFFFFu) backdrop_split = i;
                tier = 2u;
                heavy_reason |= 0x40u;
            } else if ((fl & (0x0002u | 0x0400u | 0x1000u | 0x2000u)) != 0u) {
                tier = 2u;
                heavy_reason |= (fl & (0x0002u | 0x0400u | 0x1000u | 0x2000u));
            } else if ((fl & 0xC000u) == 0xC000u) {
                tier = 2u;
                heavy_reason |= 0xC000u;
            } else if ((fl & 0xF672u) == 0u && p.shadow_blur > 0.0f) {
                tier = 2u;
                heavy_reason |= 0x10000u;
            } else if ((fl & (0x0010u | 0x0020u | 0x0200u | 0x4000u | 0x8000u)) != 0u) {
                tier = 1u;
            }
            m_prim_tiers[i] = tier;
        }

        const bool use_tiered = (backdrop_split == 0xFFFFFFFFu) && m_cs_solid && m_cs_fast;
        uint32_t tier_counts[3]{0u, 0u, 0u};
        std::span<const Tile> upload_tiles = frame.tiles;
        if (use_tiered) {
            const uint32_t tc = static_cast<uint32_t>(frame.tiles.size());
            const uint32_t idx_size = static_cast<uint32_t>(frame.indices.size());
            m_tile_tiers.resize(tc);
            for (uint32_t ti = 0; ti < tc; ++ti) {
                const auto& t = frame.tiles[ti];
                uint8_t max_t = 0u;
                const uint32_t end = std::min(idx_size, t.offset + t.count);
                for (uint32_t k = t.offset; k < end; ++k) {
                    const uint32_t pid = frame.indices[k];
                    if (pid < prim_count) {
                        const uint8_t pt = m_prim_tiers[pid];
                        if (pt > max_t) {
                            max_t = pt;
                            if (max_t == 2u) break;
                        }
                    }
                }
                m_tile_tiers[ti] = max_t;
                tier_counts[max_t]++;
            }
            m_sorted_tiles.resize(tc);
            uint32_t write_pos[3] = { 0u, tier_counts[0], tier_counts[0] + tier_counts[1] };
            for (uint32_t ti = 0; ti < tc; ++ti) {
                const uint8_t t = m_tile_tiers[ti];
                m_sorted_tiles[write_pos[t]++] = frame.tiles[ti];
            }
            upload_tiles = m_sorted_tiles;
        } else {
            tier_counts[2] = static_cast<uint32_t>(frame.tiles.size());
        }
        m_last_tier_counts[0] = tier_counts[0];
        m_last_tier_counts[1] = tier_counts[1];
        m_last_tier_counts[2] = tier_counts[2];
        m_last_used_fast = (tier_counts[2] == 0u);
        m_last_heavy_reason = heavy_reason;

        if (!upload_structured(m_prim_buf, sizeof(core::UiPrimitive), std::as_bytes(frame.primitives)) ||
            !upload_structured(m_idx_buf, sizeof(uint32_t), std::as_bytes(frame.indices)) ||
            !upload_structured(m_tile_buf, sizeof(Tile), std::as_bytes(upload_tiles)) ||
            (clips_changed && !upload_structured(m_clip_buf, sizeof(core::ClipRect), std::as_bytes(frame.clips)))) {
            return false;
        }
        if (clips_changed) {
            m_last_clips_cache.assign(frame.clips.begin(), frame.clips.end());
        }

        const auto count = static_cast<uint32_t>(frame.tiles.size());
        const auto groups_x = std::min(count, 1024u);
        const auto groups_y = (count + groups_x - 1u) / groups_x;

        std::array<uint32_t, 24> parameters{};
        parameters[0] = frame.width;
        parameters[1] = frame.height;
        parameters[2] = count;
        parameters[3] = groups_x;
        parameters[4] = static_cast<uint32_t>(frame.clips.size());
        parameters[5] = frame.mica_enabled ? 1u : 0u;
        parameters[6] = frame.render_flags;
        for (size_t i = 0; i < 16; ++i) parameters[8 + i] = frame.mica_grid[i];

        ID3D11SamplerState* smp = m_sampler.Get();
        m_ctx->CSSetSamplers(0, 1, &smp);
        ID3D11Buffer* cb = m_frame_cb.Get();
        m_ctx->CSSetConstantBuffers(0, 1, &cb);

        ID3D11ShaderResourceView* ca_srv = m_color_atlas_srv ? m_color_atlas_srv.Get() : m_atlas_srv.Get();

        auto bind_cs_resources = [&](ID3D11UnorderedAccessView* uav,
                                     ID3D11ShaderResourceView* t6,
                                     ID3D11ShaderResourceView* t7) {
            ID3D11UnorderedAccessView* null_uav = nullptr;
            m_ctx->CSSetUnorderedAccessViews(0, 1, &null_uav, nullptr);
            ID3D11ShaderResourceView* srvs[9] = {
                m_prim_buf.srv.Get(), m_idx_buf.srv.Get(), m_tile_buf.srv.Get(), m_clip_buf.srv.Get(),
                m_atlas_srv.Get(), ca_srv, t6 ? t6 : m_atlas_srv.Get(), t7 ? t7 : m_atlas_srv.Get(),
                m_waveform_buf.srv.Get()
            };
            m_ctx->CSSetShaderResources(0, 9, srvs);
            m_ctx->CSSetUnorderedAccessViews(0, 1, &uav, nullptr);
        };

        if (backdrop_split == 0xFFFFFFFFu) {
            if (m_scene || m_blur_a || m_blur_b) {
                if (++m_blur_idle_frames >= 120u) {
                    m_scene.Reset(); m_scene_uav.Reset(); m_scene_srv.Reset();
                    m_blur_a.Reset(); m_blur_a_uav.Reset(); m_blur_a_srv.Reset();
                    m_blur_b.Reset(); m_blur_b_uav.Reset(); m_blur_b_srv.Reset();
                    m_blur_idle_frames = 0u;
                    m_pending_trim = true;
                }
            }
            bind_cs_resources(m_rows.offset ? m_scroll_uav.Get() : m_output_uav.Get(), nullptr, nullptr);
            if (use_tiered) {
                auto dispatch_tier = [&](ID3D11ComputeShader* cs, uint32_t base, uint32_t cnt) {
                    if (cnt == 0u || !cs) return;
                    const uint32_t gx = std::min(cnt, 1024u);
                    const uint32_t gy = (cnt + gx - 1u) / gx;
                    parameters[2] = cnt;
                    parameters[3] = gx;
                    parameters[7] = base;
                    update_frame_cb(parameters);
                    m_ctx->CSSetShader(cs, nullptr, 0);
                    m_ctx->Dispatch(gx, gy, 1);
                };
                dispatch_tier(m_cs_solid.Get(), 0u, tier_counts[0]);
                dispatch_tier(m_cs_fast.Get(), tier_counts[0], tier_counts[1]);
                dispatch_tier(m_cs.Get(), tier_counts[0] + tier_counts[1], tier_counts[2]);
            } else {
                parameters[7] = 0u;
                update_frame_cb(parameters);
                m_ctx->CSSetShader(m_cs.Get(), nullptr, 0);
                m_ctx->Dispatch(groups_x, groups_y, 1);
            }
            if (m_rows.offset) {
                // 复用本帧所有分级排序后的瓦片。常规合成不需要为滚动增加每像素分支。
                const std::array<uint32_t, 24> scroll_params{
                    frame.width, frame.height, count, groups_x,
                    m_rows.left, m_rows.top, m_rows.right, m_rows.bottom, m_rows.offset
                };
                if (!update_frame_cb(scroll_params)) return false;
                m_ctx->CSSetConstantBuffers(1, 1, &cb);
                bind_cs_resources(m_output_uav.Get(), m_scroll_srv.Get(), nullptr);
                m_ctx->CSSetShader(m_shared->scroll_cs.Get(), nullptr, 0);
                m_ctx->Dispatch(groups_x, groups_y, 1);
            }
        } else {
            m_ctx->CSSetShader(m_cs.Get(), nullptr, 0);
            m_blur_idle_frames = 0u;
            if (!m_scene && !create_rw_tex(m_output_w, m_output_h, m_scene, m_scene_uav, m_scene_srv)) return false;
            const uint32_t bw = std::max(1u, (frame.width + 3u) / 4u);
            const uint32_t bh = std::max(1u, (frame.height + 3u) / 4u);
            if (!m_blur_a) {
                if (!create_rw_tex(bw, bh, m_blur_a, m_blur_a_uav, m_blur_a_srv)) return false;
                if (!create_rw_tex(bw, bh, m_blur_b, m_blur_b_uav, m_blur_b_srv)) return false;
                m_blur_w = bw;
                m_blur_h = bh;
            }

            parameters[7] = (1u << 28) | (backdrop_split & 0x0FFFFFFFu);
            update_frame_cb(parameters);
            bind_cs_resources(m_scene_uav.Get(), nullptr, nullptr);
            m_ctx->Dispatch(groups_x, groups_y, 1);

            const uint32_t bgx = (bw + 15u) / 16u;
            const uint32_t bgy = (bh + 15u) / 16u;
            auto run_blur = [&](uint32_t mode, uint32_t is_scene_src, ID3D11ShaderResourceView* src, ID3D11UnorderedAccessView* dst) {
                parameters[7] = (mode << 28) | is_scene_src;
                update_frame_cb(parameters);
                bind_cs_resources(dst, src, src);
                m_ctx->Dispatch(bgx, bgy, 1);
            };
            run_blur(3u, 1u, m_scene_srv.Get(), m_blur_a_uav.Get());
            run_blur(4u, 0u, m_blur_a_srv.Get(), m_blur_b_uav.Get());
            run_blur(3u, 0u, m_blur_b_srv.Get(), m_blur_a_uav.Get());
            run_blur(4u, 0u, m_blur_a_srv.Get(), m_blur_b_uav.Get());

            parameters[7] = (2u << 28) | (backdrop_split & 0x0FFFFFFFu);
            update_frame_cb(parameters);
            bind_cs_resources(m_output_uav.Get(), m_scene_srv.Get(), m_blur_b_srv.Get());
            m_ctx->Dispatch(groups_x, groups_y, 1);
        }

        // 解绑 CS UAV，防止后续 PS 绑定 m_output_srv 触发资源读写冲突被 D3D11 自动置空
        ID3D11UnorderedAccessView* null_uav = nullptr;
        m_ctx->CSSetUnorderedAccessViews(0, 1, &null_uav, nullptr);
        ID3D11ShaderResourceView* null_srvs[9]{};
        m_ctx->CSSetShaderResources(0, 9, null_srvs);
        return true;
    }

    static bool rtv_needs_srgb_to_linear(ID3D11RenderTargetView* rtv) noexcept {
        D3D11_RENDER_TARGET_VIEW_DESC desc{};
        rtv->GetDesc(&desc);
        switch (desc.Format) {
            case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
            case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
            case DXGI_FORMAT_R16G16B16A16_FLOAT:
                return true;
            default:
                return false;
        }
    }

    void overlay_blit(uint32_t width, uint32_t height, ID3D11RenderTargetView* target_rtv) {
        const uint32_t consts[4] = { rtv_needs_srgb_to_linear(target_rtv) ? 1u : 0u, 0u, 0u, 0u };
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (SUCCEEDED(m_ctx->Map(m_overlay_cb.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
            std::memcpy(mapped.pData, consts, sizeof(consts));
            m_ctx->Unmap(m_overlay_cb.Get(), 0);
        }

        D3D11_VIEWPORT vp{0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height), 0.0f, 1.0f};
        m_ctx->RSSetViewports(1, &vp);
        m_ctx->RSSetState(m_raster_state.Get());
        const FLOAT bf[4] = {0, 0, 0, 0};
        m_ctx->OMSetBlendState(m_blend_state.Get(), bf, 0xFFFFFFFFu);
        m_ctx->OMSetDepthStencilState(m_depth_state.Get(), 0);
        m_ctx->OMSetRenderTargets(1, &target_rtv, nullptr);

        m_ctx->IASetInputLayout(nullptr);
        m_ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        m_ctx->VSSetShader(m_vs.Get(), nullptr, 0);
        m_ctx->PSSetShader(m_ps.Get(), nullptr, 0);
        ID3D11ShaderResourceView* srv = m_output_srv.Get();
        m_ctx->PSSetShaderResources(0, 1, &srv);
        ID3D11Buffer* cb = m_overlay_cb.Get();
        m_ctx->PSSetConstantBuffers(0, 1, &cb);

        m_ctx->Draw(3, 0);
    }

    HWND m_hwnd{nullptr};
    bool m_external{true};
    bool m_transparent_swapchain{false};
    std::shared_ptr<SharedD3D11Device> m_shared;
    ComPtr<IDXGISwapChain> m_swapchain;
    ComPtr<IDXGISwapChain1> m_swapchain1;
    ComPtr<IDCompositionDevice> m_dcomp_device;
    ComPtr<IDCompositionTarget> m_dcomp_target;
    ComPtr<IDCompositionVisual> m_dcomp_visual;
    uint32_t m_sc_w{0}, m_sc_h{0};
    bool m_trimmed_after_init{false};
    bool m_pending_trim{false};
    bool m_supports_dirty_present{false};
    bool m_has_prev_dirty_rect{false};
    bool m_presented_once{false};
    uint32_t m_full_copy_frames{2};
    RECT m_prev_dirty_rect{};
    uint32_t m_frames_since_init{0};

    ComPtr<ID3D11Device> m_device;
    ComPtr<ID3D11DeviceContext> m_ctx;
    ComPtr<ID3D11ComputeShader> m_cs;
    ComPtr<ID3D11ComputeShader> m_cs_fast;
    ComPtr<ID3D11ComputeShader> m_cs_solid;
    ComPtr<ID3D11VertexShader> m_vs;
    ComPtr<ID3D11PixelShader> m_ps;
    ComPtr<ID3D11Buffer> m_frame_cb, m_overlay_cb;
    ComPtr<ID3D11SamplerState> m_sampler;
    ComPtr<ID3D11BlendState> m_blend_state;
    ComPtr<ID3D11RasterizerState> m_raster_state;
    ComPtr<ID3D11DepthStencilState> m_depth_state;

    StructuredBuf m_prim_buf, m_idx_buf, m_tile_buf, m_clip_buf, m_waveform_buf;
    uint64_t m_waveform_hash{0};
    std::vector<core::ClipRect> m_last_clips_cache;
    ComPtr<ID3D11Texture2D> m_atlas, m_color_atlas, m_output, m_scene, m_blur_a, m_blur_b;
    ComPtr<ID3D11ShaderResourceView> m_atlas_srv, m_color_atlas_srv, m_output_srv, m_scene_srv, m_blur_a_srv, m_blur_b_srv;
    ComPtr<ID3D11UnorderedAccessView> m_output_uav, m_scene_uav, m_blur_a_uav, m_blur_b_uav;
    uint32_t m_atlas_w{0}, m_atlas_h{0};
    uint32_t m_color_atlas_w{0}, m_color_atlas_h{0};
    uint32_t m_output_w{0}, m_output_h{0};
    ComPtr<ID3D11Texture2D> m_scroll_scratch;
    ScrollRows m_rows;
    ComPtr<ID3D11UnorderedAccessView> m_scroll_uav;
    ComPtr<ID3D11ShaderResourceView> m_scroll_srv;
    uint32_t m_blur_w{0}, m_blur_h{0};
    uint32_t m_blur_idle_frames{0};
    std::vector<CachedRtv> m_rtv_cache;
    struct GpuProfSlot {
        ComPtr<ID3D11Query> q_disjoint;
        ComPtr<ID3D11Query> q_start;
        ComPtr<ID3D11Query> q_after_compose;
        ComPtr<ID3D11Query> q_end;
        uint32_t width{0}, height{0}, tiles{0}, prims{0}, indices{0}, clips{0};
        uint32_t tier_counts[3]{0, 0, 0};
        uint32_t heavy_reason{0};
        bool used_fast{false};
        bool in_flight{false};
    };

    static bool gpu_profile_enabled() noexcept {
        static const bool s_enabled = []() {
            char buf[8]{};
            DWORD n = GetEnvironmentVariableA("KT_GPU_PROFILE", buf, sizeof(buf));
            return n > 0 && buf[0] != '0';
        }();
        return s_enabled;
    }

    GpuProfSlot* begin_gpu_profile_slot(const Frame& frame) {
        for (auto& s : m_prof_slots) {
            if (!s.in_flight) {
                if (!s.q_disjoint) {
                    D3D11_QUERY_DESC dq{};
                    dq.Query = D3D11_QUERY_TIMESTAMP_DISJOINT;
                    m_device->CreateQuery(&dq, &s.q_disjoint);
                    D3D11_QUERY_DESC tq{};
                    tq.Query = D3D11_QUERY_TIMESTAMP;
                    m_device->CreateQuery(&tq, &s.q_start);
                    m_device->CreateQuery(&tq, &s.q_after_compose);
                    m_device->CreateQuery(&tq, &s.q_end);
                }
                if (!s.q_disjoint || !s.q_start || !s.q_after_compose || !s.q_end) return nullptr;
                s.width = frame.width;
                s.height = frame.height;
                s.tiles = static_cast<uint32_t>(frame.tiles.size());
                s.prims = static_cast<uint32_t>(frame.primitives.size());
                s.indices = static_cast<uint32_t>(frame.indices.size());
                s.clips = static_cast<uint32_t>(frame.clips.size());
                s.used_fast = false;
                s.heavy_reason = 0u;
                m_ctx->Begin(s.q_disjoint.Get());
                m_ctx->End(s.q_start.Get());
                return &s;
            }
        }
        return nullptr;
    }

    void end_gpu_profile_slot_abort(GpuProfSlot& s) {
        if (s.q_disjoint) m_ctx->End(s.q_disjoint.Get());
        s.in_flight = false;
    }

    void end_gpu_profile_slot(GpuProfSlot& s) {
        s.used_fast = m_last_used_fast;
        s.heavy_reason = m_last_heavy_reason;
        s.tier_counts[0] = m_last_tier_counts[0];
        s.tier_counts[1] = m_last_tier_counts[1];
        s.tier_counts[2] = m_last_tier_counts[2];
        m_ctx->End(s.q_end.Get());
        m_ctx->End(s.q_disjoint.Get());
        s.in_flight = true;
    }

    void poll_gpu_profile_queries() {
        const auto read_query = [this](ID3D11Query* query, auto& value) {
            return m_ctx->GetData(query, &value, sizeof(value), D3D11_ASYNC_GETDATA_DONOTFLUSH);
        };
        for (auto& s : m_prof_slots) {
            if (!s.in_flight || !s.q_disjoint) continue;
            D3D11_QUERY_DATA_TIMESTAMP_DISJOINT dj{};
            HRESULT hr = read_query(s.q_disjoint.Get(), dj);
            if (hr == S_FALSE) continue;
            if (hr != S_OK || dj.Disjoint || dj.Frequency == 0) {
                s.in_flight = false;
                continue;
            }
            // 频率可能先于时间戳就绪。先查末尾，未完成的槽留到下一帧，避免丢样或阻塞。
            UINT64 t0 = 0, t1 = 0, t2 = 0;
            hr = read_query(s.q_end.Get(), t2);
            if (hr == S_OK) hr = read_query(s.q_after_compose.Get(), t1);
            if (hr == S_OK) hr = read_query(s.q_start.Get(), t0);
            if (hr == S_FALSE) continue;
            if (hr == S_OK && t0 <= t1 && t1 <= t2) {
                const double inv_ms = 1000.0 / static_cast<double>(dj.Frequency);
                const double comp_ms = static_cast<double>(t1 - t0) * inv_ms;
                const double copy_ms = static_cast<double>(t2 - t1) * inv_ms;
                const double tot_ms = static_cast<double>(t2 - t0) * inv_ms;
                const double avg_p = (s.tiles > 0) ? (static_cast<double>(s.indices) / static_cast<double>(s.tiles)) : 0.0;
                std::fprintf(stderr,
                    "[KT_GPU] %ux%u tiles=%u(t0=%u/t1=%u/t2=%u) prims=%u idx=%u (avg=%.1f/tile) clips=%u heavy=0x%X compose=%.3fms copy=%.3fms total=%.3fms\n",
                    s.width, s.height, s.tiles, s.tier_counts[0], s.tier_counts[1], s.tier_counts[2],
                    s.prims, s.indices, avg_p, s.clips,
                    s.heavy_reason, comp_ms, copy_ms, tot_ms);
            }
            s.in_flight = false;
        }
    }

    std::vector<uint8_t> m_prim_tiers;
    std::vector<uint8_t> m_tile_tiers;
    std::vector<Tile> m_sorted_tiles;
    std::array<GpuProfSlot, 6> m_prof_slots;
    uint32_t m_last_tier_counts[3]{0, 0, 0};
    bool m_last_used_fast{false};
    uint32_t m_last_heavy_reason{0};
    bool m_output_needs_clear{true};
    bool m_ready{false};
};

} // namespace

std::unique_ptr<Backend> create_external_d3d11(const ExternalD3D11Target& target) {
    if (!target.device) return nullptr;
    auto backend = std::make_unique<D3D11Backend>(target);
    return backend->ready() ? std::move(backend) : nullptr;
}

#if defined(KERNETILE_D3D11)
void prewarm(void* window, bool prefer_warp) {
    if (!window) return;
    const auto& st = d3d11_prewarm_state();
    {
        std::lock_guard<std::mutex> lock(st->mutex);
        if (st->started) return;
        st->started = true;
        st->prefer_warp = prefer_warp;
    }
    std::thread([st, window, prefer_warp]() {
        auto dev = acquire_shared_d3d11_device(prefer_warp, window);
        if (dev) {
            ensure_shared_compute_shader(*dev);
        }
        {
            std::lock_guard<std::mutex> lock(st->mutex);
            st->device = std::move(dev);
            st->finished = true;
        }
        st->cv.notify_all();
    }).detach();
}

std::unique_ptr<Backend> create(void* window, void*, bool prefer_warp, bool transparent_swapchain) {
    if (!window) return nullptr;
    auto backend = std::make_unique<D3D11Backend>(window, prefer_warp, transparent_swapchain);
    return backend->ready() ? std::move(backend) : nullptr;
}

std::unique_ptr<Backend> create_external_d3d12(const ExternalD3D12Target&) { return nullptr; }
std::unique_ptr<Backend> create_external_d3d9(const ExternalD3D9Target&) { return nullptr; }
#endif

} // namespace kernetile::compute
