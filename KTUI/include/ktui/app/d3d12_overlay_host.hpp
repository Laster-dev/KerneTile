#pragma once

#include <ktui/app/dx_overlay_host.hpp>

namespace ktui {

struct D3D12OverlayInitDesc {
    void* hwnd{nullptr};
    kernetile::ExternalD3D12Target d3d12{};
    uint32_t width{1280};
    uint32_t height{720};
    float dpi_scale{0.0f};
    bool transparent_background{true};
};

// D3D12 专用便捷包装（内部委托给统一多版本 DxOverlayHost，保持向后兼容）
class D3D12OverlayHost {
public:
    D3D12OverlayHost() = default;
    ~D3D12OverlayHost() = default;

    D3D12OverlayHost(const D3D12OverlayHost&) = delete;
    D3D12OverlayHost& operator=(const D3D12OverlayHost&) = delete;

    bool init(const D3D12OverlayInitDesc& desc);
    void shutdown() { m_host.shutdown(); }

    void set_content(WidgetPtr content) { m_host.set_content(std::move(content)); }
    void resize(uint32_t physical_width, uint32_t physical_height, float dpi_scale = 0.0f) {
        m_host.resize(physical_width, physical_height, dpi_scale);
    }

    bool handle_wndproc(void* hwnd, uint32_t msg, uintptr_t wparam, intptr_t lparam) {
        return m_host.handle_wndproc(hwnd, msg, wparam, lparam);
    }

    bool render(const kernetile::ExternalD3D12DrawParams& params) {
        return m_host.render_d3d12(params);
    }

    [[nodiscard]] bool is_ready() const noexcept { return m_host.is_ready(); }
    [[nodiscard]] bool want_capture_mouse() const noexcept { return m_host.want_capture_mouse(); }
    [[nodiscard]] bool want_capture_keyboard() const noexcept { return m_host.want_capture_keyboard(); }
    [[nodiscard]] Window* window() const noexcept { return m_host.window(); }
    [[nodiscard]] float dpi_scale() const noexcept { return m_host.dpi_scale(); }

private:
    DxOverlayHost m_host;
};

} // namespace ktui
