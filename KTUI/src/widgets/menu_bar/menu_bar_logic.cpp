#include <ktui/widgets/menu_bar/menu_bar_logic.hpp>
#include <ktui/app/window.hpp>

namespace ktui {

InputMessageResult RenderMenuBar::handle_input_message(const InputMessage& msg) {
    switch (msg.kind) {
        case InputMessageKind::Pointer:    return route_pointer_input(msg);
        case InputMessageKind::Keyboard:   return route_keyboard_input(msg);
        case InputMessageKind::TextInput:  return route_text_input(msg);
        case InputMessageKind::Focus:      return route_focus_input(msg);
        case InputMessageKind::Semantics:  return route_semantics_input(msg);
        case InputMessageKind::SystemBack:
            if (msg.back_phase == SystemBackPhase::Commit && m_open_index >= 0) {
                close_active_menu();
                return InputMessageResult::Handled;
            }
            return route_system_back_input(msg);
        case InputMessageKind::DragDrop:   return route_drag_drop_input(msg);
    }
    return InputMessageResult::Ignored;
}

void RenderMenuBar::perform_layout() {
    if (!m_style) {
        m_style = StyleRegistry::create<IMenuBarStyle, FluentMenuBarStyle>();
    }
    auto res = m_style->layout(m_items, m_constraints);
    m_item_rects = std::move(res.item_rects);
    set_size(res.size);
}

void RenderMenuBar::paint(PaintContext& ctx) {
    // 预测锥停留超时检测：鼠标停在三角形内满 300ms 后自动切换至待切换顶层项
    if (m_aim_active && m_pending_open_idx >= 0 && m_open_index >= 0) {
        auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - m_aim_last_move).count();
        if (elapsed_ms >= kAimDwellMs) {
            int target = m_pending_open_idx;
            clear_aim_cone();
            m_hovered_index = target;
            open_menu_at(target);
        } else {
            mark_needs_paint();
        }
    }

    if (!m_style) {
        m_style = StyleRegistry::create<IMenuBarStyle, FluentMenuBarStyle>();
    }
    MenuBarInteractiveState state{
        .hovered_index = m_hovered_index,
        .open_index = m_open_index
    };
    m_style->paint(ctx, size(), m_items, m_item_rects, state, ThemeContext::current(), *this);
}

bool RenderMenuBar::is_in_dropdown_aim_cone(PointF cur_pos) const noexcept {
    if (m_open_index < 0 || m_popup_client_rect.width() <= 0.0f || m_popup_client_rect.height() <= 0.0f) {
        return false;
    }
    float bar_cy = global_offset().y +
        ((m_open_index >= 0 && m_open_index < static_cast<int>(m_item_rects.size()))
             ? (m_item_rects[static_cast<size_t>(m_open_index)].min_y +
                m_item_rects[static_cast<size_t>(m_open_index)].height() * 0.5f)
             : (bar_height() * 0.5f));
    float pop_cy = m_popup_client_rect.min_y + m_popup_client_rect.height() * 0.5f;
    float near_y = (pop_cy >= bar_cy) ? m_popup_client_rect.min_y : m_popup_client_rect.max_y;
    PointF b{m_popup_client_rect.min_x, near_y};
    PointF c{m_popup_client_rect.max_x, near_y};
    return RenderMenuFlyout::point_in_triangle(cur_pos, m_aim_apex, b, c);
}

void RenderMenuBar::close_active_menu() {
    clear_aim_cone();
    m_popup_client_rect = Rect{};
    if (m_overlay_id != 0) {
        uint64_t id = m_overlay_id;
        m_overlay_id = 0;
        m_open_index = -1;
        if (Window* win = m_overlay_host.get()) {
            win->hide_overlay(id);
        }
        mark_needs_paint();
    }
}

void RenderMenuBar::open_menu_at(int idx) {
    if (idx < 0 || idx >= static_cast<int>(m_items.size())) return;
    const auto& item = m_items[static_cast<size_t>(idx)];
    if (item.disabled()) return;

    std::vector<MenuFlyoutItem> resolved = item.items_builder() ? item.items_builder()() : item.items();
    if (resolved.empty()) return;

    Window* win = Window::for_node(this);
    if (!win) return;

    clear_aim_cone();

    if (m_overlay_id != 0) {
        uint64_t old_id = m_overlay_id;
        m_overlay_id = 0;
        m_switching = true;
        if (auto* old = m_overlay_host.get()) old->hide_overlay(old_id);
        m_switching = false;
    }

    if (idx < 0 || static_cast<size_t>(idx) >= m_item_rects.size() || static_cast<size_t>(idx) >= m_items.size()) {
        return;
    }
    Vec2 bar_pos = global_offset();
    const Rect& r = m_item_rects[static_cast<size_t>(idx)];
    Vec2 anchor{bar_pos.x + r.min_x, bar_pos.y + win->window_origin_y_for_node(this) + r.max_y + 4.0f};

    m_open_index = idx;
    if (m_style) m_style->on_active_changed(*this);

    const MountedBoxRef<RenderMenuBar> self(this);
    m_overlay_host = win->ref();
    m_overlay_id = MenuFlyout::show_at(
        std::move(resolved),
        anchor,
        [self, idx]() {
            auto* bar = self.get();
            if (!bar || bar->m_switching) return;
            if (bar->m_open_index == idx) {
                bar->clear_aim_cone();
                bar->m_popup_client_rect = Rect{};
                bar->m_overlay_id = 0;
                bar->m_open_index = -1;
                bar->m_last_dismiss = std::chrono::steady_clock::now();
                bar->m_last_dismiss_idx = idx;
                bar->mark_needs_paint();
            }
        },
        [self]() {
            if (auto* bar = self.get()) bar->clear_aim_cone();
        },
        &m_popup_client_rect,
        PopupPresentationMode::Auto,
        win);
    mark_needs_paint();
}

