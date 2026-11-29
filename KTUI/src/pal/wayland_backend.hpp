#pragma once

#if defined(KTUI_HAS_WAYLAND)

#include <kernetile/core/log.hpp>
#include <ktui/pal/platform_backend.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>
#include <vector>

#include <errno.h>
#include <fcntl.h>
#include <linux/input-event-codes.h>
#include <poll.h>
#include <sys/mman.h>
#include <unistd.h>

#include <wayland-client.h>
#include <xkbcommon/xkbcommon.h>
#include "xdg-shell-client-protocol.h"
#if defined(KTUI_HAS_WAYLAND_FRACTIONAL_SCALE)
#include "fractional-scale-v1-client-protocol.h"
#endif

namespace ktui {

// XKB KeySym -> 通用虚拟键码 (对标 Windows VK_*)
static inline uint32_t xkb_keysym_to_virtual_key(xkb_keysym_t sym) {
    switch (sym) {
        case XKB_KEY_BackSpace:   return 8;
        case XKB_KEY_Tab:
        case XKB_KEY_ISO_Left_Tab:return 9;
        case XKB_KEY_Clear:       return 12;
        case XKB_KEY_Return:
        case XKB_KEY_KP_Enter:    return 13;
        case XKB_KEY_Shift_L:
        case XKB_KEY_Shift_R:     return 16;
        case XKB_KEY_Control_L:
        case XKB_KEY_Control_R:   return 17;
        case XKB_KEY_Alt_L:
        case XKB_KEY_Alt_R:       return 18;
        case XKB_KEY_Pause:       return 19;
        case XKB_KEY_Caps_Lock:   return 20;
        case XKB_KEY_Escape:      return 27;
        case XKB_KEY_space:       return 32;
        case XKB_KEY_Page_Up:     return 33;
        case XKB_KEY_Page_Down:   return 34;
        case XKB_KEY_End:         return 35;
        case XKB_KEY_Home:        return 36;
        case XKB_KEY_Left:        return 37;
        case XKB_KEY_Up:          return 38;
        case XKB_KEY_Right:       return 39;
        case XKB_KEY_Down:        return 40;
        case XKB_KEY_Insert:      return 45;
        case XKB_KEY_Delete:      return 46;
        case XKB_KEY_Super_L:     return 91;
        case XKB_KEY_Super_R:     return 92;
        default: break;
    }
    if (sym >= XKB_KEY_0 && sym <= XKB_KEY_9) return static_cast<uint32_t>(sym);
    if (sym >= XKB_KEY_a && sym <= XKB_KEY_z) return static_cast<uint32_t>(sym - XKB_KEY_a + 'A');
    if (sym >= XKB_KEY_A && sym <= XKB_KEY_Z) return static_cast<uint32_t>(sym);
    if (sym >= XKB_KEY_F1 && sym <= XKB_KEY_F12) return static_cast<uint32_t>(112 + (sym - XKB_KEY_F1));
    return 0;
}

class WaylandDispatcher final : public IPlatformDispatcher {
public:
    explicit WaylandDispatcher(int wake_write_fd) : m_wake_write_fd(wake_write_fd) {}

    void post(Fn<void()> task) override {
        if (!task) return;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_tasks.push_back(std::move(task));
        }
        wake();
    }

    void post_delayed(Fn<void()> task, uint32_t delay_ms) override {
        if (!task) return;
        auto due = std::chrono::steady_clock::now() + std::chrono::milliseconds(delay_ms);
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_delayed.push_back(DelayedTask{due, std::move(task)});
        }
        wake();
    }

    bool is_ui_thread() const noexcept override { return true; }

    void process_tasks() {
        std::deque<Fn<void()>> ready;
        const auto now = std::chrono::steady_clock::now();
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            ready.swap(m_tasks);
            auto it = m_delayed.begin();
            while (it != m_delayed.end()) {
                if (it->due <= now) {
                    ready.push_back(std::move(it->task));
                    it = m_delayed.erase(it);
                } else {
                    ++it;
                }
            }
        }
        for (auto& fn : ready) {
            if (fn) fn();
        }
    }

    int next_timeout_ms(int max_timeout_ms) const {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (!m_tasks.empty()) return 0;
        if (m_delayed.empty()) return max_timeout_ms;
        auto soonest = m_delayed.front().due;
        for (const auto& d : m_delayed) {
            if (d.due < soonest) soonest = d.due;
        }
        auto now = std::chrono::steady_clock::now();
        if (soonest <= now) return 0;
        auto diff = std::chrono::duration_cast<std::chrono::milliseconds>(soonest - now).count();
        if (max_timeout_ms < 0) return static_cast<int>(diff);
        return static_cast<int>(std::min<int64_t>(diff, max_timeout_ms));
    }

