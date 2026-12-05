#if defined(_WIN32)

#include <ktui/app/dx_overlay_host.hpp>
#include <ktui/animation/frame_clock.hpp>
#include <ktui/animation/motion.hpp>
#include <pal/headless_backend.hpp>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

namespace ktui {
namespace {

using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
using GetDpiForMonitorFn = HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*);

float query_overlay_dpi(HWND hwnd) noexcept {
    if (hwnd) {
        static auto get_dpi_for_window = reinterpret_cast<GetDpiForWindowFn>(
            GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow"));
        if (get_dpi_for_window) {
            UINT dpi = get_dpi_for_window(hwnd);
            if (dpi >= 48 && dpi <= 960) {
                return static_cast<float>(dpi) / 96.0f;
            }
        }
        static auto get_dpi_for_monitor = []() noexcept -> GetDpiForMonitorFn {
            HMODULE shcore = LoadLibraryW(L"shcore.dll");
            return shcore ? reinterpret_cast<GetDpiForMonitorFn>(
                GetProcAddress(shcore, "GetDpiForMonitor")) : nullptr;
        }();
        if (get_dpi_for_monitor) {
            HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
            UINT dpi_x = 0, dpi_y = 0;
            if (mon && SUCCEEDED(get_dpi_for_monitor(mon, 0 /* MDT_EFFECTIVE_DPI */, &dpi_x, &dpi_y)) &&
                dpi_x >= 48 && dpi_x <= 960) {
                return static_cast<float>(dpi_x) / 96.0f;
            }
        }
        HDC hdc = GetDC(hwnd);
        if (hdc) {
            int dpi = GetDeviceCaps(hdc, LOGPIXELSX);
            ReleaseDC(hwnd, hdc);
            if (dpi >= 48 && dpi <= 960) {
                return static_cast<float>(dpi) / 96.0f;
            }
        }
    }
    return 1.0f;
}

std::string utf16_to_utf8(const wchar_t* data, size_t len) {
    if (!data || len == 0) return {};
    int bytes = WideCharToMultiByte(CP_UTF8, 0, data, static_cast<int>(len), nullptr, 0, nullptr, nullptr);
    if (bytes <= 0) return {};
    std::string out(static_cast<size_t>(bytes), '\0');
    WideCharToMultiByte(CP_UTF8, 0, data, static_cast<int>(len), out.data(), bytes, nullptr, nullptr);
    return out;
}

} // namespace

DxOverlayHost::~DxOverlayHost() {
    shutdown();
}

bool DxOverlayHost::init(const DxOverlayInitDesc& desc) {
    shutdown();
    m_api = desc.api;
    m_hwnd = desc.hwnd;
    HWND hwnd = static_cast<HWND>(desc.hwnd);

    uint32_t w = desc.width;
    uint32_t h = desc.height;
    if (hwnd && (w == 0 || h == 0)) {
        RECT rc{};
        if (GetClientRect(hwnd, &rc)) {
            w = static_cast<uint32_t>(std::max<LONG>(1, rc.right - rc.left));
            h = static_cast<uint32_t>(std::max<LONG>(1, rc.bottom - rc.top));
        }
    }
    if (w == 0 || h == 0) return false;

    m_dpi_scale = (desc.dpi_scale > 0.05f) ? desc.dpi_scale : query_overlay_dpi(hwnd);
    m_width = w;
    m_height = h;

    if (!Application::current()) {
        m_owned_app = std::make_unique<Application>(std::make_unique<HeadlessBackend>());
    }
    Application* app = Application::current();
    if (!app) return false;

    WindowDesc win_desc{};
    win_desc.title = "KTUI DirectX Overlay";
    win_desc.size = Vec2{static_cast<float>(w) / m_dpi_scale, static_cast<float>(h) / m_dpi_scale};
    win_desc.custom_titlebar = false;
    win_desc.decorated = false;
    win_desc.resizable = false;

    m_window = app->create_window(win_desc);
    if (!m_window) {
        shutdown();
        return false;
    }

    if (auto* hw = static_cast<HeadlessWindow*>(m_window->platform_window())) {
        hw->set_dpi_scale(m_dpi_scale);
        hw->set_size(Vec2{static_cast<float>(w) / m_dpi_scale, static_cast<float>(h) / m_dpi_scale});
    }
    m_window->set_show_titlebar(false);
    m_window->set_transparent_background(desc.transparent_background);

    switch (m_api) {
        case DxOverlayApi::D3D9:
            m_window->set_external_d3d9_target(desc.d3d9);
            break;
        case DxOverlayApi::D3D11:
            m_window->set_external_d3d11_target(desc.d3d11);
            break;
        case DxOverlayApi::D3D12:
            m_window->set_external_d3d12_target(desc.d3d12);
            break;
    }

    if (!is_ready()) {
        shutdown();
        return false;
    }
    return true;
}

void DxOverlayHost::shutdown() {
    if (m_window) {
        if (Application* app = Application::current()) {
            app->close_window(m_window->id());
        } else {
            m_window->close();
        }
        m_window.reset();
    }
    m_owned_app.reset();
    m_hwnd = nullptr;
    m_width = 0;
    m_height = 0;
    m_pending_high_surrogate = 0;
    m_want_capture_mouse = false;
    m_want_capture_keyboard = false;
}

void DxOverlayHost::set_content(WidgetPtr content) {
    if (m_window) {
        m_window->set_content(std::move(content));
    }
}

void DxOverlayHost::resize(uint32_t physical_width, uint32_t physical_height, float dpi_scale) {
    if (!m_window || physical_width == 0 || physical_height == 0) return;
    if (dpi_scale > 0.05f) {
        m_dpi_scale = dpi_scale;
    }
    m_width = physical_width;
    m_height = physical_height;
    if (auto* hw = static_cast<HeadlessWindow*>(m_window->platform_window())) {
        hw->set_dpi_scale(m_dpi_scale);
        hw->set_size(Vec2{static_cast<float>(physical_width) / m_dpi_scale,
                          static_cast<float>(physical_height) / m_dpi_scale});
    }
    m_window->request_redraw();
}

bool DxOverlayHost::handle_wndproc(void* hwnd, uint32_t msg, uintptr_t wparam, intptr_t lparam) {
    if (!m_window) return false;
    HWND native_hwnd = static_cast<HWND>(hwnd ? hwnd : m_hwnd);

    PlatformEvent pe{};
    pe.window_handle = m_window->platform_window() ? m_window->platform_window()->get_native_handle() : nullptr;
    pe.timestamp_ms = GetTickCount64();
    pe.modifiers.shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
    pe.modifiers.ctrl  = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    pe.modifiers.alt   = (GetKeyState(VK_MENU) & 0x8000) != 0;
    const float inv_dpi = (m_dpi_scale > 0.0f) ? (1.0f / m_dpi_scale) : 1.0f;

    auto make_client_pos = [inv_dpi](intptr_t lp) noexcept -> Vec2 {
        return Vec2{
            static_cast<float>(static_cast<short>(LOWORD(lp))) * inv_dpi,
            static_cast<float>(static_cast<short>(HIWORD(lp))) * inv_dpi
        };
    };

    switch (msg) {
        case WM_MOUSEMOVE: {
            m_last_pointer_logical = make_client_pos(lparam);
            pe.buttons = ((wparam & MK_LBUTTON) ? PointerButtons::kPrimary : 0u)
                       | ((wparam & MK_RBUTTON) ? PointerButtons::kSecondary : 0u)
                       | ((wparam & MK_MBUTTON) ? PointerButtons::kMiddle : 0u)
                       | ((wparam & MK_XBUTTON1) ? PointerButtons::kBack : 0u)
                       | ((wparam & MK_XBUTTON2) ? PointerButtons::kForward : 0u);
            pe.type = (pe.buttons == PointerButtons::kNone)
                    ? PlatformEventType::PointerHover
                    : PlatformEventType::PointerMove;
            pe.position = m_last_pointer_logical;
            m_window->handle_platform_event(pe);
            m_want_capture_mouse = m_window->hit_test_ui(m_last_pointer_logical);
            return m_want_capture_mouse;
        }
        case WM_LBUTTONDOWN:
        case WM_RBUTTONDOWN:
        case WM_MBUTTONDOWN: {
            m_last_pointer_logical = make_client_pos(lparam);
            m_want_capture_mouse = m_window->hit_test_ui(m_last_pointer_logical);
            pe.type = PlatformEventType::PointerDown;
            pe.position = m_last_pointer_logical;
            pe.button = (msg == WM_RBUTTONDOWN) ? PointerButton::Secondary
                      : (msg == WM_MBUTTONDOWN) ? PointerButton::Auxiliary
                                                : PointerButton::Primary;
            pe.buttons = ((wparam & MK_LBUTTON) ? PointerButtons::kPrimary : 0u)
                       | ((wparam & MK_RBUTTON) ? PointerButtons::kSecondary : 0u)
                       | ((wparam & MK_MBUTTON) ? PointerButtons::kMiddle : 0u)
                       | PointerButtons::from_button(pe.button);
            m_window->handle_platform_event(pe);
            m_want_capture_keyboard = (m_window->focus_manager().focused_node() != nullptr);
            return m_want_capture_mouse;
        }
        case WM_LBUTTONUP:
        case WM_RBUTTONUP:
        case WM_MBUTTONUP: {
            m_last_pointer_logical = make_client_pos(lparam);
            const bool captured = m_want_capture_mouse || m_window->hit_test_ui(m_last_pointer_logical);
            pe.type = PlatformEventType::PointerUp;
            pe.position = m_last_pointer_logical;
            pe.button = (msg == WM_RBUTTONUP) ? PointerButton::Secondary
                      : (msg == WM_MBUTTONUP) ? PointerButton::Auxiliary
                                              : PointerButton::Primary;
            pe.buttons = ((wparam & MK_LBUTTON) ? PointerButtons::kPrimary : 0u)
                       | ((wparam & MK_RBUTTON) ? PointerButtons::kSecondary : 0u)
                       | ((wparam & MK_MBUTTON) ? PointerButtons::kMiddle : 0u);
            m_window->handle_platform_event(pe);
            m_want_capture_mouse = m_window->hit_test_ui(m_last_pointer_logical);
            m_want_capture_keyboard = (m_window->focus_manager().focused_node() != nullptr);
            return captured;
        }
        case WM_MOUSEWHEEL: {
            POINT pt{static_cast<short>(LOWORD(lparam)), static_cast<short>(HIWORD(lparam))};
            if (native_hwnd) ScreenToClient(native_hwnd, &pt);
            m_last_pointer_logical = Vec2{static_cast<float>(pt.x) * inv_dpi, static_cast<float>(pt.y) * inv_dpi};
            m_want_capture_mouse = m_window->hit_test_ui(m_last_pointer_logical);
            if (!m_want_capture_mouse) return false;
            short wheel_delta = GET_WHEEL_DELTA_WPARAM(wparam);
            pe.type = PlatformEventType::PointerScroll;
            pe.position = m_last_pointer_logical;
            pe.delta = Vec2{0.0f, -static_cast<float>(wheel_delta) / 120.0f * 36.0f};
            m_window->handle_platform_event(pe);
            return true;
        }
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN: {
            m_want_capture_keyboard = (m_window->focus_manager().focused_node() != nullptr);
            if (!m_want_capture_keyboard) return false;
            const bool is_repeat = (lparam & (1 << 30)) != 0;
            const bool extended = (lparam & (1 << 24)) != 0;
            const uint16_t scancode = static_cast<uint16_t>((lparam >> 16) & 0xFFu);
            pe.type = is_repeat ? PlatformEventType::KeyRepeat : PlatformEventType::KeyDown;
            pe.physical_key = key_map::win32_scancode_to_physical(scancode, extended);
            if (!pe.physical_key.valid()) {
                pe.physical_key = key_map::win32_vk_fallback_physical(static_cast<uint32_t>(wparam), extended);
            }
            pe.logical_key = key_map::win32_vk_to_logical(static_cast<uint32_t>(wparam), extended);
            m_window->handle_platform_event(pe);
            return true;
        }
        case WM_KEYUP:
        case WM_SYSKEYUP: {
            m_want_capture_keyboard = (m_window->focus_manager().focused_node() != nullptr);
            if (!m_want_capture_keyboard) return false;
            const bool extended = (lparam & (1 << 24)) != 0;
            const uint16_t scancode = static_cast<uint16_t>((lparam >> 16) & 0xFFu);
            pe.type = PlatformEventType::KeyUp;
            pe.physical_key = key_map::win32_scancode_to_physical(scancode, extended);
            if (!pe.physical_key.valid()) {
                pe.physical_key = key_map::win32_vk_fallback_physical(static_cast<uint32_t>(wparam), extended);
            }
            pe.logical_key = key_map::win32_vk_to_logical(static_cast<uint32_t>(wparam), extended);
            m_window->handle_platform_event(pe);
            return true;
        }
        case WM_CHAR: {
            m_want_capture_keyboard = (m_window->focus_manager().focused_node() != nullptr);
            if (!m_want_capture_keyboard) return false;
            const auto ch = static_cast<wchar_t>(wparam);
            if (ch >= 0xd800 && ch <= 0xdbff) {
                m_pending_high_surrogate = static_cast<uint16_t>(ch);
                return true;
            }
            const wchar_t high = static_cast<wchar_t>(std::exchange(m_pending_high_surrogate, uint16_t{0}));
            if (ch >= 32 && ch != 127) {
                wchar_t buf[2]{};
                size_t len = 0;
                if (ch >= 0xdc00 && ch <= 0xdfff) {
                    if (!high) return true;
                    buf[len++] = high;
                }
                buf[len++] = ch;
                pe.type = PlatformEventType::ImeCommit;
                pe.text = utf16_to_utf8(buf, len);
                if (!pe.text.empty()) {
                    m_window->handle_platform_event(pe);
                }
            }
            return true;
        }
        case WM_SIZE: {
            UINT width = LOWORD(lparam);
            UINT height = HIWORD(lparam);
            if (wparam != SIZE_MINIMIZED && width > 0 && height > 0) {
                resize(width, height, m_dpi_scale);
            }
            return false;
        }
        case WM_DPICHANGED: {
            const float next_dpi = static_cast<float>(LOWORD(wparam)) / 96.0f;
            if (next_dpi > 0.05f && native_hwnd) {
                RECT rc{};
                if (GetClientRect(native_hwnd, &rc)) {
                    resize(static_cast<uint32_t>(std::max<LONG>(1, rc.right - rc.left)),
                           static_cast<uint32_t>(std::max<LONG>(1, rc.bottom - rc.top)),
                           next_dpi);
                }
            }
            return false;
        }
        case WM_KILLFOCUS: {
            m_pending_high_surrogate = 0;
            m_want_capture_mouse = false;
            m_want_capture_keyboard = false;
            pe.type = PlatformEventType::WindowFocusLost;
            m_window->handle_platform_event(pe);
            return false;
        }
        default:
            return false;
    }
}

void DxOverlayHost::tick_pre_render() {
    if (Application* app = Application::current()) {
        app->dispatcher().process_tasks();
        app->backend().get_dispatcher().process_tasks();
    }
    AnimationManager::instance().tick_all(FrameClock::global().dt());
    if (m_window->has_pending_gesture_timers()) {
        m_window->tick_gestures();
    }
    if (m_window->has_blinking_cursor()) {
        m_window->tick_blinking_cursor();
    }
    m_want_capture_keyboard = (m_window->focus_manager().focused_node() != nullptr);
}

bool DxOverlayHost::render_d3d9(const kernetile::ExternalD3D9DrawParams& params) {
    if (m_api != DxOverlayApi::D3D9 || !m_window || !m_window->external_d3d9_ready()) return false;
    tick_pre_render();
    return m_window->render_external_d3d9_frame(params);
}

bool DxOverlayHost::render_d3d11(const kernetile::ExternalD3D11DrawParams& params) {
    if (m_api != DxOverlayApi::D3D11 || !m_window || !m_window->external_d3d11_ready()) return false;
    tick_pre_render();
    return m_window->render_external_d3d11_frame(params);
}

bool DxOverlayHost::render_d3d12(const kernetile::ExternalD3D12DrawParams& params) {
    if (m_api != DxOverlayApi::D3D12 || !m_window || !m_window->external_d3d12_ready()) return false;
    tick_pre_render();
    return m_window->render_external_d3d12_frame(params);
}

void DxOverlayHost::invalidate_device_objects() {
    if (m_window) {
        m_window->invalidate_external_device_objects();
    }
}

bool DxOverlayHost::is_ready() const noexcept {
    if (!m_window) return false;
    switch (m_api) {
        case DxOverlayApi::D3D9:  return m_window->external_d3d9_ready();
        case DxOverlayApi::D3D11: return m_window->external_d3d11_ready();
        case DxOverlayApi::D3D12: return m_window->external_d3d12_ready();
    }
    return false;
}

} // namespace ktui

#endif // defined(_WIN32)
