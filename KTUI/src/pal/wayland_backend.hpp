#pragma once

#if defined(KTUI_HAS_WAYLAND)

#include <ktui/tree/deferred_unmount.hpp>
#include <kernetile/core/log.hpp>
#include <ktui/pal/platform_backend.hpp>
#include <ktui/event/keyboard_keys.hpp>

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
#if defined(KTUI_HAS_WAYLAND_TEXT_INPUT)
#include "text-input-unstable-v3-client-protocol.h"
#endif
#include <unordered_map>

namespace ktui {

class WaylandDispatcher final : public IPlatformDispatcher {
public:
    explicit WaylandDispatcher(int wake_write_fd) : m_wake_write_fd(wake_write_fd) {}

    void post_task(Fn<void()> task) override {
        if (!task) return;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_tasks.push_back(std::move(task));
        }
        wake();
    }

    size_t process_tasks() override {
        std::deque<Fn<void()>> ready;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            ready.swap(m_tasks);
        }
        const size_t count = ready.size();
        for (auto& fn : ready) {
            DeferredUnmountQueue::DispatchScope unmount_guard;
            if (fn) fn();
        }
        return count;
    }

    bool has_pending_tasks() const override {
        std::lock_guard<std::mutex> lock(m_mutex);
        return !m_tasks.empty();
    }

    int next_timeout_ms(int max_timeout_ms) const {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_tasks.empty() ? max_timeout_ms : 0;
    }

private:
    void wake() {
        if (m_wake_write_fd >= 0) {
            const uint8_t b = 1;
            ssize_t ignored = ::write(m_wake_write_fd, &b, 1);
            (void)ignored;
        }
    }

    int m_wake_write_fd{-1};
    mutable std::mutex m_mutex;
    std::deque<Fn<void()>> m_tasks;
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

    bool is_sleeping() const override { return m_requests.empty(); }
    bool has_pending() const noexcept { return !m_requests.empty(); }

    void dispatch_frame(double timestamp_sec) {
        if (m_requests.empty()) return;
        auto pending = std::move(m_requests);
        m_requests.clear();
        for (auto& r : pending) {
            DeferredUnmountQueue::DispatchScope unmount_guard;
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
    uint32_t refresh_rate() const override;

    void* get_native_handle() const override { return m_surface; }
    void* get_compute_display() const override { return nullptr; }

    void present_rgba8_region(const uint8_t* rgba, uint32_t width, uint32_t height,
                              uint32_t dirty_x, uint32_t dirty_y,
                              uint32_t dirty_w, uint32_t dirty_h) override;
    void invalidate() override { m_needs_paint = true; }
    void on_paint_requested(Fn<void()> handler) override { m_paint_handler = std::move(handler); }

    void set_ime_enabled(bool enabled) override;
    void set_ime_cursor_rect(Rect cursor_rect) override;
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

    std::string get_clipboard_text() const override;
    void set_clipboard_text(const std::string& utf8_text) override;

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
    uint32_t refresh_rate() const noexcept { return m_refresh_rate; }
    void set_ime_enabled(bool enabled);
    void set_ime_cursor_rect(Rect cursor_rect);
#if defined(KTUI_HAS_WAYLAND_FRACTIONAL_SCALE)
    wp_fractional_scale_manager_v1* fractional_scale_mgr() const noexcept { return m_fractional_scale_mgr; }
#endif
    void register_window(WaylandWindow* win);
    void unregister_window(WaylandWindow* win);
    WaylandWindow* find_window_by_surface(wl_surface* s) const noexcept;
    void emit_event(const PlatformEvent& ev);

    // 协议回调转发
    void on_registry_global(wl_registry* reg, uint32_t name, const char* iface, uint32_t version);
    void on_output_mode(uint32_t flags, int32_t refresh_mhz);
    void on_seat_capabilities(uint32_t caps);
    void on_pointer_enter(wl_surface* surface, wl_fixed_t sx, wl_fixed_t sy);
    void on_pointer_leave(wl_surface* surface);
    void on_pointer_motion(wl_fixed_t sx, wl_fixed_t sy);
    void on_pointer_button(uint32_t serial, uint32_t button, uint32_t state);
    void on_pointer_axis(uint32_t axis, wl_fixed_t value);
    void on_touch_down(wl_surface* surface, int32_t id, wl_fixed_t sx, wl_fixed_t sy);
    void on_touch_up(int32_t id);
    void on_touch_motion(int32_t id, wl_fixed_t sx, wl_fixed_t sy);
    void on_touch_cancel();
    void on_keyboard_keymap(uint32_t format, int32_t fd, uint32_t size);
    void on_keyboard_enter(wl_surface* surface);
    void on_keyboard_leave(wl_surface* surface);
    void on_keyboard_key(uint32_t key, uint32_t state);
    void on_keyboard_modifiers(uint32_t depressed, uint32_t latched, uint32_t locked, uint32_t group);
    void on_data_offer(wl_data_offer* offer);
    void on_data_selection(wl_data_offer* offer);
    void on_dnd_enter(wl_surface* surface, wl_fixed_t sx, wl_fixed_t sy, wl_data_offer* offer);
    void on_dnd_motion(wl_fixed_t sx, wl_fixed_t sy);
    void on_dnd_leave();
    void on_dnd_drop();
    void on_data_source_send(const char* mime_type, int32_t fd);
    void on_data_source_cancelled(wl_data_source* source);
#if defined(KTUI_HAS_WAYLAND_TEXT_INPUT)
    void on_text_input_preedit(const char* text, int32_t cursor_begin);
    void on_text_input_commit(const char* text);
    void on_text_input_done();
#endif

private:
    void drain_wake_pipe();
    void pump_windows_and_vsync();
    std::string read_offer_mime(wl_data_offer* offer, const char* mime) const;

    wl_display* m_display{nullptr};
    wl_registry* m_registry{nullptr};
    wl_compositor* m_compositor{nullptr};
    wl_shm* m_shm{nullptr};
    xdg_wm_base* m_xdg_wm_base{nullptr};
    wl_seat* m_seat{nullptr};
    wl_pointer* m_pointer{nullptr};
    wl_keyboard* m_keyboard{nullptr};
    wl_touch* m_touch{nullptr};
    wl_output* m_output{nullptr};
    wl_data_device_manager* m_data_device_mgr{nullptr};
    wl_data_device* m_data_device{nullptr};
    wl_data_source* m_clipboard_source{nullptr};
    wl_data_offer* m_selection_offer{nullptr};
    wl_data_offer* m_dnd_offer{nullptr};
    WaylandWindow* m_dnd_window{nullptr};
    PointF m_dnd_pos{0.0f, 0.0f};
    uint32_t m_last_serial{0};
    uint32_t m_refresh_rate{60};
#if defined(KTUI_HAS_WAYLAND_FRACTIONAL_SCALE)
    wp_fractional_scale_manager_v1* m_fractional_scale_mgr{nullptr};
#endif
#if defined(KTUI_HAS_WAYLAND_TEXT_INPUT)
    zwp_text_input_manager_v3* m_text_input_mgr{nullptr};
    zwp_text_input_v3* m_text_input{nullptr};
    std::string m_ime_pending_preedit;
    int32_t m_ime_pending_cursor{0};
    bool m_ime_has_preedit{false};
    std::string m_ime_pending_commit;
    bool m_ime_has_commit{false};
#endif

    struct TouchPoint {
        WaylandWindow* win{nullptr};
        PointF pos{0.0f, 0.0f};
    };
    std::unordered_map<int32_t, TouchPoint> m_touch_points;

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
    uint32_t m_pointer_buttons{PointerButtons::kNone};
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