private:
    void wake() {
        if (m_wake_write_fd >= 0) {
            const uint8_t b = 1;
            ssize_t ignored = ::write(m_wake_write_fd, &b, 1);
            (void)ignored;
        }
    }

    struct DelayedTask {
        std::chrono::steady_clock::time_point due;
        Fn<void()> task;
    };

    int m_wake_write_fd{-1};
    mutable std::mutex m_mutex;
    std::deque<Fn<void()>> m_tasks;
    std::vector<DelayedTask> m_delayed;
};

class WaylandVSyncSource final : public IVSyncSource {
public:
    uint64_t request_frame(Fn<void(double)> callback) override {
        uint64_t id = m_next_id++;
        m_requests.push_back(Req{id, std::move(callback)});
        return id;
    }

    void cancel_frame(uint64_t request_id) override {
        m_requests.erase(
            std::remove_if(m_requests.begin(), m_requests.end(),
                           [request_id](const Req& r) { return r.id == request_id; }),
            m_requests.end());
    }

    bool has_pending() const noexcept { return !m_requests.empty(); }

    void dispatch_frame(double timestamp_sec) {
        if (m_requests.empty()) return;
        auto pending = std::move(m_requests);
        m_requests.clear();
        for (auto& r : pending) {
            if (r.cb) r.cb(timestamp_sec);
        }
    }

private:
    struct Req {
        uint64_t id{0};
        Fn<void(double)> cb;
    };
    uint64_t m_next_id{1};
    std::vector<Req> m_requests;
};

class WaylandFontResolver final : public IFontResolver {
public:
    std::string resolve_font(FontFamilyCategory category, FontWeight weight = FontWeight::Regular) override {
        (void)weight;
        switch (category) {
            case FontFamilyCategory::Serif:     return "serif";
            case FontFamilyCategory::Monospace: return "monospace";
            default:                            return "sans-serif";
        }
    }
    std::string resolve_font_by_name(const std::string& family_name) override {
        return family_name.empty() ? "sans-serif" : family_name;
    }
};

class WaylandBackend;

class WaylandWindow final : public IPlatformWindow {
public:
    WaylandWindow(WaylandBackend* backend, const WindowDesc& desc);
    ~WaylandWindow() override;

    Vec2 size() const override { return m_size; }
    void set_size(Vec2 new_size) override {
        m_size = Vec2{std::max(1.0f, new_size.x), std::max(1.0f, new_size.y)};
        if (m_resize_handler) m_resize_handler(m_size);
        invalidate();
    }
    Vec2 min_size() const override { return m_min_size; }
    void set_min_size(Vec2 min_sz) override;
    Vec2 max_size() const override { return m_max_size; }
    void set_max_size(Vec2 max_sz) override;

    Vec2 position() const override { return Vec2{0.0f, 0.0f}; }
    void set_position(Vec2 pos) override { (void)pos; }
    void center_on_screen() override {}
    Rect screen_bounds() const override { return Rect::from_xywh(0.0f, 0.0f, 1920.0f, 1080.0f); }

    void show() override;
    void hide() override { m_visible = false; }
    bool is_visible() const override { return m_visible && !m_closed; }

    void minimize() override;
    void maximize() override;
    void restore() override;
    bool is_minimized() const override { return false; }
    bool is_maximized() const override { return m_maximized; }

    void set_fullscreen(bool fullscreen) override;
    bool is_fullscreen() const override { return m_fullscreen; }

    void activate() override {}
    bool is_active() const override { return m_active; }
    void focus() override {}
    bool has_focus() const override { return m_focused; }

    void set_always_on_top(bool always_on_top) override { (void)always_on_top; }
    bool is_always_on_top() const override { return false; }
    void flash_taskbar(bool flash) override { (void)flash; }

    std::string title() const override { return m_title; }
    void set_title(const std::string& title) override;
    void set_icon(const std::string& icon_path) override { (void)icon_path; }

    void set_resizable(bool resizable) override { m_resizable = resizable; }
    bool is_resizable() const override { return m_resizable; }

    void set_opacity(float opacity) override { m_opacity = opacity; }
    float opacity() const override { return m_opacity; }

