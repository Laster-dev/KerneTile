#include "d3d12_device.hpp"
#include "d3d12_buffer.hpp"
#include "d3d12_texture.hpp"
#include "d3d12_pipeline.hpp"
#include "d3d12_swapchain.hpp"
#include "d3d12_command_recorder.hpp"
#include "embedded_vs_blit.hpp"
#include "embedded_ps_blit.hpp"
#include <cstdio>
#include <vector>

namespace kernetile::hal::d3d12 {

D3D12Device::D3D12Device(bool prefer_warp, bool allow_warp, bool init_blit, void* target_window) {
    const auto& api = d3d12_api();
    if (!api.available()) {
        KT_LOG_INFO("[D3D12] d3d12.dll or dxgi.dll unavailable, falling back to CPU/GDI renderer.");
        return;
    }

    UINT dxgi_flags = 0;
#ifdef _DEBUG
    // 仅在显式设置 KERNETILE_D3D12_DEBUG=1 时开启 D3D12 Debug Layer，避免 Debug 构建冷启动加载 d3d12SDKLayers.dll 造成数秒卡顿
    wchar_t dbg_env[8]{};
    const DWORD dbg_len = GetEnvironmentVariableW(L"KERNETILE_D3D12_DEBUG", dbg_env, 8);
    if (dbg_len > 0 && dbg_env[0] == L'1') {
        ComPtr<ID3D12Debug> debug_controller;
        if (api.get_debug_interface && SUCCEEDED(api.get_debug_interface(IID_PPV_ARGS(&debug_controller)))) {
            debug_controller->EnableDebugLayer();
            dxgi_flags |= DXGI_CREATE_FACTORY_DEBUG;
        }
    }
#endif

    HRESULT factory_hr = E_NOINTERFACE;
    if (api.create_dxgi_factory2) {
        factory_hr = api.create_dxgi_factory2(dxgi_flags, IID_PPV_ARGS(&m_factory));
    } else if (api.create_dxgi_factory1) {
        factory_hr = api.create_dxgi_factory1(IID_PPV_ARGS(&m_factory));
    }
    if (!throw_if_failed(factory_hr, "CreateDXGIFactory failed")) return;

    // 适配器选择
    if (prefer_warp) {
        if (!throw_if_failed(m_factory->EnumWarpAdapter(IID_PPV_ARGS(&m_adapter)), "EnumWarpAdapter failed")) return;
    } else {
        // 优先匹配当前窗口所在显示器直连的物理 GPU 适配器 (仅读取 DXGI 输出元数据，绝不提前对其它 GPU 调用 D3D12CreateDevice，避免双显卡同进程加载两套驱动)
        HMONITOR target_mon = target_window
            ? MonitorFromWindow(static_cast<HWND>(target_window), MONITOR_DEFAULTTONEAREST)
            : nullptr;
        if (target_mon) {
            ComPtr<IDXGIAdapter1> cand;
            for (UINT i = 0; m_factory->EnumAdapters1(i, &cand) != DXGI_ERROR_NOT_FOUND; ++i) {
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
                    if (owns_monitor &&
                        SUCCEEDED(api.create_device(cand.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&m_device)))) {
                        m_adapter = cand;
                        break;
                    }
                }
                cand.Reset();
            }
        }
        // 回退：若窗口不在任何直连输出上 (如远程桌面/虚拟屏)，优先通过 IDXGIFactory6 选低功耗 GPU，避免唤醒休眠独显
        if (!m_adapter) {
            ComPtr<IDXGIFactory6> factory6;
            if (SUCCEEDED(m_factory.As(&factory6)) && factory6) {
                for (UINT i = 0;
                     factory6->EnumAdapterByGpuPreference(
                         i, DXGI_GPU_PREFERENCE_MINIMUM_POWER, IID_PPV_ARGS(&m_adapter)) != DXGI_ERROR_NOT_FOUND;
                     ++i) {
                    DXGI_ADAPTER_DESC1 desc{};
                    m_adapter->GetDesc1(&desc);
                    if ((desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) == 0) {
                        if (SUCCEEDED(api.create_device(m_adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&m_device)))) {
                            break;
                        }
                    }
                    m_adapter.Reset();
                }
            }
        }
        if (!m_adapter) {
            for (UINT i = 0; m_factory->EnumAdapters1(i, &m_adapter) != DXGI_ERROR_NOT_FOUND; ++i) {
                DXGI_ADAPTER_DESC1 desc{};
                m_adapter->GetDesc1(&desc);
                if ((desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) == 0) {
                    if (SUCCEEDED(api.create_device(m_adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&m_device)))) {
                        break;
                    }
                }
                m_adapter.Reset();
            }
        }
        // 如果未找到硬件适配器，自动降级至 WARP
        if (!m_adapter) {
            if (!allow_warp) return;
            KT_LOG_INFO("[D3D12] Hardware GPU unavailable, falling back to WARP software adapter.");
            if (!throw_if_failed(m_factory->EnumWarpAdapter(IID_PPV_ARGS(&m_adapter)), "EnumWarpAdapter fallback failed")) return;
        }
    }

    DXGI_ADAPTER_DESC1 adapter_desc{};
    m_adapter->GetDesc1(&adapter_desc);
    m_adapter_cache_key =
        (static_cast<uint64_t>(adapter_desc.VendorId) << 48) ^
        (static_cast<uint64_t>(adapter_desc.DeviceId) << 32) ^
        (static_cast<uint64_t>(adapter_desc.SubSysId) << 8) ^
        static_cast<uint64_t>(adapter_desc.Revision);
    char name_buf[128]{};
    WideCharToMultiByte(CP_UTF8, 0, adapter_desc.Description, -1, name_buf, sizeof(name_buf), nullptr, nullptr);
    m_device_name = name_buf;

    if (!m_device) {
        if (!throw_if_failed(
            api.create_device(m_adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&m_device)),
            "D3D12CreateDevice failed"
        )) return;
    }

    // 创建直接命令队列 (Direct Command Queue)
    D3D12_COMMAND_QUEUE_DESC queue_desc{};
    queue_desc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    queue_desc.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE;
    if (!throw_if_failed(m_device->CreateCommandQueue(&queue_desc, IID_PPV_ARGS(&m_queue)), "CreateCommandQueue failed")) return;

    // 创建通用命令分配器
    if (!throw_if_failed(
        m_device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&m_cmd_allocator)),
        "CreateCommandAllocator failed"
    )) return;

    // 创建帧同步栅栏与事件
    if (!throw_if_failed(m_device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&m_fence)), "CreateFence failed")) return;
    m_fence_event = CreateEvent(nullptr, FALSE, FALSE, nullptr);
    if (!m_fence_event) {
        KT_LOG_ERR("D3D12: CreateEvent for D3D12 fence failed");
        return;
    }

    // 创建描述符堆 (CBV / SRV / UAV)
    D3D12_DESCRIPTOR_HEAP_DESC heap_desc{};
    heap_desc.NumDescriptors = 256;
    heap_desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    heap_desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    if (!throw_if_failed(m_device->CreateDescriptorHeap(&heap_desc, IID_PPV_ARGS(&m_srv_uav_heap)), "CreateDescriptorHeap failed")) return;
    m_srv_uav_descriptor_size = m_device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);

    init_root_signatures(init_blit);
    if (init_blit) {
        init_blit_pso();
    }
    init_command_signature();
    m_valid = (m_compute_root_signature != nullptr) &&
              (!init_blit || (m_graphics_root_signature != nullptr && m_blit_pso != nullptr)) &&
              (m_dispatch_cmd_signature != nullptr);
}

