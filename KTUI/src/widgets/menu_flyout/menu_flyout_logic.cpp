#include <ktui/widgets/menu_flyout/menu_flyout_logic.hpp>
#include <ktui/app/window.hpp>

namespace ktui {

InputMessageResult RenderMenuFlyout::handle_input_message(const InputMessage& msg) {
    switch (msg.kind) {
        case InputMessageKind::Pointer:    return route_pointer_input(msg);
        case InputMessageKind::Keyboard:   return route_keyboard_input(msg);
        case InputMessageKind::TextInput:  return route_text_input(msg);
        case InputMessageKind::Focus:      return route_focus_input(msg);
        case InputMessageKind::Semantics:  return route_semantics_input(msg);
        case InputMessageKind::SystemBack:
            if (msg.back_phase == SystemBackPhase::Commit) {
                if (m_on_close) m_on_close();
                return InputMessageResult::Handled;
            }
            return route_system_back_input(msg);
        case InputMessageKind::DragDrop:   return route_drag_drop_input(msg);
    }
    return InputMessageResult::Ignored;
}

Vec2 RenderMenuFlyout::compute_ideal_size() {
    if (!m_style) {
        m_style = StyleRegistry::create<IMenuFlyoutStyle, FluentMenuFlyoutStyle>();
    }
    return m_style->measure_ideal_size(m_items, m_has_leading_col, m_custom_boxes, m_trailing_boxes);
}

void RenderMenuFlyout::perform_layout() {
    if (!m_style) {
        m_style = StyleRegistry::create<IMenuFlyoutStyle, FluentMenuFlyoutStyle>();
    }
    auto res = m_style->layout(m_items, m_has_leading_col, m_custom_boxes, m_trailing_boxes);
    m_row_rects = std::move(res.row_rects);
    set_size(res.size);
    if (m_on_size_changed &&
        (std::abs(res.size.x - m_last_reported_size.x) > 0.5f ||
         std::abs(res.size.y - m_last_reported_size.y) > 0.5f)) {
        const bool had_prev = (m_last_reported_size.x > 0.0f && m_last_reported_size.y > 0.0f);
        m_last_reported_size = res.size;
        if (had_prev) {
            m_on_size_changed(res.size);
        }
    } else if (m_last_reported_size.x <= 0.0f && m_last_reported_size.y <= 0.0f) {
        m_last_reported_size = res.size;
    }
}

bool RenderMenuFlyout::hit_test(HitTestResult& result, PointF local_position) {
    if (!bounds().contains(local_position)) return false;
    for (size_t i = 0; i < m_custom_boxes.size(); ++i) {
        if (m_custom_boxes[i]) {
            PointF cp = local_position - m_custom_boxes[i]->offset();
            if (m_custom_boxes[i]->hit_test(result, cp)) {
                result.add(this, local_position);
                return true;
            }
        }
        if (m_trailing_boxes[i]) {
            PointF cp = local_position - m_trailing_boxes[i]->offset();
            if (m_trailing_boxes[i]->hit_test(result, cp)) {
                result.add(this, local_position);
                return true;
            }
        }
    }
    result.add(this, local_position);
    return true;
}

bool RenderMenuFlyout::hit_test_touch(HitTestResult& result, PointF local_position) {
    if (!bounds().contains(local_position)) return false;
    for (size_t i = 0; i < m_custom_boxes.size(); ++i) {
        if (m_custom_boxes[i]) {
            PointF cp = local_position - m_custom_boxes[i]->offset();
            if (m_custom_boxes[i]->hit_test_touch(result, cp)) {
                result.add(this, local_position);
                return true;
            }
        }
        if (m_trailing_boxes[i]) {
            PointF cp = local_position - m_trailing_boxes[i]->offset();
            if (m_trailing_boxes[i]->hit_test_touch(result, cp)) {
                result.add(this, local_position);
                return true;
            }
        }
    }
    result.add(this, local_position);
    return true;
}

void RenderMenuFlyout::paint(PaintContext& ctx) {
    // 预测锥停留超时检测：鼠标停在三角形内满 300ms 后自动切换至待切换菜单项
    if (m_aim_active && m_pending_hover_idx >= 0 && m_open_sub_index >= 0) {
        auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - m_aim_last_move).count();
        if (elapsed_ms >= kAimDwellMs) {
            int target = m_pending_hover_idx;
            clear_aim_cone();
            apply_hover_target(target);
        } else {
            mark_needs_paint();
        }
    }

