#include "test_common.hpp"
#include "kernetile/renderer.hpp"
#include <ktui/ktui.hpp>
#include <ktui/app/dx_overlay_host.hpp>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3d11.h>
#include <d3d9.h>
#include <d3d9on12.h>
#include <dxgi1_4.h>
#include <wrl/client.h>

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

std::vector<uint8_t> readback_d3d11(ID3D11Device* dev, ID3D11DeviceContext* ctx,
                                     ID3D11Texture2D* src, uint32_t w, uint32_t h) {
    D3D11_TEXTURE2D_DESC td{};
    src->GetDesc(&td);
    td.BindFlags = 0;
    td.MiscFlags = 0;
    td.Usage = D3D11_USAGE_STAGING;
    td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;

    ComPtr<ID3D11Texture2D> staging;
    KT_CHECK(SUCCEEDED(dev->CreateTexture2D(&td, nullptr, &staging)));
    ctx->CopyResource(staging.Get(), src);

    D3D11_MAPPED_SUBRESOURCE mapped{};
    KT_CHECK(SUCCEEDED(ctx->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)));
    std::vector<uint8_t> out(static_cast<size_t>(w) * h * 4u);
    for (uint32_t y = 0; y < h; ++y) {
        std::memcpy(out.data() + static_cast<size_t>(y) * w * 4u,
                    static_cast<const uint8_t*>(mapped.pData) + static_cast<size_t>(y) * mapped.RowPitch,
                    static_cast<size_t>(w) * 4u);
    }
    ctx->Unmap(staging.Get(), 0);
    return out;
}

void test_d3d11_external_overlay() {
    std::printf("[1/3] Testing KerneTileRenderer external D3D11 Compute overlay + static cache + state restore...\n");
    ComPtr<ID3D11Device> dev;
    ComPtr<ID3D11DeviceContext> ctx;
    D3D_FEATURE_LEVEL fl{};
    HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0,
                                   D3D11_SDK_VERSION, &dev, &fl, &ctx);
    if (FAILED(hr)) {
        hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0,
                               D3D11_SDK_VERSION, &dev, &fl, &ctx);
    }
    if (FAILED(hr) || !dev || !ctx) {
        std::printf("D3D11 unavailable, skipping.\n");
        return;
    }

    constexpr uint32_t kW = 320;
    constexpr uint32_t kH = 240;

    D3D11_TEXTURE2D_DESC td{};
    td.Width = kW;
    td.Height = kH;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET;
    ComPtr<ID3D11Texture2D> rt_tex;
    ComPtr<ID3D11RenderTargetView> rtv;
    KT_CHECK(SUCCEEDED(dev->CreateTexture2D(&td, nullptr, &rt_tex)));
    KT_CHECK(SUCCEEDED(dev->CreateRenderTargetView(rt_tex.Get(), nullptr, &rtv)));

    kernetile::RendererConfig cfg;
    cfg.width = kW;
    cfg.height = kH;
    cfg.enable_dithering = false;
    auto renderer = kernetile::KerneTileRenderer::create(cfg);
    KT_CHECK(renderer != nullptr);

    kernetile::ExternalD3D11Target target{};
    target.device = dev.Get();
    target.device_context = ctx.Get();
    renderer->set_external_d3d11_target(target);
    KT_CHECK(renderer->external_d3d11_ready());

    // 绑定宿主 RTV 与 Viewport 测试状态恢复
    ID3D11RenderTargetView* bound_rtv = rtv.Get();
    ctx->OMSetRenderTargets(1, &bound_rtv, nullptr);
    D3D11_VIEWPORT host_vp{10.0f, 10.0f, 100.0f, 100.0f, 0.0f, 1.0f};
    ctx->RSSetViewports(1, &host_vp);

    const float game_blue[4] = {0.20f, 0.40f, 0.80f, 1.0f}; // (51, 102, 204, 255)
    ctx->ClearRenderTargetView(rtv.Get(), game_blue);

    renderer->begin_frame();
    renderer->draw_rect(kernetile::math::Rect{16.0f, 16.0f, 80.0f, 80.0f},
                        kernetile::math::Color{1.0f, 0.0f, 0.0f, 1.0f});
    renderer->draw_rect(kernetile::math::Rect{100.0f, 16.0f, 180.0f, 80.0f},
                        kernetile::math::Color{0.0f, 1.0f, 0.0f, 0.5f});
    renderer->end_frame();

    kernetile::ExternalD3D11DrawParams draw{};
    draw.rtv = nullptr; // 故意留空，测试从宿主 OM 绑定的 RTV 自动复用 + 状态恢复
    draw.save_and_restore_state = true;
    KT_CHECK(renderer->present_external_d3d11_frame(draw));

    // 验证宿主 Viewport 被完整恢复
    UINT vp_cnt = 1;
    D3D11_VIEWPORT after_vp{};
    ctx->RSGetViewports(&vp_cnt, &after_vp);
    KT_CHECK(vp_cnt == 1 && std::abs(after_vp.TopLeftX - 10.0f) < 0.01f && std::abs(after_vp.Width - 100.0f) < 0.01f);

    auto fb1 = readback_d3d11(dev.Get(), ctx.Get(), rt_tex.Get(), kW, kH);
    check_pixel_near(fb1, kW, 8, 8, 51, 102, 204, 255, 2);
    check_pixel_near(fb1, kW, 48, 48, 255, 0, 0, 255, 2);
    check_pixel_near(fb1, kW, 140, 48, 26, 179, 102, 255, 4);

    // 静态 UI 缓存验证
    const float game_red[4] = {0.80f, 0.20f, 0.20f, 1.0f}; // (204, 51, 51, 255)
    ctx->ClearRenderTargetView(rtv.Get(), game_red);
    draw.rtv = nullptr;
    draw.back_buffer = rt_tex.Get(); // 测试 back_buffer 缓存 RTV 路径
    KT_CHECK(renderer->present_external_d3d11_frame(draw));

    auto fb2 = readback_d3d11(dev.Get(), ctx.Get(), rt_tex.Get(), kW, kH);
    check_pixel_near(fb2, kW, 8, 8, 204, 51, 51, 255, 2);
    check_pixel_near(fb2, kW, 140, 48, 102, 153, 26, 255, 4);
}

