#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3d9.h>
#include <d3d9on12.h>
#include <d3d11_1.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <wrl/client.h>

#include <ktui/ktui.hpp>
#include <ktui/app/dx_overlay_host.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

using Microsoft::WRL::ComPtr;

namespace {

struct SimTarget {
    float x{0.0f};
    float y{0.0f};
    float w{64.0f};
    float h{96.0f};
    float vx{120.0f};
    float vy{75.0f};
    std::string label;
    ktui::Color color;
};

// 轻量 2D 框选叠加绘制控件：在宿主场景上实时画方框 + 标签，演示纯叠加层绘制
class RenderBoxOverlayCanvas : public ktui::RenderBox {
public:
    void set_targets(const std::vector<SimTarget>* targets) { m_targets = targets; }
    void set_enabled(bool enabled) {
        if (m_enabled != enabled) {
            m_enabled = enabled;
            mark_needs_paint();
        }
    }
    void set_highlight_mode(bool highlight) {
        if (m_highlight != highlight) {
            m_highlight = highlight;
            mark_needs_paint();
        }
    }
    void trigger_repaint() { mark_needs_paint(); }

    void perform_layout() override {
        set_size(m_constraints.biggest());
    }

    bool hit_test(ktui::HitTestResult&, ktui::PointF) override {
        return false; // 框选层始终透传鼠标，不阻挡游戏交互
    }

    void paint(ktui::PaintContext& ctx) override {
        if (!m_enabled || !m_targets) return;
        for (const auto& t : *m_targets) {
            const ktui::Rect r = ktui::Rect::from_xywh(t.x, t.y, t.w, t.h);
            const ktui::Color box_col = m_highlight
                ? ktui::Color{0.20f, 0.95f, 0.45f, 0.95f}
                : ktui::Color{1.0f, 0.36f, 0.28f, 0.92f};
            if (m_highlight) {
                ctx.draw_rect(r, ktui::Color{box_col.r, box_col.g, box_col.b, 0.14f}, 4.0f, 0.0f);
            }
            ctx.draw_rect(r, box_col, 4.0f, 2.0f);
            ctx.draw_text(t.label, ktui::PointF{t.x, std::max(4.0f, t.y - 18.0f)}, 13.0f, ktui::Color::white());
        }
    }

private:
    const std::vector<SimTarget>* m_targets{nullptr};
    bool m_enabled{true};
    bool m_highlight{false};
};

class BoxOverlayCanvasWidget : public ktui::Widget {
public:
    BoxOverlayCanvasWidget(const std::vector<SimTarget>* targets,
                           ktui::Property<bool>& enabled,
                           ktui::Property<bool>& highlight,
                           std::shared_ptr<RenderBoxOverlayCanvas>* out_node)
        : m_targets(targets), m_enabled(&enabled), m_highlight(&highlight), m_out_node(out_node) {}

    std::shared_ptr<ktui::RenderBox> create_render_node() override {
        auto node = ktui::make_render_node<RenderBoxOverlayCanvas>();
        node->set_targets(m_targets);
        node->set_enabled(m_enabled->get());
        node->set_highlight_mode(m_highlight->get());
        if (m_out_node) *m_out_node = node;
        std::weak_ptr<RenderBoxOverlayCanvas> weak = node;
        m_enabled->subscribe([weak](bool v) {
            if (auto n = weak.lock()) n->set_enabled(v);
        });
        m_highlight->subscribe([weak](bool v) {
            if (auto n = weak.lock()) n->set_highlight_mode(v);
        });
        return node;
    }

    void update_render_node(std::shared_ptr<ktui::RenderBox> existing) override {
        if (auto n = std::static_pointer_cast<RenderBoxOverlayCanvas>(existing)) {
            n->set_targets(m_targets);
            n->set_enabled(m_enabled->get());
            n->set_highlight_mode(m_highlight->get());
        }
    }

private:
    const std::vector<SimTarget>* m_targets;
    ktui::Property<bool>* m_enabled;
    ktui::Property<bool>* m_highlight;
    std::shared_ptr<RenderBoxOverlayCanvas>* m_out_node;
};

struct MultiDxHost {
    ktui::DxOverlayApi api{ktui::DxOverlayApi::D3D11};
    HWND hwnd{nullptr};
    uint32_t width{1280};
    uint32_t height{720};
    ktui::DxOverlayHost overlay;
    bool overlay_visible{true};

