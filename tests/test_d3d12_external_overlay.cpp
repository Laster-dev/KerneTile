#include "test_common.hpp"
#include "kernetile/renderer.hpp"
#include <ktui/ktui.hpp>
#include <ktui/app/d3d12_overlay_host.hpp>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

using Microsoft::WRL::ComPtr;

#define KT_CHECK(cond)                                                                             \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            std::fprintf(stderr, "CHECK FAILED at %s:%d: %s\n", __FILE__, __LINE__, #cond);        \
            std::exit(1);                                                                          \
        }                                                                                          \
    } while (false)

namespace {

struct HostD3D12Context {
    ComPtr<IDXGIFactory4> factory;
    ComPtr<ID3D12Device> device;
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList> cmd_list;
    ComPtr<ID3D12Fence> fence;
    HANDLE fence_event{nullptr};
    uint64_t fence_val{0};

    ~HostD3D12Context() {
        wait_idle();
        if (fence_event) CloseHandle(fence_event);
    }

    bool init() {
        if (FAILED(CreateDXGIFactory2(0, IID_PPV_ARGS(&factory)))) return false;
        ComPtr<IDXGIAdapter1> adapter;
        for (UINT i = 0; factory->EnumAdapters1(i, &adapter) != DXGI_ERROR_NOT_FOUND; ++i) {
            DXGI_ADAPTER_DESC1 desc{};
            adapter->GetDesc1(&desc);
            if ((desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) == 0 &&
                SUCCEEDED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device)))) {
                break;
            }
            adapter.Reset();
        }
        if (!device) {
            if (FAILED(factory->EnumWarpAdapter(IID_PPV_ARGS(&adapter)))) return false;
            if (FAILED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device)))) return false;
        }
        D3D12_COMMAND_QUEUE_DESC qd{};
        qd.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
        if (FAILED(device->CreateCommandQueue(&qd, IID_PPV_ARGS(&queue)))) return false;
        if (FAILED(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&allocator)))) return false;
        if (FAILED(device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, allocator.Get(), nullptr, IID_PPV_ARGS(&cmd_list)))) return false;
        cmd_list->Close();
        if (FAILED(device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence)))) return false;
        fence_event = CreateEvent(nullptr, FALSE, FALSE, nullptr);
        return fence_event != nullptr;
    }

    void wait_idle() {
        if (!queue || !fence || !fence_event) return;
        const uint64_t val = ++fence_val;
        if (SUCCEEDED(queue->Signal(fence.Get(), val)) && fence->GetCompletedValue() < val) {
            fence->SetEventOnCompletion(val, fence_event);
            WaitForSingleObject(fence_event, INFINITE);
        }
    }
};

