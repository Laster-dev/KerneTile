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

#include <ktui/ktui.hpp>
#include <ktui/app/d3d12_overlay_host.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>

using Microsoft::WRL::ComPtr;

namespace {

// 模拟“宿主游戏”的自建 D3D12 环境 + SwapChain（类似实际游戏的渲染引擎）
struct SimulatedGameHost {
    static constexpr uint32_t kBufferCount = 2;

    HWND hwnd{nullptr};
    uint32_t width{1280};
    uint32_t height{720};

    ComPtr<IDXGIFactory4> factory;
    ComPtr<ID3D12Device> device;
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<IDXGISwapChain3> swapchain;
    ComPtr<ID3D12DescriptorHeap> rtv_heap;
    UINT rtv_stride{0};
    ComPtr<ID3D12Resource> back_buffers[kBufferCount];
    ComPtr<ID3D12CommandAllocator> allocators[kBufferCount];
    ComPtr<ID3D12GraphicsCommandList> cmd_list;
    ComPtr<ID3D12Fence> fence;
    HANDLE fence_event{nullptr};
    uint64_t fence_values[kBufferCount]{};
    uint64_t next_fence{1};

    ktui::D3D12OverlayHost overlay;
    bool overlay_visible{true};

    bool init(HWND window_handle, uint32_t w, uint32_t h) {
        hwnd = window_handle;
        width = std::max(1u, w);
        height = std::max(1u, h);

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

        DXGI_SWAP_CHAIN_DESC1 sd{};
        sd.Width = width;
        sd.Height = height;
        sd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        sd.SampleDesc.Count = 1;
        sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sd.BufferCount = kBufferCount;
        sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        ComPtr<IDXGISwapChain1> sc1;
        if (FAILED(factory->CreateSwapChainForHwnd(queue.Get(), hwnd, &sd, nullptr, nullptr, &sc1))) return false;
        if (FAILED(sc1.As(&swapchain))) return false;

        D3D12_DESCRIPTOR_HEAP_DESC hd{};
        hd.NumDescriptors = kBufferCount;
        hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
        if (FAILED(device->CreateDescriptorHeap(&hd, IID_PPV_ARGS(&rtv_heap)))) return false;
        rtv_stride = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
        create_rtvs();

        for (uint32_t i = 0; i < kBufferCount; ++i) {
            if (FAILED(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&allocators[i])))) return false;
        }
        if (FAILED(device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, allocators[0].Get(), nullptr, IID_PPV_ARGS(&cmd_list)))) return false;
        cmd_list->Close();

        if (FAILED(device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence)))) return false;
        fence_event = CreateEvent(nullptr, FALSE, FALSE, nullptr);
        return fence_event != nullptr;
    }

    void create_rtvs() {
        D3D12_CPU_DESCRIPTOR_HANDLE h = rtv_heap->GetCPUDescriptorHandleForHeapStart();
        for (uint32_t i = 0; i < kBufferCount; ++i) {
            back_buffers[i].Reset();
            swapchain->GetBuffer(i, IID_PPV_ARGS(&back_buffers[i]));
            device->CreateRenderTargetView(back_buffers[i].Get(), nullptr, h);
            h.ptr += rtv_stride;
        }
    }

    void wait_gpu() {
        if (!queue || !fence || !fence_event) return;
        const uint64_t v = next_fence++;
        if (SUCCEEDED(queue->Signal(fence.Get(), v)) && fence->GetCompletedValue() < v) {
            fence->SetEventOnCompletion(v, fence_event);
            WaitForSingleObject(fence_event, INFINITE);
        }
    }

    void resize(uint32_t w, uint32_t h) {
        if (w == 0 || h == 0 || (w == width && h == height)) return;
        wait_gpu();
        for (auto& bb : back_buffers) bb.Reset();
        width = w;
        height = h;
        swapchain->ResizeBuffers(kBufferCount, w, h, DXGI_FORMAT_R8G8B8A8_UNORM, 0);
        create_rtvs();
        overlay.resize(w, h);
    }

    ~SimulatedGameHost() {
        overlay.shutdown();
        wait_gpu();
        if (fence_event) CloseHandle(fence_event);
    }
};

} // namespace