    void set_decorated(bool decorated) override { m_decorated = decorated; }
    bool is_decorated() const override { return m_decorated; }
    void set_titlebar_hit_test_callback(Fn<TitlebarHitTest(PointF local_pos)> cb) override {
        m_titlebar_hit_test = std::move(cb);
    }

    float dpi_scale() const override { return m_dpi_scale; }
    float render_scale() const override { return m_dpi_scale; }
    uint32_t refresh_rate() const override { return 60; }

    void* get_native_handle() const override { return m_surface; }
    void* get_compute_display() const override { return nullptr; }

    void present_rgba8_region(const uint8_t* rgba, uint32_t width, uint32_t height,
                              uint32_t dirty_x, uint32_t dirty_y,
                              uint32_t dirty_w, uint32_t dirty_h) override;
    void invalidate() override { m_needs_paint = true; }
    void on_paint_requested(Fn<void()> handler) override { m_paint_handler = std::move(handler); }

    void set_ime_enabled(bool enabled) override { (void)enabled; }
    void set_ime_cursor_rect(Rect cursor_rect) override { (void)cursor_rect; }
    void set_cursor(CursorShape cursor) override { (void)cursor; }

    void on_close_requested(Fn<bool()> handler) override { m_close_handler = std::move(handler); }
    void on_resized(Fn<void(Vec2 new_size)> handler) override { m_resize_handler = std::move(handler); }
    void on_moved(Fn<void(Vec2 new_pos)> handler) override { m_move_handler = std::move(handler); }
    void on_dpi_changed(Fn<void(float new_dpi)> handler) override { m_dpi_handler = std::move(handler); }
    void on_focus_changed(Fn<void(bool focused)> handler) override { m_focus_handler = std::move(handler); }
    void close() override;

    // 内部供 Wayland 协议回调调用
    wl_surface* surface() const noexcept { return m_surface; }
    bool needs_paint() const noexcept { return m_needs_paint && !m_closed && m_configured; }
    void flush_paint();
    void handle_xdg_surface_configure(uint32_t serial);
    void handle_toplevel_configure(int32_t width, int32_t height, wl_array* states);
    void handle_toplevel_close();
    void handle_fractional_scale(uint32_t scale_120);
    void handle_focus_change(bool focused);
    bool try_start_interactive_move(PointF local_pos, uint32_t serial);

private:
    bool ensure_shm_buffer(uint32_t width, uint32_t height);
    void destroy_shm_buffer();

    WaylandBackend* m_backend{nullptr};
    wl_surface* m_surface{nullptr};
    xdg_surface* m_xdg_surface{nullptr};
    xdg_toplevel* m_xdg_toplevel{nullptr};
#if defined(KTUI_HAS_WAYLAND_FRACTIONAL_SCALE)
    wp_fractional_scale_v1* m_fractional_scale{nullptr};
#endif

    // wl_shm 帧缓冲
    wl_buffer* m_shm_buffer{nullptr};
    uint8_t* m_shm_data{nullptr};
    size_t m_shm_size{0};
    uint32_t m_shm_width{0};
    uint32_t m_shm_height{0};

    std::string m_title{"KerneTile"};
    Vec2 m_size{960.0f, 640.0f};
    Vec2 m_min_size{200.0f, 120.0f};
    Vec2 m_max_size{0.0f, 0.0f};
    float m_dpi_scale{1.0f};
    float m_opacity{1.0f};
    bool m_visible{false};
    bool m_configured{false};
    bool m_closed{false};
    bool m_maximized{false};
    bool m_fullscreen{false};
    bool m_active{false};
    bool m_focused{false};
    bool m_resizable{true};
    bool m_decorated{true};
    bool m_needs_paint{true};

    Fn<void()> m_paint_handler;
    Fn<bool()> m_close_handler;
    Fn<void(Vec2)> m_resize_handler;
    Fn<void(Vec2)> m_move_handler;
    Fn<void(float)> m_dpi_handler;
    Fn<void(bool)> m_focus_handler;
    Fn<TitlebarHitTest(PointF)> m_titlebar_hit_test;
};

class WaylandBackend final : public IPlatformBackend {
public:
    WaylandBackend();
    ~WaylandBackend() override;

    bool init() override;
    void poll_events() override;
    void wait_events(uint32_t timeout_ms = 0) override;
    void wake() override;
    bool quit_requested() const noexcept override { return m_quit_requested; }
    void post_quit(int exit_code = 0) override {
        (void)exit_code;
        m_quit_requested = true;
        wake();
    }