void RenderMenuBar::setup_behavior() {
    auto activate_item = [this](int idx) {
        if (idx < 0) return;
        clear_aim_cone();
        auto now = std::chrono::steady_clock::now();
        if (m_last_dismiss_idx == idx && m_last_dismiss.time_since_epoch().count() != 0 &&
            std::chrono::duration<float>(now - m_last_dismiss).count() < 0.08f) {
            m_last_dismiss_idx = -1;
            return;
        }
        if (m_open_index == idx) {
            close_active_menu();
        } else {
            open_menu_at(idx);
        }
    };

    m_tap.allow_pointer_predicate = [this](const PointerEvent& e) {
        return e.button == PointerButton::Primary && hit_item(e.local_position) >= 0;
    };
    m_tap.on_tap_down = [this, activate_item](const PointerEvent& e) {
        m_arena_tap_active = true;
        if (!e.is_touch()) {
            activate_item(hit_item(e.local_position));
        }
    };
    m_tap.on_tap = [this, activate_item](const PointerEvent& e) {
        m_arena_tap_active = false;
        if (e.is_touch()) {
            m_hovered_index = -1;
            activate_item(hit_item(e.local_position));
        }
    };
    m_tap.on_tap_cancel = [this]() {
        m_arena_tap_active = false;
    };
    add_recognizer(&m_tap);

    on_pointer_hover = [this](PointerEvent& e) {
        int idx = hit_item(e.local_position);
        const PointF cur_pos = e.position;
        const bool is_mouse = (e.device_kind != PointerDeviceKind::Touch);

        if (is_mouse && m_open_index >= 0 && m_overlay_id != 0 && idx >= 0 && idx != m_open_index &&
            !m_items[static_cast<size_t>(idx)].disabled()) {
            if (!m_aim_active && m_has_prev_mouse) {
                m_aim_apex = m_prev_mouse_pos;
                if (is_in_dropdown_aim_cone(cur_pos)) {
                    m_aim_active = true;
                    m_pending_open_idx = idx;
                    m_aim_last_move = std::chrono::steady_clock::now();
                    m_prev_mouse_pos = cur_pos;
                    m_has_prev_mouse = true;
                    mark_needs_paint();
                    return;
                }
            } else if (m_aim_active) {
                if (is_in_dropdown_aim_cone(cur_pos)) {
                    m_pending_open_idx = idx;
                    m_aim_last_move = std::chrono::steady_clock::now();
                    m_prev_mouse_pos = cur_pos;
                    m_has_prev_mouse = true;
                    mark_needs_paint();
                    return;
                }
                clear_aim_cone();
            }
        } else {
            clear_aim_cone();
        }

        m_prev_mouse_pos = cur_pos;
        m_has_prev_mouse = true;

        if (idx != m_hovered_index && is_mouse) {
            m_hovered_index = idx;
            cursor_shape = (idx >= 0 && !m_items[static_cast<size_t>(idx)].disabled())
                ? CursorShape::PointingHand : CursorShape::Defer;
            if (m_open_index >= 0 && idx >= 0 && idx != m_open_index && !m_items[static_cast<size_t>(idx)].disabled()) {
                open_menu_at(idx);
            } else {
                mark_needs_paint();
            }
        }
    };
    on_pointer_exit = [this](PointerEvent&) {
        clear_aim_cone();
        m_has_prev_mouse = false;
        if (m_hovered_index != -1) {
            m_hovered_index = -1;
            cursor_shape = CursorShape::Arrow;
            mark_needs_paint();
        }
    };
    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        clear_aim_cone();
        m_has_prev_mouse = false;
        if (m_hovered_index != -1) {
            m_hovered_index = -1;
            cursor_shape = CursorShape::Arrow;
            mark_needs_paint();
        }
    };
    on_pointer_down = [this](PointerEvent& e) {
        if (m_arena_tap_active) return;
        if (e.button != PointerButton::Primary) return;
        int idx = hit_item(e.local_position);
        if (idx < 0) return;
        clear_aim_cone();

        auto now = std::chrono::steady_clock::now();
        if (m_last_dismiss_idx == idx && m_last_dismiss.time_since_epoch().count() != 0 &&
            std::chrono::duration<float>(now - m_last_dismiss).count() < 0.08f) {
            m_last_dismiss_idx = -1;
            return;
        }
        if (m_open_index == idx) {
            close_active_menu();
        } else {
            open_menu_at(idx);
        }
    };
}

} // namespace ktui