struct HostRenderTarget {
    uint32_t width{0};
    uint32_t height{0};
    DXGI_FORMAT format{DXGI_FORMAT_R8G8B8A8_UNORM};
    ComPtr<ID3D12Resource> texture;
    ComPtr<ID3D12DescriptorHeap> rtv_heap;
    ComPtr<ID3D12Resource> readback;
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};
    UINT64 readback_bytes{0};
    D3D12_CPU_DESCRIPTOR_HANDLE rtv_handle{};

    bool init(ID3D12Device* dev, uint32_t w, uint32_t h, DXGI_FORMAT fmt = DXGI_FORMAT_R8G8B8A8_UNORM) {
        width = w;
        height = h;
        format = fmt;

        D3D12_HEAP_PROPERTIES def_heap{D3D12_HEAP_TYPE_DEFAULT};
        D3D12_RESOURCE_DESC tex_desc{};
        tex_desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        tex_desc.Width = w;
        tex_desc.Height = h;
        tex_desc.DepthOrArraySize = 1;
        tex_desc.MipLevels = 1;
        tex_desc.Format = fmt;
        tex_desc.SampleDesc.Count = 1;
        tex_desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
        if (FAILED(dev->CreateCommittedResource(&def_heap, D3D12_HEAP_FLAG_NONE, &tex_desc,
                                                D3D12_RESOURCE_STATE_PRESENT, nullptr, IID_PPV_ARGS(&texture)))) {
            return false;
        }

        D3D12_DESCRIPTOR_HEAP_DESC hd{};
        hd.NumDescriptors = 1;
        hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
        if (FAILED(dev->CreateDescriptorHeap(&hd, IID_PPV_ARGS(&rtv_heap)))) return false;
        rtv_handle = rtv_heap->GetCPUDescriptorHandleForHeapStart();
        dev->CreateRenderTargetView(texture.Get(), nullptr, rtv_handle);

        UINT64 total_bytes = 0;
        dev->GetCopyableFootprints(&tex_desc, 0, 1, 0, &footprint, nullptr, nullptr, &total_bytes);
        readback_bytes = total_bytes;

        D3D12_HEAP_PROPERTIES rb_heap{D3D12_HEAP_TYPE_READBACK};
        D3D12_RESOURCE_DESC rb_desc{};
        rb_desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        rb_desc.Width = total_bytes;
        rb_desc.Height = 1;
        rb_desc.DepthOrArraySize = 1;
        rb_desc.MipLevels = 1;
        rb_desc.Format = DXGI_FORMAT_UNKNOWN;
        rb_desc.SampleDesc.Count = 1;
        rb_desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        return SUCCEEDED(dev->CreateCommittedResource(&rb_heap, D3D12_HEAP_FLAG_NONE, &rb_desc,
                                                       D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&readback)));
    }

    void clear_to_present(HostD3D12Context& ctx, const float rgba[4]) {
        ctx.allocator->Reset();
        ctx.cmd_list->Reset(ctx.allocator.Get(), nullptr);

        D3D12_RESOURCE_BARRIER b{};
        b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        b.Transition.pResource = texture.Get();
        b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        b.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
        b.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
        ctx.cmd_list->ResourceBarrier(1, &b);

        ctx.cmd_list->ClearRenderTargetView(rtv_handle, rgba, 0, nullptr);

        b.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
        b.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
        ctx.cmd_list->ResourceBarrier(1, &b);

        ctx.cmd_list->Close();
        ID3D12CommandList* lists[] = {ctx.cmd_list.Get()};
        ctx.queue->ExecuteCommandLists(1, lists);
        ctx.wait_idle();
    }

    std::vector<uint8_t> readback_pixels(HostD3D12Context& ctx, D3D12_RESOURCE_STATES current_state = D3D12_RESOURCE_STATE_PRESENT) {
        ctx.allocator->Reset();
        ctx.cmd_list->Reset(ctx.allocator.Get(), nullptr);

        D3D12_RESOURCE_BARRIER b{};
        b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        b.Transition.pResource = texture.Get();
        b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        b.Transition.StateBefore = current_state;
        b.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
        if (current_state != D3D12_RESOURCE_STATE_COPY_SOURCE) {
            ctx.cmd_list->ResourceBarrier(1, &b);
        }

        D3D12_TEXTURE_COPY_LOCATION dst{readback.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT};
        dst.PlacedFootprint = footprint;
        D3D12_TEXTURE_COPY_LOCATION src{texture.Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
        ctx.cmd_list->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);

        if (current_state != D3D12_RESOURCE_STATE_COPY_SOURCE) {
            b.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_SOURCE;
            b.Transition.StateAfter = current_state;
            ctx.cmd_list->ResourceBarrier(1, &b);
        }

        ctx.cmd_list->Close();
        ID3D12CommandList* lists[] = {ctx.cmd_list.Get()};
        ctx.queue->ExecuteCommandLists(1, lists);
        ctx.wait_idle();

        std::vector<uint8_t> pixels(static_cast<size_t>(width) * height * 4u);
        uint8_t* mapped = nullptr;
        D3D12_RANGE range{0, static_cast<SIZE_T>(readback_bytes)};
        KT_CHECK(SUCCEEDED(readback->Map(0, &range, reinterpret_cast<void**>(&mapped))));
        for (uint32_t y = 0; y < height; ++y) {
            std::memcpy(pixels.data() + static_cast<size_t>(y) * width * 4u,
                        mapped + static_cast<size_t>(y) * footprint.Footprint.RowPitch,
                        static_cast<size_t>(width) * 4u);
        }
        D3D12_RANGE empty_range{0, 0};
        readback->Unmap(0, &empty_range);
        return pixels;
    }
};

void check_pixel_near(const std::vector<uint8_t>& fb, uint32_t w, uint32_t x, uint32_t y,
                      uint8_t er, uint8_t eg, uint8_t eb, uint8_t ea, int tol = 4) {
    const size_t idx = (static_cast<size_t>(y) * w + x) * 4u;
    const int dr = std::abs(static_cast<int>(fb[idx + 0]) - er);
    const int dg = std::abs(static_cast<int>(fb[idx + 1]) - eg);
    const int db = std::abs(static_cast<int>(fb[idx + 2]) - eb);
    const int da = std::abs(static_cast<int>(fb[idx + 3]) - ea);
    if (dr > tol || dg > tol || db > tol || da > tol) {
        std::fprintf(stderr, "Pixel (%u,%u) mismatch: got (%u,%u,%u,%u), expected (%u,%u,%u,%u), tol=%d\n",
                     x, y, fb[idx + 0], fb[idx + 1], fb[idx + 2], fb[idx + 3], er, eg, eb, ea, tol);
        std::exit(1);
    }
}