    // D3D9
    ComPtr<IDirect3D9> d3d9;
    ComPtr<IDirect3DDevice9> d3d9_dev;
    D3DPRESENT_PARAMETERS d3d9_pp{};

    // D3D11
    ComPtr<ID3D11Device> d3d11_dev;
    ComPtr<ID3D11DeviceContext> d3d11_ctx;
    ComPtr<IDXGISwapChain> d3d11_sc;
    ComPtr<ID3D11RenderTargetView> d3d11_rtv;

    // D3D12
    static constexpr uint32_t kBufCount = 2;
    ComPtr<IDXGIFactory4> dxgi_factory;
    ComPtr<ID3D12Device> d3d12_dev;
    ComPtr<ID3D12CommandQueue> d3d12_queue;
    ComPtr<IDXGISwapChain3> d3d12_sc;
    ComPtr<ID3D12DescriptorHeap> d3d12_rtv_heap;
    UINT d3d12_rtv_stride{0};
    ComPtr<ID3D12Resource> d3d12_bb[kBufCount];
    ComPtr<ID3D12CommandAllocator> d3d12_alloc[kBufCount];
    ComPtr<ID3D12GraphicsCommandList> d3d12_cmd;
    ComPtr<ID3D12Fence> d3d12_fence;
    HANDLE d3d12_event{nullptr};
    uint64_t d3d12_fence_vals[kBufCount]{};
    uint64_t d3d12_next_fence{1};

    ~MultiDxHost() {
        overlay.shutdown();
        wait_d3d12();
        if (d3d12_event) CloseHandle(d3d12_event);
    }

    bool init(ktui::DxOverlayApi target_api, HWND wnd, uint32_t w, uint32_t h) {
        api = target_api;
        hwnd = wnd;
        width = std::max(1u, w);
        height = std::max(1u, h);

        if (api == ktui::DxOverlayApi::D3D9) return init_d3d9();
        if (api == ktui::DxOverlayApi::D3D11) return init_d3d11();
        return init_d3d12();
    }