void test_ktui_dx11_expander_overlay() {
    std::printf("[2/3] Testing ktui::DxOverlayHost (D3D11) with translucent Expander & 2D bounding box...\n");
    ComPtr<ID3D11Device> dev;
    ComPtr<ID3D11DeviceContext> ctx;
    D3D_FEATURE_LEVEL fl{};
    if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0,
                                 D3D11_SDK_VERSION, &dev, &fl, &ctx))) {
        if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0,
                                     D3D11_SDK_VERSION, &dev, &fl, &ctx))) {
            std::printf("D3D11 unavailable, skipping.\n");
            return;
        }
    }

    constexpr uint32_t kW = 480;
    constexpr uint32_t kH = 360;
    D3D11_TEXTURE2D_DESC td{};
    td.Width = kW; td.Height = kH; td.MipLevels = 1; td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM; td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT; td.BindFlags = D3D11_BIND_RENDER_TARGET;
    ComPtr<ID3D11Texture2D> rt_tex;
    ComPtr<ID3D11RenderTargetView> rtv;
    KT_CHECK(SUCCEEDED(dev->CreateTexture2D(&td, nullptr, &rt_tex)));
    KT_CHECK(SUCCEEDED(dev->CreateRenderTargetView(rt_tex.Get(), nullptr, &rtv)));

    ktui::DxOverlayHost host;
    ktui::DxOverlayInitDesc desc{};
    desc.api = ktui::DxOverlayApi::D3D11;
    desc.d3d11.device = dev.Get();
    desc.d3d11.device_context = ctx.Get();
    desc.width = kW;
    desc.height = kH;
    desc.dpi_scale = 1.0f;
    desc.transparent_background = true;
    KT_CHECK(host.init(desc));
    KT_CHECK(host.is_ready());

    bool toggled = false;
    host.set_content(ktui::ZStack {
        .children = {
            ktui::Align {
                .alignment = ktui::Alignment::top_left(),
                .child = ktui::Padding {
                    .insets = ktui::EdgeInsets(16.0f),
                    .child = ktui::Box {
                        .width = 280.0f,
                        .background_color = ktui::Color{0.08f, 0.10f, 0.14f, 0.70f},
                        .corner_radius = 8.0f,
                        .padding = ktui::EdgeInsets(6.0f),
                        .child = ktui::Expander {
                            .header = "Overlay Controls",
                            .is_expanded = true,
                            .child = ktui::ToggleSwitch {
                                .checked = false,
                                .label = "Enable Box",
                                .on_change = [&toggled](bool v) { toggled = v; }
                            }
                        }
                    }
                }
            }
        }
    });

    const float bg[4] = {0.15f, 0.30f, 0.60f, 1.0f}; // (38, 77, 153, 255)
    ctx->ClearRenderTargetView(rtv.Get(), bg);
    KT_CHECK(host.render_d3d11(kernetile::ExternalD3D11DrawParams{rtv.Get(), nullptr, true}));

    auto fb = readback_d3d11(dev.Get(), ctx.Get(), rt_tex.Get(), kW, kH);
    check_pixel_near(fb, kW, 440, 320, 38, 77, 153, 255, 2); // 空白区透出游戏背景
    const size_t panel_idx = (static_cast<size_t>(40) * kW + 60) * 4u;
    KT_CHECK(fb[panel_idx + 0] != 38 || fb[panel_idx + 1] != 77 || fb[panel_idx + 2] != 153);
    // 验证 Expander 默认展开高度 (> header 48px)
    auto* root = host.window()->root_render_box();
    KT_CHECK(root && root->first_child() && root->first_child()->as_render_box());
    KT_CHECK(root->first_child()->as_render_box()->size().y > 80.0f);
    (void)toggled;
}