void test_renderer_managed_and_static_overlay(HostD3D12Context& ctx) {
    std::printf("[1/4] Testing KerneTileRenderer external D3D12 overlay (managed cmd_list + alpha blend + static cache)...\n");
    constexpr uint32_t kW = 320;
    constexpr uint32_t kH = 240;

    HostRenderTarget rt;
    KT_CHECK(rt.init(ctx.device.Get(), kW, kH, DXGI_FORMAT_R8G8B8A8_UNORM));

    kernetile::RendererConfig cfg;
    cfg.width = kW;
    cfg.height = kH;
    cfg.enable_dithering = false;
    auto renderer = kernetile::KerneTileRenderer::create(cfg);
    KT_CHECK(renderer != nullptr);

    kernetile::ExternalD3D12Target target{};
    target.device = ctx.device.Get();
    target.command_queue = ctx.queue.Get();
    target.rtv_format = static_cast<uint32_t>(DXGI_FORMAT_R8G8B8A8_UNORM);
    target.frame_count = 2;
    renderer->set_external_d3d12_target(target);
    KT_CHECK(renderer->external_d3d12_ready());

    // 1. 宿主模拟游戏帧绘制蓝色背景
    const float game_blue[4] = {0.20f, 0.40f, 0.80f, 1.0f}; // ~(51, 102, 204, 255)
    rt.clear_to_present(ctx, game_blue);

    // 2. 在 Present 前叠加上实心红色矩形与 50% 半透明绿色矩形
    renderer->begin_frame();
    renderer->draw_rect(kernetile::math::Rect{16.0f, 16.0f, 80.0f, 80.0f},
                        kernetile::math::Color{1.0f, 0.0f, 0.0f, 1.0f});
    renderer->draw_rect(kernetile::math::Rect{100.0f, 16.0f, 180.0f, 80.0f},
                        kernetile::math::Color{0.0f, 1.0f, 0.0f, 0.5f});
    renderer->end_frame();

    kernetile::ExternalD3D12DrawParams draw{};
    draw.back_buffer = rt.texture.Get();
    draw.rtv_handle = static_cast<uintptr_t>(rt.rtv_handle.ptr);
    draw.state_before = D3D12_RESOURCE_STATE_PRESENT;
    draw.state_after = D3D12_RESOURCE_STATE_PRESENT;
    draw.transition_back_buffer = true;
    KT_CHECK(renderer->present_external_d3d12_frame(draw));
    ctx.wait_idle();

    auto fb1 = rt.readback_pixels(ctx, D3D12_RESOURCE_STATE_PRESENT);
    check_pixel_near(fb1, kW, 8, 8, 51, 102, 204, 255, 2);       // 未绘制区域必须完整保留游戏背景
    check_pixel_near(fb1, kW, 48, 48, 255, 0, 0, 255, 2);       // 不透明红块
    check_pixel_near(fb1, kW, 140, 48, 26, 179, 102, 255, 4);   // 50% 绿与蓝背景预乘混合: (0.5*0+0.5*51, 0.5*255+0.5*102, 0.5*0+0.5*204)

    // 3. 静态 UI 缓存验证：宿主游戏刷新为红色背景，UI 无需 begin_frame/end_frame，直接叠加缓存结果
    const float game_red[4] = {0.80f, 0.20f, 0.20f, 1.0f}; // ~(204, 51, 51, 255)
    rt.clear_to_present(ctx, game_red);
    KT_CHECK(renderer->present_external_d3d12_frame(draw));
    ctx.wait_idle();

    auto fb2 = rt.readback_pixels(ctx, D3D12_RESOURCE_STATE_PRESENT);
    check_pixel_near(fb2, kW, 8, 8, 204, 51, 51, 255, 2);       // 新游戏背景
    check_pixel_near(fb2, kW, 140, 48, 102, 153, 26, 255, 4);   // 50% 绿与新红背景混合: (0.5*204, 127.5+25.5, 0.5*51)
}

