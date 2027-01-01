#include <ktui/app/window.hpp>
#include <ktui/app/application.hpp>
#include <ktui/animation/frame_clock.hpp>
#include <ktui/material/material_painter.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/local_raster.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <algorithm>
#include <cmath>

namespace ktui {

Window* Window::s_active_window = nullptr;
std::vector<Window*> Window::s_live_windows;
float Window::s_default_ui_scale = 1.0f;

void Window::set_cpu_render_thread_count(uint32_t count) noexcept {
    const uint32_t previous = s_cpu_render_thread_count;
    if (count == previous) return;
    s_cpu_render_thread_count = count;
    for (Window* window : s_live_windows) {
        if (window->m_renderer) window->m_renderer->set_cpu_thread_count(count);
    }
    // 缩小并发上限时也回收已创建的后台线程，单线程模式无需等到进程退出。
    if (count != 0 && (previous == 0 || count < previous)) {
        Application::release_cpu_render_threads();
    }
}

void Window::set_ui_scale(float scale) {
    const float clamped = std::clamp(scale, 0.5f, 2.5f);
    if (std::abs(m_ui_scale - clamped) < 0.001f) return;
    m_ui_scale = clamped;
    dismiss_auto_os_popups();
    m_overlay_manager.dismiss_non_modal();
    if (m_root_render_box) {
        m_root_render_box->mark_needs_layout();
        m_root_render_box->mark_needs_paint();
    }
    request_redraw();
    if (m_platform_window) m_platform_window->invalidate();
    const Vec2 new_sz = size();
    for (auto& cb : m_resize_callbacks) {
        if (cb) cb(new_sz);
    }
}

void Window::set_global_ui_scale(float scale) {
    const float clamped = std::clamp(scale, 0.5f, 2.5f);
    s_default_ui_scale = clamped;
    std::vector<WindowRef> windows;
    for (auto* w : s_live_windows) windows.emplace_back(w);
    for (const auto& ref : windows) {
        if (auto* w = ref.get(); w && !w->is_os_popup()) {
            w->set_ui_scale(clamped);
        }
    }
}

Window::Window(uint32_t id, std::unique_ptr<IPlatformWindow> platform_window, bool show_titlebar, bool is_popup)
    : m_id(id),
      m_platform_window(std::move(platform_window)),
      m_show_titlebar(show_titlebar) {
    m_is_popup = is_popup;
    s_live_windows.push_back(this);
    RenderNode::s_detach_hook = &Window::on_subtree_detached;
    m_overlay_manager.set_on_detach([this](RenderNode* root) {
        const auto restore = m_focus_manager.take_scope_restore_target(root->as_render_box());
        forget_subtree(root);
        if (!m_pending_close && !m_focus_manager.focused_node() && restore) {
            m_focus_manager.request_focus(restore.get());
        }
    });
    if (!s_active_window && !is_popup) {
        s_active_window = this;
    }
    RenderBox::s_destroy_hook = &Window::on_render_box_destroyed;
    m_event_dispatcher.set_on_cursor_changed([this](CursorShape cursor) {
        if (m_platform_window) {
            m_platform_window->set_cursor(cursor);
        }
    });
    m_event_dispatcher.set_hit_test_override([this](HitTestResult& res, PointF client_pos, PointerDeviceKind kind) {
        const float tb_h = titlebar_height();
        if (m_overlay_manager.has_active_overlay()) {
            bool blocked = false;
            const Vec2 win_pos{client_pos.x, client_pos.y + tb_h};
            m_overlay_manager.hit_test_overlays(res, win_pos, kind, blocked);
            for (auto& entry : res.path()) {
                entry.viewport_offset = Vec2{0.0f, tb_h};
            }
            if (blocked) {
                return !res.is_empty();
            }
        }
        if (m_titlebar_center_box && tb_h > 0.0f) {
            const Vec2 win_pos{client_pos.x, client_pos.y + tb_h};
            if (is_on_titlebar_center(win_pos)) {
                const Vec2 off = m_titlebar_center_box->offset();
                const PointF local_pos{win_pos.x - off.x, win_pos.y - off.y};
                const bool hit = (kind == PointerDeviceKind::Touch)
                    ? m_titlebar_center_box->hit_test_touch(res, local_pos)
                    : m_titlebar_center_box->hit_test(res, local_pos);
                for (auto& entry : res.path()) {
                    entry.viewport_offset = Vec2{0.0f, tb_h};
                }
                if (hit) return true;
            }
        }
        if (!m_root_render_box) return false;
        return (kind == PointerDeviceKind::Touch)
            ? m_root_render_box->hit_test_touch(res, client_pos)
            : m_root_render_box->hit_test(res, client_pos);
    });
    if (m_platform_window) {
        m_platform_window->set_a11y_bridge(this);
        if (!is_popup) {
            kernetile::text::prewarm_text_engine_async();
#if !defined(KERNETILE_PURE_GDI)
            if (s_hardware_acceleration_enabled) {
                if (m_platform_window->supports_native_backdrop()) {
                    const bool is_dark = ThemeContext::current().is_dark;
                    m_native_backdrop_active = m_platform_window->set_native_backdrop(
                        static_cast<uint8_t>(m_backdrop), is_dark);
                    m_native_backdrop_synced_type = m_backdrop;
                    m_native_backdrop_synced_dark = is_dark;
                }
                if (void* native = m_platform_window->get_native_handle()) {
                    kernetile::KerneTileRenderer::prewarm_gpu_async(native, false);
                }
            }
#endif
        }
    }
    m_focus_manager.set_on_focus_changed([this](RenderBox*, RenderBox* next) {
        assert((!next || !for_node(next) || for_node(next) == this) && "Focused node belongs to another window");
        if (m_ime_active_client && m_ime_active_client != next) unbind_ime();
        if (next && m_focus_manager.is_focus_visible()) {
            const float visible_bottom = std::max(0.0f, size().y - m_view_insets.bottom - titlebar_height());
            for (RenderNode* p = next->parent(); p != nullptr; p = p->parent()) {
                if (auto* pbox = p->as_render_box()) {
                    const float overlap = (m_view_insets.bottom > 0.0f)
                        ? std::max(0.0f, (pbox->global_offset().y + pbox->size().y) - visible_bottom)
                        : 0.0f;
                    pbox->scroll_child_into_view(next, overlap);
                }
            }
        }
        m_a11y_dirty = true;
        if (m_platform_window && m_platform_window->is_a11y_active()) {
            ensure_a11y_tree_synced();
            m_platform_window->notify_a11y_focus_changed(next ? next->a11y_id() : A11yTree::kRootId);
        }
    });
    init_internal_hooks();
}

Window::~Window() {
    // Keep the destroy hook active until focus, overlays and root observers are detached.
    close();
    flush_closing_os_popups();
    std::erase(s_live_windows, this);
}

bool Window::supports_os_popup() const noexcept {
    if (m_pending_close || !m_platform_window || m_platform_window->get_native_handle() == nullptr) return false;
    Application* app = Application::current();
    return app != nullptr && app->backend().supports_os_popup();
}

bool Window::should_use_os_popup(PopupPresentationMode entry_mode) const noexcept {
    if (entry_mode == PopupPresentationMode::InWindow) return false;
    if (!supports_os_popup()) return false;
    if (entry_mode == PopupPresentationMode::OsWindow) return true;
    return m_popup_mode == PopupPresentationMode::OsWindow;
}

Rect Window::monitor_work_area_in_window_coords() const {
    if (m_platform_window) {
        Rect r = m_platform_window->monitor_work_area_in_client_dip();
        if (m_ui_scale != 1.0f) {
            const float inv_s = 1.0f / m_ui_scale;
            r.min_x *= inv_s;
            r.min_y *= inv_s;
            r.max_x *= inv_s;
            r.max_y *= inv_s;
        }
        return r;
    }
    const Vec2 sz = size();
    return Rect::from_xywh(0.0f, 0.0f, sz.x, sz.y);
}

Rect Window::monitor_work_area_in_window_coords_at(Vec2 window_pos) const {
    if (m_platform_window) {
        Rect r = m_platform_window->monitor_work_area_for_client_dip(
            Vec2{window_pos.x * m_ui_scale, window_pos.y * m_ui_scale});
        if (m_ui_scale != 1.0f) {
            const float inv_s = 1.0f / m_ui_scale;
            r.min_x *= inv_s;
            r.min_y *= inv_s;
            r.max_x *= inv_s;
            r.max_y *= inv_s;
        }
        return r;
    }
    const Vec2 sz = size();
    return Rect::from_xywh(0.0f, 0.0f, sz.x, sz.y);
}

bool Window::find_os_popup_host_offset(const RenderBox* content, Vec2& out_host_pos) const noexcept {
    if (!content) return false;
    for (const auto& p : m_os_popups) {
        if (p.popup_window && p.popup_window->root_render_box() == content) {
            out_host_pos = p.host_local_pos;
            return true;
        }
    }
    return false;
}

void Window::enqueue_closing_os_popup(std::unique_ptr<Window> popup) {
    if (!popup) return;
    popup->m_pending_close = true;
    popup->m_window_token.reset();
    popup->forget_subtree(popup->root_render_box());
    popup->m_owner_window = nullptr;
    popup->hide();
    m_closing_os_popups.push_back(std::move(popup));
}

bool Window::has_dirty_os_popups() const noexcept {
    for (const auto& p : m_os_popups) {
        if (p.popup_window && !p.popup_window->is_closed() && !p.popup_window->m_pending_close && p.popup_window->root_render_box()) {
            auto* root = p.popup_window->root_render_box();
            if (p.popup_window->needs_redraw() ||
                root->needs_paint() ||
                root->needs_layout() ||
                root->child_needs_layout()) {
                return true;
            }
        }
    }
    return false;
}

void Window::render_dirty_os_popups() {
    if (m_os_popups.empty()) return;
    std::vector<uint64_t> ids;
    ids.reserve(m_os_popups.size());
    for (const auto& p : m_os_popups) {
        ids.push_back(p.id);
    }
    for (uint64_t id : ids) {
        auto it = std::find_if(m_os_popups.begin(), m_os_popups.end(),
                               [id](const ManagedOsPopup& p) { return p.id == id; });
        if (it == m_os_popups.end()) continue;
        auto* pw = it->popup_window.get();
        if (pw && !pw->is_closed() && !pw->m_pending_close && pw->root_render_box()) {
            auto* root = pw->root_render_box();
            if (pw->needs_redraw() ||
                root->needs_paint() ||
                root->needs_layout() ||
                root->child_needs_layout()) {
                pw->render_frame();
            }
        }
    }
}

void Window::tick_os_popups() {
    for (size_t i = 0; i < m_os_popups.size(); ++i) {
        auto* pw = m_os_popups[i].popup_window.get();
        if (pw && !pw->is_closed() && !pw->m_pending_close) {
            if (pw->has_pending_gesture_timers()) pw->tick_gestures();
            if (pw->has_blinking_cursor()) pw->tick_blinking_cursor();
        }
    }
}

void Window::flush_closing_os_popups() {
    if (m_closing_os_popups.empty() || DeferredUnmountQueue::global().is_dispatching()) return;
    auto closing = std::move(m_closing_os_popups);
    m_closing_os_popups.clear();
    for (auto& pw : closing) {
        if (pw) pw->close();
    }
}

Window* Window::find_os_popup_by_native_handle(void* native_handle) noexcept {
    if (!native_handle) return nullptr;
    for (auto& p : m_os_popups) {
        auto* pw = p.popup_window.get();
        if (!pw || pw->is_closed() || pw->m_pending_close) continue;
        if (pw->platform_window() && pw->platform_window()->get_native_handle() == native_handle) {
            return pw;
        }
        if (Window* nested = pw->find_os_popup_by_native_handle(native_handle)) {
            return nested;
        }
    }
    return nullptr;
}

void Window::request_redraw_os_popups() {
    for (auto& p : m_os_popups) {
        auto* pw = p.popup_window.get();
        if (!pw || pw->is_closed() || pw->m_pending_close) continue;
        pw->request_redraw();
        if (pw->platform_window()) {
            pw->platform_window()->invalidate();
        }
        pw->request_redraw_os_popups();
    }
}

std::unique_ptr<Window> Window::open_os_popup(Rect local_rect, std::shared_ptr<RenderBox> content, bool transparent) {
    if (m_is_closed || m_pending_close || !m_platform_window || !content) return nullptr;
    assert((!content->parent() && !for_node(content.get())) &&
           "Detach content from existing parent/window before opening OS popup");
    void* owner_handle = m_platform_window->get_native_handle();
    if (!owner_handle) return nullptr; // 无头模式自动回退主窗口内 Overlay
    auto& backend = Application::instance().backend();
    if (!backend.supports_os_popup()) return nullptr;

    // 逐像素透明 OS 浮窗向四周扩展 24dp 透明留白，使 32dp 高斯软阴影完整投射到桌面且不被窗口边界裁切
    const float pad = transparent ? 24.0f : 0.0f;
    const Vec2 screen_origin = m_platform_window->client_to_screen_pos(
        Vec2{(local_rect.min_x - pad) * m_ui_scale, (local_rect.min_y - pad) * m_ui_scale});
    const Rect screen_rect = Rect::from_xywh(
        screen_origin.x,
        screen_origin.y,
        std::max(1.0f, (local_rect.width() + pad * 2.0f) * m_ui_scale),
        std::max(1.0f, (local_rect.height() + pad * 2.0f) * m_ui_scale));

    auto plat_popup = backend.create_popup_window(owner_handle, screen_rect, transparent);
    if (!plat_popup) return nullptr;

    static uint32_t s_popup_window_id = 0x80000000u;
    auto popup = std::make_unique<Window>(s_popup_window_id++, std::move(plat_popup), false, true);
    popup->m_owner_window = this;
    popup->m_ui_scale = m_ui_scale;
    popup->m_backdrop = WindowBackdrop::None;
    popup->m_transparent_background = transparent;
    popup->m_popup_content_pad = pad;
    popup->set_dithering_enabled(m_dithering_enabled);
    popup->set_pixel_snapping_enabled(m_pixel_snapping_enabled);
    popup->set_font_gamma_enabled(m_font_gamma_enabled);
    popup->set_acrylic_grain_enabled(m_acrylic_grain_enabled);
    content->set_subtree_detached(false);
    popup->m_root_render_box = std::move(content);
    popup->render_frame(true);
    popup->show();
    return popup;
}

uint64_t Window::show_overlay(OverlayEntry entry) {
    if (m_is_closed || m_pending_close) return 0;
    m_direct_repaint_box = nullptr;
    assert((!entry.content || (!entry.content->parent() && !for_node(entry.content.get()))) &&
           "Hide an existing overlay before transferring it to a different window");
    const PopupPresentationMode effective_mode =
        (entry.presentation_mode == PopupPresentationMode::Auto && entry.force_os_popup)
            ? PopupPresentationMode::OsWindow
            : entry.presentation_mode;
    const bool want_os_popup =
        !entry.is_modal &&
        entry.content != nullptr &&
        entry.size.x > 0.0f &&
        entry.size.y > 0.0f &&
        should_use_os_popup(effective_mode);

    if (want_os_popup) {
        const Rect local_rect = Rect::from_xywh(entry.global_pos.x, entry.global_pos.y, entry.size.x, entry.size.y);
#if defined(_WIN32)
        constexpr bool kUseTransparentOsPopup = true;
#else
        constexpr bool kUseTransparentOsPopup = false;
#endif
        if (auto popup = open_os_popup(local_rect, entry.content, kUseTransparentOsPopup)) {
            const uint64_t id = (entry.id != 0) ? entry.id : m_next_os_popup_id++;
            m_os_popups.push_back(ManagedOsPopup{
                id,
                std::move(popup),
                std::move(entry.on_dismiss),
                std::move(entry.on_request_dismiss),
                entry.global_pos,
                entry.dismiss_on_outside_click
            });
            return id;
        }
    }
    uint64_t id = m_overlay_manager.show(std::move(entry));
    request_redraw();
    if (m_platform_window) m_platform_window->invalidate();
    return id;
}

void Window::hide_overlay(uint64_t id) {
    m_ripple_need_clean_old_fb = true;
    auto pit = std::find_if(m_os_popups.begin(), m_os_popups.end(),
                            [id](const ManagedOsPopup& p) { return p.id == id; });
    if (pit != m_os_popups.end()) {
        auto cb = std::move(pit->on_dismiss);
        auto pw = std::move(pit->popup_window);
        m_os_popups.erase(pit);
        enqueue_closing_os_popup(std::move(pw));
        if (cb) cb();
        return;
    }
    m_overlay_manager.hide(id);
    request_redraw();
    if (m_platform_window) m_platform_window->invalidate();
}

void Window::set_overlay_position(uint64_t id, Vec2 global_pos) {
    for (auto& p : m_os_popups) {
        if (p.id == id && p.popup_window && !p.popup_window->m_pending_close && m_platform_window) {
            p.host_local_pos = global_pos;
            const float pad = p.popup_window->m_popup_content_pad;
            const Vec2 screen_origin = m_platform_window->client_to_screen_pos(
                Vec2{(global_pos.x - pad) * m_ui_scale, (global_pos.y - pad) * m_ui_scale});
            p.popup_window->set_position(screen_origin);
            return;
        }
    }
    m_overlay_manager.update_position(id, global_pos);
    request_redraw();
}

void Window::set_overlay_size(uint64_t id, Vec2 new_size) {
    Vec2 clamped{std::max(1.0f, std::round(new_size.x)), std::max(1.0f, std::round(new_size.y))};
    for (auto& p : m_os_popups) {
        if (p.id == id && p.popup_window && !p.popup_window->m_pending_close) {
            const float pad = p.popup_window->m_popup_content_pad;
            p.popup_window->set_size(Vec2{clamped.x + pad * 2.0f, clamped.y + pad * 2.0f});
            p.popup_window->request_redraw();
            if (p.popup_window->platform_window()) {
                p.popup_window->platform_window()->invalidate();
            }
            return;
        }
    }
    m_overlay_manager.update_size(id, clamped);
    request_redraw();
}

void Window::set_overlay_opacity(uint64_t id, float opacity) {
    for (auto& p : m_os_popups) {
        if (p.id == id && p.popup_window && !p.popup_window->m_pending_close) {
            p.popup_window->set_opacity(std::clamp(opacity, 0.0f, 1.0f));
            return;
        }
    }
}

bool Window::dismiss_auto_os_popups() {
    if (m_os_popups.empty()) return false;
    const bool any_auto = std::any_of(m_os_popups.begin(), m_os_popups.end(),
                                      [](const ManagedOsPopup& p) { return p.dismiss_on_outside_click; });
    if (!any_auto) return false;
    std::vector<ManagedOsPopup> to_close;
    std::vector<ManagedOsPopup> remaining;
    for (auto& p : m_os_popups) {
        if (p.dismiss_on_outside_click) {
            to_close.push_back(std::move(p));
        } else {
            remaining.push_back(std::move(p));
        }
    }
    m_os_popups = std::move(remaining);
    for (auto& p : to_close) {
        enqueue_closing_os_popup(std::move(p.popup_window));
        if (p.on_dismiss) p.on_dismiss();
    }
    request_redraw();
    if (m_platform_window) m_platform_window->invalidate();
    return true;
}

void Window::dismiss_all_overlays() {
    m_ripple_need_clean_old_fb = true;
    auto popups = std::move(m_os_popups);
    m_os_popups.clear();
    for (auto& p : popups) {
        enqueue_closing_os_popup(std::move(p.popup_window));
        if (p.on_dismiss) p.on_dismiss();
    }
    m_overlay_manager.dismiss_all();
    request_redraw();
    if (m_platform_window) m_platform_window->invalidate();
}

Window* Window::for_node(const RenderNode* node) noexcept {
    if (!node) return nullptr;
    while (node->parent()) node = node->parent();
    for (Window* w : s_live_windows) {
        if (w->m_pending_close) continue;
        if (w->m_root_render_box.get() == node || w->m_titlebar_center_box.get() == node ||
            std::any_of(w->m_overlay_manager.entries().begin(), w->m_overlay_manager.entries().end(),
                [node](const auto& e) { return e.content.get() == node; })) return w;
    }
    return nullptr;
}

void Window::on_subtree_detached(RenderNode* parent, RenderNode* child) noexcept {
    if (auto* w = for_node(parent)) w->forget_subtree(child);
}

void Window::forget_box(RenderBox* box) noexcept {
    m_event_dispatcher.forget_node(box);
    m_focus_manager.forget_node(box);
    m_drag_drop.on_node_destroyed(box);
    m_a11y_tree.forget_node(box);
    m_a11y_dirty = true;
    if (m_direct_repaint_box == box) m_direct_repaint_box = nullptr;
#if KTUI_INSPECTOR_ACTIVE
    UiInspector::forget_node(m_inspector, box);
#endif
    // A destroy hook cannot call into the platform. The next IME sync will
    // disable it if there was no preceding explicit detach.
    if (m_ime_active_client == box) m_ime_active_client = nullptr;
}

void Window::forget_subtree(RenderNode* root) noexcept {
    if (!root) return;
    assert((!for_node(root) || for_node(root) == this) && "Wrong window for subtree detach");
    root->set_subtree_detached(true);
    const auto forget = [this](auto& visit, RenderNode* node) -> void {
        if (auto* box = node->as_render_box()) {
            box->is_active = false;
            box->is_hovered = false;
            forget_box(box);
            // Detached, retained controls must also stop receiving routed
            // gestures and timer events. This is never run by the destroy hook.
            for (auto* recognizer : box->recognizers()) {
                if (m_event_dispatcher.gesture_context().is_bound(recognizer)) {
                    recognizer->bind_context(nullptr);
                }
            }
        }
        for (auto* c = node->first_child(); c; c = c->next_sibling()) visit(visit, c);
    };
    forget(forget, root);
    if (m_ime_active && !m_ime_active_client) unbind_ime();
}

void Window::ensure_a11y_tree_synced() {
    if (m_pending_close || (!m_a11y_dirty && !m_a11y_tree.nodes().empty())) return;
    DeferredUnmountQueue::DispatchScope unmount_guard;
    m_a11y_tree.rebuild(
        m_root_render_box.get(),
        m_overlay_manager,
        m_focus_manager.focused_node(),
        titlebar_height(),
        size(),
        title()
    );
    m_a11y_dirty = false;
}

bool Window::perform_semantic_action(uint32_t node_id, const A11yAction& action) {
    if (m_pending_close || m_is_closed) return false;
    DeferredUnmountQueue::DispatchScope unmount_guard;
    ensure_a11y_tree_synced();
    RenderBox* box = m_a11y_tree.find_box(node_id);
    if (!box) return false;

    const MountedBoxRef target(box);
    bool handled = false;
    if (action.kind == A11yActionKind::Focus) {
        if (box->is_focusable && !box->is_focus_disabled()) {
            m_focus_manager.request_focus(box, true);
            sync_ime_state();
            handled = true;
        }
    } else {
        const InputMessage sem_msg = InputMessage::make_semantics(&action);
        handled = (box->handle_input_message(sem_msg) != InputMessageResult::Ignored);
        // A semantic handler can replace itself and still return Ignored.
        if (!handled && target && !m_pending_close && m_a11y_tree.find_box(node_id) == box &&
            (action.kind == A11yActionKind::Invoke || action.kind == A11yActionKind::Toggle)) {
            KeyDownEvent kev(PhysicalKey::enter, LogicalKey::enter, "", KeyModifiers{});
            const InputMessage key_msg = InputMessage::make_keyboard(&kev);
            handled = (box->handle_input_message(key_msg) != InputMessageResult::Ignored);
        }
    }
    if (handled) {
        m_a11y_dirty = true;
        request_redraw();
        if (m_platform_window) m_platform_window->invalidate();
    }
    return handled;
}

void Window::on_render_box_destroyed(RenderBox* box) noexcept {
    for (Window* w : s_live_windows) w->forget_box(box);
}

void Window::start_theme_ripple(const Theme& old_theme, const Theme& new_theme, Vec2 origin) {
    // 仅在上一次涟漪被打断时禁止复用含半程圆环的 target_fb；正常切换可直接 0.2ms 零开销拷贝 target_fb
    if (m_transition_ctrl.is_ripple_active() || !m_ripple_old_fb.empty()) {
        m_ripple_need_clean_old_fb = true;
    }
    m_ripple_old_fb.clear();
    m_ripple_new_fb.clear();
    m_ripple_snap_w = 0;
    m_ripple_snap_h = 0;
    m_ripple_prev_radius_px = 0.0f;
    m_direct_repaint_box = nullptr;
    m_transition_ctrl.start_theme_ripple(old_theme, new_theme, origin, size());
    request_redraw();
    if (m_platform_window) m_platform_window->invalidate();
}

void Window::start_theme_crossfade(const Theme& old_theme, const Theme& new_theme, float duration_sec) {
    m_transition_ctrl.start_theme_crossfade(old_theme, new_theme, duration_sec);
    request_redraw();
    if (m_platform_window) m_platform_window->invalidate();
}

void Window::set_content(WidgetPtr content) {
    if (m_is_closed || m_pending_close) return;
    DeferredUnmountQueue::DispatchScope unmount_guard;
    m_direct_repaint_box = nullptr;
#if KTUI_INSPECTOR_ACTIVE
    m_inspector.selected_node = nullptr;
    m_inspector.hovered_node = nullptr;
#endif
    const auto revision = ++m_content_revision;
    m_event_dispatcher.clear();
    m_drag_drop.reset_for_tree_change();
    m_focus_manager.clear_focus();
    if (m_ime_active && !m_focus_manager.focused_node()) unbind_ime();
    if (m_pending_close || revision != m_content_revision) return;
    auto old_root = std::move(m_root_render_box);
    m_a11y_tree.clear();
    m_a11y_dirty = true;
    forget_subtree(old_root.get());
    DeferredUnmountQueue::global().defer(std::move(old_root));
    if (m_pending_close || revision != m_content_revision) return;
    auto root = content ? content->create_render_node() : nullptr;
    if (m_pending_close || revision != m_content_revision) return;
    assert((!root || (!root->parent() && !for_node(root.get()))) &&
           "Detach content root from existing parent/window before set_content");
    m_content_widget = std::move(content);
    m_root_render_box = std::move(root);
    if (m_root_render_box) m_root_render_box->set_subtree_detached(false);
    m_a11y_dirty = true;
    // 先在主线程完成首帧排版（DirectWrite 测量与折行），与后台 D3D12 预热线程完全并行重叠
    if (m_root_render_box && m_platform_window) {
        const Vec2 sz = size();
        const float tb_h = titlebar_height();
        if (sz.x > 0.0f && sz.y > tb_h) {
            m_root_render_box->layout(BoxConstraints::tight(Vec2{sz.x, sz.y - tb_h}));
        }
    }
    ensure_renderer();
    request_redraw();
    if (m_platform_window) {
        m_platform_window->invalidate();
    }
}

void Window::clear_titlebar_center() {
    auto old = std::move(m_titlebar_center_box);
    forget_subtree(old.get());
    DeferredUnmountQueue::global().defer(std::move(old));
    m_titlebar_center_widget.reset();
}

void Window::set_titlebar_center_widget(WidgetPtr widget) {
    if (m_pending_close || m_is_closed) return;
    DeferredUnmountQueue::DispatchScope unmount_guard;
    clear_titlebar_center();
    if (m_pending_close || m_titlebar_center_box) return;
    m_titlebar_center_widget = std::move(widget);
    if (m_titlebar_center_widget) m_titlebar_center_box = m_titlebar_center_widget->create_render_node();
    if (m_titlebar_center_box) m_titlebar_center_box->set_subtree_detached(false);
    request_redraw();
}

bool Window::request_close(CloseRequest source) {
    if (m_is_closed) return true;
    if (m_close_request != CloseRequest::None) return false;
    DeferredUnmountQueue::DispatchScope unmount_guard;
    m_close_request = source;
    bool allow = true;
    const auto callbacks = m_close_callbacks;
    for (const auto& cb : callbacks) {
        if (cb && !cb()) allow = false;
        if (m_is_closed) break;
    }
    if (!m_is_closed && (allow || (m_platform_window && !m_platform_window->can_cancel_close()))) close();
    m_close_request = CloseRequest::None;
    return m_is_closed;
}

void Window::finish_close() {
    if (m_is_closed) return;
    DeferredUnmountQueue::DispatchScope unmount_guard;
    m_is_closed = m_pending_close = true;
    m_window_token.reset();
    m_direct_repaint_box = nullptr;
    if (s_active_window == this) {
        s_active_window = nullptr;
        for (auto it = s_live_windows.rbegin(); it != s_live_windows.rend(); ++it) {
            if (!(*it)->m_is_popup && !(*it)->m_pending_close && !(*it)->m_is_closed) {
                s_active_window = *it;
                break;
            }
        }
    }
    const WindowRef owner_ref(m_owner_window);
    m_owner_window = nullptr;
    // open_os_popup also allows ownership outside m_os_popups.
    for (auto* w : s_live_windows) {
        if (w->m_owner_window == this) w->m_owner_window = nullptr;
    }
    if (m_platform_window) {
        m_platform_window->set_a11y_bridge(nullptr);
        m_platform_window->on_paint_requested(nullptr);
        m_platform_window->on_resized(nullptr);
        m_platform_window->on_moved(nullptr);
        m_platform_window->on_dpi_changed(nullptr);
        m_platform_window->on_focus_changed(nullptr);
        if (m_close_request != CloseRequest::Native) m_platform_window->on_close_requested(nullptr);
        m_platform_window->set_titlebar_hit_test_callback(nullptr);
    }
#if KTUI_INSPECTOR_ACTIVE
    UiInspector::close_devtools_window(this);
#endif
    unbind_ime();
    m_focus_manager.clear_focus();
    m_focus_manager.reset_observers();
    m_drag_drop.reset_for_tree_change();
    m_a11y_tree.clear();
    m_event_dispatcher.clear();
    dismiss_all_overlays();
    clear_titlebar_center();
    forget_subtree(m_root_render_box.get());
    DeferredUnmountQueue::global().defer(std::move(m_root_render_box));
    m_content_widget.reset();
    m_custom_hit_test = nullptr;
    m_renderer.reset();
    std::vector<uint8_t>().swap(m_framebuffer);
    if (auto* owner = owner_ref.get()) {
        auto it = std::find_if(owner->m_os_popups.begin(), owner->m_os_popups.end(),
            [this](const auto& item) { return item.popup_window.get() == this; });
        if (it != owner->m_os_popups.end()) owner->hide_overlay(it->id);
    }
}

void Window::close() {
    if (m_is_closed) return;
    if (m_in_render_frame) {
        m_pending_close = m_close_after_render = true;
        m_window_token.reset();
        return;
    }
    finish_close();
    if (m_platform_window && m_close_request != CloseRequest::Native) m_platform_window->close();
}

void Window::set_dithering_enabled(bool enabled) {
    if (m_dithering_enabled != enabled) {
        m_dithering_enabled = enabled;
        if (m_renderer) {
            m_renderer->set_dithering_enabled(enabled);
        }
        request_redraw();
        if (m_platform_window) m_platform_window->invalidate();
    }
}

void Window::set_pixel_snapping_enabled(bool enabled) {
    if (m_pixel_snapping_enabled != enabled) {
        m_pixel_snapping_enabled = enabled;
        if (m_renderer) {
            m_renderer->set_pixel_snapping_enabled(enabled);
        }
        request_redraw();
        if (m_platform_window) m_platform_window->invalidate();
    }
}

void Window::set_font_gamma_enabled(bool enabled) {
    if (m_font_gamma_enabled != enabled) {
        m_font_gamma_enabled = enabled;
        if (m_renderer) {
            m_renderer->set_font_gamma_enabled(enabled);
        }
        request_redraw();
        if (m_platform_window) m_platform_window->invalidate();
    }
}

void Window::set_acrylic_grain_enabled(bool enabled) {
    if (m_acrylic_grain_enabled != enabled) {
        m_acrylic_grain_enabled = enabled;
        if (m_renderer) {
            m_renderer->set_acrylic_grain_enabled(enabled);
        }
        request_redraw();
        if (m_platform_window) m_platform_window->invalidate();
    }
}

void Window::ensure_renderer() {
    if (m_renderer || !m_platform_window) return;
    const Vec2 sz = size();
    m_render_scale = effective_render_scale();
    const auto w = static_cast<uint32_t>(std::max<long>(1L, std::lround(sz.x * m_render_scale)));
    const auto h = static_cast<uint32_t>(std::max<long>(1L, std::lround(sz.y * m_render_scale)));
    kernetile::RendererConfig cfg;
    cfg.width = w;
    cfg.height = h;
    // 仅多窗口场景的辅助/浮动子窗采用紧凑图集；透明 OS 浮窗（右键菜单/下拉/Tooltip）无需大彩色图集，大幅降低首帧分配耗时
    const bool is_transparent_os_popup = (m_owner_window != nullptr && m_transparent_background);
    const bool is_aux_window = (s_live_windows.size() > 1);
    const float phys_dpi_s = m_platform_window ? m_platform_window->dpi_scale() : 1.0f;
    const bool want_cleartype = ((!m_transparent_background || is_transparent_os_popup) && phys_dpi_s < 1.99f);
    if (is_transparent_os_popup) {
        cfg.atlas_size = (m_render_scale >= 2.0f) ? 512u : 256u;
        cfg.color_atlas_size = want_cleartype ? 512u : 64u;
    } else {
        cfg.atlas_size = is_aux_window
            ? (m_render_scale >= 2.0f ? 1024u : 512u)
            : (m_render_scale >= 2.0f ? 2048u : 1024u);
        cfg.color_atlas_size = is_aux_window
            ? 256u
            : (want_cleartype ? 768u : 512u);
    }
    cfg.enable_dithering = m_dithering_enabled;
    cfg.enable_pixel_snapping = m_pixel_snapping_enabled;
    cfg.enable_font_gamma = m_font_gamma_enabled;
    cfg.enable_acrylic_grain = m_acrylic_grain_enabled;
    cfg.cpu_thread_count = s_cpu_render_thread_count;
    if (is_transparent_os_popup || !s_hardware_acceleration_enabled) {
        // 逐像素透明 OS 浮窗或关闭硬件加速时统一走轻量 CPU 瓦片光栅器
        cfg.force_cpu_fallback = true;
    }
    if (!m_external_d3d12_mode && !is_transparent_os_popup && !m_transparent_background &&
        !m_owner_window && s_hardware_acceleration_enabled &&
        m_platform_window && m_platform_window->supports_native_backdrop()) {
        cfg.transparent_swapchain = true;
    }
    m_renderer = kernetile::KerneTileRenderer::create(cfg);
    m_renderer->set_cleartype_enabled(want_cleartype);
    if (!m_external_d3d12_mode && !is_transparent_os_popup) {
        m_last_native_handle = m_platform_window->get_native_handle();
        m_renderer->set_compute_target(m_last_native_handle,
                                       m_platform_window->get_compute_display());
        if (m_renderer->compute_ready() && !m_transparent_background && !m_owner_window) {
            const bool is_dark = ThemeContext::current().is_dark;
            m_native_backdrop_active = m_platform_window->set_native_backdrop(
                static_cast<uint8_t>(m_backdrop), is_dark);
            m_native_backdrop_synced_type = m_backdrop;
            m_native_backdrop_synced_dark = is_dark;
        } else {
            if (m_native_backdrop_active && m_platform_window && m_platform_window->supports_native_backdrop()) {
                m_platform_window->set_native_backdrop(0u, ThemeContext::current().is_dark);
            }
            m_native_backdrop_active = false;
        }
    } else if (is_transparent_os_popup) {
        m_last_native_handle = m_platform_window->get_native_handle();
        m_native_backdrop_active = false;
    }
    m_renderer_w = w;
    m_renderer_h = h;
}

Rect Window::offset_ime_rect(Rect r) const {
    const float tb_h = titlebar_height();
    bool in_titlebar_center = false;
    if (m_titlebar_center_box) {
        for (RenderNode* p = m_focus_manager.focused_node(); p != nullptr; p = p->parent()) {
            if (p == m_titlebar_center_box.get()) {
                in_titlebar_center = true;
                break;
            }
        }
    }
    if (!in_titlebar_center) {
        r.min_y += tb_h;
        r.max_y += tb_h;
    }
    if (m_ui_scale != 1.0f) {
        r.min_x *= m_ui_scale;
        r.min_y *= m_ui_scale;
        r.max_x *= m_ui_scale;
        r.max_y *= m_ui_scale;
    }
    return r;
}

void Window::sync_ime_state(bool force_show) {
    if (!m_platform_window) return;
    RenderBox* focused = m_focus_manager.focused_node();
    if (m_pending_close || !m_window_focused || !focused || focused->is_focus_disabled()) {
        unbind_ime();
        return;
    }
    if (auto* client = focused->as_text_input_client()) {
        if (client->accepts_text_input()) {
            const bool client_changed = (!m_ime_active || m_ime_active_client != focused);
            if (client_changed || force_show) {
                m_platform_window->set_ime_enabled(true);
                m_platform_window->set_ime_configuration(client->get_text_input_configuration());
            }
            const TextEditingValue val = client->current_editing_value();
            const size_t base = val.selection.base_offset >= 0 ? static_cast<size_t>(val.selection.base_offset) : 0;
            const size_t extent = val.selection.extent_offset >= 0 ? static_cast<size_t>(val.selection.extent_offset) : 0;
            if (client_changed || force_show || val.text != m_last_ime_text ||
                base != m_last_ime_sel_base || extent != m_last_ime_sel_extent) {
                m_platform_window->update_ime_editing_value(val.text, base, extent);
                m_last_ime_text = val.text;
                m_last_ime_sel_base = base;
                m_last_ime_sel_extent = extent;
            }
            m_platform_window->set_ime_cursor_rect(offset_ime_rect(client->get_ime_cursor_rect()));
            m_ime_active = true;
            m_ime_active_client = focused;
            return;
        }
    }
    unbind_ime();
}

void Window::unbind_ime() {
    const bool was_active = m_ime_active;
    m_ime_active = false;
    m_ime_active_client = nullptr;
    m_last_ime_text.clear();
    m_last_ime_sel_base = 0;
    m_last_ime_sel_extent = 0;
    if (was_active && m_platform_window) m_platform_window->set_ime_enabled(false);
}

void Window::trigger_haptic(HapticFeedbackKind kind) noexcept {
    if (Application* app = Application::current()) {
        app->backend().trigger_haptic(kind);
    }
}

void Window::trigger_haptic_global(HapticFeedbackKind kind) noexcept {
    if (Application* app = Application::current()) {
        app->backend().trigger_haptic(kind);
    }
}

void Window::paint_scene(PaintContext& ctx, Vec2 sz, Vec2 client_sz, float tb_h, bool mica_flag) {
    if (m_pending_close || m_is_closed) return;
    if (m_owner_window != nullptr && m_transparent_background) {
        ctx.set_os_popup_surface(true);
    }
    if (!mica_flag && !m_transparent_background && !m_native_backdrop_active) {
        const Theme& t = ThemeContext::current();
        const Color base_bg = m_owner_window
            ? Color{t.colors.flyout_surface.r, t.colors.flyout_surface.g, t.colors.flyout_surface.b, 1.0f}
            : (t.is_dark
                ? Color{0x20 / 255.0f, 0x20 / 255.0f, 0x20 / 255.0f, 1.0f}
                : Color{0xF3 / 255.0f, 0xF3 / 255.0f, 0xF3 / 255.0f, 1.0f});
        ctx.draw_rect(Rect::from_xywh(0.0f, 0.0f, sz.x, sz.y), base_bg, 0.0f, 0.0f);
    }
    if (tb_h > 0.0f) {
        if (auto root = m_root_render_box) {
            ctx.push_clip(Rect::from_xywh(0.0f, tb_h, client_sz.x, client_sz.y), 0.0f);
            {
                PaintContext::OffsetScope client_offset(ctx, Vec2{0.0f, tb_h});
                root->paint(ctx);
            }
            ctx.pop_clip();
        }
        if (m_pending_close || m_is_closed) return;
        m_titlebar.paint(ctx, sz, title(), m_window_focused, is_resizable(), is_maximized(), is_always_on_top(), mica_flag || m_native_backdrop_active);
        if (auto center = m_titlebar_center_box) {
            const float avail_left = 152.0f;
            const float avail_right = m_titlebar.buttons_left(sz, is_resizable()) - 12.0f;
            const float avail_w = std::max(0.0f, avail_right - avail_left);
            const float box_w = std::min(380.0f, avail_w);
            const float box_h = std::min(32.0f, std::max(24.0f, tb_h - 10.0f));
            if (box_w >= 80.0f) {
                center->layout(BoxConstraints{box_w, box_w, box_h, box_h});
                if (center == m_titlebar_center_box && !m_pending_close && !m_is_closed) {
                    const Vec2 csz = center->size();
                    const float cx = std::clamp((sz.x - csz.x) * 0.5f, avail_left, std::max(avail_left, avail_right - csz.x));
                    const float cy = std::round((tb_h - csz.y) * 0.5f);
                    center->set_offset(Vec2{std::round(cx), cy});
                    PaintContext::OffsetScope center_scope(ctx, center->offset());
                    center->paint(ctx);
                }
            }
        }
    } else if (auto root = m_root_render_box) {
        if (m_popup_content_pad > 0.0f) {
            PaintContext::OffsetScope popup_pad_scope(ctx, Vec2{m_popup_content_pad, m_popup_content_pad});
            root->paint(ctx);
        } else {
            root->paint(ctx);
        }
        if (!m_pending_close && !m_is_closed && has_custom_titlebar() && m_extends_content_into_titlebar) {
            m_titlebar.paint(ctx, sz, "", m_window_focused, is_resizable(), is_maximized(), is_always_on_top(), true);
        }
    }
    if (m_pending_close || m_is_closed) return;
    m_overlay_manager.layout_and_paint(ctx, sz);
    if (m_pending_close || m_is_closed) return;

    // 集中式 WinUI 3 双层键盘焦点环 (仅键盘 Tab 导航聚焦且控件未自绘焦点环时绘制)
    if (m_window_focused && m_focus_manager.is_focus_visible()) {
        if (RenderBox* focused = m_focus_manager.focused_node();
            focused && !focused->draws_own_focus_ring() &&
            focused->size().x > 0.0f && focused->size().y > 0.0f) {
            // 判断焦点节点是否位于 overlay 或标题栏中心区（其坐标已为窗口空间，不含 tb_h）
            bool in_overlay = false;
            if (m_titlebar_center_box) {
                for (RenderNode* p = focused; p != nullptr; p = p->parent()) {
                    if (p == m_titlebar_center_box.get()) {
                        in_overlay = true;
                        break;
                    }
                }
            }
            for (const auto& entry : m_overlay_manager.entries()) {
                for (RenderNode* p = focused; p != nullptr; p = p->parent()) {
                    if (p == entry.content.get()) {
                        in_overlay = true;
                        break;
                    }
                }
                if (in_overlay) break;
            }
            const Vec2 g = focused->global_offset();
            const float oy = in_overlay ? 0.0f : tb_h;
            const Rect lr = focused->focus_ring_local_rect();
            if (!lr.is_empty()) {
                const Rect r = Rect::from_xywh(g.x + lr.min_x, g.y + oy + lr.min_y, lr.width(), lr.height());
                const Theme& theme = ThemeContext::current();
                const float base_r = focused->surface_corner_radius();
                const Color outer_col = theme.colors.focus_ring;
                const Color inner_col = theme.is_dark
                    ? Color{0.0f, 0.0f, 0.0f, 0.72f}
                    : Color{1.0f, 1.0f, 1.0f, 0.85f};
                // 内层对比描边 (1px) + 外层主题焦点环 (2px)
                ctx.draw_rect(
                    Rect::from_xywh(r.min_x - 1.0f, r.min_y - 1.0f, r.width() + 2.0f, r.height() + 2.0f),
                    inner_col, base_r + 1.0f, 1.0f);
                ctx.draw_rect(
                    Rect::from_xywh(r.min_x - 2.5f, r.min_y - 2.5f, r.width() + 5.0f, r.height() + 5.0f),
                    outer_col, base_r + 2.5f, 2.0f);
            }
        }
    }
#if !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
    if (!is_decorated() && !m_transparent_background && !m_owner_window) {
        m_titlebar.paint_outer_border(ctx, sz, m_window_focused, is_maximized());
    }
#endif
#if KTUI_INSPECTOR_ACTIVE
    if (m_inspector.enabled) {
        if (m_renderer) m_renderer->mark_scene_end();
        UiInspector::paint_canvas_overlay(ctx, m_inspector, m_root_render_box.get(), tb_h, m_render_scale);
    }
#endif
}

void Window::record_scene_primitives(Vec2 sz, float scale) {
    if (m_pending_close || m_is_closed || !m_root_render_box || !m_renderer || !m_platform_window) return;
    const auto t_frame_start = std::chrono::steady_clock::now();
    // 1. 布局
    const float tb_h = titlebar_height();
    const float pad = m_popup_content_pad;
    const Vec2 client_sz{
        std::max(1.0f, sz.x - pad * 2.0f),
        std::max(1.0f, sz.y - tb_h - pad * 2.0f)
    };
    const auto layout_rev = m_content_revision;
    const bool had_layout_dirty =
        m_root_render_box->needs_layout() || m_root_render_box->child_needs_layout();
    m_root_render_box->layout(BoxConstraints::tight(client_sz));
    if (m_pending_close || m_is_closed || !m_root_render_box) return;
    if (m_content_revision != layout_rev) {
        m_root_render_box->layout(BoxConstraints::tight(client_sz));
        if (m_pending_close || m_is_closed || !m_root_render_box) return;
    }
    if (m_owner_window && m_platform_window && !m_pending_close && !m_is_closed) {
        const Vec2 content_sz = m_root_render_box->size();
        const Vec2 target_win_sz{content_sz.x + pad * 2.0f, content_sz.y + pad * 2.0f};
        const Vec2 cur_win_sz = size();
        if (content_sz.x >= 1.0f && content_sz.y >= 1.0f &&
            (std::abs(target_win_sz.x - cur_win_sz.x) > 0.5f || std::abs(target_win_sz.y - cur_win_sz.y) > 0.5f)) {
            set_size(target_win_sz);
            request_redraw();
        }
    }
    const auto t_after_layout = std::chrono::steady_clock::now();
    if ((had_layout_dirty || m_content_revision != layout_rev) &&
        m_event_dispatcher.mouse_tracker().is_mouse_connected()) {
        const auto hover_rev = m_content_revision;
        m_event_dispatcher.refresh_hover_after_frame(m_root_render_box.get());
        if (m_pending_close || m_is_closed || !m_root_render_box) return;
        if (m_content_revision != hover_rev) {
            m_root_render_box->layout(BoxConstraints::tight(client_sz));
            if (m_pending_close || m_is_closed || !m_root_render_box) return;
        }
    }

    // 1b. 若平台辅助技术处于激活态，增量同步无障碍语义树 (未启用时零开销)
    m_a11y_dirty = true;
    if (m_platform_window && m_platform_window->is_a11y_active()) {
        ensure_a11y_tree_synced();
        if (m_pending_close || m_is_closed || !m_root_render_box) return;
        m_platform_window->notify_a11y_tree_updated();
    }

    // 2. 在清脏前查找本帧是否仅单个独立重绘边界标脏（供路线 1-C 通用单控件纯 CPU/GDI 局部直通重绘登记）
    // 支持 m_root_render_box 本身就是 repaint_boundary（例如作为窗口根节点的 RenderNavigationView）
    RenderBox* single_dirty_boundary = nullptr;
    if (!m_compute_was_ready && !m_transparent_background && !m_needs_redraw &&
        !m_overlay_manager.has_active_overlay() && !m_overlay_manager.needs_redraw() &&
        !m_transition_ctrl.is_ripple_active() && !m_transition_ctrl.is_crossfade_active()) {
        if (m_root_render_box->needs_paint()) {
            if (!m_root_render_box->child_needs_paint() && m_root_render_box->is_repaint_boundary()) {
                single_dirty_boundary = m_root_render_box.get();
            }
        } else if (m_root_render_box->child_needs_paint()) {
            int dirty_count = 0;
            auto find_single = [&](auto&& self, RenderBox* node) noexcept -> void {
                if (dirty_count > 1) return;
                if (node->needs_paint()) {
                    single_dirty_boundary = node;
                    ++dirty_count;
                    return;
                }
                if (!node->child_needs_paint()) return;
                for (RenderNode* ch = node->first_child(); ch != nullptr; ch = ch->next_sibling()) {
                    if (auto* cb = ch->as_render_box()) {
                        self(self, cb);
                        if (dirty_count > 1) return;
                    }
                }
            };
            find_single(find_single, m_root_render_box.get());
            if (dirty_count != 1) {
                single_dirty_boundary = nullptr;
            }
        }
    }

    // 2b. 清理上一帧脏标记 (在 paint() 前清空以保留动效步进产生的新脏标)
    m_root_render_box->clear_dirty_recursive();
    if (m_titlebar_center_box) m_titlebar_center_box->clear_dirty_recursive();
    clear_redraw_flag();

    // 3. 推进场景转场与自算云母焦点平滑过渡
    if (m_transition_ctrl.tick(m_window_focused)) {
        request_redraw();
    }

    // 4. 录制图元 (支持圆形涟漪双 Pass 主题切换或常规单 Pass)
#if KTUI_INSPECTOR_ACTIVE
    if (m_inspector.enabled) {
        UiInspector::capture_frame_snapshot(m_inspector, m_renderer.get());
        UiInspector::sync_devtools_window(this, false);
        if (UiInspector::has_active_animations(m_inspector)) {
            request_redraw();
        }
    }
#endif
    std::array<uint32_t, 16> mica_grid{};
    const float focus_progress = m_transition_ctrl.mica_focus_progress();
    const Rect monitor_uv = m_platform_window->monitor_uv_rect();
    m_last_scroll_blit = {};
    m_last_chart_blit = PaintContext::ChartScrollBlitHint{};
    m_last_scroll_blit_safe_bg = false;
    m_direct_repaint_box = nullptr;
    m_direct_repaint_is_generic = false;

    if (m_transition_ctrl.is_ripple_active() && !m_transparent_background) {
        const float radius = m_transition_ctrl.ripple_radius();
        const Vec2 origin = m_transition_ctrl.ripple_origin();
        const Theme& old_theme = m_transition_ctrl.ripple_old_theme();
        const Theme& new_theme = m_transition_ctrl.ripple_new_theme();

        if (m_renderer->compute_ready() && !m_owner_window &&
            (m_native_backdrop_synced_type != m_backdrop || m_native_backdrop_synced_dark != new_theme.is_dark)) {
            m_native_backdrop_active = m_platform_window->set_native_backdrop(
                static_cast<uint8_t>(m_backdrop), new_theme.is_dark);
            m_native_backdrop_synced_type = m_backdrop;
            m_native_backdrop_synced_dark = new_theme.is_dark;
        }
        const bool old_mica = m_native_backdrop_active
            ? false
            : MaterialPainter::sample_window_backdrop(
                m_backdrop, old_theme.is_dark, focus_progress, monitor_uv, m_transparent_background, mica_grid);
        m_renderer->set_mica_backdrop(old_mica, mica_grid);

        m_renderer->begin_frame();
        PaintContext ctx(m_renderer.get(), scale, m_pixel_snapping_enabled);
        {
            ThemeScopeGuard old_scope(old_theme);
            paint_scene(ctx, sz, client_sz, tb_h, old_mica);
        }
        {
            ThemeScopeGuard new_scope(new_theme);
            Rect circle_bounds = Rect::from_xywh(
                origin.x - radius, origin.y - radius, radius * 2.0f, radius * 2.0f);
            ctx.push_clip(circle_bounds, radius);

            std::array<uint32_t, 16> new_mica_grid{};
            const bool new_mica = m_native_backdrop_active
                ? false
                : MaterialPainter::sample_window_backdrop(
                    m_backdrop, new_theme.is_dark, focus_progress, monitor_uv, m_transparent_background, new_mica_grid);
            if (!m_native_backdrop_active) {
                Color ripple_bg = new_theme.is_dark
                    ? Color{0x20 / 255.0f, 0x20 / 255.0f, 0x20 / 255.0f, 1.0f}
                    : Color{0xEA / 255.0f, 0xED / 255.0f, 0xF1 / 255.0f, 1.0f};
                if (new_mica) {
                    float ar = 0.0f, ag = 0.0f, ab = 0.0f;
                    for (uint32_t packed : new_mica_grid) {
                        ar += static_cast<float>(packed & 255u) / 255.0f;
                        ag += static_cast<float>((packed >> 8u) & 255u) / 255.0f;
                        ab += static_cast<float>((packed >> 16u) & 255u) / 255.0f;
                    }
                    ripple_bg = Color{ar / 16.0f, ag / 16.0f, ab / 16.0f, 1.0f};
                }
                ctx.draw_rect(Rect::from_xywh(0.0f, 0.0f, sz.x, sz.y), ripple_bg, 0.0f, 0.0f);
            }
            paint_scene(ctx, sz, client_sz, tb_h, new_mica);
            ctx.pop_clip();
        }
        m_renderer->end_frame();
        m_transition_ctrl.settle_completed_transitions();
        request_redraw();
    } else if (m_transition_ctrl.is_crossfade_active() && !m_transparent_background) {
        const float ease = m_transition_ctrl.crossfade_ease();
        const Theme& old_theme = m_transition_ctrl.crossfade_old_theme();
        const Theme& new_theme = m_transition_ctrl.crossfade_new_theme();

        if (m_renderer->compute_ready() && !m_owner_window &&
            (m_native_backdrop_synced_type != m_backdrop || m_native_backdrop_synced_dark != new_theme.is_dark)) {
            m_native_backdrop_active = m_platform_window->set_native_backdrop(
                static_cast<uint8_t>(m_backdrop), new_theme.is_dark);
            m_native_backdrop_synced_type = m_backdrop;
            m_native_backdrop_synced_dark = new_theme.is_dark;
        }
        const bool mica_active = m_native_backdrop_active
            ? false
            : MaterialPainter::blend_window_backdrop(
                m_backdrop,
                old_theme.is_dark,
                new_theme.is_dark,
                old_theme.colors.background,
                new_theme.colors.background,
                focus_progress,
                monitor_uv,
                ease,
                m_transparent_background,
                mica_grid);
        m_renderer->set_mica_backdrop(mica_active, mica_grid);

        Theme blended = Theme::lerp(old_theme, new_theme, ease);
        m_renderer->begin_frame();
        PaintContext ctx(m_renderer.get(), scale, m_pixel_snapping_enabled);
        {
            ThemeScopeGuard scope(blended);
            paint_scene(ctx, sz, client_sz, tb_h, mica_active);
        }
        m_renderer->end_frame();
        m_transition_ctrl.settle_completed_transitions();
        request_redraw();
    } else {
        const bool cur_dark = ThemeContext::current().is_dark;
        if (m_renderer->compute_ready() && !m_transparent_background && !m_owner_window &&
            (m_native_backdrop_synced_type != m_backdrop || m_native_backdrop_synced_dark != cur_dark)) {
            m_native_backdrop_active = m_platform_window->set_native_backdrop(
                static_cast<uint8_t>(m_backdrop), cur_dark);
            m_native_backdrop_synced_type = m_backdrop;
            m_native_backdrop_synced_dark = cur_dark;
        }
        const bool mica_active = m_native_backdrop_active
            ? false
            : MaterialPainter::sample_window_backdrop(
                m_backdrop, cur_dark, focus_progress, monitor_uv,
                m_transparent_background, mica_grid);
        m_renderer->set_mica_backdrop(mica_active, mica_grid);

        const auto paint_rev = m_content_revision;
        m_renderer->begin_frame();
        PaintContext ctx(m_renderer.get(), scale, m_pixel_snapping_enabled);
        if (single_dirty_boundary) {
            ctx.set_local_repaint_watch(single_dirty_boundary);
        }
        paint_scene(ctx, sz, client_sz, tb_h, mica_active);
        m_renderer->end_frame();
        const bool tree_intact = (m_content_revision == paint_rev) && !m_pending_close && !m_is_closed && m_root_render_box;
        if (tree_intact) {
            m_last_scroll_blit = ctx.scroll_blit_hint();
            m_last_chart_blit = ctx.chart_scroll_blit_hint();
        }
        const auto& dr = ctx.direct_repaint_candidate();
        const bool dr_mounted = tree_intact && dr.box_ptr && MountedBoxRef(static_cast<RenderBox*>(dr.box_ptr));
        const bool wants_scroll_blit =
            tree_intact && (m_last_scroll_blit.valid || (dr.valid && !dr.multiple && dr.is_scroll_view));
        if (wants_scroll_blit && !m_transparent_background && !has_active_overlay()) {
            if (!mica_active) {
                m_last_scroll_blit_safe_bg = true;
            } else {
                // 检查 4x4 Mica 色场垂直梯度是否足够平缓 (单步滚动仅占窗高 2%~4%，总差 <= 28 时单步误差 < 1 LSB，肉眼不可辨)
                int max_v_diff = 0;
                for (int col = 0; col < 4; ++col) {
                    const uint32_t top_c = mica_grid[static_cast<size_t>(col)];
                    const uint32_t bot_c = mica_grid[static_cast<size_t>(12 + col)];
                    const int d_r = std::abs(static_cast<int>(top_c & 255u) - static_cast<int>(bot_c & 255u));
                    const int d_g = std::abs(static_cast<int>((top_c >> 8u) & 255u) - static_cast<int>((bot_c >> 8u) & 255u));
                    const int d_b = std::abs(static_cast<int>((top_c >> 16u) & 255u) - static_cast<int>((bot_c >> 16u) & 255u));
                    max_v_diff = std::max({max_v_diff, d_r, d_g, d_b});
                }
                m_last_scroll_blit_safe_bg = (max_v_diff <= 28);
            }
        }
        if (!m_compute_was_ready && dr.valid && !dr.multiple && dr_mounted &&
            !has_active_overlay() && !m_renderer->has_atlas_overflowed()) {
            const kernetile::math::Rect reg_px{dr.clip_rect_px.min_x, dr.clip_rect_px.min_y,
                                               dr.clip_rect_px.max_x, dr.clip_rect_px.max_y};
            bool safe = !m_renderer->has_overlapping_primitives_after(reg_px, dr.post_prim_count);
            m_direct_backdrop_prims.clear();
            if (safe && (dr.is_generic_widget || dr.is_scroll_view)) {
                safe = m_renderer->supports_local_paint(reg_px, dr.pre_prim_count, dr.post_prim_count) &&
                       m_renderer->capture_intersecting_backdrop_primitives(
                           reg_px, dr.pre_prim_count, m_direct_backdrop_prims);
            }
            if (dr.is_scroll_view) {
                // Moving the composited DIB also moves any background behind the scroll content.
                for (const auto& p : m_direct_backdrop_prims) {
                    if (p.flags || p.shadow_blur > 0 || p.border_width > 0 ||
                        p.radius_top_left || p.radius_top_right || p.radius_bottom_left || p.radius_bottom_right ||
                        p.min_x > reg_px.min_x || p.min_y > reg_px.min_y ||
                        p.max_x < reg_px.max_x || p.max_y < reg_px.max_y) {
                        safe = false;
                        break;
                    }
                }
                m_last_scroll_blit_safe_bg &= safe;
                safe = m_last_scroll_blit_safe_bg;
            }
            if (safe) {
                m_direct_repaint_box = static_cast<RenderBox*>(dr.box_ptr);
                m_direct_repaint_rect_px = dr.screen_rect_px;
                m_direct_repaint_clip_px = dr.clip_rect_px;
                m_direct_repaint_origin_log = dr.world_origin_logical;
                m_direct_repaint_is_scroll = dr.is_scroll_view;
                m_direct_repaint_is_generic = dr.is_generic_widget;
            } else {
                m_direct_backdrop_prims.clear();
            }
        } else if (!m_compute_was_ready && (dr.multiple || m_renderer->has_atlas_overflowed())) {
            m_last_scroll_blit_safe_bg = false;
        }
    }

    // 若本帧发生字形图集溢出，立即预约下一帧触发自动扩容与完整补绘，杜绝静止画面残留丢字
    if (m_renderer->has_atlas_overflowed()) {
        request_redraw();
        if (m_platform_window) m_platform_window->invalidate();
    }

    const auto t_frame_end = std::chrono::steady_clock::now();
    const float layout_ms = std::chrono::duration<float, std::milli>(t_after_layout - t_frame_start).count();
    const float paint_ms  = std::chrono::duration<float, std::milli>(t_frame_end - t_after_layout).count();
    const float total_ms  = std::chrono::duration<float, std::milli>(t_frame_end - t_frame_start).count();
    m_telemetry.record(layout_ms, paint_ms, total_ms);
}

void Window::set_external_d3d12_target(const kernetile::ExternalD3D12Target& target) {
    m_external_d3d12_mode = true;
    m_external_frame_recorded = false;
    ensure_renderer();
    if (m_renderer) {
        m_renderer->set_external_d3d12_target(target);
    }
    request_redraw();
}

void Window::set_external_d3d11_target(const kernetile::ExternalD3D11Target& target) {
    m_external_d3d12_mode = true;
    m_external_frame_recorded = false;
    ensure_renderer();
    if (m_renderer) {
        m_renderer->set_external_d3d11_target(target);
    }
    request_redraw();
}

void Window::set_external_d3d9_target(const kernetile::ExternalD3D9Target& target) {
    m_external_d3d12_mode = true;
    m_external_frame_recorded = false;
    ensure_renderer();
    if (m_renderer) {
        m_renderer->set_external_d3d9_target(target);
    }
    request_redraw();
}

bool Window::prepare_external_frame() {
    if (m_pending_close || m_is_closed || !m_root_render_box || !m_platform_window) return false;
    DeferredUnmountQueue::DispatchScope unmount_guard;
    if (m_in_render_frame) return false;
    struct RenderFrameGuard {
        Window& window;
        ~RenderFrameGuard() {
            window.m_in_render_frame = false;
            if (window.m_close_after_render) {
                window.m_close_after_render = false;
                window.close();
            }
        }
    } render_guard{*this};
    m_in_render_frame = true;
    FrameClock::global().begin_frame();
    Vec2 sz = size();
    if (sz.x <= 0 || sz.y <= 0) return false;
    const float scale = effective_render_scale();
    const auto w = static_cast<uint32_t>(std::max<long>(1L, std::lround(sz.x * scale)));
    const auto h = static_cast<uint32_t>(std::max<long>(1L, std::lround(sz.y * scale)));

    ensure_renderer();
    if (!m_renderer || !external_overlay_ready()) return false;

    bool need_record = !m_external_frame_recorded ||
                       needs_redraw() ||
                       m_root_render_box->needs_paint() ||
                       m_root_render_box->needs_layout() ||
                       m_root_render_box->child_needs_layout();
    {
        const float cur_dpi_s = m_platform_window ? m_platform_window->dpi_scale() : 1.0f;
        const bool is_tr_popup = (m_owner_window != nullptr && m_transparent_background);
        m_renderer->set_cleartype_enabled((!m_transparent_background || is_tr_popup) && cur_dpi_s < 1.99f);
    }
    if (m_renderer_w != w || m_renderer_h != h || m_render_scale != scale) {
        if (m_renderer_w != 0 && (m_renderer_w != w || m_renderer_h != h)) {
            m_overlay_manager.dismiss_non_modal();
        }
        if (m_render_scale != scale) {
            m_renderer->reset_text_atlases();
        }
        m_render_scale = scale;
        m_renderer->resize(w, h);
        m_renderer_w = w;
        m_renderer_h = h;
        need_record = true;
    }

    if (need_record) {
        record_scene_primitives(sz, scale);
        if (m_pending_close || m_is_closed || !m_root_render_box || !m_renderer) {
            m_external_frame_recorded = false;
            return false;
        }
        m_external_frame_recorded = true;
    }
    return m_renderer != nullptr && !m_pending_close && !m_is_closed;
}

bool Window::render_external_d3d12_frame(const kernetile::ExternalD3D12DrawParams& params) {
    return prepare_external_frame() && m_renderer->present_external_d3d12_frame(params);
}

bool Window::render_external_d3d11_frame(const kernetile::ExternalD3D11DrawParams& params) {
    return prepare_external_frame() && m_renderer->present_external_d3d11_frame(params);
}

bool Window::render_external_d3d9_frame(const kernetile::ExternalD3D9DrawParams& params) {
    return prepare_external_frame() && m_renderer->present_external_d3d9_frame(params);
}

bool Window::hit_test_ui(Vec2 logical_pos) const {
    if (m_overlay_manager.has_modal_overlay()) return true;
    if (m_overlay_manager.has_active_overlay()) {
        for (const auto& entry : m_overlay_manager.entries()) {
            if (entry.content) {
                Rect r = Rect::from_xywh(entry.global_pos.x, entry.global_pos.y,
                                         entry.content->size().x, entry.content->size().y);
                if (r.contains(logical_pos)) return true;
            }
        }
    }
    if (!m_root_render_box) return false;
    const float tb_h = titlebar_height();
    if (tb_h > 0.0f && logical_pos.y < tb_h) return true;
    const Vec2 client_pos{logical_pos.x, logical_pos.y - tb_h};
    HitTestResult hit_res;
    if (!m_root_render_box->hit_test(hit_res, client_pos) || hit_res.path().empty()) {
        return false;
    }
    RenderBox* leaf = hit_res.path().front().target;
    if (leaf != m_root_render_box.get()) {
        return true;
    }
    return leaf->is_focusable || leaf->has_pointer_handlers();
}

void Window::render_frame(bool force_full_present) {
    if (m_pending_close || m_is_closed || !m_root_render_box || !m_platform_window) return;
    DeferredUnmountQueue::DispatchScope unmount_guard;
    if (m_in_render_frame) {
        request_redraw();
        return;
    }
    struct RenderFrameGuard {
        Window& window;
        ~RenderFrameGuard() {
            window.m_in_render_frame = false;
            if (window.m_close_after_render) {
                window.m_close_after_render = false;
                window.close();
            }
        }
    } render_guard{*this};
    m_in_render_frame = true;
    if (m_ime_active && (!m_ime_active_client || m_ime_active_client->is_focus_disabled())) unbind_ime();
    if (!FrameClock::global().is_app_tick_active()) {
        FrameClock::global().begin_frame();
    }
    Vec2 sz = size();
    if (sz.x <= 0 || sz.y <= 0) return;
    const float scale = effective_render_scale();
    const auto w = static_cast<uint32_t>(std::max<long>(1L, std::lround(sz.x * scale)));
    const auto h = static_cast<uint32_t>(std::max<long>(1L, std::lround(sz.y * scale)));

    ensure_renderer();
    if (!m_renderer) return;
    const bool is_transparent_os_popup = (m_owner_window != nullptr && m_transparent_background);
    void* cur_native_handle = m_platform_window->get_native_handle();
    bool surface_changed = false;
    if (!m_external_d3d12_mode && !is_transparent_os_popup && cur_native_handle != m_last_native_handle) {
        surface_changed = true;
        m_last_native_handle = cur_native_handle;
        m_renderer->set_compute_target(cur_native_handle, m_platform_window->get_compute_display());
        force_full_present = true;
    }
    if (m_compute_was_ready != m_renderer->compute_ready()) {
        surface_changed = force_full_present = true;
    }
    if (surface_changed) {
        m_direct_repaint_box = nullptr;
        m_renderer->invalidate_dirty_region(0, 0, w, h);
    }
    m_compute_was_ready = m_renderer->compute_ready();

    // 极速曝光恢复路径 (CPU 直接复用已有帧缓冲；GPU Flip-Model SwapChain 由 DWM 持久持有，无脏标时直接 0 开销早出)
    if (force_full_present && !surface_changed &&
        m_renderer_w == w && m_renderer_h == h && m_render_scale == scale &&
        !needs_redraw() &&
        !m_root_render_box->needs_paint() &&
        !m_root_render_box->needs_layout())
    {
        if (m_compute_was_ready) {
            return;
        }
        bool dib_realloc = false;
        if (m_platform_window->acquire_native_bgra8_surface(w, h, dib_realloc) != nullptr && !dib_realloc) {
            m_platform_window->present_native_bgra8_region(w, h, 0, 0, w, h);
            return;
        }
        if (dib_realloc) {
            m_renderer->invalidate_dirty_region(0, 0, w, h);
        } else if (m_framebuffer.size() == static_cast<size_t>(w) * h * 4) {
            m_platform_window->present_rgba8(m_framebuffer.data(), w, h);
            return;
        }
    }

    {
        const float cur_dpi_s = m_platform_window ? m_platform_window->dpi_scale() : 1.0f;
        const bool is_tr_popup = (m_owner_window != nullptr && m_transparent_background);
        m_renderer->set_cleartype_enabled((!m_transparent_background || is_tr_popup) && cur_dpi_s < 1.99f);
    }
    if (m_renderer_w != w || m_renderer_h != h || m_render_scale != scale) {
        if (m_renderer_w != 0 && (m_renderer_w != w || m_renderer_h != h)) {
            m_overlay_manager.dismiss_non_modal();
        }
        if (m_render_scale != scale) {
            m_renderer->reset_text_atlases();
        }
        m_render_scale = scale;
        m_renderer->resize(w, h);
        m_renderer_w = w;
        m_renderer_h = h;
        m_direct_repaint_box = nullptr;
        force_full_present = true;
    }

    // 路线 1-A / 1-B: 高频控件或滚动视图纯 CPU/GDI 直通局部刷新 (彻底绕过全树 paint_scene / TileBinner / DirtyTracker!)
    // 同时强制校验 target 仍挂载于当前存活的渲染树中，杜绝页面切换销毁旧节点后的悬空指针解引用
    auto is_only_dirty_repaint_boundary = [](RenderBox* root, const RenderBox* target) noexcept -> bool {
        if (!root || !target) return false;
        bool found_target = false;
        auto dfs = [&](auto&& self, RenderBox* node) noexcept -> bool {
            if (node == target) found_target = true;
            if (node->needs_paint() && node != target) return false;
            if (!node->child_needs_paint()) return true;
            for (RenderNode* ch = node->first_child(); ch != nullptr; ch = ch->next_sibling()) {
                if (auto* cb = ch->as_render_box()) {
                    if (!self(self, cb)) return false;
                }
            }
            return true;
        };
        return dfs(dfs, root) && found_target;
    };

    const bool root_dirty_matches_direct =
        (m_direct_repaint_box == m_root_render_box.get())
            ? (m_root_render_box->needs_paint() && !m_root_render_box->child_needs_paint())
            : (!m_root_render_box->needs_paint() && m_root_render_box->child_needs_paint());

    if (!m_compute_was_ready && !force_full_present && !m_transparent_background &&
        m_direct_repaint_box != nullptr && !m_renderer->has_atlas_overflowed() &&
        !m_needs_redraw && !m_overlay_manager.needs_redraw() && !has_active_overlay() &&
        !(m_window_focused && m_focus_manager.is_focus_visible()) &&
        !m_transition_ctrl.is_ripple_active() && !m_transition_ctrl.is_crossfade_active() &&
        (!m_titlebar_center_box || (!m_titlebar_center_box->needs_paint() && !m_titlebar_center_box->needs_layout())) &&
        !m_root_render_box->needs_layout() && !m_root_render_box->child_needs_layout() &&
        root_dirty_matches_direct &&
        is_only_dirty_repaint_boundary(m_root_render_box.get(), m_direct_repaint_box)) {
        bool dib_realloc = false;
        if (uint8_t* native_bgra = m_platform_window->acquire_native_bgra8_surface(w, h, dib_realloc)) {
            if (!dib_realloc) {
                uint32_t dx = 0, dy = 0, dw = 0, dh = 0;
                bool handled = false;
                auto* const target = m_direct_repaint_box;
                if (m_direct_repaint_is_generic) {
                    // 路线 1-C: 通用单控件纯 CPU/GDI 局部直通重绘（彻底绕过全树 paint_scene 与全屏 4000 瓦片分箱/哈希！）
                    Rect target_clip_px = m_direct_repaint_clip_px;
                    Rect sub_local{};
                    if (m_direct_repaint_box->take_local_dirty_rect_logical(sub_local) && !sub_local.is_empty()) {
                        const Rect sub_px{
                            std::floor((m_direct_repaint_origin_log.x + sub_local.min_x) * scale),
                            std::floor((m_direct_repaint_origin_log.y + sub_local.min_y) * scale),
                            std::ceil((m_direct_repaint_origin_log.x + sub_local.max_x) * scale),
                            std::ceil((m_direct_repaint_origin_log.y + sub_local.max_y) * scale)
                        };
                        target_clip_px = target_clip_px.intersection(sub_px);
                    }
                    const int32_t rx0 = std::clamp<int32_t>(static_cast<int32_t>(std::floor(target_clip_px.min_x)), 0, static_cast<int32_t>(w));
                    const int32_t ry0 = std::clamp<int32_t>(static_cast<int32_t>(std::floor(target_clip_px.min_y)), 0, static_cast<int32_t>(h));
                    const int32_t rx1 = std::clamp<int32_t>(static_cast<int32_t>(std::ceil(target_clip_px.max_x)), rx0, static_cast<int32_t>(w));
                    const int32_t ry1 = std::clamp<int32_t>(static_cast<int32_t>(std::ceil(target_clip_px.max_y)), ry0, static_cast<int32_t>(h));
                    if (rx1 > rx0 && ry1 > ry0) {
                        target->clear_dirty_recursive();
                        m_renderer->begin_frame();
                        if (!m_direct_backdrop_prims.empty()) {
                            m_renderer->push_raw_primitives(m_direct_backdrop_prims);
                        }
                        {
                            PaintContext ctx(m_renderer.get(), scale, m_pixel_snapping_enabled);
                            const float inv_s = 1.0f / std::max(0.5f, scale);
                            const Rect clip_log{
                                static_cast<float>(rx0) * inv_s,
                                static_cast<float>(ry0) * inv_s,
                                static_cast<float>(rx1) * inv_s,
                                static_cast<float>(ry1) * inv_s
                            };
                            ctx.push_clip(clip_log, 0.0f);
                            {
                                PaintContext::OffsetScope off_scope(ctx, m_direct_repaint_origin_log);
                                target->paint(ctx);
                            }
                            ctx.pop_clip();
                        }
                        // 注意：绝不调用 m_renderer->end_frame()，避免触发全屏 4000+ 瓦片分箱/哈希并破坏 DirtyTracker 全屏签名
                        if (m_direct_repaint_box == target && !m_pending_close &&
                            m_renderer->supports_local_paint({float(rx0), float(ry0), float(rx1), float(ry1)},
                                m_direct_backdrop_prims.size(), m_renderer->recorded_primitive_count())) {
                            dx = static_cast<uint32_t>(rx0);
                            dy = static_cast<uint32_t>(ry0);
                            dw = static_cast<uint32_t>(rx1 - rx0);
                            dh = static_cast<uint32_t>(ry1 - ry0);
                            detail::raster_bgra_strip(*m_renderer, native_bgra, w, h, rx0, ry0, rx1, ry1);
                            m_renderer->invalidate_dirty_region(dx, dy, dw, dh);
                            handled = true;
                        } else if (m_direct_repaint_box == target) {
                            target->mark_needs_paint();
                        }
                    }
                } else {
                    handled = m_direct_repaint_is_scroll
                        ? m_direct_repaint_box->try_direct_cpu_scroll_repaint(
                            m_renderer.get(), native_bgra, w, h, scale, m_pixel_snapping_enabled,
                            m_direct_repaint_origin_log, m_direct_repaint_clip_px,
                            m_direct_backdrop_prims, dx, dy, dw, dh)
                        : m_direct_repaint_box->try_direct_cpu_repaint(
                            native_bgra, w, h, scale,
                            m_direct_repaint_rect_px, m_direct_repaint_clip_px,
                            dx, dy, dw, dh);
                }
                // 若直通期间未触发外部其他控件标脏（如文本读数更新或页面滚动），直接局部 BitBlt 早退！
                if (m_pending_close || !m_root_render_box) return;
                const bool post_root_ok = (m_direct_repaint_box == m_root_render_box.get())
                    ? (!m_root_render_box->child_needs_paint())
                    : (!m_root_render_box->needs_paint());
                if (handled && m_direct_repaint_box == target && !m_needs_redraw && post_root_ok &&
                    !has_active_overlay() && !m_overlay_manager.needs_redraw() &&
                    !m_renderer->has_atlas_overflowed() && scale == effective_render_scale() &&
                    !m_root_render_box->needs_layout() && !m_root_render_box->child_needs_layout() &&
                    is_only_dirty_repaint_boundary(m_root_render_box.get(), m_direct_repaint_box)) {
                    if (!m_direct_repaint_box->needs_paint() && !m_direct_repaint_box->child_needs_paint()) {
                        for (RenderNode* p = m_direct_repaint_box->parent(); p != nullptr; p = p->parent()) {
                            bool any_dirty = false;
                            for (RenderNode* ch = p->first_child(); ch != nullptr; ch = ch->next_sibling()) {
                                if (ch->needs_paint() || ch->child_needs_paint()) {
                                    any_dirty = true;
                                    break;
                                }
                            }
                            if (any_dirty) break;
                            p->clear_child_needs_paint();
                        }
                    }
                    if (dw > 0u && dh > 0u) {
                        m_renderer->invalidate_dirty_region(dx, dy, dw, dh);
                        m_platform_window->present_native_bgra8_region(w, h, dx, dy, dw, dh);
                    }
                    return;
                }
            }
            // A rejected paint may already have moved rows or replaced the DIB.
            // Repaint every tile, even if its scene hash matches the previous full pass.
            m_direct_repaint_box = nullptr;
            m_renderer->invalidate_dirty_region(0, 0, w, h);
            force_full_present = true;
            if (scale != effective_render_scale()) {
                m_in_render_frame = false;
                render_frame(true);
                return;
            }
        }
    }

    // CPU/GDI 模式下主题全屏涟漪离屏快照路径：
    // 1. 首帧干净渲染旧/新主题双快照（杜绝快速连切残留半程圆环或复用已关闭菜单的旧帧缓冲）
    // 2. 静止帧仅对 r_prev..r_curr 增量圆环做高速拷贝与 2px 边缘抗锯齿 (< 0.3 ms/帧)
    // 3. 若过渡期间控件动画/浮层收起/交互触发标脏，复用 DirtyTracker 仅增量重绘脏瓦片并同步局部合成
    if (!m_compute_was_ready && m_transition_ctrl.is_ripple_active() && !m_transparent_background) {
        const bool external_redraw = m_needs_redraw;
        clear_redraw_flag();
        m_direct_repaint_box = nullptr;
        const float prev_focus = m_transition_ctrl.mica_focus_progress();
        m_transition_ctrl.tick(m_window_focused);
        const float focus_progress = m_transition_ctrl.mica_focus_progress();
        const bool focus_changed = std::abs(focus_progress - prev_focus) > 1e-4f;

        const size_t fb_bytes = static_cast<size_t>(w) * h * 4u;
        const float tb_h = titlebar_height();
        const Vec2 client_sz{sz.x, std::max(0.0f, sz.y - tb_h)};
        const Rect monitor_uv = m_platform_window->monitor_uv_rect();
        bool dib_realloc = false;
        uint8_t* native_bgra = m_platform_window->acquire_native_bgra8_surface(w, h, dib_realloc);
        if (dib_realloc) force_full_present = true;
        uint8_t* target_fb = native_bgra;
        if (!target_fb) {
            if (m_framebuffer.size() != fb_bytes) m_framebuffer.resize(fb_bytes);
            target_fb = m_framebuffer.data();
        } else if (!m_framebuffer.empty()) {
            std::vector<uint8_t>().swap(m_framebuffer);
        }

        const Theme& old_theme = m_transition_ctrl.ripple_old_theme();
        const Theme& new_theme = m_transition_ctrl.ripple_new_theme();
        const float r_curr = m_transition_ctrl.ripple_radius() * scale;
        const Vec2 origin = m_transition_ctrl.ripple_origin();
        const float cx = origin.x * scale;
        const float cy = origin.y * scale;
        const float r_curr_inner = std::max(0.0f, r_curr - 1.0f);
        const float r_curr_outer = r_curr + 1.0f;

        const bool need_init_snap =
            (m_ripple_snap_w != w || m_ripple_snap_h != h ||
             m_ripple_old_fb.size() != fb_bytes || m_ripple_new_fb.size() != fb_bytes);
        bool has_scene_dirty_rect = false;
        uint32_t sd_x = 0, sd_y = 0, sd_w = 0, sd_h = 0;

        if (need_init_snap) {
            m_root_render_box->layout(BoxConstraints::tight(client_sz));
            if (m_pending_close || m_is_closed || !m_root_render_box) return;
            if (m_event_dispatcher.mouse_tracker().is_mouse_connected()) {
                m_event_dispatcher.refresh_hover_after_frame(m_root_render_box.get());
                if (m_pending_close || m_is_closed || !m_root_render_box) return;
            }
            m_root_render_box->clear_dirty_recursive();
            if (m_titlebar_center_box) m_titlebar_center_box->clear_dirty_recursive();

            // 正常切换直接 0.2ms 拷贝已有干净的 target_fb；仅在连切打断 / 刚关闭浮层 / DIB 重分配时重绘旧主题快照
            if (!m_ripple_need_clean_old_fb && !dib_realloc &&
                (native_bgra != nullptr || m_framebuffer.size() == fb_bytes)) {
                m_ripple_old_fb.assign(target_fb, target_fb + fb_bytes);
            } else {
                m_ripple_old_fb.assign(fb_bytes, 0);
                std::array<uint32_t, 16> old_mica_grid{};
                const bool old_mica = MaterialPainter::sample_window_backdrop(
                    m_backdrop, old_theme.is_dark, focus_progress, monitor_uv, false, old_mica_grid);
                m_renderer->resize(w, h);
                m_renderer->set_mica_backdrop(old_mica, old_mica_grid);
                m_renderer->begin_frame();
                {
                    PaintContext ctx(m_renderer.get(), scale, m_pixel_snapping_enabled);
                    ThemeScopeGuard old_scope(old_theme);
                    paint_scene(ctx, sz, client_sz, tb_h, old_mica);
                }
                m_renderer->end_frame();
                if (native_bgra) m_renderer->render_to_bgra8(m_ripple_old_fb.data());
                else m_renderer->render_to_rgba8(m_ripple_old_fb.data());
            }
            m_ripple_need_clean_old_fb = false;

            // 干净渲染新主题快照，并让 m_renderer 的 DirtyTracker 与 m_ripple_new_fb 保持同步
            m_ripple_new_fb.assign(fb_bytes, 0);
            std::array<uint32_t, 16> new_mica_grid{};
            const bool new_mica = MaterialPainter::sample_window_backdrop(
                m_backdrop, new_theme.is_dark, focus_progress, monitor_uv, false, new_mica_grid);
            m_renderer->resize(w, h);
            m_renderer->set_mica_backdrop(new_mica, new_mica_grid);
            m_renderer->begin_frame();
            {
                PaintContext ctx(m_renderer.get(), scale, m_pixel_snapping_enabled);
                ThemeScopeGuard new_scope(new_theme);
                paint_scene(ctx, sz, client_sz, tb_h, new_mica);
            }
            m_renderer->end_frame();
            if (native_bgra) m_renderer->render_to_bgra8(m_ripple_new_fb.data());
            else m_renderer->render_to_rgba8(m_ripple_new_fb.data());
            if (m_renderer->has_atlas_overflowed()) {
                request_redraw();
            }

            std::memcpy(target_fb, m_ripple_old_fb.data(), fb_bytes);
            m_ripple_snap_w = w;
            m_ripple_snap_h = h;
            m_ripple_prev_radius_px = 0.0f;
            force_full_present = true;
        } else {
            const bool scene_dirty =
                external_redraw || focus_changed ||
                m_root_render_box->needs_layout() || m_root_render_box->child_needs_layout() ||
                m_root_render_box->needs_paint() || m_root_render_box->child_needs_paint() ||
                m_overlay_manager.needs_redraw() ||
                (m_titlebar_center_box && (m_titlebar_center_box->needs_paint() ||
                                           m_titlebar_center_box->child_needs_paint() ||
                                           m_titlebar_center_box->needs_layout() ||
                                           m_titlebar_center_box->child_needs_layout()));
            if (scene_dirty) {
                if (m_root_render_box->needs_layout() || m_root_render_box->child_needs_layout()) {
                    m_root_render_box->layout(BoxConstraints::tight(client_sz));
                    if (m_pending_close || m_is_closed || !m_root_render_box) return;
                }
                if (m_event_dispatcher.mouse_tracker().is_mouse_connected()) {
                    m_event_dispatcher.refresh_hover_after_frame(m_root_render_box.get());
                    if (m_pending_close || m_is_closed || !m_root_render_box) return;
                }
                m_root_render_box->clear_dirty_recursive();
                if (m_titlebar_center_box) m_titlebar_center_box->clear_dirty_recursive();

                // 增量刷新 m_ripple_new_fb：不调用 resize，直接复用 DirtyTracker 仅重光栅脏瓦片
                std::array<uint32_t, 16> new_mica_grid{};
                const bool new_mica = MaterialPainter::sample_window_backdrop(
                    m_backdrop, new_theme.is_dark, focus_progress, monitor_uv, false, new_mica_grid);
                m_renderer->set_mica_backdrop(new_mica, new_mica_grid);
                m_renderer->begin_frame();
                {
                    PaintContext ctx(m_renderer.get(), scale, m_pixel_snapping_enabled);
                    ThemeScopeGuard new_scope(new_theme);
                    paint_scene(ctx, sz, client_sz, tb_h, new_mica);
                }
                m_renderer->end_frame();
                if (native_bgra) m_renderer->render_to_bgra8(m_ripple_new_fb.data());
                else m_renderer->render_to_rgba8(m_ripple_new_fb.data());
                if (m_renderer->has_atlas_overflowed()) {
                    request_redraw();
                }

                const auto& stats = m_renderer->get_last_frame_stats();
                if (stats.dirty_tiles > 0 &&
                    m_renderer->get_last_dirty_bounds(sd_x, sd_y, sd_w, sd_h) &&
                    sd_w > 0u && sd_h > 0u) {
                    has_scene_dirty_rect = true;

                    // 若脏区有任何角落在当前水波纹内圆之外，同步局部刷新 m_ripple_old_fb（不破坏 DirtyTracker）
                    const float r_in_sq = r_curr_inner * r_curr_inner;
                    auto corner_outside = [&](float px, float py) noexcept -> bool {
                        const float dx = px - cx;
                        const float dy = py - cy;
                        return (dx * dx + dy * dy) > r_in_sq;
                    };
                    const float rx0_f = static_cast<float>(sd_x);
                    const float ry0_f = static_cast<float>(sd_y);
                    const float rx1_f = static_cast<float>(sd_x + sd_w);
                    const float ry1_f = static_cast<float>(sd_y + sd_h);
                    if (corner_outside(rx0_f, ry0_f) || corner_outside(rx1_f, ry0_f) ||
                        corner_outside(rx0_f, ry1_f) || corner_outside(rx1_f, ry1_f)) {
                        std::array<uint32_t, 16> old_mica_grid{};
                        const bool old_mica = MaterialPainter::sample_window_backdrop(
                            m_backdrop, old_theme.is_dark, focus_progress, monitor_uv, false, old_mica_grid);
                        // 注意：绝不调用 set_mica_backdrop(old_mica)，否则会触发 m_dirty_tracker.reset() 导致下一帧退化为全屏重光栅！
                        m_renderer->begin_frame();
                        {
                            PaintContext ctx(m_renderer.get(), scale, m_pixel_snapping_enabled);
                            ThemeScopeGuard old_scope(old_theme);
                            paint_scene(ctx, sz, client_sz, tb_h, old_mica);
                        }
                        // 注意：绝不调用 m_renderer->end_frame()，免除全屏分箱/哈希并保持 DirtyTracker 与 m_ripple_new_fb 同步
                        m_renderer->render_region_with_mica(
                            m_ripple_old_fb.data(), sd_x, sd_y, sd_w, sd_h,
                            native_bgra != nullptr, old_mica, old_mica_grid);
                    }
                }
            }
        }

        const float r_prev_inner = std::max(0.0f, m_ripple_prev_radius_px - 1.5f);

        const int32_t y0 = std::clamp<int32_t>(static_cast<int32_t>(std::floor(cy - r_curr_outer)), 0, static_cast<int32_t>(h));
        const int32_t y1 = std::clamp<int32_t>(static_cast<int32_t>(std::ceil(cy + r_curr_outer)), 0, static_cast<int32_t>(h));
        const int32_t x0_all = std::clamp<int32_t>(static_cast<int32_t>(std::floor(cx - r_curr_outer)), 0, static_cast<int32_t>(w));
        const int32_t x1_all = std::clamp<int32_t>(static_cast<int32_t>(std::ceil(cx + r_curr_outer)), 0, static_cast<int32_t>(w));

        auto blend_edge_px = [&](uint8_t* dst, const uint8_t* old_p, const uint8_t* new_p, float cov) noexcept {
            const uint32_t a = static_cast<uint32_t>(std::clamp(cov, 0.0f, 1.0f) * 256.0f + 0.5f);
            const uint32_t ia = 256u - a;
            dst[0] = static_cast<uint8_t>((old_p[0] * ia + new_p[0] * a) >> 8);
            dst[1] = static_cast<uint8_t>((old_p[1] * ia + new_p[1] * a) >> 8);
            dst[2] = static_cast<uint8_t>((old_p[2] * ia + new_p[2] * a) >> 8);
            dst[3] = static_cast<uint8_t>((old_p[3] * ia + new_p[3] * a) >> 8);
        };

        for (int32_t y = y0; y < y1; ++y) {
            const float dy = (static_cast<float>(y) + 0.5f) - cy;
            const float dy2 = dy * dy;
            const float outer_sq = r_curr_outer * r_curr_outer - dy2;
            if (outer_sq <= 0.0f) continue;
            const float half_out = std::sqrt(outer_sq);
            const int32_t rx0 = std::clamp<int32_t>(static_cast<int32_t>(std::floor(cx - half_out)), 0, static_cast<int32_t>(w));
            const int32_t rx1 = std::clamp<int32_t>(static_cast<int32_t>(std::ceil(cx + half_out)), 0, static_cast<int32_t>(w));

            const float curr_in_sq = r_curr_inner * r_curr_inner - dy2;
            int32_t c_in0 = rx1, c_in1 = rx0;
            if (curr_in_sq > 0.0f) {
                const float half_cin = std::sqrt(curr_in_sq);
                c_in0 = std::clamp<int32_t>(static_cast<int32_t>(std::ceil(cx - half_cin)), rx0, rx1);
                c_in1 = std::clamp<int32_t>(static_cast<int32_t>(std::floor(cx + half_cin)), c_in0, rx1);
            }

            const float prev_in_sq = r_prev_inner * r_prev_inner - dy2;
            int32_t p_in0 = c_in1, p_in1 = c_in0;
            if (prev_in_sq > 0.0f) {
                const float half_pin = std::sqrt(prev_in_sq);
                p_in0 = std::clamp<int32_t>(static_cast<int32_t>(std::ceil(cx - half_pin)), c_in0, c_in1);
                p_in1 = std::clamp<int32_t>(static_cast<int32_t>(std::floor(cx + half_pin)), p_in0, c_in1);
            }

            const size_t row_byte = static_cast<size_t>(y) * w * 4u;
            uint8_t* dst_row = target_fb + row_byte;
            const uint8_t* old_row = m_ripple_old_fb.data() + row_byte;
            const uint8_t* new_row = m_ripple_new_fb.data() + row_byte;

            auto process_edge_span = [&](int32_t sx0, int32_t sx1) {
                for (int32_t x = sx0; x < sx1; ++x) {
                    const float dx = (static_cast<float>(x) + 0.5f) - cx;
                    const float dist = std::sqrt(dx * dx + dy2);
                    const float cov = std::clamp(0.5f + (r_curr - dist), 0.0f, 1.0f);
                    const size_t off = static_cast<size_t>(x) * 4u;
                    if (cov >= 0.999f) {
                        std::memcpy(dst_row + off, new_row + off, 4u);
                    } else if (cov > 0.001f) {
                        blend_edge_px(dst_row + off, old_row + off, new_row + off, cov);
                    }
                }
            };

            if (c_in0 < c_in1) {
                process_edge_span(rx0, c_in0);
                if (p_in0 < p_in1) {
                    if (p_in0 > c_in0) {
                        std::memcpy(dst_row + static_cast<size_t>(c_in0) * 4u,
                                    new_row + static_cast<size_t>(c_in0) * 4u,
                                    static_cast<size_t>(p_in0 - c_in0) * 4u);
                    }
                    if (c_in1 > p_in1) {
                        std::memcpy(dst_row + static_cast<size_t>(p_in1) * 4u,
                                    new_row + static_cast<size_t>(p_in1) * 4u,
                                    static_cast<size_t>(c_in1 - p_in1) * 4u);
                    }
                } else {
                    std::memcpy(dst_row + static_cast<size_t>(c_in0) * 4u,
                                new_row + static_cast<size_t>(c_in0) * 4u,
                                static_cast<size_t>(c_in1 - c_in0) * 4u);
                }
                process_edge_span(c_in1, rx1);
            } else {
                process_edge_span(rx0, rx1);
            }
        }

        // 若本帧场景局部变化（开关滑块/菜单收起/悬停等），按当前水波纹圆同步重合成脏矩形
        int32_t pres_x0 = x0_all;
        int32_t pres_y0 = y0;
        int32_t pres_x1 = x1_all;
        int32_t pres_y1 = y1;
        if (has_scene_dirty_rect) {
            const int32_t dx0 = std::clamp<int32_t>(static_cast<int32_t>(sd_x), 0, static_cast<int32_t>(w));
            const int32_t dy0 = std::clamp<int32_t>(static_cast<int32_t>(sd_y), 0, static_cast<int32_t>(h));
            const int32_t dx1 = std::clamp<int32_t>(static_cast<int32_t>(sd_x + sd_w), dx0, static_cast<int32_t>(w));
            const int32_t dy1 = std::clamp<int32_t>(static_cast<int32_t>(sd_y + sd_h), dy0, static_cast<int32_t>(h));
            for (int32_t y = dy0; y < dy1; ++y) {
                const float dy = (static_cast<float>(y) + 0.5f) - cy;
                const float dy2 = dy * dy;
                const size_t row_byte = static_cast<size_t>(y) * w * 4u;
                uint8_t* dst_row = target_fb + row_byte;
                const uint8_t* old_row = m_ripple_old_fb.data() + row_byte;
                const uint8_t* new_row = m_ripple_new_fb.data() + row_byte;
                for (int32_t x = dx0; x < dx1; ++x) {
                    const float dx = (static_cast<float>(x) + 0.5f) - cx;
                    const float dist = std::sqrt(dx * dx + dy2);
                    const float cov = std::clamp(0.5f + (r_curr - dist), 0.0f, 1.0f);
                    const size_t off = static_cast<size_t>(x) * 4u;
                    if (cov >= 0.999f) {
                        std::memcpy(dst_row + off, new_row + off, 4u);
                    } else if (cov <= 0.001f) {
                        std::memcpy(dst_row + off, old_row + off, 4u);
                    } else {
                        blend_edge_px(dst_row + off, old_row + off, new_row + off, cov);
                    }
                }
            }
            if (pres_x1 <= pres_x0 || pres_y1 <= pres_y0) {
                pres_x0 = dx0; pres_y0 = dy0; pres_x1 = dx1; pres_y1 = dy1;
            } else {
                pres_x0 = std::min(pres_x0, dx0);
                pres_y0 = std::min(pres_y0, dy0);
                pres_x1 = std::max(pres_x1, dx1);
                pres_y1 = std::max(pres_y1, dy1);
            }
        }

        m_ripple_prev_radius_px = r_curr;
        m_transition_ctrl.settle_completed_transitions();

        if (!m_transition_ctrl.is_ripple_active()) {
            if (native_bgra) {
                std::memcpy(native_bgra, m_ripple_new_fb.data(), fb_bytes);
                m_platform_window->present_native_bgra8_region(w, h, 0, 0, w, h);
            } else {
                m_framebuffer = std::move(m_ripple_new_fb);
                m_platform_window->present_rgba8(m_framebuffer.data(), w, h);
            }
            std::vector<uint8_t>().swap(m_ripple_old_fb);
            std::vector<uint8_t>().swap(m_ripple_new_fb);
            m_ripple_snap_w = 0;
            m_ripple_snap_h = 0;
            m_ripple_prev_radius_px = 0.0f;
        } else {
            if (force_full_present) {
                if (native_bgra) m_platform_window->present_native_bgra8_region(w, h, 0, 0, w, h);
                else m_platform_window->present_rgba8(m_framebuffer.data(), w, h);
            } else if (pres_x1 > pres_x0 && pres_y1 > pres_y0) {
                if (native_bgra) {
                    m_platform_window->present_native_bgra8_region(
                        w, h,
                        static_cast<uint32_t>(pres_x0), static_cast<uint32_t>(pres_y0),
                        static_cast<uint32_t>(pres_x1 - pres_x0), static_cast<uint32_t>(pres_y1 - pres_y0));
                } else {
                    m_platform_window->present_rgba8_region(
                        m_framebuffer.data(), w, h,
                        static_cast<uint32_t>(pres_x0), static_cast<uint32_t>(pres_y0),
                        static_cast<uint32_t>(pres_x1 - pres_x0), static_cast<uint32_t>(pres_y1 - pres_y0));
                }
            }
        }
        return;
    } else if (!m_ripple_old_fb.empty() || !m_ripple_new_fb.empty()) {
        std::vector<uint8_t>().swap(m_ripple_old_fb);
        std::vector<uint8_t>().swap(m_ripple_new_fb);
        m_ripple_snap_w = 0;
        m_ripple_snap_h = 0;
        m_ripple_prev_radius_px = 0.0f;
        m_ripple_need_clean_old_fb = false;
        m_renderer->resize(w, h);
        force_full_present = true;
    }

    m_ripple_need_clean_old_fb = false;
    record_scene_primitives(sz, scale);
    if (m_is_closed || m_pending_close || !m_root_render_box || !m_renderer || !m_platform_window) {
        return;
    }
    {
        const Vec2 post_sz = size();
        if (post_sz.x > 0.0f && post_sz.y > 0.0f &&
            (std::abs(post_sz.x - sz.x) > 0.5f || std::abs(post_sz.y - sz.y) > 0.5f)) {
            // 布局阶段动态调整了窗口尺寸（如自适应子菜单 OS 浮窗）：放弃以旧尺寸提交，立刻用新尺寸重绘一帧
            m_in_render_frame = false;
            render_frame(true);
            return;
        }
    }

    // 5. GPU 计算呈现或 CPU 软件回退呈现
    if (m_compute_was_ready && !force_full_present && m_last_scroll_blit_safe_bg &&
        m_last_scroll_blit.valid && !m_last_scroll_blit.blocked && m_last_scroll_blit.dy_px != 0 &&
        !m_transparent_background &&
        !m_transition_ctrl.is_ripple_active() && !m_transition_ctrl.is_crossfade_active() &&
        !(m_window_focused && m_focus_manager.is_focus_visible())) {
        int32_t vx0 = std::clamp<int32_t>(static_cast<int32_t>(m_last_scroll_blit.viewport_px.min_x), 0, static_cast<int32_t>(w));
        int32_t vy0 = std::clamp<int32_t>(static_cast<int32_t>(m_last_scroll_blit.viewport_px.min_y), 0, static_cast<int32_t>(h));
        int32_t vx1 = std::clamp<int32_t>(static_cast<int32_t>(m_last_scroll_blit.viewport_px.max_x), vx0, static_cast<int32_t>(w));
        int32_t vy1 = std::clamp<int32_t>(static_cast<int32_t>(m_last_scroll_blit.viewport_px.max_y), vy0, static_cast<int32_t>(h));
        // 保护无边框主窗 1px 外框不被 Scroll-Blit 搬移破坏
        if (!is_decorated() && !m_owner_window) {
            const int32_t border_guard = std::max<int32_t>(2, static_cast<int32_t>(std::ceil(scale * 1.5f)));
            vx0 = std::min(vx1, std::max(vx0, border_guard));
            vx1 = std::max(vx0, std::min(vx1, static_cast<int32_t>(w) - border_guard));
            vy1 = std::max(vy0, std::min(vy1, static_cast<int32_t>(h) - border_guard));
        }
        const int32_t vw = vx1 - vx0;
        const int32_t vh = vy1 - vy0;
        const int32_t shift = std::abs(m_last_scroll_blit.dy_px);
        if (vw >= 64 && vh >= 64 && shift > 0 && shift < (vh / 2)) {
            m_renderer->set_gpu_scroll_blit(
                static_cast<uint32_t>(vx0), static_cast<uint32_t>(vy0),
                static_cast<uint32_t>(vx1), static_cast<uint32_t>(vy1),
                m_last_scroll_blit.dy_px,
                m_last_scroll_blit.extra_dirty_count > 0 ? &m_last_scroll_blit.extra_dirty_px[0].min_x : nullptr,
                m_last_scroll_blit.extra_dirty_count);
        }
    }
    {
        kernetile::KerneTileRenderer::ChartScrollRegionPx regs[PaintContext::ChartScrollBlitHint::kMaxRegions];
        uint32_t extra_buf[PaintContext::ChartScrollBlitHint::kMaxExtraDirty * 4];
        size_t reg_count = 0;
        size_t extra_used = 0;
        const bool chart_blit_blocked_now =
            m_last_chart_blit.blocked || has_active_overlay();
        if (m_compute_was_ready && !force_full_present && !m_transparent_background &&
            !chart_blit_blocked_now && !m_prev_chart_blit_blocked &&
            !m_transition_ctrl.is_ripple_active() && !m_transition_ctrl.is_crossfade_active() &&
            !(m_window_focused && m_focus_manager.is_focus_visible())) {
            for (int i = 0; i < m_last_chart_blit.region_count; ++i) {
                const auto& r = m_last_chart_blit.regions[i];
                const int32_t rx0 = std::clamp<int32_t>(static_cast<int32_t>(r.rect_px.min_x), 0, static_cast<int32_t>(w));
                const int32_t ry0 = std::clamp<int32_t>(static_cast<int32_t>(r.rect_px.min_y), 0, static_cast<int32_t>(h));
                const int32_t rx1 = std::clamp<int32_t>(static_cast<int32_t>(r.rect_px.max_x), rx0, static_cast<int32_t>(w));
                const int32_t ry1 = std::clamp<int32_t>(static_cast<int32_t>(r.rect_px.max_y), ry0, static_cast<int32_t>(h));
                if (rx1 - rx0 < 32 || ry1 - ry0 < 32 || r.dx_px == 0) continue;
                auto& out = regs[reg_count];
                out.x0 = static_cast<uint32_t>(rx0);
                out.y0 = static_cast<uint32_t>(ry0);
                out.x1 = static_cast<uint32_t>(rx1);
                out.y1 = static_cast<uint32_t>(ry1);
                out.dx_px = r.dx_px;
                const size_t ec = std::min<size_t>(r.extra_count,
                    m_last_chart_blit.extra_dirty_count > r.extra_begin
                        ? m_last_chart_blit.extra_dirty_count - r.extra_begin : 0u);
                const size_t efit = std::min<size_t>(ec,
                    (PaintContext::ChartScrollBlitHint::kMaxExtraDirty - extra_used));
                for (size_t j = 0; j < efit; ++j) {
                    const auto& er = m_last_chart_blit.extra_dirty_px[r.extra_begin + j];
                    extra_buf[(extra_used + j) * 4 + 0] = static_cast<uint32_t>(std::max(0.0f, std::floor(er.min_x)));
                    extra_buf[(extra_used + j) * 4 + 1] = static_cast<uint32_t>(std::max(0.0f, std::floor(er.min_y)));
                    extra_buf[(extra_used + j) * 4 + 2] = static_cast<uint32_t>(std::max(0.0f, std::ceil(er.max_x)));
                    extra_buf[(extra_used + j) * 4 + 3] = static_cast<uint32_t>(std::max(0.0f, std::ceil(er.max_y)));
                }
                out.extra_ltrb = efit > 0 ? &extra_buf[extra_used * 4] : nullptr;
                out.extra_count = static_cast<uint32_t>(efit);
                extra_used += efit;
                ++reg_count;
            }
        }
        m_prev_chart_blit_blocked = chart_blit_blocked_now;
        m_renderer->set_gpu_chart_scroll_blits(regs, reg_count);
    }
    if (m_renderer->present_computed_frame(force_full_present)) {
        m_framebuffer.clear();
        return;
    }

    // 优先使用平台原生 BGRA8 零拷贝表面 (Win32 GDI CreateDIBSection 直写，免双缓冲与 RGBA->BGRA 转换)
    bool dib_reallocated = false;
    uint8_t* native_bgra = m_platform_window->acquire_native_bgra8_surface(w, h, dib_reallocated);
    const bool new_cpu_surface = native_bgra ? dib_reallocated : m_framebuffer.empty();
    if (native_bgra) {
        if (dib_reallocated) force_full_present = true;
        if (!m_framebuffer.empty()) {
            std::vector<uint8_t>().swap(m_framebuffer);
        }
    } else {
        if (m_framebuffer.empty()) force_full_present = true;
        m_framebuffer.resize(static_cast<size_t>(w) * h * 4);
    }
    uint8_t* target_fb = native_bgra ? native_bgra : m_framebuffer.data();

    // 视口级 Scroll-Blit 增量搬移：仅 memmove 滚动视口像素，跳过已安全搬移的内部整瓦片 (省 90%~97% 光栅开销)
    bool did_scroll_blit = false;
    uint32_t sb_x = 0, sb_y = 0, sb_w = 0, sb_h = 0;
    if (!force_full_present && m_last_scroll_blit_safe_bg &&
        m_last_scroll_blit.valid && !m_last_scroll_blit.blocked && m_last_scroll_blit.dy_px != 0 &&
        m_last_scroll_blit.extra_dirty_count == 0) {
        const int32_t vx0 = std::clamp<int32_t>(static_cast<int32_t>(m_last_scroll_blit.viewport_px.min_x), 0, static_cast<int32_t>(w));
        const int32_t vy0 = std::clamp<int32_t>(static_cast<int32_t>(m_last_scroll_blit.viewport_px.min_y), 0, static_cast<int32_t>(h));
        const int32_t vx1 = std::clamp<int32_t>(static_cast<int32_t>(m_last_scroll_blit.viewport_px.max_x), vx0, static_cast<int32_t>(w));
        const int32_t vy1 = std::clamp<int32_t>(static_cast<int32_t>(m_last_scroll_blit.viewport_px.max_y), vy0, static_cast<int32_t>(h));
        const int32_t vw = vx1 - vx0;
        const int32_t vh = vy1 - vy0;
        const int32_t dy = m_last_scroll_blit.dy_px;
        const int32_t shift = std::abs(dy);
        if (vw >= 64 && vh >= 64 && shift > 0 && shift < (vh / 2)) {
            const size_t row_bytes = static_cast<size_t>(vw) * 4u;
            const size_t stride_bytes = static_cast<size_t>(w) * 4u;
            const size_t x_off_bytes = static_cast<size_t>(vx0) * 4u;
            if (dy < 0) {
                // 内容向上滚动 shift 行
                for (int32_t y = vy0; y < vy1 - shift; ++y) {
                    std::memcpy(target_fb + static_cast<size_t>(y) * stride_bytes + x_off_bytes,
                                target_fb + static_cast<size_t>(y + shift) * stride_bytes + x_off_bytes,
                                row_bytes);
                }
                m_renderer->set_scroll_blit_skip_rect(
                    static_cast<uint32_t>(vx0), static_cast<uint32_t>(vy0),
                    static_cast<uint32_t>(vw), static_cast<uint32_t>(vh - shift));
            } else {
                // 内容向下滚动 shift 行
                for (int32_t y = vy1 - 1; y >= vy0 + shift; --y) {
                    std::memcpy(target_fb + static_cast<size_t>(y) * stride_bytes + x_off_bytes,
                                target_fb + static_cast<size_t>(y - shift) * stride_bytes + x_off_bytes,
                                row_bytes);
                }
                m_renderer->set_scroll_blit_skip_rect(
                    static_cast<uint32_t>(vx0), static_cast<uint32_t>(vy0 + shift),
                    static_cast<uint32_t>(vw), static_cast<uint32_t>(vh - shift));
            }
            did_scroll_blit = true;
            sb_x = static_cast<uint32_t>(vx0);
            sb_y = static_cast<uint32_t>(vy0);
            sb_w = static_cast<uint32_t>(vw);
            sb_h = static_cast<uint32_t>(vh);
        }
    }

    if (new_cpu_surface && m_renderer->get_last_frame_stats().dirty_tiles <
                           m_renderer->get_last_frame_stats().total_tiles) {
        // The surface was acquired after end_frame, so the old dirty list cannot initialize it.
        if (native_bgra) m_renderer->render_region_to_bgra8(native_bgra, 0, 0, w, h);
        else m_renderer->render_region_to_rgba8(target_fb, 0, 0, w, h);
    } else if (native_bgra) {
        m_renderer->render_to_bgra8(native_bgra);
    } else {
        m_renderer->render_to_rgba8(m_framebuffer.data());
    }

    const auto& stats = m_renderer->get_last_frame_stats();
    auto present_region = [&](uint32_t px, uint32_t py, uint32_t pw, uint32_t ph) {
        if (native_bgra) {
            m_platform_window->present_native_bgra8_region(w, h, px, py, pw, ph);
        } else {
            m_platform_window->present_rgba8_region(m_framebuffer.data(), w, h, px, py, pw, ph);
        }
    };
    if (force_full_present) {
        present_region(0, 0, w, h);
    } else if (stats.dirty_tiles > 0 || did_scroll_blit) {
        uint32_t dirty_x = 0, dirty_y = 0, dirty_w = w, dirty_h = h;
        const bool has_dirty = m_renderer->get_last_dirty_bounds(dirty_x, dirty_y, dirty_w, dirty_h);
        if (has_dirty && did_scroll_blit) {
            const uint32_t x0 = std::min(dirty_x, sb_x);
            const uint32_t y0 = std::min(dirty_y, sb_y);
            const uint32_t x1 = std::max(dirty_x + dirty_w, sb_x + sb_w);
            const uint32_t y1 = std::max(dirty_y + dirty_h, sb_y + sb_h);
            present_region(x0, y0, x1 - x0, y1 - y0);
        } else if (did_scroll_blit) {
            present_region(sb_x, sb_y, sb_w, sb_h);
        } else if (has_dirty) {
            present_region(dirty_x, dirty_y, dirty_w, dirty_h);
        } else {
            present_region(0, 0, w, h);
        }
    }
}

bool Window::route_titlebar_event(const PlatformEvent& pe, float tb_h) {
    const bool extended_tb = has_custom_titlebar() && m_extends_content_into_titlebar;
    if (tb_h <= 0.0f && !extended_tb) return false;
    // 客户端已捕获该指针（如正在拖动滚动条滑块、滑块条、文本选区等），绝不允许标题栏/右调整边框截胡 Move/Up/Cancel
    if ((pe.type == PlatformEventType::PointerMove ||
         pe.type == PlatformEventType::PointerUp ||
         pe.type == PlatformEventType::PointerCancel) &&
        (m_event_dispatcher.has_active_pointer(pe.pointer_id) || m_event_dispatcher.is_dragging())) {
        if (m_nonclient_cursor_active) {
            m_nonclient_cursor_active = false;
            if (m_platform_window) {
                m_platform_window->set_cursor(m_event_dispatcher.mouse_tracker().active_cursor());
            }
        }
        return false;
    }
    const Vec2 win_sz = size();
    const bool resizable = is_resizable();
    const bool maximized = is_maximized();

    if (extended_tb) {
        const TitlebarHitTest raw_ht = m_titlebar.hit_test(pe.position, win_sz, resizable, maximized);
        const bool on_chrome = (raw_ht == TitlebarHitTest::CloseBtn ||
                                raw_ht == TitlebarHitTest::MaximizeBtn ||
                                raw_ht == TitlebarHitTest::MinimizeBtn ||
                                static_cast<int>(raw_ht) >= static_cast<int>(TitlebarHitTest::BorderLeft) ||
                                m_titlebar.is_interactive_button_hit(pe.position, win_sz, resizable));
        if (!on_chrome && pe.type != PlatformEventType::PointerRemoved) {
            if (m_titlebar.handle_pointer_leave()) {
                request_redraw();
            }
            if (m_nonclient_cursor_active) {
                m_nonclient_cursor_active = false;
                if (m_platform_window) {
                    m_platform_window->set_cursor(m_event_dispatcher.mouse_tracker().active_cursor());
                }
            }
            return false;
        }
    }

    if (m_titlebar_center_box && is_on_titlebar_center(pe.position)) {
        if (m_titlebar.handle_pointer_leave()) {
            request_redraw();
        }
        if (m_nonclient_cursor_active) {
            m_nonclient_cursor_active = false;
            if (m_platform_window) {
                m_platform_window->set_cursor(m_event_dispatcher.mouse_tracker().active_cursor());
            }
        }
        return false;
    }

    if (pe.type == PlatformEventType::PointerHover || pe.type == PlatformEventType::PointerMove ||
        pe.type == PlatformEventType::PointerRemoved) {
        if (pe.type == PlatformEventType::PointerRemoved || pe.position.x < 0.0f || pe.position.y < 0.0f) {
            if (m_titlebar.handle_pointer_leave()) {
                request_redraw();
            }
            if (m_nonclient_cursor_active) {
                m_nonclient_cursor_active = false;
                if (m_platform_window) {
                    m_platform_window->set_cursor(m_event_dispatcher.mouse_tracker().active_cursor());
                }
            }
            return false;
        }
        if (m_titlebar.handle_pointer_move(pe.position, win_sz, resizable)) {
            request_redraw();
        }
        TitlebarHitTest ht = m_titlebar.hit_test(pe.position, win_sz, resizable, maximized);
        const bool on_tb_interactive = m_titlebar.is_interactive_button_hit(pe.position, win_sz, resizable);
        if (ht != TitlebarHitTest::Client || on_tb_interactive) {
            PointerRemovedEvent leave_ev;
            leave_ev.device = pe.device_id;
            leave_ev.device_kind = pe.device_kind;
            leave_ev.position = PointF{-1.0f, -1.0f};
            m_event_dispatcher.dispatch_pointer_event(m_root_render_box.get(), leave_ev);
            if (m_platform_window) {
                CursorShape cur = m_titlebar.is_hand_cursor_region() ? CursorShape::PointingHand : CursorShape::Arrow;
                switch (ht) {
                    case TitlebarHitTest::BorderLeft:
                    case TitlebarHitTest::BorderRight:       cur = CursorShape::ResizeEW; break;
                    case TitlebarHitTest::BorderTop:
                    case TitlebarHitTest::BorderBottom:      cur = CursorShape::ResizeNS; break;
                    case TitlebarHitTest::BorderTopLeft:
                    case TitlebarHitTest::BorderBottomRight: cur = CursorShape::ResizeNWSE; break;
                    case TitlebarHitTest::BorderTopRight:
                    case TitlebarHitTest::BorderBottomLeft:  cur = CursorShape::ResizeNESW; break;
                    default: break;
                }
                m_nonclient_cursor_active = true;
                m_platform_window->set_cursor(cur);
            }
            return true;
        }
        if (m_nonclient_cursor_active) {
            m_nonclient_cursor_active = false;
            if (m_platform_window) {
                m_platform_window->set_cursor(m_event_dispatcher.mouse_tracker().active_cursor());
            }
        }
    } else if (pe.type == PlatformEventType::PointerDown) {
        bool tb_dirty = false;
        if (m_titlebar.handle_pointer_down(pe.position, pe.button, win_sz, resizable, maximized, tb_dirty)) {
            if (tb_dirty) {
                request_redraw();
                if (m_platform_window) m_platform_window->invalidate();
            }
            return true;
        }
        if (tb_h > 0.0f && pe.position.y < tb_h) {
            return true;
        }
    } else if (pe.type == PlatformEventType::PointerUp) {
        bool tb_dirty = false;
        if (m_titlebar.handle_pointer_up(pe.position, pe.button, win_sz, resizable, tb_dirty)) {
            if (tb_dirty) {
                request_redraw();
                if (m_platform_window) m_platform_window->invalidate();
            }
            return true;
        }
    }
    return false;
}

void Window::handle_platform_event(const PlatformEvent& pe_in) {
    // Cover focus changes, system back, and post-dispatch navigation as well
    // as nested pointer and keyboard callbacks. Only removed subtrees are kept.
    DeferredUnmountQueue::DispatchScope unmount_guard;
    if (m_pending_close || m_is_closed) return;
    if (pe_in.type == PlatformEventType::WindowCloseRequested) {
        request_close(CloseRequest::Event);
        return;
    }
    if (auto* owner = WindowRef(m_owner_window).get()) {
        s_active_window = owner;
    } else if (!m_is_popup) {
        s_active_window = this;
    }
    if (!m_root_render_box) return;

    PlatformEvent pe = pe_in;
    if (m_ui_scale != 1.0f) {
        const float inv_s = 1.0f / m_ui_scale;
        pe.position.x *= inv_s;
        pe.position.y *= inv_s;
        pe.pan.x *= inv_s;
        pe.pan.y *= inv_s;
        pe.pan_delta.x *= inv_s;
        pe.pan_delta.y *= inv_s;
    }

    if (pe.type == PlatformEventType::PointerDown ||
        pe.type == PlatformEventType::PointerMove ||
        pe.type == PlatformEventType::PointerHover ||
        pe.type == PlatformEventType::PointerUp) {
        touch::InputModeTracker::notify(pe.device_kind);
    }
    if (pe.type == PlatformEventType::PointerDown || pe.type == PlatformEventType::PointerUp ||
        pe.type == PlatformEventType::PointerHover || pe.type == PlatformEventType::PointerMove) {
        if (pe.position.x >= 0.0f && pe.position.y >= 0.0f) {
            m_last_pointer_pos = pe.position;
            m_has_last_pointer = true;
        }
    }

#if KTUI_INSPECTOR_ACTIVE
    if (pe.type == PlatformEventType::KeyDown && UiInspector::is_f12_key(pe.logical_key)) {
        if (pe.modifiers.shift) {
            if (!m_inspector.enabled) {
                UiInspector::toggle_devtools_window(this);
            }
            m_inspector.show_dirty_tiles = !m_inspector.show_dirty_tiles;
            if (!m_inspector.show_dirty_tiles) m_inspector.tile_heats.clear();
            UiInspector::sync_devtools_window(this, true);
        } else {
            UiInspector::toggle_devtools_window(this);
        }
        request_redraw();
        if (m_platform_window) m_platform_window->invalidate();
        return;
    }
    if (m_inspector.enabled && m_inspector.pick_mode) {
        if (UiInspector::handle_canvas_event(m_inspector, pe, m_root_render_box.get(), titlebar_height())) {
            UiInspector::sync_devtools_window(this, true);
            request_redraw();
            if (m_platform_window) m_platform_window->invalidate();
            return;
        }
    }
#endif

    const float tb_h = titlebar_height();
    if (!m_overlay_manager.has_modal_overlay()) {
        if (route_titlebar_event(pe, tb_h)) {
            // 点击标题栏空白处或窗口按钮（非居中标题栏控件区）时，文本编辑框立即失焦
            if (pe.type == PlatformEventType::PointerDown) {
                if (RenderBox* cur = m_focus_manager.focused_node(); cur && cur->as_text_input_client()) {
                    m_focus_manager.clear_focus();
                }
            }
            return;
        }
    }

    const Vec2 client_pos{pe.position.x - m_popup_content_pad, pe.position.y - tb_h - m_popup_content_pad};

    auto make_pointer_ev = [&](PlatformEventType t) {
        PointerEvent ev(t, client_pos, pe.button, pe.modifiers, pe.delta);
        ev.pointer = pe.pointer_id;
        ev.device = pe.device_id;
        ev.device_kind = pe.device_kind;
        ev.buttons = pe.buttons;
        ev.contact_size = pe.contact_size;
        ev.pressure = pe.pressure;
        ev.pressure_min = pe.pressure_min;
        ev.pressure_max = pe.pressure_max;
        ev.tilt = pe.tilt;
        ev.orientation = pe.orientation;
        ev.pan = pe.pan;
        ev.pan_delta = pe.pan_delta;
        ev.scale = pe.scale;
        ev.rotation = pe.rotation;
        ev.synthesized = pe.synthesized;
        ev.timestamp_ms = pe.timestamp_ms;
        return ev;
    };

    switch (pe.type) {
        case PlatformEventType::PointerAdded:
        case PlatformEventType::PointerRemoved:
        case PlatformEventType::PointerHover:
        case PlatformEventType::PointerMove: {
            if (m_touch_lp_active && pe.device_kind == PointerDeviceKind::Touch &&
                pe.pointer_id == m_touch_lp_pointer_id) {
                if (std::hypot(client_pos.x - m_touch_lp_start_pos.x,
                               client_pos.y - m_touch_lp_start_pos.y) > 12.0f) {
                    m_touch_lp_active = false;
                }
            }
            PointerEvent ev = make_pointer_ev(pe.type);
            m_event_dispatcher.dispatch_pointer_event(m_root_render_box.get(), ev);
            if (pe.device_kind == PointerDeviceKind::Touch || pe.type == PlatformEventType::PointerMove) {
                request_redraw();
                if (m_platform_window) m_platform_window->invalidate();
            }
            break;
        }
        case PlatformEventType::PointerScroll:
        case PlatformEventType::PointerPanZoomStart:
        case PlatformEventType::PointerPanZoomUpdate:
        case PlatformEventType::PointerPanZoomEnd: {
            PointerEvent ev = make_pointer_ev(pe.type);
            m_event_dispatcher.dispatch_pointer_event(m_root_render_box.get(), ev);
            request_redraw();
            if (m_platform_window) m_platform_window->invalidate();
            break;
        }
        case PlatformEventType::PointerDown: {
            // 独立 OS 浮窗外部点击自动关闭（点击宿主窗口任意位置均视为浮窗外部）
            // 左键关闭浮窗后吞掉事件防误触；右键关闭旧浮窗后继续向下派发，使表格/列表右键切行可一步弹出新菜单
            const bool dismissed_popup = dismiss_auto_os_popups();
            // 模态遮罩必须吞掉所有按键，即使 invalidate() 同步完成退场并移除了浮层。
            const bool blocked_by_modal = !dismissed_popup && m_overlay_manager.process_outside_clicks_on_down(pe.position);
            if (blocked_by_modal) {
                request_redraw();
                if (m_platform_window) m_platform_window->invalidate();
            }
            if (blocked_by_modal || (dismissed_popup && pe.button != PointerButton::Secondary)) {
                // 关闭浮窗的同时，如果点击位置不在当前聚焦的文本编辑框内，则让编辑框立即失焦
                if (RenderBox* cur = m_focus_manager.focused_node(); cur && cur->as_text_input_client()) {
                    HitTestResult blur_hit = m_event_dispatcher.perform_hit_test(
                        m_root_render_box.get(), client_pos, pe.device_kind);
                    bool hit_cur = false;
                    for (const auto& entry : blur_hit.path()) {
                        if (entry.target == cur) {
                            hit_cur = true;
                            break;
                        }
                    }
                    if (!hit_cur) {
                        m_focus_manager.clear_focus();
                    }
                }
                return;
            }

            // 按下节点焦点转移 (兼容 Overlay 与主树同一 HitTest 路径；命中不可聚焦浮层控件如选区水滴手柄时不清除现有焦点)
            bool hit_in_overlay = false;
            if (m_overlay_manager.has_active_overlay()) {
                bool ov_blocked = false;
                HitTestResult ov_res;
                const Vec2 win_pos{client_pos.x, client_pos.y + tb_h};
                m_overlay_manager.hit_test_overlays(ov_res, win_pos, pe.device_kind, ov_blocked);
                hit_in_overlay = ov_blocked && !ov_res.is_empty();
            }
            HitTestResult focus_hit_res = m_event_dispatcher.perform_hit_test(
                m_root_render_box.get(), client_pos, pe.device_kind);
            RenderBox* new_focus = nullptr;
            for (const auto& entry : focus_hit_res.path()) {
                if (entry.target && entry.target->is_focusable && !entry.target->is_focus_disabled()) {
                    new_focus = entry.target;
                    break;
                }
            }
            if (new_focus) {
                // 移动端触控在 Down 阶段尚不确定是“点击”还是“滑屏”，禁止提前抢占焦点（文本控件在 Tap/LongPress 胜出时再聚焦）；
                // 但如果当前聚焦的是文本输入控件而本次触摸不在该输入控件路径内（例如点击了 NavigationView / 列表 / 按钮），需立刻失焦并收起输入法
                if (pe.device_kind != PointerDeviceKind::Touch) {
                    m_focus_manager.request_focus(new_focus);
                } else if (RenderBox* cur = m_focus_manager.focused_node(); cur && cur->as_text_input_client() && !hit_in_overlay) {
                    bool hit_cur = false;
                    for (const auto& entry : focus_hit_res.path()) {
                        if (entry.target == cur) {
                            hit_cur = true;
                            break;
                        }
                    }
                    if (!hit_cur) {
                        m_focus_manager.clear_focus();
                    }
                }
            } else if (!hit_in_overlay) {
                m_focus_manager.clear_focus();
            }

            PointerEvent ev = make_pointer_ev(PlatformEventType::PointerDown);
            m_event_dispatcher.dispatch_pointer_event(m_root_render_box.get(), ev);
            if (pe.device_kind == PointerDeviceKind::Touch && pe.button == PointerButton::Primary) {
                if (!m_touch_lp_active && !m_event_dispatcher.has_active_gestures()) {
                    m_touch_lp_active = true;
                    m_touch_lp_fired = false;
                    m_touch_lp_pointer_id = pe.pointer_id;
                    m_touch_lp_start_pos = client_pos;
                    m_touch_lp_start_time = std::chrono::steady_clock::now();
                    m_touch_lp_overlay_count_at_down = m_overlay_manager.entries().size();
                    m_touch_lp_os_popup_count_at_down = m_os_popups.size();
                } else {
                    // 多指触控或命中自带长按手势的控件（如 TextBox/TextArea/GestureDetector）时，不抢占长按判定
                    m_touch_lp_active = false;
                }
            }
            sync_ime_state();
            request_redraw();
            if (m_platform_window) m_platform_window->invalidate();
            break;
        }
        case PlatformEventType::PointerUp:
        case PlatformEventType::PointerCancel: {
            if (pe.device_kind == PointerDeviceKind::Touch && pe.pointer_id == m_touch_lp_pointer_id) {
                const bool was_fired = m_touch_lp_fired;
                m_touch_lp_active = false;
                m_touch_lp_fired = false;
                if (was_fired && pe.type == PlatformEventType::PointerUp) {
                    // 长按已触发右键菜单并取消了原主触控，吞掉抬手避免误触或关掉菜单
                    break;
                }
            }
            PointerEvent ev = make_pointer_ev(pe.type);
            m_event_dispatcher.dispatch_pointer_event(m_root_render_box.get(), ev);
            sync_ime_state();
            request_redraw();
            if (m_platform_window) m_platform_window->invalidate();
            break;
        }
        case PlatformEventType::KeyDown:
        case PlatformEventType::KeyRepeat:
        case PlatformEventType::KeyUp: {
            RenderBox* key_root = m_overlay_manager.top_modal_content();
            if (!key_root) key_root = m_root_render_box.get();
            const KeyEventResult res = m_event_dispatcher.dispatch_platform_key_event(m_focus_manager, key_root, pe);
            if (pe.type == PlatformEventType::KeyDown && res == KeyEventResult::Ignored) {
                if (pe.logical_key == LogicalKey::escape && dismiss_auto_os_popups()) {
                    // 已关闭独立 OS 浮窗
                } else if (pe.logical_key == LogicalKey::escape && m_overlay_manager.has_active_overlay()) {
                    m_overlay_manager.dismiss_top();
                } else if (pe.logical_key == LogicalKey::tab) {
                    m_focus_manager.focus_next(key_root, pe.modifiers.shift);
                } else if (m_focus_manager.is_focus_visible() && !pe.modifiers.ctrl && !pe.modifiers.alt && !pe.modifiers.meta) {
                    if (pe.logical_key == LogicalKey::arrow_up) {
                        m_focus_manager.focus_in_direction(key_root, FocusDirection::Up);
                    } else if (pe.logical_key == LogicalKey::arrow_down) {
                        m_focus_manager.focus_in_direction(key_root, FocusDirection::Down);
                    } else if (pe.logical_key == LogicalKey::arrow_left) {
                        m_focus_manager.focus_in_direction(key_root, FocusDirection::Left);
                    } else if (pe.logical_key == LogicalKey::arrow_right) {
                        m_focus_manager.focus_in_direction(key_root, FocusDirection::Right);
                    } else if (pe.logical_key == LogicalKey::escape) {
                        m_focus_manager.clear_focus();
                    }
                } else if (pe.logical_key == LogicalKey::escape) {
                    m_focus_manager.clear_focus();
                }
            }
            sync_ime_state();
            request_redraw();
            if (m_platform_window) m_platform_window->invalidate();
            break;
        }
        case PlatformEventType::ImeComposition: {
            if (RenderBox* focused = m_focus_manager.focused_node()) {
                const InputMessage msg = InputMessage::make_text_composition(
                    pe.text, std::min(pe.ime_cursor_byte, pe.text.size()));
                if (focused->handle_input_message(msg) != InputMessageResult::Ignored) {
                    if (auto* client = focused->as_text_input_client(); client && m_platform_window) {
                        m_platform_window->set_ime_cursor_rect(offset_ime_rect(client->get_ime_cursor_rect()));
                    }
                    request_redraw();
                    if (m_platform_window) m_platform_window->invalidate();
                }
            }
            break;
        }
        case PlatformEventType::ImeCommit: {
            // TextInput 专有轨道：经强制 InputContract 派发给聚焦 ITextInputClient
            if (RenderBox* focused = m_focus_manager.focused_node()) {
                const InputMessage msg = InputMessage::make_text_commit(pe.text);
                if (focused->handle_input_message(msg) != InputMessageResult::Ignored) {
                    sync_ime_state();
                    request_redraw();
                    if (m_platform_window) m_platform_window->invalidate();
                }
            }
            break;
        }
        case PlatformEventType::ImeAction: {
            if (RenderBox* focused = m_focus_manager.focused_node()) {
                const InputMessage msg = InputMessage::make_text_action(static_cast<TextInputAction>(pe.ime_action));
                if (focused->handle_input_message(msg) != InputMessageResult::Ignored) {
                    sync_ime_state();
                    request_redraw();
                    if (m_platform_window) m_platform_window->invalidate();
                }
            }
            break;
        }
        case PlatformEventType::ImeEditingValue: {
            if (RenderBox* focused = m_focus_manager.focused_node()) {
                TextEditingValue tv;
                tv.text = pe.text;
                tv.selection = TextSelection{static_cast<int32_t>(pe.ime_selection_base),
                                             static_cast<int32_t>(pe.ime_selection_extent)};
                const InputMessage msg = InputMessage::make_editing_value(&tv);
                if (focused->handle_input_message(msg) != InputMessageResult::Ignored) {
                    sync_ime_state();
                    request_redraw();
                    if (m_platform_window) m_platform_window->invalidate();
                }
            }
            break;
        }
        case PlatformEventType::ViewInsetsChanged: {
            m_view_insets = pe.view_insets;
            if (RenderBox* focused = m_focus_manager.focused_node()) {
                const InputMessage msg = InputMessage::make_view_insets_changed(pe.view_insets);
                focused->handle_input_message(msg);
                if (m_view_insets.bottom > 0.0f) {
                    const float visible_bottom = std::max(0.0f, size().y - m_view_insets.bottom - titlebar_height());
                    for (RenderNode* p = focused->parent(); p != nullptr; p = p->parent()) {
                        if (auto* pbox = p->as_render_box()) {
                            const float overlap = std::max(0.0f, (pbox->global_offset().y + pbox->size().y) - visible_bottom);
                            if (overlap > 0.0f) {
                                pbox->scroll_child_into_view(focused, overlap);
                            }
                        }
                    }
                }
            }
            request_redraw();
            if (m_platform_window) m_platform_window->invalidate();
            break;
        }
        case PlatformEventType::SystemBackStart:
        case PlatformEventType::SystemBackProgress:
        case PlatformEventType::SystemBackCommit:
        case PlatformEventType::SystemBackCancel: {
            SystemBackPhase phase = SystemBackPhase::Cancel;
            if (pe.type == PlatformEventType::SystemBackStart) phase = SystemBackPhase::Start;
            else if (pe.type == PlatformEventType::SystemBackProgress) phase = SystemBackPhase::Progress;
            else if (pe.type == PlatformEventType::SystemBackCommit) phase = SystemBackPhase::Commit;

            const InputMessage back_msg = InputMessage::make_system_back(phase, pe.back_progress, pe.back_edge);
            bool consumed = false;

            if (m_overlay_manager.has_active_overlay()) {
                const auto snapshot = m_overlay_manager.entries();
                for (size_t i = snapshot.size(); i > 0 && !consumed; --i) {
                    const auto& entry = snapshot[i - 1];
                    if (entry.content && entry.content->handle_input_message(back_msg) != InputMessageResult::Ignored) {
                        consumed = true;
                        break;
                    }
                    if (phase == SystemBackPhase::Commit && entry.dismiss_on_outside_click) {
                        m_overlay_manager.hide(entry.id);
                        consumed = true;
                        break;
                    }
                    if (entry.is_modal) break;
                }
            }

            if (!consumed) {
                RenderBox* cur = m_focus_manager.focused_node() ? m_focus_manager.focused_node() : m_root_render_box.get();
                while (cur) {
                    if (cur->handle_input_message(back_msg) != InputMessageResult::Ignored) {
                        consumed = true;
                        break;
                    }
                    cur = cur->parent() ? cur->parent()->as_render_box() : nullptr;
                }
            }
            if (!consumed && m_on_system_back) {
                consumed = m_on_system_back(phase, pe.back_progress);
            }
            if (consumed) {
                sync_ime_state();
                request_redraw();
                if (m_platform_window) m_platform_window->invalidate();
            }
            break;
        }
        case PlatformEventType::FileDragEnter:
        case PlatformEventType::FileDragOver:
        case PlatformEventType::FileDragLeave: {
            if (m_root_render_box) {
                DragEventType dt = DragEventType::DragOver;
                if (pe.type == PlatformEventType::FileDragEnter) dt = DragEventType::DragEnter;
                else if (pe.type == PlatformEventType::FileDragLeave) dt = DragEventType::DragLeave;
                DragPayload payload;
                payload.mime_type = "text/uri-list";
                payload.files = pe.dropped_files;
                DragEvent dev(dt, client_pos, std::move(payload), pe.modifiers);
                HitTestResult hit = m_event_dispatcher.perform_hit_test(m_root_render_box.get(), client_pos, PointerDeviceKind::Mouse);
                for (const auto& entry : hit.path()) {
                    if (!entry.target) continue;
                    dev.local_position = entry.local_position;
                    InputMessage dmsg = InputMessage::make_drag_drop(&dev);
                    if (entry.target->handle_input_message(dmsg) != InputMessageResult::Ignored || dev.accepted) {
                        break;
                    }
                }
                request_redraw();
            }
            break;
        }
        case PlatformEventType::FileDrop: {
            if (!pe.dropped_files.empty()) {
                m_event_dispatcher.dispatch_file_drop(m_root_render_box.get(), client_pos,
                                                      pe.dropped_files, pe.modifiers);
                for (auto& cb : m_file_drop_callbacks) {
                    if (cb) cb(pe.dropped_files, client_pos);
                }
                request_redraw();
                if (m_platform_window) m_platform_window->invalidate();
            }
            break;
        }
        case PlatformEventType::WindowFocusLost: {
            RenderBox* key_root = m_overlay_manager.top_modal_content();
            if (!key_root) key_root = m_root_render_box.get();
            m_event_dispatcher.on_window_focus_lost(m_focus_manager, key_root, pe.timestamp_ms);
            request_redraw();
            if (m_platform_window) m_platform_window->invalidate();
            break;
        }
        default:
            break;
    }
}

void Window::init_internal_hooks() {
    if (!m_platform_window) return;

    m_titlebar.on_minimize = [this]() { minimize(); };
    m_titlebar.on_maximize_toggle = [this]() {
        if (is_maximized()) restore();
        else maximize();
        request_redraw();
    };
    m_titlebar.on_close = [this]() { request_close(CloseRequest::Event); };
    m_titlebar.on_pin_toggle = [this]() {
        set_always_on_top(!is_always_on_top());
        request_redraw();
    };

    m_platform_window->set_titlebar_hit_test_callback([this](PointF local_pos) -> TitlebarHitTest {
        if (m_ui_scale != 1.0f) {
            const float inv_s = 1.0f / m_ui_scale;
            local_pos.x *= inv_s;
            local_pos.y *= inv_s;
        }
        if (has_custom_titlebar()) {
            if (m_extends_content_into_titlebar) {
                const TitlebarHitTest ht = m_titlebar.hit_test(local_pos, size(), is_resizable(), is_maximized());
                if (ht == TitlebarHitTest::CloseBtn ||
                    ht == TitlebarHitTest::MaximizeBtn ||
                    ht == TitlebarHitTest::MinimizeBtn ||
                    static_cast<int>(ht) >= static_cast<int>(TitlebarHitTest::BorderLeft)) {
                    return ht;
                }
                if (m_custom_hit_test) {
                    return m_custom_hit_test(local_pos);
                }
                return TitlebarHitTest::Client;
            }
            if (is_on_titlebar_center(local_pos)) return TitlebarHitTest::Client;
            return m_titlebar.hit_test(local_pos, size(), is_resizable(), is_maximized());
        }
        if (m_custom_hit_test) {
            TitlebarHitTest custom_ht = m_custom_hit_test(local_pos);
            if (custom_ht != TitlebarHitTest::Client) return custom_ht;
        }
        // 无系统标题栏且关闭框架默认大标题栏的浮动工具窗，仍保留 5px 边缘 8 向缩放命中测试
#if !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
        if (!is_decorated() && is_resizable() && !is_maximized()) {
            const Vec2 sz = size();
            constexpr float kEdge = 5.0f;
            const bool l = local_pos.x < kEdge;
            const bool r = local_pos.x >= sz.x - kEdge;
            const bool t = local_pos.y < kEdge;
            const bool b = local_pos.y >= sz.y - kEdge;
            if (t && l) return TitlebarHitTest::BorderTopLeft;
            if (t && r) return TitlebarHitTest::BorderTopRight;
            if (b && l) return TitlebarHitTest::BorderBottomLeft;
            if (b && r) return TitlebarHitTest::BorderBottomRight;
            if (l) return TitlebarHitTest::BorderLeft;
            if (r) return TitlebarHitTest::BorderRight;
            if (t) return TitlebarHitTest::BorderTop;
            if (b) return TitlebarHitTest::BorderBottom;
        }
#endif
        return TitlebarHitTest::Client;
    });

    m_platform_window->on_paint_requested([this]() {
        render_frame(true);
    });

    m_platform_window->on_resized([this](Vec2) {
        request_redraw();
        const Vec2 scaled_sz = size();
        for (auto& cb : m_resize_callbacks) {
            if (cb) cb(scaled_sz);
        }
    });

    m_platform_window->on_moved([this](Vec2) {
        dismiss_auto_os_popups();
        if (m_backdrop != WindowBackdrop::None && !m_native_backdrop_active) {
            request_redraw();
        }
    });

    m_platform_window->on_close_requested([this]() { return request_close(CloseRequest::Native); });

    m_platform_window->on_dpi_changed([this](float dpi) {
        request_redraw();
        for (auto& cb : m_dpi_callbacks) {
            if (cb) cb(dpi);
        }
    });

    m_platform_window->on_focus_changed([this](bool focused) {
        DeferredUnmountQueue::DispatchScope unmount_guard;
        m_window_focused = focused;
        if (!focused) unbind_ime();
        else sync_ime_state();
        if (focused && !m_is_popup && !m_pending_close) {
            s_active_window = this;
        }
        m_transition_ctrl.reset_clock();
        if (!focused) {
            m_touch_lp_active = false;
            m_touch_lp_fired = false;
            dismiss_auto_os_popups();
            m_titlebar.handle_pointer_leave();
            RenderBox* key_root = m_overlay_manager.top_modal_content();
            if (!key_root) key_root = m_root_render_box.get();
            m_event_dispatcher.on_window_focus_lost(m_focus_manager, key_root);
        }
        request_redraw();
        if (m_platform_window) m_platform_window->invalidate();
        for (auto& cb : m_focus_callbacks) {
            if (cb) cb(focused);
        }
    });
}

void Window::tick_touch_long_press(std::chrono::steady_clock::time_point now) {
    if (!m_touch_lp_active || m_touch_lp_fired || m_is_closed || !m_root_render_box) return;
    constexpr auto kTouchLongPressThreshold = std::chrono::milliseconds(500);
    if (now - m_touch_lp_start_time < kTouchLongPressThreshold) return;

    m_touch_lp_fired = true;
    // 若控件自带的长按手势（如 TextBox/TextArea）已在同一时刻弹出了菜单或浮层，则不重复派发右键
    if (m_overlay_manager.entries().size() > m_touch_lp_overlay_count_at_down ||
        m_os_popups.size() > m_touch_lp_os_popup_count_at_down) {
        return;
    }

    // 1. 取消原主触控按压，防止抬手或按钮按压误触发
    PointerEvent cancel_ev{};
    cancel_ev.kind_tag = PointerEventKind::Cancel;
    cancel_ev.pointer = m_touch_lp_pointer_id;
    cancel_ev.device_kind = PointerDeviceKind::Touch;
    cancel_ev.position = m_touch_lp_start_pos;
    cancel_ev.local_position = m_touch_lp_start_pos;
    cancel_ev.button = PointerButton::Primary;
    cancel_ev.buttons = PointerButtons::kNone;
    m_event_dispatcher.dispatch_pointer_event(m_root_render_box.get(), cancel_ev);

    // 2. 在触控长按位置统一派发合成右键 Down + Up（覆盖所有 ContextMenuArea 及自定义右键控件）
    PointerEvent rdown{};
    rdown.kind_tag = PointerEventKind::Down;
    rdown.pointer = m_touch_lp_pointer_id + 10000;
    rdown.device_kind = PointerDeviceKind::Touch;
    rdown.position = m_touch_lp_start_pos;
    rdown.local_position = m_touch_lp_start_pos;
    rdown.button = PointerButton::Secondary;
    rdown.buttons = PointerButtons::kSecondary;
    m_event_dispatcher.dispatch_pointer_event(m_root_render_box.get(), rdown);

    PointerEvent rup = rdown;
    rup.kind_tag = PointerEventKind::Up;
    rup.buttons = PointerButtons::kNone;
    m_event_dispatcher.dispatch_pointer_event(m_root_render_box.get(), rup);

    sync_ime_state();
    request_redraw();
    if (m_platform_window) m_platform_window->invalidate();
}

} // namespace ktui
