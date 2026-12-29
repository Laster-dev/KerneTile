#pragma once

#include "platform_types.hpp"
#include "platform_dispatcher.hpp"
#include "vsync_source.hpp"
#include "font_resolver.hpp"
#include <ktui/event/text_input_client.hpp>
#include <ktui/a11y/semantics.hpp>
#include <memory>
#include <ktui/core/fn.hpp>

namespace ktui {

// 跨平台抽象物理窗口接口
class IPlatformWindow {
public:
    virtual ~IPlatformWindow() = default;

    // ==================== 几何与尺寸 ====================
    virtual Vec2 size() const = 0;
    virtual void set_size(Vec2 new_size) = 0;
    virtual Vec2 min_size() const = 0;
    virtual void set_min_size(Vec2 min_sz) = 0;
    virtual Vec2 max_size() const = 0;
    virtual void set_max_size(Vec2 max_sz) = 0;

    virtual Vec2 position() const = 0;
    virtual void set_position(Vec2 pos) = 0;
    virtual void center_on_screen() = 0;
    virtual Rect screen_bounds() const = 0;

    // 将本窗口客户区内的逻辑 DIP 坐标转换为操作系统屏幕坐标（供独立 OS 浮窗定位）
    virtual Vec2 client_to_screen_pos(Vec2 local_dip) const {
        Vec2 wp = position();
        return Vec2{wp.x + local_dip.x, wp.y + local_dip.y};
    }

    // 当前窗口所在显示器的可用工作区边界，映射至本窗口客户区逻辑 DIP 坐标系中（用于独立 OS 浮窗翻转与防裁切）
    virtual Rect monitor_work_area_in_client_dip() const {
        Rect sb = screen_bounds();
        Vec2 wp = position();
        if (sb.width() > 0.0f && sb.height() > 0.0f) {
            return Rect::from_xywh(sb.min_x - wp.x, sb.min_y - wp.y, sb.width(), sb.height());
        }
        Vec2 sz = size();
        return Rect::from_xywh(0.0f, 0.0f, sz.x, sz.y);
    }

    // 获取指定客户区逻辑 DIP 坐标所在显示器的可用工作区边界（用于托盘菜单等跨屏弹出场景）
    virtual Rect monitor_work_area_for_client_dip(Vec2 /*local_dip*/) const {
        return monitor_work_area_in_client_dip();
    }

    // 窗口客户区在当前显示器上的归一化坐标 [0..1]，用于自算云母 (Mica) 屏幕空间壁纸采样
    virtual Rect monitor_uv_rect() const {
        Rect sb = screen_bounds();
        Vec2 pos = position();
        Vec2 sz = size();
        float mw = std::max(1.0f, sb.width());
        float mh = std::max(1.0f, sb.height());
        return Rect::from_xywh((pos.x - sb.min_x) / mw, (pos.y - sb.min_y) / mh, sz.x / mw, sz.y / mh);
    }

    // ==================== 呈现状态 ====================
    virtual void show() = 0;
    virtual void hide() = 0;
    virtual bool is_visible() const = 0;

    virtual void minimize() = 0;
    virtual void maximize() = 0;
    virtual void restore() = 0;
    virtual bool is_minimized() const = 0;
    virtual bool is_maximized() const = 0;

    virtual void set_fullscreen(bool fullscreen) = 0;
    virtual bool is_fullscreen() const = 0;

    virtual void activate() = 0;
    virtual bool is_active() const = 0;
    virtual void focus() = 0;
    virtual bool has_focus() const = 0;

    virtual void set_always_on_top(bool always_on_top) = 0;
    virtual bool is_always_on_top() const = 0;
    virtual void flash_taskbar(bool flash) = 0;

    // ==================== 外观与标题栏 ====================
    virtual std::string title() const = 0;
    virtual void set_title(const std::string& title) = 0;
    virtual void set_icon(const std::string& icon_path) = 0;

    virtual void set_resizable(bool resizable) = 0;
    virtual bool is_resizable() const = 0;

    virtual void set_opacity(float opacity) = 0;
    virtual float opacity() const = 0;

    virtual void set_decorated(bool decorated) = 0;
    virtual bool is_decorated() const = 0;
    // Return the left inset in platform points if native buttons replace the drawn controls.
    virtual float set_custom_titlebar_buttons(TitlebarButtons) { return 0.0f; }
    virtual void set_titlebar_hit_test_callback(Fn<TitlebarHitTest(PointF local_pos)> cb) = 0;

    // 原生系统级窗口背景材质 (Windows 11 22H2+ DWMWA_SYSTEMBACKDROP_TYPE)
    // backdrop_type: 0=None, 1=Mica, 2=MicaAlt, 3=Acrylic
    // 返回 true 表示原生系统已接管背景材质（配合透明交换链）；返回 false 表示回退到内置自算材质
    [[nodiscard]] virtual bool supports_native_backdrop() const noexcept { return false; }
    [[nodiscard]] virtual bool set_native_backdrop(uint8_t backdrop_type, bool is_dark) {
        (void)backdrop_type;
        (void)is_dark;
        return false;
    }

    // ==================== 显示器与 DPI ====================
    virtual float dpi_scale() const = 0;
    virtual float render_scale() const = 0;
    virtual uint32_t refresh_rate() const = 0;

    // ==================== 原生句柄 ====================
    virtual void* get_native_handle() const = 0;
    virtual void* get_compute_display() const = 0;