void test_renderer_external_command_list(HostD3D12Context& ctx) {
    std::printf("[2/4] Testing KerneTileRenderer external command_list injection mode...\n");
    constexpr uint32_t kW = 256;
    constexpr uint32_t kH = 192;

    HostRenderTarget rt;
    KT_CHECK(rt.init(ctx.device.Get(), kW, kH, DXGI_FORMAT_R8G8B8A8_UNORM));

    kernetile::RendererConfig cfg;
    cfg.width = kW;
    cfg.height = kH;
    cfg.enable_dithering = false;
    auto renderer = kernetile::KerneTileRenderer::create(cfg);

    kernetile::ExternalD3D12Target target{};
    target.device = ctx.device.Get();
    target.command_queue = nullptr; // 故意不传 Queue，验证纯外部 CommandList 录制路径
    target.rtv_format = static_cast<uint32_t>(DXGI_FORMAT_R8G8B8A8_UNORM);
    target.frame_count = 3;
    renderer->set_external_d3d12_target(target);
    KT_CHECK(renderer->external_d3d12_ready());

    ctx.allocator->Reset();
    ctx.cmd_list->Reset(ctx.allocator.Get(), nullptr);

    D3D12_RESOURCE_BARRIER b{};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition.pResource = rt.texture.Get();
    b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    b.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
    b.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
    ctx.cmd_list->ResourceBarrier(1, &b);

    const float game_green[4] = {0.10f, 0.70f, 0.30f, 1.0f}; // ~(26, 179, 77, 255)
    ctx.cmd_list->ClearRenderTargetView(rt.rtv_handle, game_green, 0, nullptr);

    renderer->begin_frame();
    renderer->draw_rect(kernetile::math::Rect{40.0f, 40.0f, 120.0f, 100.0f},
                        kernetile::math::Color{0.0f, 0.0f, 1.0f, 0.5f});
    renderer->end_frame();

    kernetile::ExternalD3D12DrawParams draw{};
    draw.command_list = ctx.cmd_list.Get();
    draw.back_buffer = rt.texture.Get();
    draw.rtv_handle = static_cast<uintptr_t>(rt.rtv_handle.ptr);
    draw.state_before = D3D12_RESOURCE_STATE_RENDER_TARGET;
    draw.state_after = D3D12_RESOURCE_STATE_PRESENT;
    draw.transition_back_buffer = true;
    KT_CHECK(renderer->present_external_d3d12_frame(draw));

    ctx.cmd_list->Close();
    ID3D12CommandList* lists[] = {ctx.cmd_list.Get()};
    ctx.queue->ExecuteCommandLists(1, lists);
    ctx.wait_idle();

    auto fb = rt.readback_pixels(ctx, D3D12_RESOURCE_STATE_PRESENT);
    check_pixel_near(fb, kW, 10, 10, 26, 179, 77, 255, 2);
    check_pixel_near(fb, kW, 80, 70, 13, 89, 166, 255, 4); // 50% 蓝 + 50% (26, 179, 77)
}

void test_bgra_format_overlay(HostD3D12Context& ctx) {
    std::printf("[3/4] Testing BGRA8_UNORM swapchain format compatibility...\n");
    constexpr uint32_t kW = 192;
    constexpr uint32_t kH = 192;

    HostRenderTarget rt;
    KT_CHECK(rt.init(ctx.device.Get(), kW, kH, DXGI_FORMAT_B8G8R8A8_UNORM));

    kernetile::RendererConfig cfg;
    cfg.width = kW;
    cfg.height = kH;
    cfg.enable_dithering = false;
    auto renderer = kernetile::KerneTileRenderer::create(cfg);

    kernetile::ExternalD3D12Target target{};
    target.device = ctx.device.Get();
    target.command_queue = ctx.queue.Get();
    target.rtv_format = static_cast<uint32_t>(DXGI_FORMAT_B8G8R8A8_UNORM);
    renderer->set_external_d3d12_target(target);
    KT_CHECK(renderer->external_d3d12_ready());

    const float bg[4] = {0.20f, 0.40f, 0.80f, 1.0f}; // B=204, G=102, R=51
    rt.clear_to_present(ctx, bg);

    renderer->begin_frame();
    renderer->draw_rect(kernetile::math::Rect{32.0f, 32.0f, 96.0f, 96.0f},
                        kernetile::math::Color{1.0f, 0.0f, 0.0f, 1.0f});
    renderer->end_frame();

    kernetile::ExternalD3D12DrawParams draw{};
    draw.back_buffer = rt.texture.Get();
    draw.rtv_handle = static_cast<uintptr_t>(rt.rtv_handle.ptr);
    KT_CHECK(renderer->present_external_d3d12_frame(draw));
    ctx.wait_idle();

    auto fb = rt.readback_pixels(ctx, D3D12_RESOURCE_STATE_PRESENT);
    // BGRA 内存布局: byte0=B, byte1=G, byte2=R, byte3=A
    check_pixel_near(fb, kW, 8, 8, 204, 102, 51, 255, 2);
    check_pixel_near(fb, kW, 64, 64, 0, 0, 255, 255, 2);
}