    bool init_d3d9() {
        d3d9.Attach(Direct3DCreate9(D3D_SDK_VERSION));
        if (!d3d9) return false;
        d3d9_pp = {};
        d3d9_pp.Windowed = TRUE;
        d3d9_pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
        d3d9_pp.BackBufferFormat = D3DFMT_UNKNOWN;
        d3d9_pp.BackBufferWidth = width;
        d3d9_pp.BackBufferHeight = height;
        d3d9_pp.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;
        d3d9_pp.hDeviceWindow = hwnd;
        HRESULT hr = d3d9->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hwnd,
                                        D3DCREATE_HARDWARE_VERTEXPROCESSING, &d3d9_pp, &d3d9_dev);
        if (FAILED(hr)) {
            hr = d3d9->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hwnd,
                                    D3DCREATE_SOFTWARE_VERTEXPROCESSING, &d3d9_pp, &d3d9_dev);
        }
        if (FAILED(hr)) {
            HMODULE h_d3d9 = GetModuleHandleW(L"d3d9.dll");
            auto fn_9on12 = h_d3d9
                ? reinterpret_cast<PFN_Direct3DCreate9On12>(GetProcAddress(h_d3d9, "Direct3DCreate9On12"))
                : nullptr;
            ComPtr<IDXGIAdapter1> adapter;
            if (fn_9on12 && SUCCEEDED(CreateDXGIFactory2(0, IID_PPV_ARGS(&dxgi_factory))) &&
                SUCCEEDED(dxgi_factory->EnumWarpAdapter(IID_PPV_ARGS(&adapter))) &&
                SUCCEEDED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&d3d12_dev)))) {
                D3D12_COMMAND_QUEUE_DESC qd{D3D12_COMMAND_LIST_TYPE_DIRECT, 0, D3D12_COMMAND_QUEUE_FLAG_NONE, 0};
                if (SUCCEEDED(d3d12_dev->CreateCommandQueue(&qd, IID_PPV_ARGS(&d3d12_queue)))) {
                    D3D9ON12_ARGS args{};
                    args.Enable9On12 = TRUE;
                    args.pD3D12Device = d3d12_dev.Get();
                    args.ppD3D12Queues[0] = d3d12_queue.Get();
                    args.NumQueues = 1;
                    ComPtr<IDirect3D9> wrap;
                    wrap.Attach(fn_9on12(D3D_SDK_VERSION, &args, 1));
                    if (wrap) {
                        d3d9 = wrap;
                        hr = d3d9->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hwnd,
                                                D3DCREATE_HARDWARE_VERTEXPROCESSING, &d3d9_pp, &d3d9_dev);
                    }
                }
            }
        }
        if (FAILED(hr) || !d3d9_dev) {
            std::fprintf(stderr, "D3D9 CreateDevice failed: 0x%08lX\n", static_cast<unsigned long>(hr));
            return false;
        }
        return true;
    }

    bool init_d3d11() {
        DXGI_SWAP_CHAIN_DESC sd{};
        sd.BufferCount = 2;
        sd.BufferDesc.Width = width;
        sd.BufferDesc.Height = height;
        sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sd.OutputWindow = hwnd;
        sd.SampleDesc.Count = 1;
        sd.Windowed = TRUE;
        sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

        D3D_FEATURE_LEVEL fl{};
        if (FAILED(D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0,
                                                 D3D11_SDK_VERSION, &sd, &d3d11_sc, &d3d11_dev, &fl, &d3d11_ctx))) {
            if (FAILED(D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0,
                                                     D3D11_SDK_VERSION, &sd, &d3d11_sc, &d3d11_dev, &fl, &d3d11_ctx))) {
                return false;
            }
        }
        create_d3d11_rtv();
        return d3d11_rtv != nullptr;
    }

    void create_d3d11_rtv() {
        d3d11_rtv.Reset();
        ComPtr<ID3D11Texture2D> bb;
        if (SUCCEEDED(d3d11_sc->GetBuffer(0, IID_PPV_ARGS(&bb)))) {
            d3d11_dev->CreateRenderTargetView(bb.Get(), nullptr, &d3d11_rtv);
        }
    }

    bool init_d3d12() {
        if (FAILED(CreateDXGIFactory2(0, IID_PPV_ARGS(&dxgi_factory)))) return false;
        ComPtr<IDXGIAdapter1> adapter;
        for (UINT i = 0; dxgi_factory->EnumAdapters1(i, &adapter) != DXGI_ERROR_NOT_FOUND; ++i) {
            DXGI_ADAPTER_DESC1 desc{};
            adapter->GetDesc1(&desc);
            if ((desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) == 0 &&
                SUCCEEDED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&d3d12_dev)))) {
                break;
            }
            adapter.Reset();
        }
        if (!d3d12_dev && SUCCEEDED(dxgi_factory->EnumWarpAdapter(IID_PPV_ARGS(&adapter)))) {
            D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&d3d12_dev));
        }
        if (!d3d12_dev) return false;
        D3D12_COMMAND_QUEUE_DESC qd{D3D12_COMMAND_LIST_TYPE_DIRECT, 0, D3D12_COMMAND_QUEUE_FLAG_NONE, 0};
        if (FAILED(d3d12_dev->CreateCommandQueue(&qd, IID_PPV_ARGS(&d3d12_queue)))) return false;
        DXGI_SWAP_CHAIN_DESC1 sd{};
        sd.Width = width; sd.Height = height; sd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        sd.SampleDesc.Count = 1; sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sd.BufferCount = kBufCount; sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        ComPtr<IDXGISwapChain1> sc1;
        if (FAILED(dxgi_factory->CreateSwapChainForHwnd(d3d12_queue.Get(), hwnd, &sd, nullptr, nullptr, &sc1))) return false;
        if (FAILED(sc1.As(&d3d12_sc))) return false;
        D3D12_DESCRIPTOR_HEAP_DESC hd{D3D12_DESCRIPTOR_HEAP_TYPE_RTV, kBufCount, D3D12_DESCRIPTOR_HEAP_FLAG_NONE, 0};
        if (FAILED(d3d12_dev->CreateDescriptorHeap(&hd, IID_PPV_ARGS(&d3d12_rtv_heap)))) return false;
        d3d12_rtv_stride = d3d12_dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
        create_d3d12_rtvs();
        for (uint32_t i = 0; i < kBufCount; ++i) {
            if (FAILED(d3d12_dev->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&d3d12_alloc[i])))) return false;
        }
        if (FAILED(d3d12_dev->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, d3d12_alloc[0].Get(), nullptr, IID_PPV_ARGS(&d3d12_cmd)))) return false;
        d3d12_cmd->Close();
        if (FAILED(d3d12_dev->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&d3d12_fence)))) return false;
        d3d12_event = CreateEvent(nullptr, FALSE, FALSE, nullptr);
        return d3d12_event != nullptr;
    }

    void create_d3d12_rtvs() {
        D3D12_CPU_DESCRIPTOR_HANDLE h = d3d12_rtv_heap->GetCPUDescriptorHandleForHeapStart();
        for (uint32_t i = 0; i < kBufCount; ++i) {
            d3d12_bb[i].Reset();
            d3d12_sc->GetBuffer(i, IID_PPV_ARGS(&d3d12_bb[i]));
            d3d12_dev->CreateRenderTargetView(d3d12_bb[i].Get(), nullptr, h);
            h.ptr += d3d12_rtv_stride;
        }
    }

    void wait_d3d12() {
        if (!d3d12_queue || !d3d12_fence || !d3d12_event) return;
        const uint64_t v = d3d12_next_fence++;
        if (SUCCEEDED(d3d12_queue->Signal(d3d12_fence.Get(), v)) && d3d12_fence->GetCompletedValue() < v) {
            d3d12_fence->SetEventOnCompletion(v, d3d12_event);
            WaitForSingleObject(d3d12_event, INFINITE);
        }
    }

    void resize(uint32_t w, uint32_t h) {
        if (w == 0 || h == 0 || (w == width && h == height)) return;
        width = w;
        height = h;
        if (api == ktui::DxOverlayApi::D3D9 && d3d9_dev) {
            overlay.invalidate_device_objects();
            d3d9_pp.BackBufferWidth = w;
            d3d9_pp.BackBufferHeight = h;
            d3d9_dev->Reset(&d3d9_pp);
        } else if (api == ktui::DxOverlayApi::D3D11 && d3d11_sc) {
            d3d11_rtv.Reset();
            d3d11_sc->ResizeBuffers(0, w, h, DXGI_FORMAT_UNKNOWN, 0);
            create_d3d11_rtv();
        } else if (api == ktui::DxOverlayApi::D3D12 && d3d12_sc) {
            wait_d3d12();
            for (auto& bb : d3d12_bb) bb.Reset();
            d3d12_sc->ResizeBuffers(kBufCount, w, h, DXGI_FORMAT_R8G8B8A8_UNORM, 0);
            create_d3d12_rtvs();
        }
        overlay.resize(w, h);
    }

    void render_frame(const std::vector<SimTarget>& targets, float dpi_scale, bool vsync) {
        const float s = (dpi_scale > 0.1f) ? dpi_scale : 1.0f;
        if (api == ktui::DxOverlayApi::D3D9) {
            d3d9_dev->Clear(0, nullptr, D3DCLEAR_TARGET, D3DCOLOR_XRGB(26, 36, 48), 1.0f, 0);
            if (SUCCEEDED(d3d9_dev->BeginScene())) {
                for (const auto& t : targets) {
                    D3DRECT rc{static_cast<LONG>(std::lround(t.x * s)),
                               static_cast<LONG>(std::lround(t.y * s)),
                               static_cast<LONG>(std::lround((t.x + t.w) * s)),
                               static_cast<LONG>(std::lround((t.y + t.h) * s))};
                    D3DCOLOR c = D3DCOLOR_XRGB(
                        static_cast<int>(t.color.r * 255.0f),
                        static_cast<int>(t.color.g * 255.0f),
                        static_cast<int>(t.color.b * 255.0f));
                    d3d9_dev->Clear(1, &rc, D3DCLEAR_TARGET, c, 1.0f, 0);
                }
                if (overlay_visible) {
                    overlay.render_d3d9({true});
                }
                d3d9_dev->EndScene();
            }
            HRESULT hr = d3d9_dev->Present(nullptr, nullptr, nullptr, nullptr);
            if (hr == D3DERR_DEVICELOST && d3d9_dev->TestCooperativeLevel() == D3DERR_DEVICENOTRESET) {
                overlay.invalidate_device_objects();
                d3d9_dev->Reset(&d3d9_pp);
            }
            return;
        }

        if (api == ktui::DxOverlayApi::D3D11) {
            const float bg[4] = {0.10f, 0.14f, 0.20f, 1.0f};
            d3d11_ctx->ClearRenderTargetView(d3d11_rtv.Get(), bg);
            ComPtr<ID3D11DeviceContext1> ctx1;
            if (SUCCEEDED(d3d11_ctx.As(&ctx1))) {
                for (const auto& t : targets) {
                    D3D11_RECT rc{std::max<LONG>(0, static_cast<LONG>(std::lround(t.x * s))),
                                  std::max<LONG>(0, static_cast<LONG>(std::lround(t.y * s))),
                                  std::min<LONG>(static_cast<LONG>(width), static_cast<LONG>(std::lround((t.x + t.w) * s))),
                                  std::min<LONG>(static_cast<LONG>(height), static_cast<LONG>(std::lround((t.y + t.h) * s)))};
                    if (rc.right > rc.left && rc.bottom > rc.top) {
                        const float c[4] = {t.color.r, t.color.g, t.color.b, 1.0f};
                        ctx1->ClearView(d3d11_rtv.Get(), c, &rc, 1);
                    }
                }
            }
            if (overlay_visible) {
                kernetile::ExternalD3D11DrawParams p{};
                p.rtv = d3d11_rtv.Get();
                p.save_and_restore_state = true;
                overlay.render_d3d11(p);
            }
            d3d11_sc->Present(vsync ? 1 : 0, 0);
            return;
        }

        const UINT idx = d3d12_sc->GetCurrentBackBufferIndex();
        if (d3d12_fence->GetCompletedValue() < d3d12_fence_vals[idx]) {
            d3d12_fence->SetEventOnCompletion(d3d12_fence_vals[idx], d3d12_event);
            WaitForSingleObject(d3d12_event, INFINITE);
        }
        d3d12_alloc[idx]->Reset();
        d3d12_cmd->Reset(d3d12_alloc[idx].Get(), nullptr);

        D3D12_RESOURCE_BARRIER b{};
        b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        b.Transition.pResource = d3d12_bb[idx].Get();
        b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        b.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
        b.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
        d3d12_cmd->ResourceBarrier(1, &b);

        D3D12_CPU_DESCRIPTOR_HANDLE rtv = d3d12_rtv_heap->GetCPUDescriptorHandleForHeapStart();
        rtv.ptr += static_cast<SIZE_T>(idx) * d3d12_rtv_stride;
        const float bg[4] = {0.10f, 0.14f, 0.20f, 1.0f};
        d3d12_cmd->ClearRenderTargetView(rtv, bg, 0, nullptr);
        for (const auto& t : targets) {
            D3D12_RECT rc{std::max<LONG>(0, static_cast<LONG>(std::lround(t.x * s))),
                          std::max<LONG>(0, static_cast<LONG>(std::lround(t.y * s))),
                          std::min<LONG>(static_cast<LONG>(width), static_cast<LONG>(std::lround((t.x + t.w) * s))),
                          std::min<LONG>(static_cast<LONG>(height), static_cast<LONG>(std::lround((t.y + t.h) * s)))};
            if (rc.right > rc.left && rc.bottom > rc.top) {
                const float c[4] = {t.color.r, t.color.g, t.color.b, 1.0f};
                d3d12_cmd->ClearRenderTargetView(rtv, c, 1, &rc);
            }
        }

        b.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
        b.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
        d3d12_cmd->ResourceBarrier(1, &b);
        d3d12_cmd->Close();
        ID3D12CommandList* lists[] = {d3d12_cmd.Get()};
        d3d12_queue->ExecuteCommandLists(1, lists);

        if (overlay_visible) {
            kernetile::ExternalD3D12DrawParams p{};
            p.back_buffer = d3d12_bb[idx].Get();
            p.rtv_handle = static_cast<uintptr_t>(rtv.ptr);
            p.state_before = D3D12_RESOURCE_STATE_PRESENT;
            p.state_after = D3D12_RESOURCE_STATE_PRESENT;
            p.transition_back_buffer = true;
            overlay.render_d3d12(p);
        }

        d3d12_sc->Present(vsync ? 1 : 0, 0);
        d3d12_fence_vals[idx] = d3d12_next_fence++;
        d3d12_queue->Signal(d3d12_fence.Get(), d3d12_fence_vals[idx]);
    }
};

} // namespace

