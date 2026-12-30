#pragma once

#if defined(_WIN32)

#include <ktui/pal/platform_backend.hpp>
#include "headless_backend.hpp"
#include "win32_uia.hpp"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <atomic>
#include <vector>

namespace ktui {

class Win32Window : public IPlatformWindow {
public:
    Win32Window(const WindowDesc& desc, HINSTANCE hinstance);
    ~Win32Window() override;

    Vec2 size() const override { return m_size; }
    void set_size(Vec2 new_size) override;
    Vec2 min_size() const override { return m_min_size; }
    void set_min_size(Vec2 min_sz) override { m_min_size = min_sz; }
    Vec2 max_size() const override { return m_max_size; }
    void set_max_size(Vec2 max_sz) override { m_max_size = max_sz; }

    Vec2 position() const override { return m_position; }
    void set_position(Vec2 pos) override;
    void center_on_screen() override;
    Rect screen_bounds() const override;
    Vec2 client_to_screen_pos(Vec2 local_dip) const override;
    Rect monitor_work_area_in_client_dip() const override;
    Rect monitor_work_area_for_client_dip(Vec2 local_dip) const override;
    Rect monitor_uv_rect() const override;

    void show() override;
    void hide() override;
    bool is_visible() const override;

    void minimize() override;
    void maximize() override;
    void restore() override;
    bool is_minimized() const override;
    bool is_maximized() const override;

    void set_fullscreen(bool fullscreen) override;
    bool is_fullscreen() const override { return m_fullscreen; }

    void activate() override;
    bool is_active() const override;
    void focus() override;
    bool has_focus() const override;

    void set_always_on_top(bool always_on_top) override;
    bool is_always_on_top() const override { return m_always_on_top; }
    void flash_taskbar(bool flash) override;

    std::string title() const override { return m_title; }
    void set_title(const std::string& title) override;
    void set_icon(const std::string& icon_path) override;

    void set_resizable(bool resizable) override;
    bool is_resizable() const override { return m_resizable; }

    void set_opacity(float opacity) override;
    float opacity() const override { return m_opacity; }

    void set_decorated(bool decorated) override;
    bool is_decorated() const override { return m_decorated; }
    void set_titlebar_hit_test_callback(Fn<TitlebarHitTest(PointF local_pos)> cb) override {
        m_titlebar_hit_test = std::move(cb);
    }

    float dpi_scale() const override { return m_dpi_scale; }
    uint32_t refresh_rate() const override { return m_refresh_rate; }

    float render_scale() const override { return m_dpi_scale; }
    void* get_compute_display() const override { return nullptr; }
    void* get_native_handle() const override { return static_cast<void*>(m_hwnd); }
    bool supports_native_backdrop() const noexcept override;
    bool set_native_backdrop(uint8_t backdrop_type, bool is_dark) override;

    void present_rgba8(const uint8_t* rgba, uint32_t width, uint32_t height) override;
    void present_rgba8_region(const uint8_t* rgba, uint32_t width, uint32_t height,
                              uint32_t dirty_x, uint32_t dirty_y,
                              uint32_t dirty_w, uint32_t dirty_h) override;
    uint8_t* acquire_native_bgra8_surface(uint32_t width, uint32_t height, bool& out_reallocated) override;
    void present_native_bgra8_region(uint32_t width, uint32_t height,
                                     uint32_t dirty_x, uint32_t dirty_y,
                                     uint32_t dirty_w, uint32_t dirty_h) override;
    void invalidate() override;
    void on_paint_requested(Fn<void()> handler) override { m_on_paint = std::move(handler); }

    void set_ime_enabled(bool enabled) override;
    void set_ime_cursor_rect(Rect cursor_rect) override;
    void set_cursor(CursorShape cursor) override;

    void set_a11y_bridge(IA11yBridge* bridge) override {
        m_uia_host.attach(m_hwnd, bridge, m_dpi_scale);
    }
    bool is_a11y_active() const noexcept override {
        return m_uia_host.is_active();
    }
    void notify_a11y_tree_updated() override {
        m_uia_host.notify_tree_updated();
    }
    void notify_a11y_focus_changed(uint32_t node_id) override {
        m_uia_host.notify_focus_changed(node_id);
    }

    void on_close_requested(Fn<bool()> handler) override { m_on_close = std::move(handler); }
    [[nodiscard]] bool can_cancel_close() const noexcept override { return !m_close_notified; }
    void on_resized(Fn<void(Vec2 new_size)> handler) override { m_on_resized = std::move(handler); }
    void on_moved(Fn<void(Vec2 new_pos)> handler) override { m_on_moved = std::move(handler); }
    void on_dpi_changed(Fn<void(float new_dpi)> handler) override { m_on_dpi_changed = std::move(handler); }
    void on_focus_changed(Fn<void(bool focused)> handler) override { m_on_focus_changed = std::move(handler); }
    void close() override;