void test_ktui_overlay_host(HostD3D12Context& ctx) {
    std::printf("[4/4] Testing ktui::D3D12OverlayHost widgets, transparent background & WndProc routing...\n");
    constexpr uint32_t kW = 400;
    constexpr uint32_t kH = 300;

    HostRenderTarget rt;
    KT_CHECK(rt.init(ctx.device.Get(), kW, kH, DXGI_FORMAT_R8G8B8A8_UNORM));

    ktui::D3D12OverlayHost host;
    ktui::D3D12OverlayInitDesc init_desc{};
    init_desc.d3d12.device = ctx.device.Get();
    init_desc.d3d12.command_queue = ctx.queue.Get();
    init_desc.d3d12.rtv_format = static_cast<uint32_t>(DXGI_FORMAT_R8G8B8A8_UNORM);
    init_desc.width = kW;
    init_desc.height = kH;
    init_desc.dpi_scale = 1.0f;
    init_desc.transparent_background = true;
    KT_CHECK(host.init(init_desc));
    KT_CHECK(host.is_ready());

    int click_count = 0;
    host.set_content(ktui::ZStack {
        .children = {
            ktui::Align {
                .alignment = ktui::Alignment::top_left(),
                .child = ktui::Padding {
                    .insets = ktui::EdgeInsets(20.0f),
                    .child = ktui::Button {
                        .text = "Hook Overlay Button",
                        .variant = ktui::ButtonVariant::Accent,
                        .on_click = [&click_count]() { ++click_count; }
                    }
                }
            }
        }
    });

    const float game_bg[4] = {0.15f, 0.30f, 0.60f, 1.0f}; // ~(38, 77, 153, 255)
    rt.clear_to_present(ctx, game_bg);

    kernetile::ExternalD3D12DrawParams draw{};
    draw.back_buffer = rt.texture.Get();
    draw.rtv_handle = static_cast<uintptr_t>(rt.rtv_handle.ptr);
    draw.state_before = D3D12_RESOURCE_STATE_PRESENT;
    draw.state_after = D3D12_RESOURCE_STATE_PRESENT;
    draw.transition_back_buffer = true;
    KT_CHECK(host.render(draw));
    ctx.wait_idle();

    auto fb = rt.readback_pixels(ctx, D3D12_RESOURCE_STATE_PRESENT);
    // 右下角空白处应透出底层游戏画面
    check_pixel_near(fb, kW, 350, 260, 38, 77, 153, 255, 2);
    // 左上角按钮区域 (20..140, 20..52) 应被 KTUI Accent 按钮覆盖，不再是背景色
    const size_t btn_idx = (static_cast<size_t>(36) * kW + 60) * 4u;
    KT_CHECK(std::abs(static_cast<int>(fb[btn_idx + 0]) - 38) > 10 ||
             std::abs(static_cast<int>(fb[btn_idx + 1]) - 77) > 10 ||
             std::abs(static_cast<int>(fb[btn_idx + 2]) - 153) > 10);

    // 验证 WndProc 消息路由与 want_capture_mouse() 穿透判断
    KT_CHECK(!host.handle_wndproc(nullptr, WM_MOUSEMOVE, 0, MAKELPARAM(350, 260)));
    KT_CHECK(!host.want_capture_mouse());

    KT_CHECK(host.handle_wndproc(nullptr, WM_MOUSEMOVE, 0, MAKELPARAM(60, 36)));
    KT_CHECK(host.want_capture_mouse());

    KT_CHECK(host.handle_wndproc(nullptr, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(60, 36)));
    KT_CHECK(host.handle_wndproc(nullptr, WM_LBUTTONUP, 0, MAKELPARAM(60, 36)));
    KT_CHECK(click_count == 1);
}

} // namespace

int main() {
    configure_test_environment();
    HostD3D12Context ctx;
    if (!ctx.init()) {
        std::printf("D3D12 unavailable on this machine, skipping.\n");
        return 0;
    }

    test_renderer_managed_and_static_overlay(ctx);
    test_renderer_external_command_list(ctx);
    test_bgra_format_overlay(ctx);
    test_ktui_overlay_host(ctx);

    std::printf("All D3D12 external overlay tests passed!\n");
    return 0;
}
