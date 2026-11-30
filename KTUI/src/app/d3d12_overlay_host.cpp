#if defined(_WIN32)

#include <ktui/app/d3d12_overlay_host.hpp>

namespace ktui {

bool D3D12OverlayHost::init(const D3D12OverlayInitDesc& desc) {
    DxOverlayInitDesc dx{};
    dx.hwnd = desc.hwnd;
    dx.api = DxOverlayApi::D3D12;
    dx.d3d12 = desc.d3d12;
    dx.width = desc.width;
    dx.height = desc.height;
    dx.dpi_scale = desc.dpi_scale;
    dx.transparent_background = desc.transparent_background;
    return m_host.init(dx);
}

} // namespace ktui

#endif // defined(_WIN32)