D3D12Device::D3D12Device(ID3D12Device* external_device, ID3D12CommandQueue* external_queue)
    : m_device(external_device), m_queue(external_queue) {
    if (!m_device) return;

    m_device_name = "External D3D12 Device";
    if (m_queue) {
        if (!throw_if_failed(
                m_device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&m_cmd_allocator)),
                "CreateCommandAllocator (external) failed")) return;
        if (!throw_if_failed(m_device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&m_fence)),
                "CreateFence (external) failed")) return;
        m_fence_event = CreateEvent(nullptr, FALSE, FALSE, nullptr);
        if (!m_fence_event) {
            KT_LOG_ERR("D3D12: CreateEvent for external D3D12 fence failed");
            return;
        }
    }

    m_srv_uav_descriptor_size = m_device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    init_root_signatures(false);
    init_command_signature();
    m_valid = (m_compute_root_signature != nullptr);
}

D3D12Device::~D3D12Device() {
    if (m_valid && m_queue) wait_idle();
    if (m_fence_event) {
        CloseHandle(m_fence_event);
        m_fence_event = nullptr;
    }
}

void D3D12Device::init_root_signatures(bool init_blit) {
    const auto& api = d3d12_api();
    if (!m_device || !api.serialize_root_signature) return;
    // 1. 计算根签名 (Compute Root Signature)
    // 参数 0: Root SRV (t0: UiPrimitives)
    // 参数 1: Root SRV (t1: TileIndices)
    // 参数 2: Root SRV (t2: TileHeaders)
    // 参数 3: Root SRV (t3: DirtyTiles)
    // 参数 4: Descriptor Table (1 UAV: u0 OutputStorage)
    // 参数 5: Descriptor Table (1 SRV: t4 Atlas Texture)
    D3D12_ROOT_PARAMETER root_params[8]{};

    // t0
    root_params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    root_params[0].Descriptor.ShaderRegister = 0;
    root_params[0].Descriptor.RegisterSpace = 0;
    root_params[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    // t1
    root_params[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    root_params[1].Descriptor.ShaderRegister = 1;
    root_params[1].Descriptor.RegisterSpace = 0;
    root_params[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    // t2
    root_params[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    root_params[2].Descriptor.ShaderRegister = 2;
    root_params[2].Descriptor.RegisterSpace = 0;
    root_params[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    // t3 (DirtyTiles)
    root_params[3].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    root_params[3].Descriptor.ShaderRegister = 3;
    root_params[3].Descriptor.RegisterSpace = 0;
    root_params[3].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    // u0 Table
    D3D12_DESCRIPTOR_RANGE uav_range{};
    uav_range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_UAV;
    uav_range.NumDescriptors = 1;
    uav_range.BaseShaderRegister = 0;
    uav_range.RegisterSpace = 0;
    uav_range.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

    root_params[4].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    root_params[4].DescriptorTable.NumDescriptorRanges = 1;
    root_params[4].DescriptorTable.pDescriptorRanges = &uav_range;
    root_params[4].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    // t4..t7 Table (t4: R8 Glyph Atlas, t5: RGBA8 Color Atlas, t6: Scene Backdrop, t7: Blurred Backdrop)
    D3D12_DESCRIPTOR_RANGE srv_range{};
    srv_range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    srv_range.NumDescriptors = 4;
    srv_range.BaseShaderRegister = 4;
    srv_range.RegisterSpace = 0;
    srv_range.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

    root_params[5].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    root_params[5].DescriptorTable.NumDescriptorRanges = 1;
    root_params[5].DescriptorTable.pDescriptorRanges = &srv_range;
    root_params[5].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    root_params[6].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    root_params[6].Constants.Num32BitValues = 24;
    root_params[6].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    // t8 (Waveform 1D Heights StructuredBuffer)
    root_params[7].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    root_params[7].Descriptor.ShaderRegister = 8;
    root_params[7].Descriptor.RegisterSpace = 0;
    root_params[7].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    // 静态采样器 (Clamp s0)
    D3D12_STATIC_SAMPLER_DESC sampler{};
    sampler.Filter = D3D12_FILTER_MIN_MAG_LINEAR_MIP_POINT;
    sampler.AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    sampler.AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    sampler.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    sampler.ShaderRegister = 0;
    sampler.RegisterSpace = 0;
    sampler.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    D3D12_ROOT_SIGNATURE_DESC compute_sig_desc{};
    compute_sig_desc.NumParameters = 7;
    compute_sig_desc.pParameters = root_params;
    compute_sig_desc.NumStaticSamplers = 1;
    compute_sig_desc.pStaticSamplers = &sampler;
    compute_sig_desc.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;

    ComPtr<ID3DBlob> serialized_sig;
    ComPtr<ID3DBlob> error_blob;
    if (throw_if_failed(
            api.serialize_root_signature(&compute_sig_desc, D3D_ROOT_SIGNATURE_VERSION_1, &serialized_sig, &error_blob),
            "Serialize Compute Root Signature failed") && serialized_sig) {
        throw_if_failed(
            m_device->CreateRootSignature(0, serialized_sig->GetBufferPointer(), serialized_sig->GetBufferSize(), IID_PPV_ARGS(&m_compute_root_signature)),
            "Create Compute Root Signature failed"
        );
    }

    if (!init_blit) return;

    sampler.Filter = D3D12_FILTER_MIN_MAG_MIP_POINT;
    // 2. 图形根签名 (Graphics Blit Root Signature)
    D3D12_DESCRIPTOR_RANGE blit_srv_range{};
    blit_srv_range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    blit_srv_range.NumDescriptors = 1;
    blit_srv_range.BaseShaderRegister = 0;
    blit_srv_range.RegisterSpace = 0;
    blit_srv_range.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

    D3D12_ROOT_PARAMETER gfx_param{};
    gfx_param.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    gfx_param.DescriptorTable.NumDescriptorRanges = 1;
    gfx_param.DescriptorTable.pDescriptorRanges = &blit_srv_range;
    gfx_param.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    D3D12_ROOT_SIGNATURE_DESC gfx_sig_desc{};
    gfx_sig_desc.NumParameters = 1;
    gfx_sig_desc.pParameters = &gfx_param;
    gfx_sig_desc.NumStaticSamplers = 1;
    gfx_sig_desc.pStaticSamplers = &sampler;
    gfx_sig_desc.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

    serialized_sig.Reset();
    error_blob.Reset();
    if (throw_if_failed(
            api.serialize_root_signature(&gfx_sig_desc, D3D_ROOT_SIGNATURE_VERSION_1, &serialized_sig, &error_blob),
            "Serialize Graphics Root Signature failed") && serialized_sig) {
        throw_if_failed(
            m_device->CreateRootSignature(0, serialized_sig->GetBufferPointer(), serialized_sig->GetBufferSize(), IID_PPV_ARGS(&m_graphics_root_signature)),
            "Create Graphics Root Signature failed"
        );
    }
}

void D3D12Device::init_blit_pso() {
    D3D12_GRAPHICS_PIPELINE_STATE_DESC pso_desc{};
    pso_desc.pRootSignature = m_graphics_root_signature.Get();
    pso_desc.VS = { g_embedded_vs_blit, sizeof(g_embedded_vs_blit) };
    pso_desc.PS = { g_embedded_ps_blit, sizeof(g_embedded_ps_blit) };

    // 不透明渲染，直接覆盖
    pso_desc.BlendState.AlphaToCoverageEnable = FALSE;
    pso_desc.BlendState.IndependentBlendEnable = FALSE;
    pso_desc.BlendState.RenderTarget[0].BlendEnable = FALSE;
    pso_desc.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;

    pso_desc.SampleMask = UINT_MAX;
    pso_desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    pso_desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    pso_desc.DepthStencilState.DepthEnable = FALSE;
    pso_desc.DepthStencilState.StencilEnable = FALSE;
    pso_desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pso_desc.NumRenderTargets = 1;
    pso_desc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
    pso_desc.SampleDesc.Count = 1;

    throw_if_failed(
        m_device->CreateGraphicsPipelineState(&pso_desc, IID_PPV_ARGS(&m_blit_pso)),
        "CreateGraphicsPipelineState for Blit failed"
    );
}

void D3D12Device::init_command_signature() {
    D3D12_INDIRECT_ARGUMENT_DESC arg{};
    arg.Type = D3D12_INDIRECT_ARGUMENT_TYPE_DISPATCH;

    D3D12_COMMAND_SIGNATURE_DESC desc{};
    desc.ByteStride = sizeof(D3D12_DISPATCH_ARGUMENTS);
    desc.NumArgumentDescs = 1;
    desc.pArgumentDescs = &arg;

    throw_if_failed(
        m_device->CreateCommandSignature(&desc, nullptr, IID_PPV_ARGS(&m_dispatch_cmd_signature)),
        "CreateCommandSignature failed"
    );
}

std::unique_ptr<GpuBuffer> D3D12Device::create_buffer(const BufferDesc& desc) {
    return std::make_unique<D3D12Buffer>(m_device.Get(), desc);
}

std::unique_ptr<GpuTexture> D3D12Device::create_texture(const TextureDesc& desc) {
    return std::make_unique<D3D12Texture>(m_device.Get(), desc);
}

std::unique_ptr<ComputePipeline> D3D12Device::create_compute_pipeline(std::span<const uint8_t> bytecode) {
    return std::make_unique<D3D12ComputePipeline>(
        m_device.Get(), m_compute_root_signature.Get(), bytecode, m_adapter_cache_key);
}

std::shared_ptr<D3D12Device> D3D12Device::acquire_shared(
    bool prefer_warp, bool allow_warp, bool init_blit, void* target_window) {
    static std::mutex s_shared_mutex;
    static std::weak_ptr<D3D12Device> s_hw_device;
    static std::weak_ptr<D3D12Device> s_warp_device;

    std::lock_guard<std::mutex> lock(s_shared_mutex);
    auto& slot = prefer_warp ? s_warp_device : s_hw_device;
    if (auto existing = slot.lock()) {
        if (existing->is_valid() && SUCCEEDED(existing->get_native_device()->GetDeviceRemovedReason())) {
            return existing;
        }
        slot.reset();
    }
    auto created = std::make_shared<D3D12Device>(prefer_warp, allow_warp, init_blit, target_window);
    if (!created->is_valid()) {
        return nullptr;
    }
    slot = created;
    return created;
}

std::unique_ptr<CommandRecorder> D3D12Device::create_command_recorder() {
    return create_command_recorder(m_cmd_allocator.Get(), nullptr);
}

std::unique_ptr<CommandRecorder> D3D12Device::create_command_recorder(
    ID3D12CommandAllocator* allocator,
    ID3D12DescriptorHeap* srv_uav_heap_override) {
    return std::make_unique<D3D12CommandRecorder>(
        m_device.Get(),
        allocator,
        m_compute_root_signature.Get(),
        m_graphics_root_signature.Get(),
        m_blit_pso.Get(),
        m_dispatch_cmd_signature.Get(),
        srv_uav_heap_override ? srv_uav_heap_override : m_srv_uav_heap.Get(),
        m_srv_uav_descriptor_size
    );
}

std::unique_ptr<CommandRecorder> D3D12Device::wrap_external_command_list(
    ID3D12GraphicsCommandList* external_cmd_list,
    ID3D12DescriptorHeap* srv_uav_heap_override) {
    return std::make_unique<D3D12CommandRecorder>(
        m_device.Get(),
        external_cmd_list,
        m_graphics_root_signature.Get(),
        m_blit_pso.Get(),
        m_dispatch_cmd_signature.Get(),
        srv_uav_heap_override ? srv_uav_heap_override : m_srv_uav_heap.Get(),
        m_srv_uav_descriptor_size
    );
}

std::unique_ptr<Swapchain> D3D12Device::create_swapchain(void* native_window_handle, uint32_t width, uint32_t height, bool transparent) {
    if (!m_factory || !m_queue) return nullptr;
    std::lock_guard<std::mutex> lock(m_queue_mutex);
    return std::make_unique<D3D12Swapchain>(
        m_factory.Get(),
        m_device.Get(),
        m_queue.Get(),
        static_cast<HWND>(native_window_handle),
        width,
        height,
        transparent
    );
}

void D3D12Device::submit(std::unique_ptr<CommandRecorder> recorder) {
    if (!recorder || !m_queue) return;
    std::lock_guard<std::mutex> lock(m_queue_mutex);
    auto* d3d_rec = static_cast<D3D12CommandRecorder*>(recorder.get());
    ID3D12CommandList* raw_list = d3d_rec ? d3d_rec->get_native_list() : nullptr;
    if (!raw_list) return;
    ID3D12CommandList* lists[] = { raw_list };
    m_queue->ExecuteCommandLists(1, lists);
}

uint64_t D3D12Device::signal_fence() {
    if (!m_queue || !m_fence) return 0;
    std::lock_guard<std::mutex> lock(m_queue_mutex);
    m_fence_value++;
    if (!throw_if_failed(m_queue->Signal(m_fence.Get(), m_fence_value), "Queue Signal failed")) {
        return 0;
    }
    return m_fence_value;
}

void D3D12Device::wait_fence(uint64_t value) {
    if (value == 0 || !m_fence || !m_fence_event) return;
    if (m_fence->GetCompletedValue() < value) {
        std::lock_guard<std::mutex> lock(m_queue_mutex);
        if (m_fence->GetCompletedValue() < value) {
            if (!throw_if_failed(m_fence->SetEventOnCompletion(value, m_fence_event), "SetEventOnCompletion failed")) {
                return;
            }
            const DWORD wait_res = WaitForSingleObject(m_fence_event, 2000);
            if (wait_res != WAIT_OBJECT_0) {
                const HRESULT removed = m_device ? m_device->GetDeviceRemovedReason() : E_FAIL;
                KT_LOG_ERR("D3D12: wait_fence timeout/error (res=%lu, removed=0x%08lX)",
                           static_cast<unsigned long>(wait_res), static_cast<unsigned long>(removed));
            }
        }
    }
}

void D3D12Device::wait_idle() {
    if (!m_queue || !m_fence) return;
    wait_fence(signal_fence());
    if (m_cmd_allocator) {
        throw_if_failed(m_cmd_allocator->Reset(), "CommandAllocator Reset failed");
    }
}

} // namespace kernetile::hal::d3d12

namespace kernetile::hal {

std::unique_ptr<GraphicsDevice> create_d3d12_device(bool prefer_warp) {
    auto dev = std::make_unique<d3d12::D3D12Device>(prefer_warp);
    return dev->is_valid() ? std::move(dev) : nullptr;
}

} // namespace kernetile::hal