    if (!m_style) {
        m_style = StyleRegistry::create<IMenuFlyoutStyle, FluentMenuFlyoutStyle>();
    }
    MenuFlyoutInteractiveState state{
        .hovered_index = m_hovered_index,
        .pressed_index = m_pressed_index,
        .open_sub_index = m_open_sub_index
    };
    m_style->paint(ctx, size(), m_items, m_has_leading_col, m_row_rects,
                   m_custom_boxes, m_trailing_boxes, state, ThemeContext::current(), *this);
}

bool RenderMenuFlyout::point_in_triangle(PointF p, PointF a, PointF b, PointF c) noexcept {
    auto cross = [](PointF o, PointF u, PointF v) noexcept -> float {
        return (u.x - o.x) * (v.y - o.y) - (u.y - o.y) * (v.x - o.x);
    };
    if (std::abs(cross(a, b, c)) < 1.0f) return false;
    float d1 = cross(p, a, b);
    float d2 = cross(p, b, c);
    float d3 = cross(p, c, a);
    bool has_neg = (d1 < 0.0f) || (d2 < 0.0f) || (d3 < 0.0f);
    bool has_pos = (d1 > 0.0f) || (d2 > 0.0f) || (d3 > 0.0f);
    return !(has_neg && has_pos);
}

bool RenderMenuFlyout::is_in_submenu_aim_cone(PointF cur_pos) const noexcept {
    if (m_open_sub_index < 0 || m_sub_client_rect.width() <= 0.0f || m_sub_client_rect.height() <= 0.0f) {
        return false;
    }
    float my_center_x = global_offset().x + size().x * 0.5f;
    float sub_center_x = m_sub_client_rect.min_x + m_sub_client_rect.width() * 0.5f;
    float near_x = (sub_center_x >= my_center_x) ? m_sub_client_rect.min_x : m_sub_client_rect.max_x;
    PointF b{near_x, m_sub_client_rect.min_y};
    PointF c{near_x, m_sub_client_rect.max_y};
    return point_in_triangle(cur_pos, m_aim_apex, b, c);
}

int RenderMenuFlyout::hit_index(float ly) const noexcept {
    for (int i = 0; i < static_cast<int>(m_row_rects.size()); ++i) {
        const size_t ui = static_cast<size_t>(i);
        const Rect& rr = m_row_rects[ui];
        if (ly >= rr.min_y && ly < rr.max_y) {
            if (m_items[ui].is_separator() || m_custom_boxes[ui]) return -1;
            return i;
        }
    }
    return -1;
}

void RenderMenuFlyout::close_submenu() {
    clear_aim_cone();
    m_sub_client_rect = Rect{};
    if (m_sub_overlay_id != 0) {
        uint64_t sid = m_sub_overlay_id;
        Window* host_win = m_sub_overlay_win;
        m_sub_overlay_id = 0;
        m_sub_overlay_win = nullptr;
        m_open_sub_index = -1;
        if (host_win && Window::is_live_window(host_win) && !host_win->is_closed()) {
            host_win->hide_overlay(sid);
        } else if (Window* win = Window::active_window()) {
            win->hide_overlay(sid);
        }
    }
}

