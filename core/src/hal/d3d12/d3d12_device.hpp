#pragma once

#include "kernetile/hal/hal.hpp"
#include "d3d12_common.hpp"
#include <memory>
#include <mutex>
#include <vector>

namespace kernetile::hal::d3d12 {

class D3D12Device final : public GraphicsDevice {
public:
    explicit D3D12Device(bool prefer_warp, bool allow_warp = true, bool init_blit = true, void* target_window = nullptr);
    D3D12Device(ID3D12Device* external_device, ID3D12CommandQueue* external_queue = nullptr);
    ~D3D12Device() override;

    // 进程级共享 D3D12Device（所有窗口共享唯一 ID3D12Device + ID3D12CommandQueue + RootSignature + Fence，
    // 消除每窗口重复创建 CommandQueue 导致的 ~15-25 MB WDDM 驱动内存开销）
    [[nodiscard]] static std::shared_ptr<D3D12Device> acquire_shared(
        bool prefer_warp, bool allow_warp = true, bool init_blit = false, void* target_window = nullptr);

    [[nodiscard]] std::unique_ptr<GpuBuffer> create_buffer(const BufferDesc& desc) override;
    [[nodiscard]] std::unique_ptr<GpuTexture> create_texture(const TextureDesc& desc) override;
    [[nodiscard]] std::unique_ptr<ComputePipeline> create_compute_pipeline(
        std::span<const uint8_t> bytecode) override;

    [[nodiscard]] std::unique_ptr<CommandRecorder> create_command_recorder() override;
    [[nodiscard]] std::unique_ptr<CommandRecorder> create_command_recorder(
        ID3D12CommandAllocator* allocator,
        ID3D12DescriptorHeap* srv_uav_heap_override = nullptr);
    [[nodiscard]] std::unique_ptr<CommandRecorder> wrap_external_command_list(
        ID3D12GraphicsCommandList* external_cmd_list,
        ID3D12DescriptorHeap* srv_uav_heap_override = nullptr);
    [[nodiscard]] std::unique_ptr<Swapchain> create_swapchain(
        void* native_window_handle, 
        uint32_t width, 
        uint32_t height,
        bool transparent = false) override;

    void submit(std::unique_ptr<CommandRecorder> recorder) override;
    void wait_idle() override;
    [[nodiscard]] uint64_t signal_fence();
    void wait_fence(uint64_t value);
    [[nodiscard]] std::string_view get_device_name() const noexcept override { return m_device_name; }

    [[nodiscard]] ID3D12Device* get_native_device() const noexcept { return m_device.Get(); }
    [[nodiscard]] ID3D12CommandQueue* get_native_queue() const noexcept { return m_queue.Get(); }
    [[nodiscard]] uint32_t get_srv_uav_descriptor_size() const noexcept { return m_srv_uav_descriptor_size; }
    [[nodiscard]] bool is_valid() const noexcept { return m_valid; }

    void execute_command_list(ID3D12CommandList* list) {
        std::lock_guard<std::mutex> lock(m_queue_mutex);
        if (m_queue && list) {
            ID3D12CommandList* lists[] = { list };
            m_queue->ExecuteCommandLists(1, lists);
        }
    }

private:
    void init_root_signatures(bool init_blit);
    void init_blit_pso();
    void init_command_signature();

    std::string m_device_name;
    uint64_t m_adapter_cache_key{0};
    ComPtr<IDXGIFactory4> m_factory;
    ComPtr<IDXGIAdapter1> m_adapter;
    ComPtr<ID3D12Device> m_device;
    ComPtr<ID3D12CommandQueue> m_queue;
    ComPtr<ID3D12CommandAllocator> m_cmd_allocator;
    ComPtr<ID3D12Fence> m_fence;
    HANDLE m_fence_event{nullptr};
    uint64_t m_fence_value{0};

    // 根签名与固定管线
    ComPtr<ID3D12RootSignature> m_compute_root_signature;
    ComPtr<ID3D12RootSignature> m_graphics_root_signature;
    ComPtr<ID3D12PipelineState> m_blit_pso;
    ComPtr<ID3D12CommandSignature> m_dispatch_cmd_signature;

    // 共享描述符堆 (CBV / SRV / UAV)
    ComPtr<ID3D12DescriptorHeap> m_srv_uav_heap;
    uint32_t m_srv_uav_descriptor_size{0};
    mutable std::mutex m_queue_mutex;
    bool m_valid{false};
};

} // namespace kernetile::hal::d3d12