    std::unique_ptr<IPlatformWindow> create_window(const WindowDesc& desc) override;

    IPlatformDispatcher& get_dispatcher() override { return *m_dispatcher; }
    IVSyncSource& get_vsync_source() override { return m_vsync; }
    IFontResolver& get_font_resolver() override { return m_font_resolver; }

    std::string get_clipboard_text() const override { return m_clipboard_fallback; }
    void set_clipboard_text(const std::string& utf8_text) override { m_clipboard_fallback = utf8_text; }

    void set_event_callback(Fn<void(const PlatformEvent&)> callback) override {
        m_event_callback = std::move(callback);
    }

    void shutdown() override;

    // 供 WaylandWindow 与静态监听器访问
    wl_display* display() const noexcept { return m_display; }
    wl_compositor* compositor() const noexcept { return m_compositor; }
    wl_shm* shm() const noexcept { return m_shm; }
    xdg_wm_base* xdg_wm() const noexcept { return m_xdg_wm_base; }
    wl_seat* seat() const noexcept { return m_seat; }
#if defined(KTUI_HAS_WAYLAND_FRACTIONAL_SCALE)
    wp_fractional_scale_manager_v1* fractional_scale_mgr() const noexcept { return m_fractional_scale_mgr; }
#endif
    void register_window(WaylandWindow* win);
    void unregister_window(WaylandWindow* win);
    WaylandWindow* find_window_by_surface(wl_surface* s) const noexcept;
    void emit_event(const PlatformEvent& ev);

    // 协议回调转发
    void on_registry_global(wl_registry* reg, uint32_t name, const char* iface, uint32_t version);
    void on_seat_capabilities(uint32_t caps);
    void on_pointer_enter(wl_surface* surface, wl_fixed_t sx, wl_fixed_t sy);
    void on_pointer_leave(wl_surface* surface);
    void on_pointer_motion(wl_fixed_t sx, wl_fixed_t sy);
    void on_pointer_button(uint32_t serial, uint32_t button, uint32_t state);
    void on_pointer_axis(uint32_t axis, wl_fixed_t value);
    void on_keyboard_keymap(uint32_t format, int32_t fd, uint32_t size);
    void on_keyboard_enter(wl_surface* surface);
    void on_keyboard_leave(wl_surface* surface);
    void on_keyboard_key(uint32_t key, uint32_t state);
    void on_keyboard_modifiers(uint32_t depressed, uint32_t latched, uint32_t locked, uint32_t group);

private:
    void drain_wake_pipe();
    void pump_windows_and_vsync();

    wl_display* m_display{nullptr};
    wl_registry* m_registry{nullptr};
    wl_compositor* m_compositor{nullptr};
    wl_shm* m_shm{nullptr};
    xdg_wm_base* m_xdg_wm_base{nullptr};
    wl_seat* m_seat{nullptr};
    wl_pointer* m_pointer{nullptr};
    wl_keyboard* m_keyboard{nullptr};
#if defined(KTUI_HAS_WAYLAND_FRACTIONAL_SCALE)
    wp_fractional_scale_manager_v1* m_fractional_scale_mgr{nullptr};
#endif

    xkb_context* m_xkb_ctx{nullptr};
    xkb_keymap* m_xkb_keymap{nullptr};
    xkb_state* m_xkb_state{nullptr};

    int m_wake_pipe[2]{-1, -1};
    std::unique_ptr<WaylandDispatcher> m_dispatcher;
    WaylandVSyncSource m_vsync;
    WaylandFontResolver m_font_resolver;

    std::vector<WaylandWindow*> m_windows;
    WaylandWindow* m_pointer_window{nullptr};
    WaylandWindow* m_keyboard_window{nullptr};
    PointF m_pointer_pos{0.0f, 0.0f};
    uint32_t m_pointer_buttons{0};
    KeyModifiers m_modifiers{};

    std::string m_clipboard_fallback;
    Fn<void(const PlatformEvent&)> m_event_callback;
    bool m_initialized{false};
    bool m_quit_requested{false};
    std::chrono::steady_clock::time_point m_start_time{std::chrono::steady_clock::now()};
};

std::unique_ptr<IPlatformBackend> create_wayland_platform_backend();

} // namespace ktui

#endif // KTUI_HAS_WAYLAND