    // ==================== 帧呈现与重绘请求 ====================
    virtual void present_rgba8(const uint8_t* rgba, uint32_t width, uint32_t height) {
        present_rgba8_region(rgba, width, height, 0, 0, width, height);
    }
    virtual void present_rgba8_region(const uint8_t* rgba, uint32_t width, uint32_t height,
                                      uint32_t dirty_x, uint32_t dirty_y,
                                      uint32_t dirty_w, uint32_t dirty_h) = 0;
    // 可选零拷贝原生 BGRA8 表面接口 (Win32 GDI CreateDIBSection 直写，免除 RGBA->BGRA 转换与双份帧缓冲)
    virtual uint8_t* acquire_native_bgra8_surface(uint32_t width, uint32_t height, bool& out_reallocated) {
        (void)width; (void)height; out_reallocated = false;
        return nullptr;
    }
    virtual void present_native_bgra8_region(uint32_t width, uint32_t height,
                                             uint32_t dirty_x, uint32_t dirty_y,
                                             uint32_t dirty_w, uint32_t dirty_h) {
        (void)width; (void)height; (void)dirty_x; (void)dirty_y; (void)dirty_w; (void)dirty_h;
    }
    virtual void invalidate() = 0;
    virtual void on_paint_requested(Fn<void()> handler) = 0;

    // ==================== 框架级 IME 输入法与光标形状控制 ====================
    virtual void set_ime_enabled(bool enabled) = 0;
    virtual void set_ime_cursor_rect(Rect cursor_rect) = 0;
    virtual void set_ime_configuration(const TextInputConfiguration& config) { (void)config; }
    virtual void update_ime_editing_value(std::string_view text, size_t sel_base, size_t sel_extent) {
        (void)text;
        (void)sel_base;
        (void)sel_extent;
    }
    virtual void set_cursor(CursorShape cursor) = 0;

    // ==================== 跨平台无障碍桥接 (按需惰性激活，默认零开销空实现) ====================
    virtual void set_a11y_bridge(IA11yBridge* bridge) { (void)bridge; }
    virtual bool is_a11y_active() const noexcept { return false; }
    virtual void notify_a11y_tree_updated() {}
    virtual void notify_a11y_focus_changed(uint32_t node_id) { (void)node_id; }
    virtual void notify_a11y_announcement(std::string_view text) { (void)text; }

    // ==================== 回调与销毁 ====================
    virtual void on_close_requested(Fn<bool()> handler) = 0;
    virtual void on_resized(Fn<void(Vec2 new_size)> handler) = 0;
    virtual void on_moved(Fn<void(Vec2 new_pos)> handler) = 0;
    virtual void on_dpi_changed(Fn<void(float new_dpi)> handler) = 0;
    virtual void on_focus_changed(Fn<void(bool focused)> handler) = 0;
    virtual void close() = 0;
};

// 跨平台平台抽象层统一后端接口
class IPlatformBackend {
public:
    virtual ~IPlatformBackend() = default;

    virtual bool init() = 0;
    virtual void poll_events() = 0;
    virtual void wait_events(uint32_t timeout_ms = 0) = 0;
    virtual void wait_events_us(uint64_t timeout_us) {
        wait_events(timeout_us == 0 ? 0u : static_cast<uint32_t>((timeout_us + 999u) / 1000u));
    }
    virtual void wake() {}
    virtual bool quit_requested() const noexcept { return false; }
    virtual void post_quit(int exit_code = 0) { (void)exit_code; wake(); }

    // 创建顶层窗口
    virtual std::unique_ptr<IPlatformWindow> create_window(const WindowDesc& desc) = 0;

    // 当前平台是否支持创建独立系统级顶层浮窗 (Windows/macOS/Linux X11 为 true; Web/Android/Headless 单窗口平台为 false)
    virtual bool supports_os_popup() const noexcept { return false; }

    // 创建可突破宿主窗口边界的 OS 级无边框顶层浮窗 (不抢占主窗口激活状态)
    virtual std::unique_ptr<IPlatformWindow> create_popup_window(
        void* owner_native_handle, Rect screen_rect, bool transparent = false) {
        if (!supports_os_popup()) return nullptr;
        WindowDesc desc{};
        desc.title = "KTUI Popup";
        desc.type = WindowType::Popup;
        desc.parent_handle = owner_native_handle;
        desc.position = {screen_rect.min_x, screen_rect.min_y};
        desc.size = {std::max(1.0f, screen_rect.width()), std::max(1.0f, screen_rect.height())};
        desc.min_size = {1.0f, 1.0f};
        desc.resizable = false;
        desc.decorated = false;
        desc.custom_titlebar = false;
        desc.always_on_top = true;
        desc.transparent = transparent;
        return create_window(desc);
    }

    // 获取核心子系统抽象引用
    virtual IPlatformDispatcher& get_dispatcher() = 0;
    virtual IVSyncSource& get_vsync_source() = 0;
    virtual IFontResolver& get_font_resolver() = 0;

    // 系统剪贴板 (UTF-8)
    virtual std::string get_clipboard_text() const = 0;
    virtual void set_clipboard_text(const std::string& utf8_text) = 0;

    // 注册全局事件监听器
    virtual void set_event_callback(Fn<void(const PlatformEvent&)> callback) = 0;

    // 触感反馈 (HapticFeedback)
    virtual void trigger_haptic(HapticFeedbackKind kind) { (void)kind; }

    virtual void shutdown() = 0;
};

// 平台后端统一工厂
std::unique_ptr<IPlatformBackend> create_platform_backend(bool force_headless = false);

} // namespace ktui
