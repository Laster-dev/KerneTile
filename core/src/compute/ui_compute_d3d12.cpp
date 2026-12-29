#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "ui_compute.hpp"
#include "kernetile/renderer.hpp"
#if defined(KT_PRECOMPILED_DXBC)
#include "ui_compute_dxbc.hpp"
#include "ui_overlay_vs_dxbc.hpp"
#include "ui_overlay_ps_dxbc.hpp"
#else
#include "ui_compute_shader.hpp"
#include "ui_overlay_blit_shader.hpp"
#include "d3d_dynamic_compiler.hpp"
#endif
#include "d3d12_buffer.hpp"
#include "d3d12_command_recorder.hpp"
#include "d3d12_device.hpp"

#include <algorithm>
#include <array>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>
#include <thread>

namespace kernetile::compute {
namespace {
using namespace hal;
using namespace hal::d3d12;

std::shared_ptr<ComputePipeline> acquire_shared_compute_pipeline(D3D12Device& device) {
    static std::mutex s_pso_mutex;
    static std::weak_ptr<ComputePipeline> s_pso_cache;
    static ID3D12Device* s_pso_device = nullptr;

    std::lock_guard<std::mutex> lock(s_pso_mutex);
    if (s_pso_device == device.get_native_device()) {
        if (auto existing = s_pso_cache.lock()) {
            return existing;
        }
    }

    std::unique_ptr<ComputePipeline> raw;
#if defined(KT_PRECOMPILED_DXBC)
    raw = device.create_compute_pipeline({ui_compute_dxbc, sizeof(ui_compute_dxbc)});
#else
    ComPtr<ID3DBlob> binary, errors;
    const auto status = dynamic_d3d_compile(shader_source, sizeof(shader_source) - 1, "ui_compute_d3d12.hlsl",
        nullptr, nullptr, "compose", "cs_5_1", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &binary, &errors);
    if (FAILED(status) && errors) {
        KT_LOG_ERR("D3D12 Shader: %s", static_cast<const char*>(errors->GetBufferPointer()));
    }
    if (!throw_if_failed(status, "Compile UI tile shader") || !binary) {
        return nullptr;
    }
    raw = device.create_compute_pipeline(
        {static_cast<const uint8_t*>(binary->GetBufferPointer()), binary->GetBufferSize()});
#endif
    if (!raw) return nullptr;
    std::shared_ptr<ComputePipeline> shared(std::move(raw));
    s_pso_device = device.get_native_device();
    s_pso_cache = shared;
    return shared;
}

// 纯内存后台 GPU 预热槽：在窗口创建时与 UI 树构建 / DirectWrite 首帧排版完全并行
struct PrewarmState {
    std::mutex mutex;
    std::condition_variable cv;
    bool started{false};
    bool finished{false};
    bool prefer_warp{false};
    std::shared_ptr<D3D12Device> device;
    std::shared_ptr<ComputePipeline> pipeline;
};

const std::shared_ptr<PrewarmState>& prewarm_state() {
    static auto s_state = std::make_shared<PrewarmState>();
    return s_state;
}

std::shared_ptr<D3D12Device> take_prewarmed_device(bool prefer_warp, void* window) {
    const auto& st = prewarm_state();
    std::unique_lock<std::mutex> lock(st->mutex);
    if (st->started && st->prefer_warp == prefer_warp) {
        st->cv.wait(lock, [&]() { return st->finished; });
        if (st->device && st->device->is_valid()) {
            auto dev = std::move(st->device);
            // pipeline 仍由调用方通过 acquire_shared_compute_pipeline 零开销命中 s_pso_cache，
            // 保持引用直到本次返回后再释放预热槽
            return dev;
        }
    }
    lock.unlock();
    return D3D12Device::acquire_shared(prefer_warp, prefer_warp, false, window);
}

void release_prewarm_pipeline_hold() {
    const auto& st = prewarm_state();
    std::lock_guard<std::mutex> lock(st->mutex);
    if (st->finished) {
        st->device.reset();
        st->pipeline.reset();
    }
}

class D3D12Backend final : public Backend {
public:
    static constexpr size_t kMaxFramesInFlight = 4;

    explicit D3D12Backend(void* window, bool prefer_warp, bool transparent_swapchain = false)
        : m_window(window),
          m_device(take_prewarmed_device(prefer_warp, window)),
          m_slot_count(2),
          m_external(false),
          m_transparent_swapchain(transparent_swapchain) {
        init_common(true);
        release_prewarm_pipeline_hold();
    }

    explicit D3D12Backend(const ExternalD3D12Target& target)
        : m_window(nullptr),
          m_slot_count(std::clamp<size_t>(target.frame_count, 2u, kMaxFramesInFlight)),
          m_external(true),
          m_external_rtv_format(target.rtv_format ? static_cast<DXGI_FORMAT>(target.rtv_format) : DXGI_FORMAT_R8G8B8A8_UNORM) {
        if (!target.device) {
            m_failed = true;
            return;
        }
        m_device = std::make_shared<D3D12Device>(
            static_cast<ID3D12Device*>(target.device),
            static_cast<ID3D12CommandQueue*>(target.command_queue));
        if (!init_common(target.command_queue != nullptr)) {
            m_failed = true;
            return;
        }
        if (!init_overlay_pipeline()) {
            m_failed = true;
            return;
        }
    }

    ~D3D12Backend() override {
        if (m_device && m_device->is_valid() && m_device->get_native_queue()) {
            wait_all_frames();
        }
    }

