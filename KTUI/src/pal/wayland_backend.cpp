#include "wayland_backend.hpp"

#if defined(KTUI_HAS_WAYLAND)

#include <sys/syscall.h>

namespace ktui {
namespace {

int create_shm_file(size_t size) {
    int fd = -1;
#if defined(SYS_memfd_create)
    fd = static_cast<int>(syscall(SYS_memfd_create, "kernetile-wl-shm", 0x0001u /* MFD_CLOEXEC */));
#endif
    if (fd < 0) {
        char name[64];
        std::snprintf(name, sizeof(name), "/kernetile-shm-%d-%llu",
                      static_cast<int>(getpid()),
                      static_cast<unsigned long long>(
                          std::chrono::steady_clock::now().time_since_epoch().count()));
        fd = shm_open(name, O_RDWR | O_CREAT | O_EXCL, 0600);
        if (fd >= 0) shm_unlink(name);
    }
    if (fd < 0) return -1;
    if (ftruncate(fd, static_cast<off_t>(size)) < 0) {
        ::close(fd);
        return -1;
    }
    return fd;
}

// ==================== Wayland 静态 C 回调表 ====================

void xdg_wm_base_ping(void*, xdg_wm_base* base, uint32_t serial) {
    xdg_wm_base_pong(base, serial);
}
const xdg_wm_base_listener kXdgWmBaseListener = {
    xdg_wm_base_ping
};

void xdg_surface_configure(void* data, xdg_surface*, uint32_t serial) {
    static_cast<WaylandWindow*>(data)->handle_xdg_surface_configure(serial);
}
const xdg_surface_listener kXdgSurfaceListener = {
    xdg_surface_configure
};

void xdg_toplevel_configure(void* data, xdg_toplevel*, int32_t w, int32_t h, wl_array* states) {
    static_cast<WaylandWindow*>(data)->handle_toplevel_configure(w, h, states);
}
void xdg_toplevel_close(void* data, xdg_toplevel*) {
    static_cast<WaylandWindow*>(data)->handle_toplevel_close();
}
const xdg_toplevel_listener kXdgToplevelListener = {
    xdg_toplevel_configure,
    xdg_toplevel_close
};

#if defined(KTUI_HAS_WAYLAND_FRACTIONAL_SCALE)
void fractional_scale_preferred(void* data, wp_fractional_scale_v1*, uint32_t scale) {
    static_cast<WaylandWindow*>(data)->handle_fractional_scale(scale);
}
const wp_fractional_scale_v1_listener kFractionalScaleListener = {
    fractional_scale_preferred
};
#endif

void registry_global(void* data, wl_registry* reg, uint32_t name, const char* iface, uint32_t version) {
    static_cast<WaylandBackend*>(data)->on_registry_global(reg, name, iface, version);
}
void registry_global_remove(void*, wl_registry*, uint32_t) {}
const wl_registry_listener kRegistryListener = {
    registry_global,
    registry_global_remove
};

void seat_capabilities(void* data, wl_seat*, uint32_t caps) {
    static_cast<WaylandBackend*>(data)->on_seat_capabilities(caps);
}
void seat_name(void*, wl_seat*, const char*) {}
const wl_seat_listener kSeatListener = {
    seat_capabilities,
    seat_name
};

void pointer_enter(void* data, wl_pointer*, uint32_t, wl_surface* surface, wl_fixed_t sx, wl_fixed_t sy) {
    static_cast<WaylandBackend*>(data)->on_pointer_enter(surface, sx, sy);
}
void pointer_leave(void* data, wl_pointer*, uint32_t, wl_surface* surface) {
    static_cast<WaylandBackend*>(data)->on_pointer_leave(surface);
}
void pointer_motion(void* data, wl_pointer*, uint32_t, wl_fixed_t sx, wl_fixed_t sy) {
    static_cast<WaylandBackend*>(data)->on_pointer_motion(sx, sy);
}
void pointer_button(void* data, wl_pointer*, uint32_t serial, uint32_t, uint32_t button, uint32_t state) {
    static_cast<WaylandBackend*>(data)->on_pointer_button(serial, button, state);
}
void pointer_axis(void* data, wl_pointer*, uint32_t, uint32_t axis, wl_fixed_t value) {
    static_cast<WaylandBackend*>(data)->on_pointer_axis(axis, value);
}
void pointer_frame(void*, wl_pointer*) {}
void pointer_axis_source(void*, wl_pointer*, uint32_t) {}
void pointer_axis_stop(void*, wl_pointer*, uint32_t, uint32_t) {}
void pointer_axis_discrete(void*, wl_pointer*, uint32_t, int32_t) {}
const wl_pointer_listener kPointerListener = {
    pointer_enter,
    pointer_leave,
    pointer_motion,
    pointer_button,
    pointer_axis,
    pointer_frame,
    pointer_axis_source,
    pointer_axis_stop,
    pointer_axis_discrete
};

void keyboard_keymap(void* data, wl_keyboard*, uint32_t format, int32_t fd, uint32_t size) {
    static_cast<WaylandBackend*>(data)->on_keyboard_keymap(format, fd, size);
}
void keyboard_enter(void* data, wl_keyboard*, uint32_t, wl_surface* surface, wl_array*) {
    static_cast<WaylandBackend*>(data)->on_keyboard_enter(surface);
}
void keyboard_leave(void* data, wl_keyboard*, uint32_t, wl_surface* surface) {
    static_cast<WaylandBackend*>(data)->on_keyboard_leave(surface);
}
void keyboard_key(void* data, wl_keyboard*, uint32_t, uint32_t, uint32_t key, uint32_t state) {
    static_cast<WaylandBackend*>(data)->on_keyboard_key(key, state);
}
void keyboard_modifiers(void* data, wl_keyboard*, uint32_t, uint32_t depressed, uint32_t latched, uint32_t locked, uint32_t group) {
    static_cast<WaylandBackend*>(data)->on_keyboard_modifiers(depressed, latched, locked, group);
}
void keyboard_repeat_info(void*, wl_keyboard*, int32_t, int32_t) {}
const wl_keyboard_listener kKeyboardListener = {
    keyboard_keymap,
    keyboard_enter,
    keyboard_leave,
    keyboard_key,
    keyboard_modifiers,
    keyboard_repeat_info
};

void output_geometry(void*, wl_output*, int32_t, int32_t, int32_t, int32_t, int32_t, const char*, const char*, int32_t) {}
void output_mode(void* data, wl_output*, uint32_t flags, int32_t, int32_t, int32_t refresh) {
    static_cast<WaylandBackend*>(data)->on_output_mode(flags, refresh);
}
void output_done(void*, wl_output*) {}
void output_scale(void*, wl_output*, int32_t) {}
const wl_output_listener kOutputListener = {
    output_geometry,
    output_mode,
    output_done,
    output_scale
};

void touch_down(void* data, wl_touch*, uint32_t, uint32_t, wl_surface* surface, int32_t id, wl_fixed_t sx, wl_fixed_t sy) {
    static_cast<WaylandBackend*>(data)->on_touch_down(surface, id, sx, sy);
}
void touch_up(void* data, wl_touch*, uint32_t, uint32_t, int32_t id) {
    static_cast<WaylandBackend*>(data)->on_touch_up(id);
}
void touch_motion(void* data, wl_touch*, uint32_t, int32_t id, wl_fixed_t sx, wl_fixed_t sy) {
    static_cast<WaylandBackend*>(data)->on_touch_motion(id, sx, sy);
}
void touch_frame(void*, wl_touch*) {}
void touch_cancel(void* data, wl_touch*) {
    static_cast<WaylandBackend*>(data)->on_touch_cancel();
}
const wl_touch_listener kTouchListener = {
    touch_down,
    touch_up,
    touch_motion,
    touch_frame,
    touch_cancel
};

void data_offer_offer(void*, wl_data_offer*, const char*) {}
void data_offer_source_actions(void*, wl_data_offer*, uint32_t) {}
void data_offer_action(void*, wl_data_offer*, uint32_t) {}
const wl_data_offer_listener kDataOfferListener = {
    data_offer_offer,
    data_offer_source_actions,
    data_offer_action
};

void data_device_data_offer(void* data, wl_data_device*, wl_data_offer* id) {
    static_cast<WaylandBackend*>(data)->on_data_offer(id);
}
void data_device_enter(void* data, wl_data_device*, uint32_t, wl_surface* surface, wl_fixed_t sx, wl_fixed_t sy, wl_data_offer* id) {
    static_cast<WaylandBackend*>(data)->on_dnd_enter(surface, sx, sy, id);
}
void data_device_leave(void* data, wl_data_device*) {
    static_cast<WaylandBackend*>(data)->on_dnd_leave();
}
void data_device_motion(void* data, wl_data_device*, uint32_t, wl_fixed_t sx, wl_fixed_t sy) {
    static_cast<WaylandBackend*>(data)->on_dnd_motion(sx, sy);
}
void data_device_drop(void* data, wl_data_device*) {
    static_cast<WaylandBackend*>(data)->on_dnd_drop();
}
void data_device_selection(void* data, wl_data_device*, wl_data_offer* id) {
    static_cast<WaylandBackend*>(data)->on_data_selection(id);
}
const wl_data_device_listener kDataDeviceListener = {
    data_device_data_offer,
    data_device_enter,
    data_device_leave,
    data_device_motion,
    data_device_drop,
    data_device_selection
};

void data_source_target(void*, wl_data_source*, const char*) {}
void data_source_send(void* data, wl_data_source*, const char* mime_type, int32_t fd) {
    static_cast<WaylandBackend*>(data)->on_data_source_send(mime_type, fd);
}
void data_source_cancelled(void* data, wl_data_source* source) {
    static_cast<WaylandBackend*>(data)->on_data_source_cancelled(source);
}
void data_source_dnd_drop_performed(void*, wl_data_source*) {}
void data_source_dnd_finished(void*, wl_data_source*) {}
void data_source_action(void*, wl_data_source*, uint32_t) {}
const wl_data_source_listener kDataSourceListener = {
    data_source_target,
    data_source_send,
    data_source_cancelled,
    data_source_dnd_drop_performed,
    data_source_dnd_finished,
    data_source_action
};

#if defined(KTUI_HAS_WAYLAND_TEXT_INPUT)
void ti_enter(void*, zwp_text_input_v3*, wl_surface*) {}
void ti_leave(void*, zwp_text_input_v3*, wl_surface*) {}
void ti_preedit_string(void* data, zwp_text_input_v3*, const char* text, int32_t cursor_begin, int32_t) {
    static_cast<WaylandBackend*>(data)->on_text_input_preedit(text, cursor_begin);
}
void ti_commit_string(void* data, zwp_text_input_v3*, const char* text) {
    static_cast<WaylandBackend*>(data)->on_text_input_commit(text);
}
void ti_delete_surrounding_text(void*, zwp_text_input_v3*, uint32_t, uint32_t) {}
void ti_done(void* data, zwp_text_input_v3*, uint32_t) {
    static_cast<WaylandBackend*>(data)->on_text_input_done();
}
const zwp_text_input_v3_listener kTextInputListener = {
    ti_enter,
    ti_leave,
    ti_preedit_string,
    ti_commit_string,
    ti_delete_surrounding_text,
    ti_done
};
#endif

std::vector<std::string> parse_uri_list(const std::string& raw) {
    std::vector<std::string> out;
    size_t pos = 0;
    while (pos < raw.size()) {
        size_t end = raw.find('\n', pos);
        if (end == std::string::npos) end = raw.size();
        std::string line = raw.substr(pos, end - pos);
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (line.rfind("file://", 0) == 0) {
            std::string path = line.substr(7);
            std::string decoded;
            decoded.reserve(path.size());
            for (size_t i = 0; i < path.size(); ++i) {
                if (path[i] == '%' && i + 2 < path.size()) {
                    auto hex = [](char c) -> int {
                        if (c >= '0' && c <= '9') return c - '0';
                        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
                        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
                        return -1;
                    };
                    int hi = hex(path[i + 1]);
                    int lo = hex(path[i + 2]);
                    if (hi >= 0 && lo >= 0) {
                        decoded.push_back(static_cast<char>((hi << 4) | lo));
                        i += 2;
                        continue;
                    }
                }
                decoded.push_back(path[i]);
            }
            if (!decoded.empty()) out.push_back(std::move(decoded));
        }
        pos = end + 1;
    }
    return out;
}

} // namespace

// ==================== WaylandWindow ====================

WaylandWindow::WaylandWindow(WaylandBackend* backend, const WindowDesc& desc)
    : m_backend(backend),
      m_title(desc.title),
      m_size(Vec2{std::max(1.0f, desc.size.x), std::max(1.0f, desc.size.y)}),
      m_min_size(desc.min_size),
      m_max_size(desc.max_size),
      m_resizable(desc.resizable),
      m_decorated(desc.decorated)
{
    if (!m_backend || !m_backend->compositor() || !m_backend->xdg_wm()) return;

    m_surface = wl_compositor_create_surface(m_backend->compositor());
    if (!m_surface) return;

    m_xdg_surface = xdg_wm_base_get_xdg_surface(m_backend->xdg_wm(), m_surface);
    xdg_surface_add_listener(m_xdg_surface, &kXdgSurfaceListener, this);

    m_xdg_toplevel = xdg_surface_get_toplevel(m_xdg_surface);
    xdg_toplevel_add_listener(m_xdg_toplevel, &kXdgToplevelListener, this);
    xdg_toplevel_set_title(m_xdg_toplevel, m_title.c_str());
    xdg_toplevel_set_app_id(m_xdg_toplevel, "org.kernetile.ktui");
    if (m_min_size.x > 0.0f && m_min_size.y > 0.0f) {
        xdg_toplevel_set_min_size(m_xdg_toplevel, static_cast<int32_t>(m_min_size.x), static_cast<int32_t>(m_min_size.y));
    }

#if defined(KTUI_HAS_WAYLAND_FRACTIONAL_SCALE)
    if (m_backend->fractional_scale_mgr()) {
        m_fractional_scale = wp_fractional_scale_manager_v1_get_fractional_scale(
            m_backend->fractional_scale_mgr(), m_surface);
        if (m_fractional_scale) {
            wp_fractional_scale_v1_add_listener(m_fractional_scale, &kFractionalScaleListener, this);
        }
    }
#endif

    wl_surface_commit(m_surface);
    wl_display_roundtrip(m_backend->display());
    m_backend->register_window(this);
}

WaylandWindow::~WaylandWindow() {
    close();
    if (m_backend) m_backend->unregister_window(this);
    destroy_shm_buffer();
#if defined(KTUI_HAS_WAYLAND_FRACTIONAL_SCALE)
    if (m_fractional_scale) {
        wp_fractional_scale_v1_destroy(m_fractional_scale);
        m_fractional_scale = nullptr;
    }
#endif
    if (m_xdg_toplevel) { xdg_toplevel_destroy(m_xdg_toplevel); m_xdg_toplevel = nullptr; }
    if (m_xdg_surface)  { xdg_surface_destroy(m_xdg_surface);   m_xdg_surface = nullptr; }
    if (m_surface)      { wl_surface_destroy(m_surface);        m_surface = nullptr; }
}

void WaylandWindow::set_min_size(Vec2 min_sz) {
    m_min_size = min_sz;
    if (m_xdg_toplevel) {
        xdg_toplevel_set_min_size(m_xdg_toplevel, static_cast<int32_t>(min_sz.x), static_cast<int32_t>(min_sz.y));
    }
}

void WaylandWindow::set_max_size(Vec2 max_sz) {
    m_max_size = max_sz;
    if (m_xdg_toplevel) {
        xdg_toplevel_set_max_size(m_xdg_toplevel, static_cast<int32_t>(max_sz.x), static_cast<int32_t>(max_sz.y));
    }
}

void WaylandWindow::show() {
    m_visible = true;
    m_needs_paint = true;
    if (m_surface) wl_surface_commit(m_surface);
}

void WaylandWindow::minimize() {
    if (m_xdg_toplevel) xdg_toplevel_set_minimized(m_xdg_toplevel);
}

void WaylandWindow::maximize() {
    if (m_xdg_toplevel) {
        xdg_toplevel_set_maximized(m_xdg_toplevel);
        m_maximized = true;
    }
}

void WaylandWindow::restore() {
    if (m_xdg_toplevel) {
        xdg_toplevel_unset_maximized(m_xdg_toplevel);
        m_maximized = false;
    }
}

void WaylandWindow::set_fullscreen(bool fullscreen) {
    if (!m_xdg_toplevel) return;
    if (fullscreen) xdg_toplevel_set_fullscreen(m_xdg_toplevel, nullptr);
    else xdg_toplevel_unset_fullscreen(m_xdg_toplevel);
    m_fullscreen = fullscreen;
}

void WaylandWindow::set_title(const std::string& title) {
    m_title = title;
    if (m_xdg_toplevel) xdg_toplevel_set_title(m_xdg_toplevel, m_title.c_str());
}

void WaylandWindow::close() {
    if (m_closed) return;
    m_closed = true;
    m_visible = false;
}

bool WaylandWindow::ensure_shm_buffer(uint32_t width, uint32_t height) {
    if (!m_backend || !m_backend->shm() || width == 0 || height == 0) return false;
    if (m_shm_buffer && m_shm_width == width && m_shm_height == height) return true;

    destroy_shm_buffer();
    const uint32_t stride = width * 4u;
    const size_t size = static_cast<size_t>(stride) * static_cast<size_t>(height);
    int fd = create_shm_file(size);
    if (fd < 0) return false;

    void* ptr = mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (ptr == MAP_FAILED) {
        ::close(fd);
        return false;
    }

    wl_shm_pool* pool = wl_shm_create_pool(m_backend->shm(), fd, static_cast<int32_t>(size));
    ::close(fd);
    if (!pool) {
        munmap(ptr, size);
        return false;
    }

    m_shm_buffer = wl_shm_pool_create_buffer(
        pool, 0, static_cast<int32_t>(width), static_cast<int32_t>(height),
        static_cast<int32_t>(stride), WL_SHM_FORMAT_XRGB8888);
    wl_shm_pool_destroy(pool);
    if (!m_shm_buffer) {
        munmap(ptr, size);
        return false;
    }

    m_shm_data = static_cast<uint8_t*>(ptr);
    m_shm_size = size;
    m_shm_width = width;
    m_shm_height = height;
    return true;
}

void WaylandWindow::destroy_shm_buffer() {
    if (m_shm_buffer) { wl_buffer_destroy(m_shm_buffer); m_shm_buffer = nullptr; }
    if (m_shm_data)   { munmap(m_shm_data, m_shm_size);  m_shm_data = nullptr; }
    m_shm_size = 0;
    m_shm_width = 0;
    m_shm_height = 0;
}

void WaylandWindow::present_rgba8_region(const uint8_t* rgba, uint32_t width, uint32_t height,
                                         uint32_t dirty_x, uint32_t dirty_y,
                                         uint32_t dirty_w, uint32_t dirty_h) {
    if (!m_surface || !rgba || width == 0 || height == 0) return;
    if (!ensure_shm_buffer(width, height)) return;

    const uint32_t x0 = std::min(dirty_x, width);
    const uint32_t y0 = std::min(dirty_y, height);
    const uint32_t x1 = std::min(dirty_x + dirty_w, width);
    const uint32_t y1 = std::min(dirty_y + dirty_h, height);
    if (x1 <= x0 || y1 <= y0) return;

    // RGBA8 -> Wayland XRGB8888 (小端序 B, G, R, X)
    for (uint32_t y = y0; y < y1; ++y) {
        const uint8_t* src = rgba + (static_cast<size_t>(y) * width + x0) * 4u;
        uint8_t* dst = m_shm_data + (static_cast<size_t>(y) * width + x0) * 4u;
        const uint32_t count = x1 - x0;
        for (uint32_t i = 0; i < count; ++i) {
            dst[i * 4 + 0] = src[i * 4 + 2]; // B
            dst[i * 4 + 1] = src[i * 4 + 1]; // G
            dst[i * 4 + 2] = src[i * 4 + 0]; // R
            dst[i * 4 + 3] = 0xFFu;          // X
        }
    }

    const int32_t int_scale = std::max<int32_t>(1, static_cast<int32_t>(std::lround(m_dpi_scale)));
    wl_surface_set_buffer_scale(m_surface, int_scale);
    wl_surface_attach(m_surface, m_shm_buffer, 0, 0);
    wl_surface_damage_buffer(m_surface,
                             static_cast<int32_t>(x0), static_cast<int32_t>(y0),
                             static_cast<int32_t>(x1 - x0), static_cast<int32_t>(y1 - y0));
    wl_surface_commit(m_surface);
}

void WaylandWindow::flush_paint() {
    if (!needs_paint()) return;
    m_needs_paint = false;
    if (m_paint_handler) m_paint_handler();
}

void WaylandWindow::handle_xdg_surface_configure(uint32_t serial) {
    if (m_xdg_surface) xdg_surface_ack_configure(m_xdg_surface, serial);
    m_configured = true;
    m_needs_paint = true;
}

void WaylandWindow::handle_toplevel_configure(int32_t width, int32_t height, wl_array* states) {
    bool is_max = false, is_fs = false, is_act = false;
    if (states) {
        const auto* begin = static_cast<const uint32_t*>(states->data);
        const auto* end = begin + (states->size / sizeof(uint32_t));
        for (const uint32_t* s = begin; s < end; ++s) {
            if (*s == XDG_TOPLEVEL_STATE_MAXIMIZED)  is_max = true;
            if (*s == XDG_TOPLEVEL_STATE_FULLSCREEN) is_fs = true;
            if (*s == XDG_TOPLEVEL_STATE_ACTIVATED)  is_act = true;
        }
    }
    m_maximized = is_max;
    m_fullscreen = is_fs;
    m_active = is_act;

    if (width > 0 && height > 0) {
        Vec2 next{static_cast<float>(width), static_cast<float>(height)};
        if (std::abs(next.x - m_size.x) > 0.5f || std::abs(next.y - m_size.y) > 0.5f) {
            m_size = next;
            if (m_resize_handler) m_resize_handler(m_size);
        }
    }
    m_needs_paint = true;
}

void WaylandWindow::handle_toplevel_close() {
    bool allow = true;
    if (m_close_handler) allow = m_close_handler();
    if (allow) {
        close();
        if (m_backend) {
            PlatformEvent ev;
            ev.type = PlatformEventType::WindowCloseRequested;
            ev.window_handle = m_surface;
            m_backend->emit_event(ev);
        }
    }
}

void WaylandWindow::handle_fractional_scale(uint32_t scale_120) {
    if (scale_120 == 0) return;
    float next = std::max(0.5f, static_cast<float>(scale_120) / 120.0f);
    if (std::abs(next - m_dpi_scale) > 0.01f) {
        m_dpi_scale = next;
        if (m_dpi_handler) m_dpi_handler(m_dpi_scale);
        m_needs_paint = true;
    }
}

void WaylandWindow::handle_focus_change(bool focused) {
    if (m_focused == focused) return;
    m_focused = focused;
    if (m_focus_handler) m_focus_handler(focused);
}

bool WaylandWindow::try_start_interactive_move(PointF local_pos, uint32_t serial) {
    if (!m_titlebar_hit_test || !m_xdg_toplevel || !m_backend || !m_backend->seat()) return false;
    TitlebarHitTest hit = m_titlebar_hit_test(local_pos);
    if (hit == TitlebarHitTest::Caption) {
        xdg_toplevel_move(m_xdg_toplevel, m_backend->seat(), serial);
        return true;
    }
    return false;
}

// ==================== WaylandBackend ====================

WaylandBackend::WaylandBackend() {
    if (pipe(m_wake_pipe) == 0) {
        fcntl(m_wake_pipe[0], F_SETFL, O_NONBLOCK | O_CLOEXEC);
        fcntl(m_wake_pipe[1], F_SETFL, O_NONBLOCK | O_CLOEXEC);
    }
    m_dispatcher = std::make_unique<WaylandDispatcher>(m_wake_pipe[1]);
}

WaylandBackend::~WaylandBackend() {
    shutdown();
    if (m_wake_pipe[0] >= 0) ::close(m_wake_pipe[0]);
    if (m_wake_pipe[1] >= 0) ::close(m_wake_pipe[1]);
}

bool WaylandBackend::init() {
    if (m_initialized) return true;
    m_display = wl_display_connect(nullptr);
    if (!m_display) return false;

    m_xkb_ctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    m_registry = wl_display_get_registry(m_display);
    wl_registry_add_listener(m_registry, &kRegistryListener, this);
    wl_display_roundtrip(m_display);
    wl_display_roundtrip(m_display);

    if (!m_compositor || !m_shm || !m_xdg_wm_base) {
        shutdown();
        return false;
    }

    m_initialized = true;
    KT_LOG_INFO("KTUI: Native Wayland backend initialized");
    return true;
}

void WaylandBackend::shutdown() {
    m_initialized = false;
    m_pointer_window = nullptr;
    m_keyboard_window = nullptr;
    m_dnd_window = nullptr;
    m_touch_points.clear();
    m_windows.clear();
    if (m_xkb_state)  { xkb_state_unref(m_xkb_state);   m_xkb_state = nullptr; }
    if (m_xkb_keymap) { xkb_keymap_unref(m_xkb_keymap); m_xkb_keymap = nullptr; }
    if (m_xkb_ctx)    { xkb_context_unref(m_xkb_ctx);   m_xkb_ctx = nullptr; }
#if defined(KTUI_HAS_WAYLAND_TEXT_INPUT)
    if (m_text_input)     { zwp_text_input_v3_destroy(m_text_input); m_text_input = nullptr; }
    if (m_text_input_mgr) { zwp_text_input_manager_v3_destroy(m_text_input_mgr); m_text_input_mgr = nullptr; }
#endif
    if (m_clipboard_source) { wl_data_source_destroy(m_clipboard_source); m_clipboard_source = nullptr; }
    if (m_selection_offer)  { wl_data_offer_destroy(m_selection_offer);   m_selection_offer = nullptr; }
    if (m_dnd_offer)        { wl_data_offer_destroy(m_dnd_offer);         m_dnd_offer = nullptr; }
    if (m_data_device)      { wl_data_device_destroy(m_data_device);      m_data_device = nullptr; }
    if (m_data_device_mgr)  { wl_data_device_manager_destroy(m_data_device_mgr); m_data_device_mgr = nullptr; }
    if (m_output)     { wl_output_destroy(m_output);     m_output = nullptr; }
    if (m_touch)      { wl_touch_destroy(m_touch);       m_touch = nullptr; }
    if (m_keyboard)   { wl_keyboard_destroy(m_keyboard); m_keyboard = nullptr; }
    if (m_pointer)    { wl_pointer_destroy(m_pointer);   m_pointer = nullptr; }
    if (m_seat)       { wl_seat_destroy(m_seat);         m_seat = nullptr; }
#if defined(KTUI_HAS_WAYLAND_FRACTIONAL_SCALE)
    if (m_fractional_scale_mgr) {
        wp_fractional_scale_manager_v1_destroy(m_fractional_scale_mgr);
        m_fractional_scale_mgr = nullptr;
    }
#endif
    if (m_xdg_wm_base){ xdg_wm_base_destroy(m_xdg_wm_base); m_xdg_wm_base = nullptr; }
    if (m_shm)        { wl_shm_destroy(m_shm);              m_shm = nullptr; }
    if (m_compositor) { wl_compositor_destroy(m_compositor);m_compositor = nullptr; }
    if (m_registry)   { wl_registry_destroy(m_registry);    m_registry = nullptr; }
    if (m_display)    { wl_display_disconnect(m_display);   m_display = nullptr; }
}

void WaylandBackend::wake() {
    if (m_wake_pipe[1] >= 0) {
        const uint8_t b = 1;
        ssize_t ignored = ::write(m_wake_pipe[1], &b, 1);
        (void)ignored;
    }
}

void WaylandBackend::drain_wake_pipe() {
    if (m_wake_pipe[0] < 0) return;
    uint8_t buf[64];
    while (::read(m_wake_pipe[0], buf, sizeof(buf)) > 0) {}
}

void WaylandBackend::pump_windows_and_vsync() {
    m_dispatcher->process_tasks();
    if (m_vsync.has_pending()) {
        double now = std::chrono::duration<double>(std::chrono::steady_clock::now() - m_start_time).count();
        m_vsync.dispatch_frame(now);
    }
    auto wins = m_windows;
    for (WaylandWindow* w : wins) {
        if (w && w->needs_paint()) w->flush_paint();
    }
    if (m_display) wl_display_flush(m_display);
}

void WaylandBackend::poll_events() {
    if (!m_display) return;
    drain_wake_pipe();
    wl_display_dispatch_pending(m_display);
    wl_display_flush(m_display);
    if (wl_display_prepare_read(m_display) == 0) {
        struct pollfd pfd{wl_display_get_fd(m_display), POLLIN, 0};
        if (poll(&pfd, 1, 0) > 0 && (pfd.revents & POLLIN)) {
            wl_display_read_events(m_display);
        } else {
            wl_display_cancel_read(m_display);
        }
        wl_display_dispatch_pending(m_display);
    }
    pump_windows_and_vsync();
}

void WaylandBackend::wait_events(uint32_t timeout_ms) {
    if (!m_display) return;
    wl_display_dispatch_pending(m_display);
    wl_display_flush(m_display);

    bool any_dirty = m_vsync.has_pending();
    for (WaylandWindow* w : m_windows) {
        if (w && w->needs_paint()) { any_dirty = true; break; }
    }
    int wait_ms = any_dirty ? 0 : m_dispatcher->next_timeout_ms(timeout_ms > 0 ? static_cast<int>(timeout_ms) : 16);

    if (wl_display_prepare_read(m_display) == 0) {
        struct pollfd fds[2];
        fds[0] = {wl_display_get_fd(m_display), POLLIN, 0};
        fds[1] = {m_wake_pipe[0], POLLIN, 0};
        nfds_t nfds = (m_wake_pipe[0] >= 0) ? 2 : 1;
        int rc = poll(fds, nfds, wait_ms);
        if (rc > 0 && (fds[0].revents & POLLIN)) {
            wl_display_read_events(m_display);
        } else {
            wl_display_cancel_read(m_display);
        }
        if (rc > 0 && nfds == 2 && (fds[1].revents & POLLIN)) {
            drain_wake_pipe();
        }
        wl_display_dispatch_pending(m_display);
    }
    pump_windows_and_vsync();
}

std::unique_ptr<IPlatformWindow> WaylandBackend::create_window(const WindowDesc& desc) {
    if (!m_initialized && !init()) return nullptr;
    auto win = std::make_unique<WaylandWindow>(this, desc);
    if (!win->surface()) return nullptr;
    return win;
}

void WaylandBackend::register_window(WaylandWindow* win) {
    m_windows.push_back(win);
}

void WaylandBackend::unregister_window(WaylandWindow* win) {
    if (m_pointer_window == win) m_pointer_window = nullptr;
    if (m_keyboard_window == win) m_keyboard_window = nullptr;
    if (m_dnd_window == win) m_dnd_window = nullptr;
    for (auto it = m_touch_points.begin(); it != m_touch_points.end(); ) {
        if (it->second.window == win) {
            it = m_touch_points.erase(it);
        } else {
            ++it;
        }
    }
    m_windows.erase(std::remove(m_windows.begin(), m_windows.end(), win), m_windows.end());
}

WaylandWindow* WaylandBackend::find_window_by_surface(wl_surface* s) const noexcept {
    for (WaylandWindow* w : m_windows) {
        if (w && w->surface() == s) return w;
    }
    return nullptr;
}

void WaylandBackend::emit_event(const PlatformEvent& ev) {
    if (m_event_callback) m_event_callback(ev);
}

void WaylandBackend::on_registry_global(wl_registry* reg, uint32_t name, const char* iface, uint32_t version) {
    if (std::strcmp(iface, wl_compositor_interface.name) == 0) {
        m_compositor = static_cast<wl_compositor*>(wl_registry_bind(reg, name, &wl_compositor_interface, std::min(version, 4u)));
    } else if (std::strcmp(iface, wl_shm_interface.name) == 0) {
        m_shm = static_cast<wl_shm*>(wl_registry_bind(reg, name, &wl_shm_interface, 1));
    } else if (std::strcmp(iface, xdg_wm_base_interface.name) == 0) {
        m_xdg_wm_base = static_cast<xdg_wm_base*>(wl_registry_bind(reg, name, &xdg_wm_base_interface, 1));
        xdg_wm_base_add_listener(m_xdg_wm_base, &kXdgWmBaseListener, this);
    } else if (std::strcmp(iface, wl_seat_interface.name) == 0) {
        m_seat = static_cast<wl_seat*>(wl_registry_bind(reg, name, &wl_seat_interface, std::min(version, 5u)));
        wl_seat_add_listener(m_seat, &kSeatListener, this);
        if (m_data_device_mgr && !m_data_device) {
            m_data_device = wl_data_device_manager_get_data_device(m_data_device_mgr, m_seat);
            wl_data_device_add_listener(m_data_device, &kDataDeviceListener, this);
        }
#if defined(KTUI_HAS_WAYLAND_TEXT_INPUT)
        if (m_text_input_mgr && !m_text_input) {
            m_text_input = zwp_text_input_manager_v3_get_text_input(m_text_input_mgr, m_seat);
            zwp_text_input_v3_add_listener(m_text_input, &kTextInputListener, this);
        }
#endif
    } else if (std::strcmp(iface, wl_output_interface.name) == 0 && !m_output) {
        m_output = static_cast<wl_output*>(wl_registry_bind(reg, name, &wl_output_interface, std::min(version, 2u)));
        wl_output_add_listener(m_output, &kOutputListener, this);
    } else if (std::strcmp(iface, wl_data_device_manager_interface.name) == 0 && !m_data_device_mgr) {
        m_data_device_mgr = static_cast<wl_data_device_manager*>(
            wl_registry_bind(reg, name, &wl_data_device_manager_interface, std::min(version, 3u)));
        if (m_seat && !m_data_device) {
            m_data_device = wl_data_device_manager_get_data_device(m_data_device_mgr, m_seat);
            wl_data_device_add_listener(m_data_device, &kDataDeviceListener, this);
        }
    }
#if defined(KTUI_HAS_WAYLAND_FRACTIONAL_SCALE)
    else if (std::strcmp(iface, wp_fractional_scale_manager_v1_interface.name) == 0) {
        m_fractional_scale_mgr = static_cast<wp_fractional_scale_manager_v1*>(
            wl_registry_bind(reg, name, &wp_fractional_scale_manager_v1_interface, 1));
    }
#endif
#if defined(KTUI_HAS_WAYLAND_TEXT_INPUT)
    else if (std::strcmp(iface, zwp_text_input_manager_v3_interface.name) == 0 && !m_text_input_mgr) {
        m_text_input_mgr = static_cast<zwp_text_input_manager_v3*>(
            wl_registry_bind(reg, name, &zwp_text_input_manager_v3_interface, 1));
        if (m_seat && !m_text_input) {
            m_text_input = zwp_text_input_manager_v3_get_text_input(m_text_input_mgr, m_seat);
            zwp_text_input_v3_add_listener(m_text_input, &kTextInputListener, this);
        }
    }
#endif
}

void WaylandBackend::on_output_mode(uint32_t flags, int32_t refresh_mhz) {
    if ((flags & WL_OUTPUT_MODE_CURRENT) && refresh_mhz >= 24000 && refresh_mhz <= 360000) {
        m_refresh_rate = static_cast<uint32_t>((refresh_mhz + 500) / 1000);
    }
}

void WaylandBackend::on_seat_capabilities(uint32_t caps) {
    if ((caps & WL_SEAT_CAPABILITY_POINTER) && !m_pointer) {
        m_pointer = wl_seat_get_pointer(m_seat);
        wl_pointer_add_listener(m_pointer, &kPointerListener, this);
    } else if (!(caps & WL_SEAT_CAPABILITY_POINTER) && m_pointer) {
        wl_pointer_destroy(m_pointer);
        m_pointer = nullptr;
    }
    if ((caps & WL_SEAT_CAPABILITY_KEYBOARD) && !m_keyboard) {
        m_keyboard = wl_seat_get_keyboard(m_seat);
        wl_keyboard_add_listener(m_keyboard, &kKeyboardListener, this);
    } else if (!(caps & WL_SEAT_CAPABILITY_KEYBOARD) && m_keyboard) {
        wl_keyboard_destroy(m_keyboard);
        m_keyboard = nullptr;
    }
    if ((caps & WL_SEAT_CAPABILITY_TOUCH) && !m_touch) {
        m_touch = wl_seat_get_touch(m_seat);
        wl_touch_add_listener(m_touch, &kTouchListener, this);
    } else if (!(caps & WL_SEAT_CAPABILITY_TOUCH) && m_touch) {
        wl_touch_destroy(m_touch);
        m_touch = nullptr;
    }
}

void WaylandBackend::on_pointer_enter(wl_surface* surface, wl_fixed_t sx, wl_fixed_t sy) {
    m_pointer_window = find_window_by_surface(surface);
    m_pointer_pos = PointF{static_cast<float>(wl_fixed_to_double(sx)), static_cast<float>(wl_fixed_to_double(sy))};
    if (m_pointer_window) {
        PlatformEvent ev;
        ev.type = (m_pointer_buttons == PointerButtons::kNone)
                ? PlatformEventType::PointerHover
                : PlatformEventType::PointerMove;
        ev.window_handle = surface;
        ev.device_kind = PointerDeviceKind::Mouse;
        ev.buttons = m_pointer_buttons;
        ev.position = m_pointer_pos;
        ev.modifiers = m_modifiers;
        emit_event(ev);
    }
}

void WaylandBackend::on_pointer_leave(wl_surface* surface) {
    if (m_pointer_window && m_pointer_window->surface() == surface) {
        PlatformEvent ev;
        ev.type = PlatformEventType::PointerRemoved;
        ev.window_handle = surface;
        ev.device_kind = PointerDeviceKind::Mouse;
        ev.position = PointF{-1.0f, -1.0f};
        emit_event(ev);
        m_pointer_window = nullptr;
    }
}

void WaylandBackend::on_pointer_motion(wl_fixed_t sx, wl_fixed_t sy) {
    m_pointer_pos = PointF{static_cast<float>(wl_fixed_to_double(sx)), static_cast<float>(wl_fixed_to_double(sy))};
    if (!m_pointer_window) return;
    PlatformEvent ev;
    ev.type = (m_pointer_buttons == PointerButtons::kNone)
            ? PlatformEventType::PointerHover
            : PlatformEventType::PointerMove;
    ev.window_handle = m_pointer_window->surface();
    ev.device_kind = PointerDeviceKind::Mouse;
    ev.buttons = m_pointer_buttons;
    ev.position = m_pointer_pos;
    ev.modifiers = m_modifiers;
    emit_event(ev);
}

void WaylandBackend::on_pointer_button(uint32_t serial, uint32_t button, uint32_t state) {
    m_last_serial = serial;
    if (!m_pointer_window) return;
    PointerButton btn = PointerButton::None;
    if (button == BTN_LEFT) btn = PointerButton::Primary;
    else if (button == BTN_RIGHT) btn = PointerButton::Secondary;
    else if (button == BTN_MIDDLE) btn = PointerButton::Auxiliary;
    else if (button == BTN_SIDE) btn = PointerButton::Back;
    else if (button == BTN_EXTRA) btn = PointerButton::Forward;
    else return;

    const bool pressed = (state == WL_POINTER_BUTTON_STATE_PRESSED);
    if (pressed) m_pointer_buttons |= PointerButtons::from_button(btn);
    else         m_pointer_buttons &= ~PointerButtons::from_button(btn);

    if (pressed && btn == PointerButton::Primary) {
        if (m_pointer_window->try_start_interactive_move(m_pointer_pos, serial)) {
            return;
        }
    }

    PlatformEvent ev;
    ev.type = pressed ? PlatformEventType::PointerDown : PlatformEventType::PointerUp;
    ev.window_handle = m_pointer_window->surface();
    ev.device_kind = PointerDeviceKind::Mouse;
    ev.position = m_pointer_pos;
    ev.button = btn;
    ev.buttons = m_pointer_buttons;
    ev.modifiers = m_modifiers;
    emit_event(ev);
}

void WaylandBackend::on_pointer_axis(uint32_t axis, wl_fixed_t value) {
    if (!m_pointer_window) return;
    float delta = static_cast<float>(wl_fixed_to_double(value));
    PlatformEvent ev;
    ev.type = PlatformEventType::PointerScroll;
    ev.window_handle = m_pointer_window->surface();
    ev.position = m_pointer_pos;
    ev.delta = (axis == WL_POINTER_AXIS_HORIZONTAL_SCROLL) ? Vec2{-delta, 0.0f} : Vec2{0.0f, -delta};
    ev.modifiers = m_modifiers;
    emit_event(ev);
}

void WaylandBackend::on_keyboard_keymap(uint32_t format, int32_t fd, uint32_t size) {
    if (format != WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1 || !m_xkb_ctx) {
        ::close(fd);
        return;
    }
    void* map = mmap(nullptr, size, PROT_READ, MAP_PRIVATE, fd, 0);
    ::close(fd);
    if (map == MAP_FAILED) return;

    xkb_keymap* km = xkb_keymap_new_from_string(m_xkb_ctx, static_cast<const char*>(map),
                                                XKB_KEYMAP_FORMAT_TEXT_V1, XKB_KEYMAP_COMPILE_NO_FLAGS);
    munmap(map, size);
    if (!km) return;

    if (m_xkb_state) xkb_state_unref(m_xkb_state);
    if (m_xkb_keymap) xkb_keymap_unref(m_xkb_keymap);
    m_xkb_keymap = km;
    m_xkb_state = xkb_state_new(m_xkb_keymap);
}

void WaylandBackend::on_keyboard_enter(wl_surface* surface) {
    m_keyboard_window = find_window_by_surface(surface);
    if (m_keyboard_window) {
        m_keyboard_window->handle_focus_change(true);
        PlatformEvent ev;
        ev.type = PlatformEventType::WindowFocusGained;
        ev.window_handle = surface;
        emit_event(ev);
    }
}

void WaylandBackend::on_keyboard_leave(wl_surface* surface) {
    if (m_keyboard_window && m_keyboard_window->surface() == surface) {
        m_keyboard_window->handle_focus_change(false);
        PlatformEvent ev;
        ev.type = PlatformEventType::WindowFocusLost;
        ev.window_handle = surface;
        emit_event(ev);
        m_keyboard_window = nullptr;
    }
}

void WaylandBackend::on_keyboard_key(uint32_t key, uint32_t state) {
    if (!m_keyboard_window) return;
    const xkb_keycode_t keycode = key + 8u; // evdev -> xkb offset
    xkb_keysym_t sym = m_xkb_state ? xkb_state_key_get_one_sym(m_xkb_state, keycode) : XKB_KEY_NoSymbol;
    const PhysicalKeyboardKey phys = key_map::evdev_to_physical(key);
    const LogicalKeyboardKey logi = key_map::xkb_keysym_to_logical(static_cast<uint32_t>(sym));
    const bool pressed = (state == WL_KEYBOARD_KEY_STATE_PRESSED || state == 2u);
    const bool is_repeat = (state == 2u);

    PlatformEvent ev;
    ev.type = !pressed ? PlatformEventType::KeyUp
            : (is_repeat ? PlatformEventType::KeyRepeat : PlatformEventType::KeyDown);
    ev.window_handle = m_keyboard_window->surface();
    ev.physical_key = phys;
    ev.logical_key = logi;
    ev.modifiers = m_modifiers;
    emit_event(ev);

    if (pressed && m_xkb_state && !m_modifiers.ctrl && !m_modifiers.alt && !m_modifiers.meta) {
        char utf8[32] = {};
        int len = xkb_state_key_get_utf8(m_xkb_state, keycode, utf8, sizeof(utf8));
        if (len > 0) {
            const size_t clamped_len = std::min<size_t>(static_cast<size_t>(len), sizeof(utf8) - 1);
            if (static_cast<unsigned char>(utf8[0]) >= 0x20u && utf8[0] != 0x7F) {
                PlatformEvent te;
                te.type = PlatformEventType::ImeCommit;
                te.window_handle = m_keyboard_window->surface();
                te.text.assign(utf8, clamped_len);
                emit_event(te);
            }
        }
    }
}

void WaylandBackend::on_keyboard_modifiers(uint32_t depressed, uint32_t latched, uint32_t locked, uint32_t group) {
    if (!m_xkb_state) return;
    xkb_state_update_mask(m_xkb_state, depressed, latched, locked, 0, 0, group);
    m_modifiers.shift = xkb_state_mod_name_is_active(m_xkb_state, XKB_MOD_NAME_SHIFT, XKB_STATE_MODS_EFFECTIVE) > 0;
    m_modifiers.ctrl  = xkb_state_mod_name_is_active(m_xkb_state, XKB_MOD_NAME_CTRL,  XKB_STATE_MODS_EFFECTIVE) > 0;
    m_modifiers.alt   = xkb_state_mod_name_is_active(m_xkb_state, XKB_MOD_NAME_ALT,   XKB_STATE_MODS_EFFECTIVE) > 0;
    m_modifiers.meta  = xkb_state_mod_name_is_active(m_xkb_state, XKB_MOD_NAME_LOGO,  XKB_STATE_MODS_EFFECTIVE) > 0;
}

std::unique_ptr<IPlatformBackend> create_wayland_platform_backend() {
    auto backend = std::make_unique<WaylandBackend>();
    if (!backend->init()) return nullptr;
    return backend;
}

uint32_t WaylandWindow::refresh_rate() const {
    return m_backend ? m_backend->refresh_rate() : 60u;
}

void WaylandWindow::set_ime_enabled(bool enabled) {
    if (m_backend) m_backend->set_ime_enabled(enabled);
}

void WaylandWindow::set_ime_cursor_rect(Rect cursor_rect) {
    if (m_backend) m_backend->set_ime_cursor_rect(cursor_rect);
}

void WaylandBackend::set_ime_enabled(bool enabled) {
#if defined(KTUI_HAS_WAYLAND_TEXT_INPUT)
    if (!m_text_input) return;
    if (enabled) {
        zwp_text_input_v3_enable(m_text_input);
    } else {
        zwp_text_input_v3_disable(m_text_input);
    }
    zwp_text_input_v3_commit(m_text_input);
    if (m_display) wl_display_flush(m_display);
#else
    (void)enabled;
#endif
}

void WaylandBackend::set_ime_cursor_rect(Rect cursor_rect) {
#if defined(KTUI_HAS_WAYLAND_TEXT_INPUT)
    if (!m_text_input) return;
    zwp_text_input_v3_set_cursor_rectangle(
        m_text_input,
        static_cast<int32_t>(std::round(cursor_rect.min_x)),
        static_cast<int32_t>(std::round(cursor_rect.min_y)),
        std::max<int32_t>(1, static_cast<int32_t>(std::round(cursor_rect.width()))),
        std::max<int32_t>(1, static_cast<int32_t>(std::round(cursor_rect.height()))));
    zwp_text_input_v3_commit(m_text_input);
    if (m_display) wl_display_flush(m_display);
#else
    (void)cursor_rect;
#endif
}

std::string WaylandBackend::read_offer_mime(wl_data_offer* offer, const char* mime) const {
    if (!offer || !m_display) return {};
    int fds[2]{-1, -1};
    if (pipe(fds) != 0) return {};
    wl_data_offer_receive(offer, mime, fds[1]);
    ::close(fds[1]);
    wl_display_flush(m_display);

    std::string result;
    struct pollfd pfd{fds[0], POLLIN, 0};
    char buf[4096];
    while (poll(&pfd, 1, 200) > 0 && (pfd.revents & POLLIN)) {
        ssize_t n = ::read(fds[0], buf, sizeof(buf));
        if (n <= 0) break;
        result.append(buf, static_cast<size_t>(n));
        if (result.size() > 4u * 1024u * 1024u) break;
    }
    ::close(fds[0]);
    return result;
}

std::string WaylandBackend::get_clipboard_text() const {
    if (m_selection_offer) {
        std::string txt = read_offer_mime(m_selection_offer, "text/plain;charset=utf-8");
        if (!txt.empty()) return txt;
        txt = read_offer_mime(m_selection_offer, "text/plain");
        if (!txt.empty()) return txt;
    }
    return m_clipboard_fallback;
}

void WaylandBackend::set_clipboard_text(const std::string& utf8_text) {
    m_clipboard_fallback = utf8_text;
    if (!m_data_device_mgr || !m_data_device) return;
    if (m_clipboard_source) {
        wl_data_source_destroy(m_clipboard_source);
        m_clipboard_source = nullptr;
    }
    m_clipboard_source = wl_data_device_manager_create_data_source(m_data_device_mgr);
    if (!m_clipboard_source) return;
    wl_data_source_add_listener(m_clipboard_source, &kDataSourceListener, this);
    wl_data_source_offer(m_clipboard_source, "text/plain;charset=utf-8");
    wl_data_source_offer(m_clipboard_source, "text/plain");
    wl_data_source_offer(m_clipboard_source, "UTF8_STRING");
    wl_data_device_set_selection(m_data_device, m_clipboard_source, m_last_serial);
    if (m_display) wl_display_flush(m_display);
}

void WaylandBackend::on_data_offer(wl_data_offer* offer) {
    if (offer) wl_data_offer_add_listener(offer, &kDataOfferListener, this);
}

void WaylandBackend::on_data_selection(wl_data_offer* offer) {
    if (m_selection_offer && m_selection_offer != offer) {
        wl_data_offer_destroy(m_selection_offer);
    }
    m_selection_offer = offer;
}

void WaylandBackend::on_dnd_enter(wl_surface* surface, wl_fixed_t sx, wl_fixed_t sy, wl_data_offer* offer) {
    m_dnd_window = find_window_by_surface(surface);
    m_dnd_pos = PointF{static_cast<float>(wl_fixed_to_double(sx)), static_cast<float>(wl_fixed_to_double(sy))};
    if (m_dnd_offer && m_dnd_offer != offer) {
        wl_data_offer_destroy(m_dnd_offer);
    }
    m_dnd_offer = offer;
    if (m_dnd_offer) {
        wl_data_offer_accept(m_dnd_offer, m_last_serial, "text/uri-list");
    }
}

void WaylandBackend::on_dnd_motion(wl_fixed_t sx, wl_fixed_t sy) {
    m_dnd_pos = PointF{static_cast<float>(wl_fixed_to_double(sx)), static_cast<float>(wl_fixed_to_double(sy))};
}

void WaylandBackend::on_dnd_leave() {
    m_dnd_window = nullptr;
    if (m_dnd_offer) {
        wl_data_offer_destroy(m_dnd_offer);
        m_dnd_offer = nullptr;
    }
}

void WaylandBackend::on_dnd_drop() {
    if (m_dnd_offer && m_dnd_window) {
        std::string uri_raw = read_offer_mime(m_dnd_offer, "text/uri-list");
        auto files = parse_uri_list(uri_raw);
        if (!files.empty()) {
            PlatformEvent ev;
            ev.type = PlatformEventType::FileDrop;
            ev.window_handle = m_dnd_window->surface();
            ev.position = m_dnd_pos;
            ev.dropped_files = std::move(files);
            emit_event(ev);
        }
        wl_data_offer_finish(m_dnd_offer);
    }
    on_dnd_leave();
}

void WaylandBackend::on_data_source_send(const char* /*mime_type*/, int32_t fd) {
    if (fd >= 0) {
        if (!m_clipboard_fallback.empty()) {
            ssize_t ignored = ::write(fd, m_clipboard_fallback.data(), m_clipboard_fallback.size());
            (void)ignored;
        }
        ::close(fd);
    }
}

void WaylandBackend::on_data_source_cancelled(wl_data_source* source) {
    if (source == m_clipboard_source) {
        wl_data_source_destroy(m_clipboard_source);
        m_clipboard_source = nullptr;
    }
}

void WaylandBackend::on_touch_down(wl_surface* surface, int32_t id, wl_fixed_t sx, wl_fixed_t sy) {
    WaylandWindow* win = find_window_by_surface(surface);
    PointF pos{static_cast<float>(wl_fixed_to_double(sx)), static_cast<float>(wl_fixed_to_double(sy))};
    m_touch_points[id] = TouchPoint{win, pos};
    if (win) {
        PlatformEvent ev;
        ev.type = PlatformEventType::PointerDown;
        ev.window_handle = surface;
        ev.device_kind = PointerDeviceKind::Touch;
        ev.pointer_id = static_cast<uint32_t>(id + 100);
        ev.button = PointerButton::Primary;
        ev.buttons = PointerButtons::kPrimary;
        ev.position = pos;
        ev.modifiers = m_modifiers;
        emit_event(ev);
    }
}

void WaylandBackend::on_touch_motion(int32_t id, wl_fixed_t sx, wl_fixed_t sy) {
    auto it = m_touch_points.find(id);
    if (it == m_touch_points.end() || !it->second.win) return;
    PointF pos{static_cast<float>(wl_fixed_to_double(sx)), static_cast<float>(wl_fixed_to_double(sy))};
    it->second.pos = pos;
    PlatformEvent ev;
    ev.type = PlatformEventType::PointerMove;
    ev.window_handle = it->second.win->surface();
    ev.device_kind = PointerDeviceKind::Touch;
    ev.pointer_id = static_cast<uint32_t>(id + 100);
    ev.buttons = PointerButtons::kPrimary;
    ev.position = pos;
    ev.modifiers = m_modifiers;
    emit_event(ev);
}

void WaylandBackend::on_touch_up(int32_t id) {
    auto it = m_touch_points.find(id);
    if (it == m_touch_points.end()) return;
    WaylandWindow* win = it->second.win;
    PointF pos = it->second.pos;
    m_touch_points.erase(it);
    if (win) {
        PlatformEvent ev;
        ev.type = PlatformEventType::PointerUp;
        ev.window_handle = win->surface();
        ev.device_kind = PointerDeviceKind::Touch;
        ev.pointer_id = static_cast<uint32_t>(id + 100);
        ev.button = PointerButton::Primary;
        ev.buttons = PointerButtons::kNone;
        ev.position = pos;
        ev.modifiers = m_modifiers;
        emit_event(ev);
    }
}

void WaylandBackend::on_touch_cancel() {
    for (const auto& kv : m_touch_points) {
        if (kv.second.win) {
            PlatformEvent ev;
            ev.type = PlatformEventType::PointerCancel;
            ev.window_handle = kv.second.win->surface();
            ev.device_kind = PointerDeviceKind::Touch;
            ev.pointer_id = static_cast<uint32_t>(kv.first + 100);
            ev.position = kv.second.pos;
            emit_event(ev);
        }
    }
    m_touch_points.clear();
}

#if defined(KTUI_HAS_WAYLAND_TEXT_INPUT)
void WaylandBackend::on_text_input_preedit(const char* text, int32_t cursor_begin) {
    m_ime_pending_preedit = text ? text : "";
    m_ime_pending_cursor = std::max<int32_t>(0, cursor_begin);
    m_ime_has_preedit = true;
}

void WaylandBackend::on_text_input_commit(const char* text) {
    m_ime_pending_commit = text ? text : "";
    m_ime_has_commit = true;
}

void WaylandBackend::on_text_input_done() {
    if (m_keyboard_window) {
        if (m_ime_has_preedit) {
            PlatformEvent ev;
            ev.type = PlatformEventType::ImeComposition;
            ev.window_handle = m_keyboard_window->surface();
            ev.text = m_ime_pending_preedit;
            ev.ime_cursor_byte = static_cast<size_t>(m_ime_pending_cursor);
            emit_event(ev);
        }
        if (m_ime_has_commit && !m_ime_pending_commit.empty()) {
            PlatformEvent ev;
            ev.type = PlatformEventType::ImeCommit;
            ev.window_handle = m_keyboard_window->surface();
            ev.text = m_ime_pending_commit;
            emit_event(ev);
        }
    }
    m_ime_has_preedit = false;
    m_ime_has_commit = false;
    m_ime_pending_preedit.clear();
    m_ime_pending_commit.clear();
}
#endif

} // namespace ktui

#endif // KTUI_HAS_WAYLAND