void test_d3d9_external_overlay() {
    std::printf("[3/3] Testing KerneTileRenderer + ktui::DxOverlayHost D3D9 overlay & Reset recovery...\n");
    ComPtr<IDirect3D9> d3d9;
    d3d9.Attach(Direct3DCreate9(D3D_SDK_VERSION));
    if (!d3d9) {
        std::printf("Direct3DCreate9 unavailable, skipping.\n");
        return;
    }

    WNDCLASSEXW wc{sizeof(wc)};
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"KT_D3D9_Test_Wnd";
    RegisterClassExW(&wc);
    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"", WS_OVERLAPPEDWINDOW,
                                0, 0, 320, 240, nullptr, nullptr, wc.hInstance, nullptr);
    KT_CHECK(hwnd != nullptr);

    constexpr uint32_t kW = 320;
    constexpr uint32_t kH = 240;
    D3DPRESENT_PARAMETERS pp{};
    pp.Windowed = TRUE;
    pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    pp.BackBufferFormat = D3DFMT_A8R8G8B8;
    pp.BackBufferWidth = kW;
    pp.BackBufferHeight = kH;
    pp.hDeviceWindow = hwnd;

    ComPtr<IDirect3DDevice9> dev;
    ComPtr<ID3D12Device> d3d9on12_d12dev;
    ComPtr<ID3D12CommandQueue> d3d9on12_d12q;
    HRESULT hr = d3d9->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hwnd,
                                    D3DCREATE_HARDWARE_VERTEXPROCESSING, &pp, &dev);
    if (FAILED(hr)) {
        hr = d3d9->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hwnd,
                                D3DCREATE_SOFTWARE_VERTEXPROCESSING, &pp, &dev);
    }
    if (FAILED(hr) || !dev) {
        // 无头/虚拟显示器回退到 Windows 内置 D3D9On12，依然真实执行全套 IDirect3DDevice9 绘制与像素回读断言
        HMODULE h_d3d9 = GetModuleHandleW(L"d3d9.dll");
        auto fn_9on12 = h_d3d9
            ? reinterpret_cast<PFN_Direct3DCreate9On12>(GetProcAddress(h_d3d9, "Direct3DCreate9On12"))
            : nullptr;
        ComPtr<IDXGIFactory4> factory;
        ComPtr<IDXGIAdapter1> adapter;
        if (fn_9on12 && SUCCEEDED(CreateDXGIFactory2(0, IID_PPV_ARGS(&factory))) &&
            SUCCEEDED(factory->EnumWarpAdapter(IID_PPV_ARGS(&adapter))) &&
            SUCCEEDED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&d3d9on12_d12dev)))) {
            D3D12_COMMAND_QUEUE_DESC qd{D3D12_COMMAND_LIST_TYPE_DIRECT, 0, D3D12_COMMAND_QUEUE_FLAG_NONE, 0};
            if (SUCCEEDED(d3d9on12_d12dev->CreateCommandQueue(&qd, IID_PPV_ARGS(&d3d9on12_d12q)))) {
                D3D9ON12_ARGS args{};
                args.Enable9On12 = TRUE;
                args.pD3D12Device = d3d9on12_d12dev.Get();
                args.ppD3D12Queues[0] = d3d9on12_d12q.Get();
                args.NumQueues = 1;
                ComPtr<IDirect3D9> d3d9_wrap;
                d3d9_wrap.Attach(fn_9on12(D3D_SDK_VERSION, &args, 1));
                if (d3d9_wrap) {
                    d3d9 = d3d9_wrap;
                    pp.BackBufferFormat = D3DFMT_X8R8G8B8;
                    hr = d3d9->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hwnd,
                                            D3DCREATE_HARDWARE_VERTEXPROCESSING, &pp, &dev);
                    if (FAILED(hr)) {
                        hr = d3d9->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hwnd,
                                                D3DCREATE_SOFTWARE_VERTEXPROCESSING, &pp, &dev);
                    }
                }
            }
        }
    }
    if (FAILED(hr) || !dev) {
        DestroyWindow(hwnd);
        std::printf("D3D9 device creation unavailable on this adapter, skipping.\n");
        return;
    }

    kernetile::RendererConfig cfg;
    cfg.width = kW;
    cfg.height = kH;
    cfg.enable_dithering = false;
    auto renderer = kernetile::KerneTileRenderer::create(cfg);

    kernetile::ExternalD3D9Target target{dev.Get()};
    renderer->set_external_d3d9_target(target);
    KT_CHECK(renderer->external_d3d9_ready());

    // Clear D3D9 backbuffer to blue: (R=51, G=102, B=204, A=255)
    KT_CHECK(SUCCEEDED(dev->Clear(0, nullptr, D3DCLEAR_TARGET, D3DCOLOR_ARGB(255, 51, 102, 204), 1.0f, 0)));
    KT_CHECK(SUCCEEDED(dev->BeginScene()));
    renderer->begin_frame();
    renderer->draw_rect(kernetile::math::Rect{16.0f, 16.0f, 80.0f, 80.0f},
                        kernetile::math::Color{1.0f, 0.0f, 0.0f, 1.0f});
    renderer->draw_rect(kernetile::math::Rect{100.0f, 16.0f, 180.0f, 80.0f},
                        kernetile::math::Color{0.0f, 1.0f, 0.0f, 0.5f});
    renderer->end_frame();
    KT_CHECK(renderer->present_external_d3d9_frame({true}));
    KT_CHECK(SUCCEEDED(dev->EndScene()));

    ComPtr<IDirect3DSurface9> bb_surf, sys_surf;
    KT_CHECK(SUCCEEDED(dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb_surf)));
    KT_CHECK(SUCCEEDED(dev->CreateOffscreenPlainSurface(kW, kH, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &sys_surf, nullptr)));
    KT_CHECK(SUCCEEDED(dev->GetRenderTargetData(bb_surf.Get(), sys_surf.Get())));

    D3DLOCKED_RECT locked{};
    KT_CHECK(SUCCEEDED(sys_surf->LockRect(&locked, nullptr, D3DLOCK_READONLY)));
    std::vector<uint8_t> fb(static_cast<size_t>(kW) * kH * 4u);
    for (uint32_t y = 0; y < kH; ++y) {
        const auto* src = reinterpret_cast<const uint32_t*>(static_cast<const uint8_t*>(locked.pBits) + static_cast<size_t>(y) * locked.Pitch);
        for (uint32_t x = 0; x < kW; ++x) {
            const uint32_t argb = src[x];
            const size_t idx = (static_cast<size_t>(y) * kW + x) * 4u;
            fb[idx + 0] = static_cast<uint8_t>((argb >> 16) & 0xFFu); // R
            fb[idx + 1] = static_cast<uint8_t>((argb >> 8) & 0xFFu);  // G
            fb[idx + 2] = static_cast<uint8_t>(argb & 0xFFu);         // B
            fb[idx + 3] = static_cast<uint8_t>((argb >> 24) & 0xFFu); // A
        }
    }
    sys_surf->UnlockRect();

    check_pixel_near(fb, kW, 8, 8, 51, 102, 204, 255, 2);
    check_pixel_near(fb, kW, 48, 48, 255, 0, 0, 255, 2);
    check_pixel_near(fb, kW, 140, 48, 26, 179, 102, 255, 4);

    // 验证 D3D9 Reset() 恢复生命周期
    bb_surf.Reset();
    sys_surf.Reset();
    renderer->invalidate_external_device_objects();
    KT_CHECK(SUCCEEDED(dev->Reset(&pp)));
    KT_CHECK(SUCCEEDED(dev->Clear(0, nullptr, D3DCLEAR_TARGET, D3DCOLOR_ARGB(255, 20, 20, 20), 1.0f, 0)));
    KT_CHECK(SUCCEEDED(dev->BeginScene()));
    KT_CHECK(renderer->present_external_d3d9_frame({true}));
    KT_CHECK(SUCCEEDED(dev->EndScene()));

    DestroyWindow(hwnd);
    UnregisterClassW(wc.lpszClassName, wc.hInstance);
}

} // namespace

int main() {
    configure_test_environment();
    test_d3d11_external_overlay();
    test_ktui_dx11_expander_overlay();
    test_d3d9_external_overlay();
    std::printf("All DX9/DX11 external overlay tests passed!\n");
    return 0;
}