    bool ready() const noexcept override {
        if (m_failed || !m_device || !m_device->is_valid() || !m_pipeline || !m_srv_uav_heap) return false;
        if (m_external) {
            return m_overlay_root_sig != nullptr && m_overlay_pso != nullptr;
        }
        return true;
    }

    bool submit(const Frame& frame) override {
        if (m_external || !ready() || frame.width == 0 || frame.height == 0) return false;
        auto& slot = m_slots[m_frame_slot];
        if (!slot.allocator) return false;
        // 仅等待当前帧槽对应的 GPU Fence 完成，实现 2 帧并发流水线而非每帧全队列 wait_idle
        m_device->wait_fence(slot.fence_value);
        slot.retired_textures.clear();
        // 上一轮全量/大图集上传已完成，及时释放大型 Upload Staging 缓冲区，避免每窗口常驻数 MB 映射堆
        if (slot.atlas_upload && slot.atlas_upload->get_size_bytes() > 65536) {
            slot.atlas_upload.reset();
        }
        if (slot.color_atlas_upload && slot.color_atlas_upload->get_size_bytes() > 65536) {
            slot.color_atlas_upload.reset();
        }
        if (FAILED(slot.allocator->Reset())) {
            return false;
        }
        resize(frame);
        if (!m_swapchain || !m_output || !m_output->get_native_resource()) {
            return false;
        }
        auto* back_ptr = static_cast<D3D12Swapchain&>(*m_swapchain).get_current_back_buffer();
        if (!back_ptr || !back_ptr->get_native_resource()) {
            return false;
        }
        // 每帧槽复用同一个 ID3D12GraphicsCommandList，并隔离着色器可见描述符槽位，彻底杜绝并发帧写覆盖与句柄耗尽
        if (!slot.recorder) {
            slot.recorder = m_device->create_command_recorder(slot.allocator.Get(), m_srv_uav_heap.Get());
            if (!slot.recorder || !static_cast<D3D12CommandRecorder&>(*slot.recorder).is_valid()) {
                slot.recorder.reset();
                return false;
            }
        } else {
            if (!static_cast<D3D12CommandRecorder&>(*slot.recorder).reset(slot.allocator.Get())) {
                return false;
            }
        }
        auto& commands = static_cast<D3D12CommandRecorder&>(*slot.recorder);
        commands.set_descriptor_base(static_cast<uint32_t>(m_frame_slot * 128));
        if (!frame.tiles.empty()) compose(commands, slot, frame);
        auto& back = *back_ptr;
        commands.resource_barrier(*m_output, m_output->get_current_state(), ResourceState::CopySrc);
        commands.resource_barrier(back, ResourceState::Present, ResourceState::CopyDst);
        if (m_output->get_width() == frame.width && m_output->get_height() == frame.height) {
            commands.get_native_list()->CopyResource(back.get_native_resource(), m_output->get_native_resource());
        } else {
            D3D12_TEXTURE_COPY_LOCATION src{m_output->get_native_resource(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
            D3D12_TEXTURE_COPY_LOCATION dst{back.get_native_resource(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
            D3D12_BOX box{0u, 0u, 0u, frame.width, frame.height, 1u};
            commands.get_native_list()->CopyTextureRegion(&dst, 0, 0, 0, &src, &box);
        }
        commands.resource_barrier(back, ResourceState::CopyDst, ResourceState::Present);
        commands.close();
        m_device->execute_command_list(commands.get_native_list());
        m_swapchain->present(false);
        if (FAILED(m_device->get_native_device()->GetDeviceRemovedReason())) {
            return false;
        }
        slot.fence_value = m_device->signal_fence();
        m_frame_slot = (m_frame_slot + 1) % m_slot_count;
        return true;
    }

    bool submit_external_d3d12(const Frame& frame, const ExternalD3D12DrawParams& params) override {
        if (!m_external || !ready() || frame.width == 0 || frame.height == 0 || params.rtv_handle == 0) {
            return false;
        }
        const bool use_external_list = (params.command_list != nullptr);
        if (!use_external_list && !m_device->get_native_queue()) {
            return false;
        }
        auto& slot = m_slots[m_frame_slot];
        if (!use_external_list) {
            if (!slot.allocator) return false;
            m_device->wait_fence(slot.fence_value);
            slot.retired_textures.clear();
            if (slot.atlas_upload && slot.atlas_upload->get_size_bytes() > 65536) {
                slot.atlas_upload.reset();
            }
            if (slot.color_atlas_upload && slot.color_atlas_upload->get_size_bytes() > 65536) {
                slot.color_atlas_upload.reset();
            }
            if (FAILED(slot.allocator->Reset())) {
                return false;
            }
        } else {
            // 外部命令列表模式下，延后到相同槽位轮转回归后再释放旧纹理，避免与尚未提交/执行完毕的宿主列表产生 GPU UAF
            slot.retired_textures.clear();
        }
        resize(frame);
        if (!m_output || !m_output->get_native_resource()) {
            return false;
        }

        std::unique_ptr<CommandRecorder> external_recorder;
        D3D12CommandRecorder* commands_ptr = nullptr;
        if (use_external_list) {
            external_recorder = m_device->wrap_external_command_list(
                static_cast<ID3D12GraphicsCommandList*>(params.command_list), m_srv_uav_heap.Get());
            if (!external_recorder || !static_cast<D3D12CommandRecorder&>(*external_recorder).is_valid()) {
                return false;
            }
            commands_ptr = &static_cast<D3D12CommandRecorder&>(*external_recorder);
        } else {
            if (!slot.recorder) {
                slot.recorder = m_device->create_command_recorder(slot.allocator.Get(), m_srv_uav_heap.Get());
                if (!slot.recorder || !static_cast<D3D12CommandRecorder&>(*slot.recorder).is_valid()) {
                    slot.recorder.reset();
                    return false;
                }
            } else if (!static_cast<D3D12CommandRecorder&>(*slot.recorder).reset(slot.allocator.Get())) {
                return false;
            }
            commands_ptr = &static_cast<D3D12CommandRecorder&>(*slot.recorder);
        }

        auto& commands = *commands_ptr;
        const uint32_t base_desc = static_cast<uint32_t>(m_frame_slot * 128);
        commands.set_descriptor_base(base_desc);
        if (!frame.tiles.empty()) {
            compose(commands, slot, frame);
        }
        overlay_blit_to_rtv(commands, base_desc, frame.width, frame.height, params);

        if (!use_external_list) {
            commands.close();
            m_device->execute_command_list(commands.get_native_list());
            if (FAILED(m_device->get_native_device()->GetDeviceRemovedReason())) {
                return false;
            }
            slot.fence_value = m_device->signal_fence();
        }
        m_frame_slot = (m_frame_slot + 1) % m_slot_count;
        return true;
    }

private:
    struct FrameSlot {
        ComPtr<ID3D12CommandAllocator> allocator;
        std::unique_ptr<CommandRecorder> recorder;
        std::unique_ptr<D3D12Buffer> upload_buf; // 单块合并 Upload Buffer，消除 4×64KB 最小提交对齐浪费
        std::unique_ptr<D3D12Buffer> atlas_upload;
        std::unique_ptr<D3D12Buffer> color_atlas_upload;
        std::vector<std::unique_ptr<D3D12Texture>> retired_textures;
        uint64_t fence_value{0};
        uint32_t upload_low_frames{0};
    };

    bool init_common(bool create_allocators) {
        if (!m_device || !m_device->is_valid()) {
            m_failed = true;
            return false;
        }
        // 每窗口/实例独立轻量化着色器可见描述符堆 (4×128 = 512 slots)，隔离多并发帧描述符槽位
        D3D12_DESCRIPTOR_HEAP_DESC heap_desc{};
        heap_desc.NumDescriptors = static_cast<UINT>(kMaxFramesInFlight * 128u);
        heap_desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
        heap_desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
        if (FAILED(m_device->get_native_device()->CreateDescriptorHeap(&heap_desc, IID_PPV_ARGS(&m_srv_uav_heap)))) {
            m_failed = true;
            return false;
        }
        if (create_allocators) {
            for (size_t i = 0; i < m_slot_count; ++i) {
                if (FAILED(m_device->get_native_device()->CreateCommandAllocator(
                        D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&m_slots[i].allocator)))) {
                    m_failed = true;
                    return false;
                }
            }
        }
        m_pipeline = acquire_shared_compute_pipeline(*m_device);
        if (!m_pipeline) {
            m_failed = true;
            return false;
        }
        return true;
    }

    bool init_overlay_pipeline() {
        auto* dev = m_device->get_native_device();
        if (!dev) return false;

        D3D12_DESCRIPTOR_RANGE srv_range{};
        srv_range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
        srv_range.NumDescriptors = 1;
        srv_range.BaseShaderRegister = 0;
        srv_range.RegisterSpace = 0;
        srv_range.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

        D3D12_ROOT_PARAMETER params[2]{};
        params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        params[0].DescriptorTable.NumDescriptorRanges = 1;
        params[0].DescriptorTable.pDescriptorRanges = &srv_range;
        params[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

        params[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        params[1].Constants.ShaderRegister = 0;
        params[1].Constants.RegisterSpace = 0;
        params[1].Constants.Num32BitValues = 4;
        params[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

        D3D12_ROOT_SIGNATURE_DESC sig_desc{};
        sig_desc.NumParameters = 2;
        sig_desc.pParameters = params;
        sig_desc.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;

        ComPtr<ID3DBlob> sig_blob, sig_err;
        const auto& d3d_api = d3d12_api();
        if (!d3d_api.serialize_root_signature ||
            !throw_if_failed(d3d_api.serialize_root_signature(&sig_desc, D3D_ROOT_SIGNATURE_VERSION_1, &sig_blob, &sig_err),
                             "Serialize overlay root signature failed") || !sig_blob) {
            return false;
        }
        if (!throw_if_failed(dev->CreateRootSignature(0, sig_blob->GetBufferPointer(), sig_blob->GetBufferSize(),
                                                    IID_PPV_ARGS(&m_overlay_root_sig)),
                             "Create overlay root signature failed")) {
            return false;
        }

        D3D12_SHADER_BYTECODE vs_bc{};
        D3D12_SHADER_BYTECODE ps_bc{};
#if defined(KT_PRECOMPILED_DXBC)
        vs_bc = { ui_overlay_vs_dxbc, sizeof(ui_overlay_vs_dxbc) };
        ps_bc = { ui_overlay_ps_dxbc, sizeof(ui_overlay_ps_dxbc) };
#else
        ComPtr<ID3DBlob> vs_blob, ps_blob, err_blob;
        if (!throw_if_failed(dynamic_d3d_compile(overlay_blit_shader_source, sizeof(overlay_blit_shader_source) - 1,
                                        "ui_overlay_blit_d3d12.hlsl", nullptr, nullptr, "vs_overlay", "vs_5_0",
                                        D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &vs_blob, &err_blob),
                             "Compile overlay VS failed") || !vs_blob) {
            return false;
        }
        if (!throw_if_failed(dynamic_d3d_compile(overlay_blit_shader_source, sizeof(overlay_blit_shader_source) - 1,
                                        "ui_overlay_blit_d3d12.hlsl", nullptr, nullptr, "ps_overlay", "ps_5_0",
                                        D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &ps_blob, &err_blob),
                             "Compile overlay PS failed") || !ps_blob) {
            return false;
        }
        vs_bc = { vs_blob->GetBufferPointer(), vs_blob->GetBufferSize() };
        ps_bc = { ps_blob->GetBufferPointer(), ps_blob->GetBufferSize() };
#endif

        D3D12_GRAPHICS_PIPELINE_STATE_DESC pso_desc{};
        pso_desc.pRootSignature = m_overlay_root_sig.Get();
        pso_desc.VS = vs_bc;
        pso_desc.PS = ps_bc;
        pso_desc.BlendState.AlphaToCoverageEnable = FALSE;
        pso_desc.BlendState.IndependentBlendEnable = FALSE;
        auto& rt0 = pso_desc.BlendState.RenderTarget[0];
        rt0.BlendEnable = TRUE;
        rt0.LogicOpEnable = FALSE;
        // 严格匹配 KerneTile 预乘 Alpha 输出 (C_pm = C * A)：Src * 1 + Dst * (1 - A)
        rt0.SrcBlend = D3D12_BLEND_ONE;
        rt0.DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
        rt0.BlendOp = D3D12_BLEND_OP_ADD;
        rt0.SrcBlendAlpha = D3D12_BLEND_ONE;
        rt0.DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
        rt0.BlendOpAlpha = D3D12_BLEND_OP_ADD;
        rt0.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
        pso_desc.SampleMask = UINT_MAX;
        pso_desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
        pso_desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
        pso_desc.DepthStencilState.DepthEnable = FALSE;
        pso_desc.DepthStencilState.StencilEnable = FALSE;
        pso_desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        pso_desc.NumRenderTargets = 1;
        pso_desc.RTVFormats[0] = m_external_rtv_format;
        pso_desc.SampleDesc.Count = 1;

        return throw_if_failed(dev->CreateGraphicsPipelineState(&pso_desc, IID_PPV_ARGS(&m_overlay_pso)),
                               "Create overlay graphics PSO failed");
    }

    static bool needs_srgb_to_linear(DXGI_FORMAT fmt) noexcept {
        switch (fmt) {
            case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
            case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
            case DXGI_FORMAT_R16G16B16A16_FLOAT:
                return true;
            default:
                return false;
        }
    }

    void overlay_blit_to_rtv(
        D3D12CommandRecorder& commands,
        uint32_t base_desc,
        uint32_t width,
        uint32_t height,
        const ExternalD3D12DrawParams& params)
    {
        auto* list = commands.get_native_list();
        auto* dev = m_device->get_native_device();
        auto* back_res = static_cast<ID3D12Resource*>(params.back_buffer);

        commands.resource_barrier(*m_output, m_output->get_current_state(), ResourceState::PixelShaderResource);

        if (params.transition_back_buffer && back_res &&
            params.state_before != D3D12_RESOURCE_STATE_RENDER_TARGET) {
            D3D12_RESOURCE_BARRIER b{};
            b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            b.Transition.pResource = back_res;
            b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            b.Transition.StateBefore = static_cast<D3D12_RESOURCE_STATES>(params.state_before);
            b.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
            list->ResourceBarrier(1, &b);
        }

        ID3D12DescriptorHeap* heaps[] = { m_srv_uav_heap.Get() };
        list->SetDescriptorHeaps(1, heaps);
        list->SetGraphicsRootSignature(m_overlay_root_sig.Get());
        list->SetPipelineState(m_overlay_pso.Get());

        // 槽位 base_desc + 0 专用于 m_output SRV，避免与 compose() 使用的槽位 1..4 / 10 冲突
        D3D12_SHADER_RESOURCE_VIEW_DESC srv_desc{};
        srv_desc.Format = to_dxgi_format(m_output->get_format());
        srv_desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        srv_desc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        srv_desc.Texture2D.MipLevels = 1;

        const uint32_t desc_size = m_device->get_srv_uav_descriptor_size();
        D3D12_CPU_DESCRIPTOR_HANDLE cpu_h = m_srv_uav_heap->GetCPUDescriptorHandleForHeapStart();
        cpu_h.ptr += static_cast<SIZE_T>(base_desc) * desc_size;
        dev->CreateShaderResourceView(m_output->get_native_resource(), &srv_desc, cpu_h);

        D3D12_GPU_DESCRIPTOR_HANDLE gpu_h = m_srv_uav_heap->GetGPUDescriptorHandleForHeapStart();
        gpu_h.ptr += static_cast<SIZE_T>(base_desc) * desc_size;
        list->SetGraphicsRootDescriptorTable(0, gpu_h);

        const uint32_t consts[4] = { needs_srgb_to_linear(m_external_rtv_format) ? 1u : 0u, 0u, 0u, 0u };
        list->SetGraphicsRoot32BitConstants(1, 4, consts, 0);

        D3D12_VIEWPORT vp{0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height), 0.0f, 1.0f};
        D3D12_RECT sc{0, 0, static_cast<LONG>(width), static_cast<LONG>(height)};
        list->RSSetViewports(1, &vp);
        list->RSSetScissorRects(1, &sc);

        D3D12_CPU_DESCRIPTOR_HANDLE rtv{ static_cast<SIZE_T>(params.rtv_handle) };
        list->OMSetRenderTargets(1, &rtv, FALSE, nullptr);

        list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        list->DrawInstanced(3, 1, 0, 0);

        if (params.transition_back_buffer && back_res &&
            params.state_after != D3D12_RESOURCE_STATE_RENDER_TARGET) {
            D3D12_RESOURCE_BARRIER b{};
            b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            b.Transition.pResource = back_res;
            b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            b.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
            b.Transition.StateAfter = static_cast<D3D12_RESOURCE_STATES>(params.state_after);
            list->ResourceBarrier(1, &b);
        }
    }

    void wait_all_frames() {
        for (size_t i = 0; i < m_slot_count; ++i) {
            m_device->wait_fence(m_slots[i].fence_value);
        }
    }

    void resize(const Frame& frame) {
        if (!m_external) {
            if (!m_swapchain) {
                m_swapchain = m_device->create_swapchain(m_window, frame.width, frame.height, m_transparent_swapchain);
            } else if (m_swapchain->get_width() != frame.width || m_swapchain->get_height() != frame.height) {
                wait_all_frames();
                m_swapchain->resize(frame.width, frame.height);
            }
        }
        // 按 256px 步长向上对齐容量复用 m_output UAV 纹理；大幅缩小时自动收缩释放显存
        const uint32_t cap_w = ((frame.width + 255u) / 256u) * 256u;
        const uint32_t cap_h = ((frame.height + 255u) / 256u) * 256u;
        const bool need_grow = !m_output ||
            m_output->get_width() < frame.width ||
            m_output->get_height() < frame.height;
        const bool need_shrink = m_output &&
            (uint64_t(m_output->get_width()) * m_output->get_height() > uint64_t(cap_w) * cap_h * 2ull);
        if (need_grow || need_shrink) {
            auto& cur_slot = m_slots[m_frame_slot];
            if (m_output) {
                wait_all_frames();
                cur_slot.retired_textures.push_back(std::move(m_output));
            }
            m_output = std::make_unique<D3D12Texture>(m_device->get_native_device(),
                TextureDesc{cap_w, cap_h, TextureFormat::RGBA8_UNORM, true});
            if (m_scene) cur_slot.retired_textures.push_back(std::move(m_scene));
        }
        const uint32_t bw = std::max(1u, (frame.width + 3u) / 4u);
        const uint32_t bh = std::max(1u, (frame.height + 3u) / 4u);
        if (m_blur_a && (m_blur_a->get_width() != bw || m_blur_a->get_height() != bh)) {
            wait_all_frames();
            auto& cur_slot = m_slots[m_frame_slot];
            cur_slot.retired_textures.push_back(std::move(m_blur_a));
            if (m_blur_b) cur_slot.retired_textures.push_back(std::move(m_blur_b));
        }
    }

    D3D12Buffer& ensure_upload_buf(FrameSlot& slot, size_t total_size) {
        auto& buffer = slot.upload_buf;
        if (buffer && buffer->get_size_bytes() > 262144u) {
            if (total_size <= 65536u) {
                if (++slot.upload_low_frames >= 120u) {
                    buffer.reset();
                    slot.upload_low_frames = 0u;
                }
            } else {
                slot.upload_low_frames = 0u;
            }
        } else {
            slot.upload_low_frames = 0u;
        }
        if (!buffer || buffer->get_size_bytes() < total_size) {
            const size_t alloc_size = std::max<size_t>(65536, (total_size + 4095u) & ~size_t(4095u));
            buffer = std::make_unique<D3D12Buffer>(m_device->get_native_device(),
                BufferDesc{alloc_size, BufferUsage::Upload});
        }
        return *buffer;
    }

    D3D12Buffer& atlas_upload_buffer(FrameSlot& slot, size_t size) {
        auto& buffer = slot.atlas_upload;
        if (!buffer || buffer->get_size_bytes() < size) {
            buffer = std::make_unique<D3D12Buffer>(m_device->get_native_device(),
                BufferDesc{std::max<size_t>(256, size), BufferUsage::Upload});
        }
        return *buffer;
    }

    D3D12Buffer& color_atlas_upload_buffer(FrameSlot& slot, size_t size) {
        auto& buffer = slot.color_atlas_upload;
        if (!buffer || buffer->get_size_bytes() < size) {
            buffer = std::make_unique<D3D12Buffer>(m_device->get_native_device(),
                BufferDesc{std::max<size_t>(256, size), BufferUsage::Upload});
        }
        return *buffer;
    }

    void compose(D3D12CommandRecorder& commands, FrameSlot& slot, const Frame& frame) {
        const bool had_previous_atlas = (m_atlas != nullptr);
        const bool recreate_atlas = !m_atlas ||
            m_atlas->get_desc().width != frame.atlas_width ||
            m_atlas->get_desc().height != frame.atlas_height;
        if (recreate_atlas) {
            if (m_atlas) {
                wait_all_frames();
                slot.retired_textures.push_back(std::move(m_atlas));
            }
            m_atlas = std::make_unique<D3D12Texture>(m_device->get_native_device(),
                TextureDesc{frame.atlas_width, frame.atlas_height, TextureFormat::R8_UNORM, false});
        }

        using DirtyRect = std::remove_cvref_t<decltype(frame.atlas_updates)>::value_type;
        std::vector<DirtyRect> full_rect_storage;
        std::span<const DirtyRect> rects = frame.atlas_updates;
        // 仅当扩容重建或首帧无增量脏区时才全量上传；首帧已有精确增量脏区时只上传实际字形区域
        if (recreate_atlas && (had_previous_atlas || rects.empty()) &&
            frame.atlas_width > 0 && frame.atlas_height > 0 && !frame.atlas.empty()) {
            full_rect_storage.push_back(DirtyRect{0, 0, frame.atlas_width, frame.atlas_height});
            rects = full_rect_storage;
        }

        if (!rects.empty()) {
            const auto aligned = [](size_t value, size_t alignment) {
                return (value + alignment - 1) & ~(alignment - 1);
            };
            size_t total = 0;
            for (const auto& rect : rects) {
                total += aligned(aligned(rect.w, D3D12_TEXTURE_DATA_PITCH_ALIGNMENT) * rect.h,
                                 D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT);
            }
            auto& staging = atlas_upload_buffer(slot, total);
            auto* bytes = static_cast<uint8_t*>(staging.map());
            if (!bytes || !m_atlas || !m_atlas->get_native_resource()) return;
            commands.resource_barrier(*m_atlas, m_atlas->get_current_state(), ResourceState::CopyDst);
            size_t offset = 0;
            for (const auto& rect : rects) {
                const auto pitch = static_cast<UINT>(aligned(rect.w, D3D12_TEXTURE_DATA_PITCH_ALIGNMENT));
                for (uint32_t row = 0; row < rect.h; ++row) {
                    const size_t source = size_t(rect.y + row) * frame.atlas_width + rect.x;
                    std::memcpy(bytes + offset + size_t(row) * pitch, frame.atlas.data() + source, rect.w);
                }
                D3D12_TEXTURE_COPY_LOCATION src{staging.get_native_resource(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT};
                src.PlacedFootprint.Offset = offset;
                src.PlacedFootprint.Footprint = {DXGI_FORMAT_R8_UNORM, rect.w, rect.h, 1, pitch};
                D3D12_TEXTURE_COPY_LOCATION dst{m_atlas->get_native_resource(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
                commands.get_native_list()->CopyTextureRegion(&dst, rect.x, rect.y, 0, &src, nullptr);
                offset += aligned(size_t(pitch) * rect.h, D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT);
            }
            commands.resource_barrier(*m_atlas, ResourceState::CopyDst, ResourceState::ComputeShaderResource);
        } else if (recreate_atlas) {
            commands.resource_barrier(*m_atlas, m_atlas->get_current_state(), ResourceState::ComputeShaderResource);
        }

        // 彩色 RGBA8 图集按需惰性创建与增量上传 (未调用 draw_image 时零显存分配，t5 直接复用 m_atlas 占位)
        const bool has_color_atlas = (frame.color_atlas_width > 0 && frame.color_atlas_height > 0 && !frame.color_atlas.empty());
        if (has_color_atlas) {
            const uint32_t ca_w = frame.color_atlas_width;
            const uint32_t ca_h = frame.color_atlas_height;
            const bool recreate_color = !m_color_atlas ||
                m_color_atlas->get_width() != ca_w || m_color_atlas->get_height() != ca_h;
            if (recreate_color) {
                if (m_color_atlas) {
                    wait_all_frames();
                    slot.retired_textures.push_back(std::move(m_color_atlas));
                }
                m_color_atlas = std::make_unique<D3D12Texture>(m_device->get_native_device(),
                    TextureDesc{ca_w, ca_h, TextureFormat::RGBA8_UNORM, false});
            }
            std::vector<DirtyRect> full_color_rect_storage;
            std::span<const DirtyRect> color_rects = frame.color_atlas_updates;
            if (recreate_color) {
                full_color_rect_storage.push_back(DirtyRect{0, 0, ca_w, ca_h});
                color_rects = full_color_rect_storage;
            }
            if (!color_rects.empty()) {
                const auto aligned = [](size_t value, size_t alignment) {
                    return (value + alignment - 1) & ~(alignment - 1);
                };
                size_t total = 0;
                for (const auto& rect : color_rects) {
                    total += aligned(aligned(size_t(rect.w) * 4u, D3D12_TEXTURE_DATA_PITCH_ALIGNMENT) * rect.h,
                                     D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT);
                }
                auto& staging = color_atlas_upload_buffer(slot, total);
                auto* bytes = static_cast<uint8_t*>(staging.map());
                if (!bytes || !m_color_atlas || !m_color_atlas->get_native_resource()) return;
                commands.resource_barrier(*m_color_atlas, m_color_atlas->get_current_state(), ResourceState::CopyDst);
                size_t offset = 0;
                for (const auto& rect : color_rects) {
                    const auto row_bytes = size_t(rect.w) * 4u;
                    const auto pitch = static_cast<UINT>(aligned(row_bytes, D3D12_TEXTURE_DATA_PITCH_ALIGNMENT));
                    for (uint32_t row = 0; row < rect.h; ++row) {
                        const size_t source = (size_t(rect.y + row) * ca_w + rect.x) * 4u;
                        std::memcpy(bytes + offset + size_t(row) * pitch, frame.color_atlas.data() + source, row_bytes);
                    }
                    D3D12_TEXTURE_COPY_LOCATION src{staging.get_native_resource(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT};
                    src.PlacedFootprint.Offset = offset;
                    src.PlacedFootprint.Footprint = {DXGI_FORMAT_R8G8B8A8_UNORM, rect.w, rect.h, 1, pitch};
                    D3D12_TEXTURE_COPY_LOCATION dst{m_color_atlas->get_native_resource(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
                    commands.get_native_list()->CopyTextureRegion(&dst, rect.x, rect.y, 0, &src, nullptr);
                    offset += aligned(size_t(pitch) * rect.h, D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT);
                }
                commands.resource_barrier(*m_color_atlas, ResourceState::CopyDst, ResourceState::ComputeShaderResource);
            } else if (recreate_color) {
                commands.resource_barrier(*m_color_atlas, m_color_atlas->get_current_state(), ResourceState::ComputeShaderResource);
            }
        }

        commands.set_compute_pipeline(*m_pipeline);
        const std::array input{std::as_bytes(frame.primitives), std::as_bytes(frame.indices),
                               std::as_bytes(frame.tiles), std::as_bytes(frame.clips),
                               std::as_bytes(frame.waveform_data)};
        static_assert(input.size() == kComputeInputs.size());
        std::array<size_t, kComputeInputs.size()> offsets{};
        size_t total_upload = 0;
        for (size_t i = 0; i < input.size(); ++i) {
            offsets[i] = total_upload;
            const size_t sz = std::max<size_t>(sizeof(float), input[i].size());
            total_upload += (sz + 255u) & ~size_t(255u);
        }
        auto& merged_buf = ensure_upload_buf(slot, total_upload);
        auto* mapped_base = static_cast<uint8_t*>(merged_buf.map());
        if (!mapped_base) return;
        const uint64_t gpu_base = merged_buf.get_gpu_virtual_address();
        for (uint32_t i = 0; i < input.size(); ++i) {
            if (!input[i].empty()) {
                std::memcpy(mapped_base + offsets[i], input[i].data(), input[i].size());
            }
            // t0..t3 占根参数 0..3，波形 t8 占根参数 7
            commands.get_native_list()->SetComputeRootShaderResourceView(
                kComputeInputs[i].root_slot, gpu_base + offsets[i]);
        }
        const auto count = static_cast<uint32_t>(frame.tiles.size());
        const auto groups_x = std::min(count, 1024u);
        const auto groups_y = (count + groups_x - 1) / groups_x;
        std::array<uint32_t, 24> parameters{};
        parameters[0] = frame.width;
        parameters[1] = frame.height;
        parameters[2] = count;
        parameters[3] = groups_x;
        parameters[4] = static_cast<uint32_t>(frame.clips.size());
        parameters[5] = frame.mica_enabled ? 1u : 0u;
        parameters[6] = frame.render_flags;
        for (size_t i = 0; i < 16; ++i) parameters[8 + i] = frame.mica_grid[i];

        uint32_t backdrop_split = 0xFFFFFFFFu;
        for (uint32_t i = 0; i < static_cast<uint32_t>(frame.primitives.size()); ++i) {
            if ((frame.primitives[i].flags & static_cast<uint16_t>(core::PrimitiveFlags::IsBackdropFilter)) != 0) {
                backdrop_split = i;
                break;
            }
        }

        const uint32_t base_desc = static_cast<uint32_t>(m_frame_slot * 128);
        const D3D12Texture& ca_tex = m_color_atlas ? *m_color_atlas : *m_atlas;

        if (backdrop_split == 0xFFFFFFFFu) {
            // 连续 120 帧未使用背景模糊时自动释放离屏模糊纹理，避免关闭弹出层后永久占用显存
            if (m_scene || m_blur_a || m_blur_b) {
                if (++m_blur_idle_frames >= 120u) {
                    wait_all_frames();
                    m_scene.reset();
                    m_blur_a.reset();
                    m_blur_b.reset();
                    m_blur_idle_frames = 0u;
                }
            }
            commands.set_descriptor_base(base_desc);
            commands.resource_barrier(*m_output, m_output->get_current_state(), ResourceState::UnorderedAccess);
            commands.set_storage_texture(0, *m_output);
            commands.set_compute_atlases(*m_atlas, ca_tex);
            parameters[7] = 0u;
            commands.get_native_list()->SetComputeRoot32BitConstants(6, static_cast<UINT>(parameters.size()), parameters.data(), 0);
            commands.dispatch(groups_x, groups_y, 1);
            return;
        }
        m_blur_idle_frames = 0u;

        // 惰性分配背景场景与 1/4 分辨率模糊纹理 (无弹出层时零显存开销)
        if (!m_scene) {
            m_scene = std::make_unique<D3D12Texture>(m_device->get_native_device(),
                TextureDesc{m_output->get_width(), m_output->get_height(), TextureFormat::RGBA8_UNORM, true});
        }
        const uint32_t bw = std::max(1u, (frame.width + 3u) / 4u);
        const uint32_t bh = std::max(1u, (frame.height + 3u) / 4u);
        if (!m_blur_a) {
            m_blur_a = std::make_unique<D3D12Texture>(m_device->get_native_device(),
                TextureDesc{bw, bh, TextureFormat::RGBA8_UNORM, true});
            m_blur_b = std::make_unique<D3D12Texture>(m_device->get_native_device(),
                TextureDesc{bw, bh, TextureFormat::RGBA8_UNORM, true});
        }

        // Pass 1: 主场景 (prim_id < backdrop_split) 写入 m_scene
        commands.set_descriptor_base(base_desc + 0u);
        commands.resource_barrier(*m_scene, m_scene->get_current_state(), ResourceState::UnorderedAccess);
        commands.set_storage_texture(0, *m_scene);
        commands.set_compute_atlases(*m_atlas, ca_tex);
        parameters[7] = (1u << 28) | (backdrop_split & 0x0FFFFFFFu);
        commands.get_native_list()->SetComputeRoot32BitConstants(6, static_cast<UINT>(parameters.size()), parameters.data(), 0);
        commands.dispatch(groups_x, groups_y, 1);
        commands.resource_barrier(*m_scene, ResourceState::UnorderedAccess, ResourceState::ComputeShaderResource);

        // Pass 2: 双轮 1/4 分辨率 13-tap 可分离高斯重度背景模糊 (WinUI 3 Acrylic 级模糊)
        const uint32_t bgx = (bw + 15u) / 16u;
        const uint32_t bgy = (bh + 15u) / 16u;
        auto run_blur = [&](uint32_t desc_off, uint32_t mode, uint32_t is_scene_src, D3D12Texture& src, D3D12Texture& dst) {
            commands.set_descriptor_base(base_desc + desc_off);
            commands.resource_barrier(dst, dst.get_current_state(), ResourceState::UnorderedAccess);
            commands.set_storage_texture(0, dst);
            commands.set_compute_atlases(*m_atlas, ca_tex, &src, &src);
            parameters[7] = (mode << 28) | is_scene_src;
            commands.get_native_list()->SetComputeRoot32BitConstants(6, static_cast<UINT>(parameters.size()), parameters.data(), 0);
            commands.dispatch(bgx, bgy, 1);
            commands.resource_barrier(dst, ResourceState::UnorderedAccess, ResourceState::ComputeShaderResource);
        };
        run_blur(16u, 3u, 1u, *m_scene,  *m_blur_a);
        run_blur(32u, 4u, 0u, *m_blur_a, *m_blur_b);
        run_blur(48u, 3u, 0u, *m_blur_b, *m_blur_a);
        run_blur(64u, 4u, 0u, *m_blur_a, *m_blur_b);

        // Pass 3: 从 m_scene 恢复底层并在弹出层区域采样 m_blur_b 执行 WinUI 3 亚克力合成
        commands.set_descriptor_base(base_desc + 80u);
        commands.resource_barrier(*m_output, m_output->get_current_state(), ResourceState::UnorderedAccess);
        commands.set_storage_texture(0, *m_output);
        commands.set_compute_atlases(*m_atlas, ca_tex, m_scene.get(), m_blur_b.get());
        parameters[7] = (2u << 28) | (backdrop_split & 0x0FFFFFFFu);
        commands.get_native_list()->SetComputeRoot32BitConstants(6, static_cast<UINT>(parameters.size()), parameters.data(), 0);
        commands.dispatch(groups_x, groups_y, 1);
    }

    void* m_window;
    std::shared_ptr<D3D12Device> m_device;
    std::shared_ptr<ComputePipeline> m_pipeline;
    ComPtr<ID3D12DescriptorHeap> m_srv_uav_heap;
    ComPtr<ID3D12RootSignature> m_overlay_root_sig;
    ComPtr<ID3D12PipelineState> m_overlay_pso;
    std::unique_ptr<Swapchain> m_swapchain;
    std::unique_ptr<D3D12Texture> m_output, m_atlas, m_color_atlas;
    std::unique_ptr<D3D12Texture> m_scene, m_blur_a, m_blur_b;
    std::array<FrameSlot, kMaxFramesInFlight> m_slots;
    size_t m_slot_count{2};
    size_t m_frame_slot{0};
    uint32_t m_blur_idle_frames{0};
    bool m_external{false};
    bool m_transparent_swapchain{false};
    DXGI_FORMAT m_external_rtv_format{DXGI_FORMAT_R8G8B8A8_UNORM};
    bool m_failed{false};
};
} // namespace

void prewarm(void* window, bool prefer_warp) {
    if (!window) return;
    const auto& st = prewarm_state();
    {
        std::lock_guard<std::mutex> lock(st->mutex);
        if (st->started) return;
        st->started = true;
        st->prefer_warp = prefer_warp;
    }
    std::thread([st, window, prefer_warp]() {
        auto dev = D3D12Device::acquire_shared(prefer_warp, prefer_warp, false, window);
        std::shared_ptr<ComputePipeline> pso;
        if (dev && dev->is_valid()) {
            pso = acquire_shared_compute_pipeline(*dev);
        }
        {
            std::lock_guard<std::mutex> lock(st->mutex);
            st->device = std::move(dev);
            st->pipeline = std::move(pso);
            st->finished = true;
        }
        st->cv.notify_all();
    }).detach();
}

std::unique_ptr<Backend> create(void* window, void*, bool prefer_warp, bool transparent_swapchain) {
    if (!window) return nullptr;
    auto backend = std::make_unique<D3D12Backend>(window, prefer_warp, transparent_swapchain);
    return backend->ready() ? std::move(backend) : nullptr;
}

std::unique_ptr<Backend> create_external_d3d12(const ExternalD3D12Target& target) {
    if (!target.device) return nullptr;
    auto backend = std::make_unique<D3D12Backend>(target);
    return backend->ready() ? std::move(backend) : nullptr;
}

} // namespace kernetile::compute
