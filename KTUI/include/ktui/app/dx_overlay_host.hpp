#pragma once

#include <ktui/app/application.hpp>
#include <ktui/app/window.hpp>
#include <kernetile/renderer.hpp>
#include <cstdint>
#include <memory>

namespace ktui {

enum class DxOverlayApi : uint8_t {
    D3D9  = 9,
    D3D11 = 11,
    D3D12 = 12
};

struct DxOverlayInitDesc {
    void* hwnd{nullptr};                          // 可选: 宿主窗口 HWND，用于自动查询 DPI 与客户区尺寸
    DxOverlayApi api{DxOverlayApi::D3D11};        // 目标图形 API: D3D9 / D3D11 / D3D12
    kernetile::ExternalD3D9Target d3d9{};         // api == D3D9 时使用
    kernetile::ExternalD3D11Target d3d11{};       // api == D3D11 时使用
    kernetile::ExternalD3D12Target d3d12{};       // api == D3D12 时使用
    uint32_t width{1280};                         // 初始物理像素宽度 (若 hwnd 有效且为 0 时自动读取客户区)
    uint32_t height{720};                         // 初始物理像素高度
    float dpi_scale{0.0f};                        // <= 0 时自动从 hwnd 查询 DPI (默认 1.0)
    bool transparent_background{true};            // true 时仅渲染 UI 图元，透出底层游戏画面
};

// 面向 Windows 游戏 Present / EndScene Hook 的统一多版本 DirectX Overlay 宿主 (D3D9 / D3D11 / D3D12)
// 1. 不创建独立 OS 窗口、不建立 SwapChain、不调用 Present/EndScene
// 2. 通过 handle_wndproc() 接管外部消息并输出 want_capture_mouse() / want_capture_keyboard()
// 3. 按当前 API 调用 render_d3d9 / render_d3d11 / render_d3d12 即可将声明式 KTUI 界面透明叠加到游戏画面上
class DxOverlayHost {
public:
    DxOverlayHost() = default;
    ~DxOverlayHost();

    DxOverlayHost(const DxOverlayHost&) = delete;
    DxOverlayHost& operator=(const DxOverlayHost&) = delete;

    bool init(const DxOverlayInitDesc& desc);
    void shutdown();

    void set_content(WidgetPtr content);
    void resize(uint32_t physical_width, uint32_t physical_height, float dpi_scale = 0.0f);

    bool handle_wndproc(void* hwnd, uint32_t msg, uintptr_t wparam, intptr_t lparam);

    bool render_d3d9(const kernetile::ExternalD3D9DrawParams& params = {});
    bool render_d3d11(const kernetile::ExternalD3D11DrawParams& params = {});
    bool render_d3d12(const kernetile::ExternalD3D12DrawParams& params);

    void invalidate_device_objects();

    [[nodiscard]] bool is_ready() const noexcept;
    [[nodiscard]] DxOverlayApi api() const noexcept { return m_api; }
    [[nodiscard]] bool want_capture_mouse() const noexcept { return m_want_capture_mouse; }
    [[nodiscard]] bool want_capture_keyboard() const noexcept { return m_want_capture_keyboard; }
    [[nodiscard]] Window* window() const noexcept { return m_window.get(); }
    [[nodiscard]] float dpi_scale() const noexcept { return m_dpi_scale; }

private:
    void tick_pre_render();

    std::unique_ptr<Application> m_owned_app;
    std::shared_ptr<Window> m_window;
    DxOverlayApi m_api{DxOverlayApi::D3D11};
    void* m_hwnd{nullptr};
    uint32_t m_width{0};
    uint32_t m_height{0};
    float m_dpi_scale{1.0f};
    uint16_t m_pending_high_surrogate{0};
    Vec2 m_last_pointer_logical{-1.0f, -1.0f};
    bool m_want_capture_mouse{false};
    bool m_want_capture_keyboard{false};
};

} // namespace ktui