int main(int argc, char** argv) {
    ktui::DxOverlayApi api = ktui::DxOverlayApi::D3D11;
    int max_frames = 0;
    for (int i = 1; i < argc; ++i) {
        std::string arg(argv[i]);
        if (arg == "--dx9") api = ktui::DxOverlayApi::D3D9;
        else if (arg == "--dx11") api = ktui::DxOverlayApi::D3D11;
        else if (arg == "--dx12") api = ktui::DxOverlayApi::D3D12;
        else if (arg == "--smoke") max_frames = 5;
    }

    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    MultiDxHost host;
    WNDCLASSEXW wc{sizeof(wc)};
    wc.lpfnWndProc = [](HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) -> LRESULT {
        auto* h = reinterpret_cast<MultiDxHost*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (msg == WM_NCCREATE) {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        } else if (h) {
            if (msg == WM_KEYDOWN && wp == VK_INSERT) {
                h->overlay_visible = !h->overlay_visible;
                return 0;
            }
            if (h->overlay_visible && h->overlay.handle_wndproc(hwnd, msg, wp, lp)) {
                return 0;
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
    wc.lpszClassName = L"KTUI_Multi_DX_Overlay_Demo";
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    RegisterClassExW(&wc);

    const wchar_t* title = (api == ktui::DxOverlayApi::D3D9)
        ? L"KTUI Multi-DX Overlay Demo [D3D9] - Expander & 2D Box Layer (INSERT toggles)"
        : (api == ktui::DxOverlayApi::D3D12)
            ? L"KTUI Multi-DX Overlay Demo [D3D12] - Expander & 2D Box Layer (INSERT toggles)"
            : L"KTUI Multi-DX Overlay Demo [D3D11] - Expander & 2D Box Layer (INSERT toggles)";

    RECT wr{0, 0, 1280, 720};
    AdjustWindowRectEx(&wr, WS_OVERLAPPEDWINDOW, FALSE, 0);
    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, title, WS_OVERLAPPEDWINDOW,
                                CW_USEDEFAULT, CW_USEDEFAULT, wr.right - wr.left, wr.bottom - wr.top,
                                nullptr, nullptr, wc.hInstance, &host);
    if (!hwnd) return 1;

    RECT rc{};
    GetClientRect(hwnd, &rc);
    const uint32_t cw = static_cast<uint32_t>(std::max<LONG>(1, rc.right - rc.left));
    const uint32_t ch = static_cast<uint32_t>(std::max<LONG>(1, rc.bottom - rc.top));
    if (!host.init(api, hwnd, cw, ch)) {
        std::fprintf(stderr, "Failed to initialize DX%d host.\n", static_cast<int>(api));
        return 1;
    }

    ktui::DxOverlayInitDesc ov_desc{};
    ov_desc.hwnd = hwnd;
    ov_desc.api = api;
    ov_desc.width = cw;
    ov_desc.height = ch;
    ov_desc.transparent_background = true;
    ov_desc.d3d9.device = host.d3d9_dev.Get();
    ov_desc.d3d11.device = host.d3d11_dev.Get();
    ov_desc.d3d11.device_context = host.d3d11_ctx.Get();
    ov_desc.d3d12.device = host.d3d12_dev.Get();
    ov_desc.d3d12.command_queue = host.d3d12_queue.Get();
    ov_desc.d3d12.rtv_format = static_cast<uint32_t>(DXGI_FORMAT_R8G8B8A8_UNORM);
    ov_desc.d3d12.frame_count = MultiDxHost::kBufCount;

    if (!host.overlay.init(ov_desc)) {
        std::fprintf(stderr, "Failed to initialize KTUI DxOverlayHost.\n");
        return 1;
    }

    std::vector<SimTarget> targets{
        {380.0f, 180.0f, 56.0f, 92.0f, 110.0f, 65.0f, "Target #1", ktui::Color{0.30f, 0.55f, 0.85f, 1.0f}},
        {640.0f, 340.0f, 64.0f, 100.0f, -95.0f, 80.0f, "Target #2", ktui::Color{0.82f, 0.45f, 0.25f, 1.0f}},
        {860.0f, 220.0f, 52.0f, 84.0f, 75.0f, -105.0f, "Target #3", ktui::Color{0.45f, 0.78f, 0.42f, 1.0f}}
    };

    ktui::Property<bool> show_boxes{true};
    ktui::Property<bool> highlight_mode{false};
    ktui::Property<bool> expander_open{true};
    ktui::Property<float> panel_alpha{0.72f};
    ktui::Property<ktui::Color> panel_bg{ktui::Color{0.08f, 0.10f, 0.14f, 0.72f}};
    ktui::Property<std::string> api_label{
        std::string("Graphics API: DirectX ") + std::to_string(static_cast<int>(api))
    };
    std::shared_ptr<RenderBoxOverlayCanvas> box_canvas;

    auto canvas_widget = std::make_shared<BoxOverlayCanvasWidget>(&targets, show_boxes, highlight_mode, &box_canvas);
    host.overlay.set_content(ktui::ZStack {
        .children = {
            canvas_widget,
            ktui::Align {
                .alignment = ktui::Alignment::top_left(),
                .child = ktui::Padding {
                    .insets = ktui::EdgeInsets(20.0f),
                    .child = ktui::Box {
                        .width = 350.0f,
                        .background_color = panel_bg.get(),
                        .border_color = ktui::Color{1.0f, 1.0f, 1.0f, 0.18f},
                        .border_width = 1.0f,
                        .corner_radius = 10.0f,
                        .padding = ktui::EdgeInsets(8.0f),
                        .child = ktui::Expander {
                            .header = "KerneTile Overlay (Expander)",
                            .subtitle = "半透明叠加控制面板 · INSERT 显隐",
                            .is_expanded = true,
                            .child = ktui::VStack {
                                .align_items = ktui::AlignItems::Stretch,
                                .spacing = 10.0f,
                                .children = {
                                    ktui::Text { .font_size = 13.0f, .color = ktui::Color{0.72f, 0.85f, 1.0f, 1.0f} }
                                        .bind(&ktui::RenderText::set_text, api_label),
                                    ktui::ToggleSwitch { .label = "绘制 2D 目标方框 (Overlay)" }.bind_two_way(show_boxes),
                                    ktui::ToggleSwitch { .label = "高亮填充模式" }.bind_two_way(highlight_mode),
                                    ktui::Text { .text = "面板透明度", .font_size = 12.5f, .color = ktui::Color{0.85f, 0.88f, 0.94f, 1.0f} },
                                    ktui::Slider {
                                        .value = panel_alpha.get(),
                                        .min_value = 0.25f,
                                        .max_value = 0.96f,
                                        .on_change = [&](float v) {
                                            panel_alpha.set(v);
                                            panel_bg.set(ktui::Color{0.08f, 0.10f, 0.14f, v});
                                        }
                                    }
                                }
                            }
                        }.bind_two_way(expander_open)
                    }.bind(&ktui::RenderDecoratedBox::set_background_color, panel_bg)
                }
            }
        }
    });

    if (max_frames == 0) ShowWindow(hwnd, SW_SHOW);

    auto prev = std::chrono::steady_clock::now();
    int frames = 0;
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

        auto now = std::chrono::steady_clock::now();
        float dt = std::clamp(std::chrono::duration<float>(now - prev).count(), 0.0f, 0.05f);
        prev = now;

        const float lw = static_cast<float>(host.width) / std::max(0.5f, host.overlay.dpi_scale());
        const float lh = static_cast<float>(host.height) / std::max(0.5f, host.overlay.dpi_scale());
        for (auto& t : targets) {
            t.x += t.vx * dt;
            t.y += t.vy * dt;
            if (t.x < 30.0f) { t.x = 30.0f; t.vx = std::abs(t.vx); }
            if (t.y < 30.0f) { t.y = 30.0f; t.vy = std::abs(t.vy); }
            if (t.x + t.w > lw - 30.0f) { t.x = std::max(30.0f, lw - 30.0f - t.w); t.vx = -std::abs(t.vx); }
            if (t.y + t.h > lh - 30.0f) { t.y = std::max(30.0f, lh - 30.0f - t.h); t.vy = -std::abs(t.vy); }
        }
        if (box_canvas && show_boxes.get()) {
            box_canvas->trigger_repaint();
        }

        host.render_frame(targets, host.overlay.dpi_scale(), max_frames == 0);
        if (max_frames > 0 && ++frames >= max_frames) break;
    }

    return 0;
}