void RenderMenuFlyout::open_submenu_for(int idx) {
    if (idx == m_open_sub_index) return;
    close_submenu();
    if (idx < 0 || idx >= static_cast<int>(m_items.size())) return;
    const auto& it = m_items[static_cast<size_t>(idx)];
    if (it.disabled() || it.sub_items().empty()) return;

    Window* win = Window::active_window();
    if (!win) return;

    auto sub_id = std::make_shared<uint64_t>(0);
    auto close_all = m_on_close_all ? m_on_close_all : m_on_close;
    auto alive = m_alive;
    auto notify_parent = [this, alive]() {
        if (!*alive) return;
        clear_aim_cone();
        if (m_on_pointer_activity) m_on_pointer_activity();
    };
    auto sub = make_render_node<RenderMenuFlyout>(
        it.sub_items(),
        [win, sub_id]() {
            if (*sub_id != 0) {
                uint64_t id = *sub_id;
                *sub_id = 0;
                if (win && Window::is_live_window(win) && !win->is_closed()) {
                    win->hide_overlay(id);
                } else if (Window* w = Window::active_window()) {
                    w->hide_overlay(id);
                }
            }
        },
        close_all,
        std::move(notify_parent));

    sub->set_popup_mode(m_popup_mode);

    Vec2 sub_sz = sub->compute_ideal_size();
    const bool use_os = win->should_use_os_popup(m_popup_mode);
    // Both the overlay offset and a native popup's host position are in window coordinates.
    Vec2 my_pos;
    if (!win->find_os_popup_host_offset(this, my_pos)) my_pos = global_offset();
    const float inset = MenuFlyoutMetrics::px(4.0f);
    const float row_y = (static_cast<size_t>(idx) < m_row_rects.size()) ? m_row_rects[static_cast<size_t>(idx)].min_y : inset;

    float gx = my_pos.x + size().x - 4.0f;
    float gy = my_pos.y + row_y - inset;
    if (use_os) {
        const Rect bounds = win->monitor_work_area_in_window_coords_at(my_pos);
        if (gx + sub_sz.x > bounds.max_x - 4.0f) {
            gx = std::max(bounds.min_x + 4.0f, my_pos.x - sub_sz.x + 4.0f);
        }
        if (gy + sub_sz.y > bounds.max_y - 4.0f) {
            gy = std::max(bounds.min_y + 4.0f, bounds.max_y - sub_sz.y - 4.0f);
        }
    } else {
        Vec2 win_sz = win->size();
        if (gx + sub_sz.x > win_sz.x - 6.0f) {
            gx = std::max(6.0f, my_pos.x - sub_sz.x + 4.0f);
        }
        if (gy + sub_sz.y > win_sz.y - 6.0f) {
            gy = std::max(win->titlebar_height() + 6.0f, win_sz.y - sub_sz.y - 6.0f);
        }
    }

    OverlayEntry entry;
    entry.content = sub;
    entry.global_pos = Vec2{std::round(gx), std::round(gy)};
    entry.size = sub_sz;
    entry.dismiss_on_outside_click = false;
    entry.is_modal = false;
    entry.allow_os_popup = true;
    entry.presentation_mode = m_popup_mode;

    m_sub_client_rect = Rect::from_xywh(std::round(gx), std::round(gy) - win->titlebar_height(), sub_sz.x, sub_sz.y);
    m_sub_overlay_win = win;
    m_sub_overlay_id = win->show_overlay(std::move(entry));
    *sub_id = m_sub_overlay_id;
    if (m_sub_overlay_id == 0) {
        m_sub_overlay_win = nullptr;
        m_open_sub_index = -1;
    } else {
        m_open_sub_index = idx;
        const float anchor_gx = std::round(gx);
        const float anchor_gy = std::round(gy);
        auto cur_pos_state = std::make_shared<Vec2>(Vec2{anchor_gx, anchor_gy});
        sub->set_on_size_changed([this, alive, win, sub_id, anchor_gx, anchor_gy, cur_pos_state, use_os, my_pos](Vec2 new_sz) {
            if (*sub_id == 0 || !win || !Window::is_live_window(win) || win->is_closed()) return;
            float nx = anchor_gx;
            float ny = anchor_gy;
            if (use_os) {
                const Rect bounds = win->monitor_work_area_in_window_coords_at(my_pos);
                if (nx + new_sz.x > bounds.max_x - 4.0f) {
                    nx = std::max(bounds.min_x + 4.0f, bounds.max_x - new_sz.x - 4.0f);
                }
                if (ny + new_sz.y > bounds.max_y - 4.0f) {
                    ny = std::max(bounds.min_y + 4.0f, bounds.max_y - new_sz.y - 4.0f);
                }
            } else {
                Vec2 win_sz = win->size();
                if (nx + new_sz.x > win_sz.x - 6.0f) {
                    nx = std::max(6.0f, win_sz.x - new_sz.x - 6.0f);
                }
                if (ny + new_sz.y > win_sz.y - 6.0f) {
                    ny = std::max(win->titlebar_height() + 6.0f, win_sz.y - new_sz.y - 6.0f);
                }
            }
            nx = std::round(nx);
            ny = std::round(ny);
            if (std::abs(nx - cur_pos_state->x) > 0.5f || std::abs(ny - cur_pos_state->y) > 0.5f) {
                *cur_pos_state = Vec2{nx, ny};
                win->set_overlay_position(*sub_id, Vec2{nx, ny});
            }
            win->set_overlay_size(*sub_id, new_sz);
            if (*alive && m_sub_overlay_id == *sub_id) {
                m_sub_client_rect = Rect::from_xywh(nx, ny - win->titlebar_height(), new_sz.x, new_sz.y);
            }
        });
    }
    mark_needs_paint();
}