int main(int argc, char** argv) {
    int max_frames = 0;
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--smoke") {
            max_frames = 5; // 供自动化快速冒烟测试
        }
    }

    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    SimulatedGameHost host;

    WNDCLASSEXW wc{sizeof(wc)};
    wc.lpfnWndProc = [](HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) -> LRESULT {
        auto* h = reinterpret_cast<SimulatedGameHost*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (msg == WM_NCCREATE) {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        } else if (h) {
            if (msg == WM_KEYDOWN && wp == VK_INSERT) {
                h->overlay_visible = !h->overlay_visible;
                return 0;
            }
            if (h->overlay_visible && h->overlay.handle_wndproc(hwnd, msg, wp, lp)) {
                return 0; // UI 消费了该输入，不再透传给“游戏”
            }
            if (msg == WM_SIZE && wp != SIZE_MINIMIZED) {
                h->resize(LOWORD(lp), HIWORD(lp));
            } else if (msg == WM_DESTROY) {
                PostQuitMessage(0);
                return 0;
            }
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    };
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"KTUI_D3D12_Overlay_Demo";
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    RegisterClassExW(&wc);

    RECT wr{0, 0, 1280, 720};
    AdjustWindowRectEx(&wr, WS_OVERLAPPEDWINDOW, FALSE, 0);
    HWND hwnd = CreateWindowExW(
        0, wc.lpszClassName, L"KerneTile + KTUI External D3D12 Present-Hook Overlay Demo (INSERT toggles UI)",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
        wr.right - wr.left, wr.bottom - wr.top, nullptr, nullptr, wc.hInstance, &host);
    if (!hwnd) return 1;

    RECT client{};
    GetClientRect(hwnd, &client);
    if (!host.init(hwnd, static_cast<uint32_t>(client.right - client.left),
                   static_cast<uint32_t>(client.bottom - client.top))) {
        std::fprintf(stderr, "Failed to init SimulatedGameHost D3D12.\n");
        return 1;
    }

    // 初始化 KTUI External D3D12 Overlay（注入游戏已有 Device 与 CommandQueue）
    ktui::D3D12OverlayInitDesc ov_desc{};
    ov_desc.hwnd = hwnd;
    ov_desc.d3d12.device = host.device.Get();
    ov_desc.d3d12.command_queue = host.queue.Get();
    ov_desc.d3d12.rtv_format = static_cast<uint32_t>(DXGI_FORMAT_R8G8B8A8_UNORM);
    ov_desc.d3d12.frame_count = SimulatedGameHost::kBufferCount;
    ov_desc.width = host.width;
    ov_desc.height = host.height;
    ov_desc.transparent_background = true;
    if (!host.overlay.init(ov_desc)) {
        std::fprintf(stderr, "Failed to init KTUI D3D12OverlayHost.\n");
        return 1;
    }

    ktui::Property<int> click_count{0};
    ktui::Property<bool> god_mode{false};
    ktui::Property<float> hud_opacity{0.82f};
    ktui::Property<std::string> status_text{"点击次数: 0 | 按 INSERT 显示/隐藏浮层"};

    host.overlay.set_content(ktui::ZStack {
        .children = {
            ktui::Align {
                .alignment = ktui::Alignment::top_left(),
                .child = ktui::Padding {
                    .insets = ktui::EdgeInsets(24.0f),
                    .child = ktui::Box {
                        .width = 340.0f,
                        .background_color = ktui::Color{0.10f, 0.12f, 0.16f, 0.84f},
                        .border_color = ktui::Color{1.0f, 1.0f, 1.0f, 0.16f},
                        .border_width = 1.0f,
                        .corner_radius = 10.0f,
                        .padding = ktui::EdgeInsets(16.0f),
                        .child = ktui::VStack {
                            .align_items = ktui::AlignItems::Stretch,
                            .spacing = 10.0f,
                            .children = {
                                ktui::Text {
                                    .text = "KTUI Present-Hook Overlay",
                                    .font_size = 18.0f,
                                    .color = ktui::Color::white(),
                                    .font_weight = ktui::FontWeight::SemiBold
                                },
                                ktui::Text {
                                    .font_size = 13.0f,
                                    .color = ktui::Color{0.78f, 0.84f, 0.94f, 1.0f}
                                }.bind(&ktui::RenderText::set_text, status_text),
                                ktui::HStack {
                                    .align_items = ktui::AlignItems::Center,
                                    .spacing = 10.0f,
                                    .children = {
                                        ktui::Text { .text = "模拟功能开关", .font_size = 13.5f, .color = ktui::Color::white() },
                                        ktui::ToggleSwitch {
                                            .checked = god_mode.get(),
                                            .on_change = [&god_mode](bool v) { god_mode.set(v); }
                                        }
                                    }
                                },
                                ktui::Slider {
                                    .value = hud_opacity.get(),
                                    .min_value = 0.2f,
                                    .max_value = 1.0f,
                                    .on_change = [&hud_opacity](float v) { hud_opacity.set(v); }
                                },
                                ktui::Button {
                                    .text = "测试交互 (+1)",
                                    .variant = ktui::ButtonVariant::Accent,
                                    .on_click = [&]() {
                                        click_count.set(click_count.get() + 1);
                                        status_text.set("点击次数: " + std::to_string(click_count.get()) +
                                                        (god_mode.get() ? " | 开关: ON" : " | 开关: OFF"));
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    });

    if (max_frames == 0) {
        ShowWindow(hwnd, SW_SHOW);
    }

    auto t0 = std::chrono::steady_clock::now();
    int frame_num = 0;
    MSG msg{};
    bool running = true;
    while (running) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                running = false;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (!running) break;

        // 1. 宿主游戏正常渲染自己的帧画面（动态色彩 + 移动的亮色“游戏方块”）
        const UINT idx = host.swapchain->GetCurrentBackBufferIndex();
        if (host.fence->GetCompletedValue() < host.fence_values[idx]) {
            host.fence->SetEventOnCompletion(host.fence_values[idx], host.fence_event);
            WaitForSingleObject(host.fence_event, INFINITE);
        }
        host.allocators[idx]->Reset();
        host.cmd_list->Reset(host.allocators[idx].Get(), nullptr);

        D3D12_RESOURCE_BARRIER b{};
        b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        b.Transition.pResource = host.back_buffers[idx].Get();
        b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        b.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
        b.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
        host.cmd_list->ResourceBarrier(1, &b);

        const float sec = std::chrono::duration<float>(std::chrono::steady_clock::now() - t0).count();
        const float bg[4] = {
            0.15f + 0.10f * std::sin(sec * 1.1f),
            0.22f + 0.12f * std::sin(sec * 1.7f + 1.0f),
            0.38f + 0.15f * std::cos(sec * 0.9f),
            1.0f
        };
        D3D12_CPU_DESCRIPTOR_HANDLE rtv = host.rtv_heap->GetCPUDescriptorHandleForHeapStart();
        rtv.ptr += static_cast<SIZE_T>(idx) * host.rtv_stride;
        host.cmd_list->ClearRenderTargetView(rtv, bg, 0, nullptr);

        // 画几个移动的矩形模拟游戏内物体穿过 UI 背后
        const LONG cx = static_cast<LONG>((0.5f + 0.35f * std::sin(sec * 1.3f)) * static_cast<float>(host.width));
        const LONG cy = static_cast<LONG>((0.5f + 0.35f * std::cos(sec * 0.9f)) * static_cast<float>(host.height));
        D3D12_RECT game_rect{std::max<LONG>(0, cx - 160), std::max<LONG>(0, cy - 90),
                              std::min<LONG>(static_cast<LONG>(host.width), cx + 160),
                              std::min<LONG>(static_cast<LONG>(host.height), cy + 90)};
        const float accent[4] = {0.92f, 0.45f, 0.18f, 1.0f};
        host.cmd_list->ClearRenderTargetView(rtv, accent, 1, &game_rect);

        b.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
        b.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
        host.cmd_list->ResourceBarrier(1, &b);
        host.cmd_list->Close();

        ID3D12CommandList* lists[] = {host.cmd_list.Get()};
        host.queue->ExecuteCommandLists(1, lists);

        // 2. 在游戏调用 Present() 前的最后一瞬间，“截胡”并将 KTUI 叠加画到同一个 BackBuffer 上！
        if (host.overlay_visible) {
            kernetile::ExternalD3D12DrawParams ov_draw{};
            ov_draw.back_buffer = host.back_buffers[idx].Get();
            ov_draw.rtv_handle = static_cast<uintptr_t>(rtv.ptr);
            ov_draw.state_before = D3D12_RESOURCE_STATE_PRESENT;
            ov_draw.state_after = D3D12_RESOURCE_STATE_PRESENT;
            ov_draw.transition_back_buffer = true;
            host.overlay.render(ov_draw);
        }

        // 3. 宿主执行原始 Present
        host.swapchain->Present(max_frames > 0 ? 0 : 1, 0);
        host.fence_values[idx] = host.next_fence++;
        host.queue->Signal(host.fence.Get(), host.fence_values[idx]);

        if (max_frames > 0 && ++frame_num >= max_frames) {
            break;
        }
    }
    return 0;
}