    HWND hwnd() const { return m_hwnd; }
    void attach_hwnd(HWND hwnd) noexcept { m_hwnd = hwnd; }
    LRESULT handle_message(UINT msg, WPARAM wparam, LPARAM lparam);

private:
    [[nodiscard]] bool uses_native_resize_frame() const noexcept;
    void update_window_style();
    void update_dwm_chrome();

    void release_gdi_surface();

    HWND m_hwnd = nullptr;
    HINSTANCE m_hinstance = nullptr;
    HDC m_mem_dc = nullptr;
    HBITMAP m_dib_bitmap = nullptr;
    HGDIOBJ m_dib_old_obj = nullptr;
    uint32_t* m_dib_bits = nullptr;
    uint32_t m_dib_w = 0;
    uint32_t m_dib_h = 0;
    std::string m_title;
    Vec2 m_size;
    Vec2 m_min_size;
    Vec2 m_max_size;
    Vec2 m_position{100.0f, 100.0f};
    Vec2 m_move_start_pos{100.0f, 100.0f};
    bool m_in_size_move = false;
    bool m_minimized = false;
    bool m_size_dirty_in_modal = false;
    int64_t m_last_size_paint_qpc = 0;
    double m_qpc_inv_freq = 0.0;
    bool m_fullscreen = false;
    bool m_last_maximized = false;
    bool m_always_on_top = false;
    bool m_resizable = true;
    bool m_decorated = true;
    bool m_is_popup = false;
    bool m_transparent = false;
    bool m_has_no_redirection_bitmap = false;
    bool m_native_backdrop_active = false;
    bool m_native_backdrop_dark = true;
    uint8_t m_native_backdrop_type = 0;
    float m_opacity = 1.0f;
    float m_dpi_scale = 1.0f;
    uint32_t m_refresh_rate = 60;
    RECT m_normal_rect{}; // 退出全屏时的窗口恢复坐标

    Fn<TitlebarHitTest(PointF)> m_titlebar_hit_test;
    Fn<void()> m_on_paint;
    Fn<bool()> m_on_close;
    Fn<void(Vec2)> m_on_resized;
    Fn<void(Vec2)> m_on_moved;
    Fn<void(float)> m_on_dpi_changed;
    Fn<void(bool)> m_on_focus_changed;
    Rect m_ime_cursor_rect{};
    bool m_ime_enabled = false;
    bool m_close_notified = false;
    bool m_mouse_leave_tracked = false;
    wchar_t m_pending_high_surrogate = 0;
    CursorShape m_cursor_shape = CursorShape::Arrow;
    HICON m_custom_icon = nullptr;
    Win32UiaHost m_uia_host;
    std::shared_ptr<bool> m_alive{std::make_shared<bool>(true)};

public:
    void set_mouse_leave_tracked(bool v) noexcept { m_mouse_leave_tracked = v; }
    [[nodiscard]] bool mouse_leave_tracked() const noexcept { return m_mouse_leave_tracked; }
    [[nodiscard]] std::shared_ptr<bool> alive_token() const noexcept { return m_alive; }
};

// Windows 原生 PAL 平台后端
class Win32Backend : public IPlatformBackend {
public:
    Win32Backend();
    ~Win32Backend() override;

    bool init() override;
    void poll_events() override;
    void wait_events(uint32_t timeout_ms = 0) override;
    void wait_events_us(uint64_t timeout_us) override;
    void wake() override;
    bool quit_requested() const noexcept override { return m_quit_requested; }
    void post_quit(int exit_code = 0) override;

    void unregister_window(HWND hwnd);

    bool supports_os_popup() const noexcept override { return true; }
    std::unique_ptr<IPlatformWindow> create_window(const WindowDesc& desc) override;

    IPlatformDispatcher& get_dispatcher() override { return m_dispatcher; }
    IVSyncSource& get_vsync_source() override { return m_vsync; }
    IFontResolver& get_font_resolver() override { return m_font_resolver; }

    std::string get_clipboard_text() const override;
    void set_clipboard_text(const std::string& utf8_text) override;

    void set_event_callback(Fn<void(const PlatformEvent&)> callback) override {
        m_event_callback = std::move(callback);
    }

    void shutdown() override;

    static Win32Backend* instance() { return s_instance; }
    void dispatch_platform_event(const PlatformEvent& event);

private:
    static LRESULT CALLBACK static_wnd_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);

    static Win32Backend* s_instance;
    HINSTANCE m_hinstance = nullptr;
    HeadlessDispatcher m_dispatcher;
    HeadlessVSyncSource m_vsync;
    DefaultFontResolver m_font_resolver;
    Fn<void(const PlatformEvent&)> m_event_callback;
    std::vector<std::pair<HWND, Win32Window*>> m_window_map;
    std::atomic<HWND> m_primary_hwnd{nullptr};
    HANDLE m_wait_timer = nullptr;
    DWORD m_ui_thread_id = 0;
    bool m_mouse_move_seen = false;
    bool m_class_registered = false;
    bool m_quit_requested = false;
};

} // namespace ktui

#endif // defined(_WIN32)