void RenderMenuFlyout::setup_behavior() {
    auto activate_row = [this](int idx) {
        if (idx < 0 || idx >= static_cast<int>(m_items.size()) || m_items[static_cast<size_t>(idx)].disabled()) {
            mark_needs_paint();
            return;
        }
        auto& item = m_items[static_cast<size_t>(idx)];
        if (!item.sub_items().empty()) {
            open_submenu_for(idx);
            return;
        }
        auto apply_radio_group = [&](int target_idx) {
            // 在相邻分割线之间对同组 radio 项执行互斥选中
            int start = target_idx;
            while (start > 0 && !m_items[static_cast<size_t>(start - 1)].is_separator()) --start;
            int end = target_idx;
            while (end + 1 < static_cast<int>(m_items.size()) && !m_items[static_cast<size_t>(end + 1)].is_separator()) ++end;
            for (int i = start; i <= end; ++i) {
                auto& sibling = m_items[static_cast<size_t>(i)];
                if (sibling.is_radio()) {
                    sibling.checked(i == target_idx);
                }
            }
        };
        if (item.keep_open_on_click()) {
            if (item.is_radio()) {
                apply_radio_group(idx);
            } else if (item.is_checkable()) {
                item.checked(!item.checked());
            }
            const bool cur_checked = item.checked();
            auto tcb = item.on_toggle();
            auto ccb = item.on_click();
            mark_needs_paint();
            if (tcb) tcb(cur_checked);
            if (ccb) ccb();
            if (m_items_sync) m_items_sync(m_items);
            mark_needs_paint();
            return;
        }
        auto cb = item.on_click();
        auto tcb = item.on_toggle();
        bool next_chk = item.checked();
        if (item.is_radio()) {
            apply_radio_group(idx);
            next_chk = true;
        } else if (item.is_checkable()) {
            next_chk = !item.checked();
        }
        auto close_cb = m_on_close_all ? m_on_close_all : m_on_close;
        if (close_cb) close_cb();
        if (tcb) tcb(next_chk);
        if (cb) cb();
    };

    m_tap.allow_pointer_predicate = [this](const PointerEvent& e) {
        if (e.button != PointerButton::Primary) return false;
        int idx = hit_index(e.local_position.y);
        return idx >= 0 && !m_items[static_cast<size_t>(idx)].disabled();
    };
    m_tap.on_tap_down = [this](const PointerEvent& e) {
        m_arena_tap_active = true;
        if (m_on_pointer_activity) m_on_pointer_activity();
        m_pressed_index = hit_index(e.local_position.y);
        mark_needs_paint();
    };
    m_tap.on_tap = [this, activate_row](const PointerEvent& e) {
        m_arena_tap_active = false;
        int pressed = m_pressed_index;
        m_pressed_index = -1;
        if (e.is_touch()) m_hovered_index = -1;
        int idx = hit_index(e.local_position.y);
        if (idx >= 0 && idx == pressed) {
            activate_row(idx);
        } else {
            mark_needs_paint();
        }
    };
    m_tap.on_tap_cancel = [this]() {
        m_arena_tap_active = false;
        if (m_pressed_index != -1) {
            m_pressed_index = -1;
            mark_needs_paint();
        }
    };
    add_recognizer(&m_tap);

    on_pointer_enter = [this](PointerEvent&) {
        if (m_on_pointer_activity) m_on_pointer_activity();
    };
    on_pointer_hover = [this](PointerEvent& e) {
        if (m_on_pointer_activity) m_on_pointer_activity();
        int idx = hit_index(e.local_position.y);
        const PointF cur_pos = e.position;
        const bool is_mouse = (e.device_kind != PointerDeviceKind::Touch);

        if (is_mouse && m_open_sub_index >= 0 && m_sub_overlay_id != 0 && idx >= 0 && idx != m_open_sub_index) {
            if (!m_aim_active && m_has_prev_mouse) {
                m_aim_apex = m_prev_mouse_pos;
                if (is_in_submenu_aim_cone(cur_pos)) {
                    m_aim_active = true;
                    m_pending_hover_idx = idx;
                    m_aim_last_move = std::chrono::steady_clock::now();
                    m_prev_mouse_pos = cur_pos;
                    m_has_prev_mouse = true;
                    mark_needs_paint();
                    e.stop_propagation();
                    return;
                }
            } else if (m_aim_active) {
                if (is_in_submenu_aim_cone(cur_pos)) {
                    m_pending_hover_idx = idx;
                    m_aim_last_move = std::chrono::steady_clock::now();
                    m_prev_mouse_pos = cur_pos;
                    m_has_prev_mouse = true;
                    mark_needs_paint();
                    e.stop_propagation();
                    return;
                }
                clear_aim_cone();
            }
        } else {
            clear_aim_cone();
        }

        m_prev_mouse_pos = cur_pos;
        m_has_prev_mouse = true;

        if (is_mouse && idx != m_hovered_index) {
            apply_hover_target(idx);
        }
        e.stop_propagation();
    };
    on_pointer_exit = [this](PointerEvent&) {
        clear_aim_cone();
        m_has_prev_mouse = false;
        if (m_hovered_index != -1 || m_pressed_index != -1) {
            m_hovered_index = -1;
            m_pressed_index = -1;
            mark_needs_paint();
        }
    };
    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        clear_aim_cone();
        m_has_prev_mouse = false;
        if (m_hovered_index != -1 || m_pressed_index != -1) {
            m_hovered_index = -1;
            m_pressed_index = -1;
            mark_needs_paint();
        }
    };
    on_pointer_down = [this](PointerEvent& e) {
        if (m_arena_tap_active) return;
        if (m_on_pointer_activity) m_on_pointer_activity();
        if (e.button != PointerButton::Primary) return;
        int idx = hit_index(e.local_position.y);
        if (idx >= 0 && !m_items[static_cast<size_t>(idx)].disabled()) {
            m_pressed_index = idx;
            mark_needs_paint();
        }
    };
    on_pointer_up = [this](PointerEvent& e) {
        if (m_arena_tap_active) return;
        int idx = hit_index(e.local_position.y);
        int pressed = m_pressed_index;
        m_pressed_index = -1;
        if (idx >= 0 && idx == pressed && !m_items[static_cast<size_t>(idx)].disabled()) {
            auto& item = m_items[static_cast<size_t>(idx)];
            if (!item.sub_items().empty()) {
                open_submenu_for(idx);
                return;
            }
            if (item.keep_open_on_click()) {
                if (item.is_checkable()) item.checked(!item.checked());
                auto tcb = item.on_toggle();
                auto ccb = item.on_click();
                mark_needs_paint();
                if (tcb) tcb(item.checked());
                if (ccb) ccb();
                if (m_items_sync) m_items_sync(m_items);
                mark_needs_paint();
                return;
            }
            auto cb = item.on_click();
            auto tcb = item.on_toggle();
            bool next_chk = item.is_checkable() ? !item.checked() : item.checked();
            auto close_cb = m_on_close_all ? m_on_close_all : m_on_close;
            if (close_cb) close_cb();
            if (tcb) tcb(next_chk);
            if (cb) cb();
            return;
        }
        mark_needs_paint();
    };
}

InputMessageResult RenderContextMenuArea::handle_input_message(const InputMessage& msg) {
    switch (msg.kind) {
        case InputMessageKind::Pointer:    return route_pointer_input(msg);
        case InputMessageKind::Keyboard:   return route_keyboard_input(msg);
        case InputMessageKind::TextInput:  return route_text_input(msg);
        case InputMessageKind::Focus:      return route_focus_input(msg);
        case InputMessageKind::Semantics:  return route_semantics_input(msg);
        case InputMessageKind::SystemBack: return route_system_back_input(msg);
        case InputMessageKind::DragDrop:   return route_drag_drop_input(msg);
    }
    return InputMessageResult::Ignored;
}

} // namespace ktui
