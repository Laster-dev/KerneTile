#include <ktui/widgets/pivot/pivot_logic.hpp>

namespace ktui {

InputMessageResult RenderPivot::handle_input_message(const InputMessage& msg) {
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

void RenderPivot::set_properties(std::vector<PivotItem> items,
                        int selected_index,
                        float width,
                        float height,
                        float font_size,
                        float item_spacing,
                        bool equal_width,
                        bool show_divider,
                        PivotOverflowMode overflow_mode,
                        Fn<WidgetPtr(int)> content_builder,
                        Fn<void(int)> on_selection_changed) {
    bool items_changed = (m_items.size() != items.size());
    if (!items_changed) {
        for (size_t i = 0; i < items.size(); ++i) {
            if (m_items[i].header() != items[i].header() ||
                m_items[i].id() != items[i].id() ||
                m_items[i].svg_path() != items[i].svg_path() ||
                m_items[i].disabled() != items[i].disabled()) {
                items_changed = true;
                break;
            }
        }
    }
    m_items = std::move(items);
    m_width = width;
    m_height = height;
    m_font_size = std::max(11.0f, font_size);
    m_item_spacing = std::max(0.0f, item_spacing);
    m_equal_width = equal_width;
    m_show_divider = show_divider;
    m_overflow_mode = overflow_mode;
    m_content_builder = std::move(content_builder);
    m_on_selected = std::move(on_selection_changed);

    int max_idx = std::max(0, static_cast<int>(m_items.size()) - 1);
    int clamped = m_items.empty() ? 0 : std::clamp(selected_index, 0, max_idx);
    if (!m_items.empty() && m_items[static_cast<size_t>(clamped)].disabled()) {
        for (size_t i = 0; i < m_items.size(); ++i) {
            if (!m_items[i].disabled()) {
                clamped = static_cast<int>(i);
                break;
            }
        }
    }
    bool sel_changed = (clamped != m_selected);
    m_selected = clamped;

    if (m_content_builder) {
        if (items_changed || sel_changed || !m_active_content_box) {
            rebuild_active_content();
        }
    } else if (m_active_content_box) {
        clear_active_content();
    }
    mark_needs_layout();
}

void RenderPivot::set_selected_index(int idx) {
    if (m_items.empty()) return;
    int max_idx = static_cast<int>(m_items.size()) - 1;
    int clamped = std::clamp(idx, 0, max_idx);
    if (m_items[static_cast<size_t>(clamped)].disabled()) return;
    if (m_selected != clamped) {
        trigger_slide_anim(m_selected, clamped);
        m_selected = clamped;
        ensure_selected_visible();
        if (m_content_builder) rebuild_active_content();
        mark_needs_layout();
    }
}

void RenderPivot::select(int idx) {
    if (m_items.empty()) return;
    int max_idx = static_cast<int>(m_items.size()) - 1;
    int clamped = std::clamp(idx, 0, max_idx);
    if (m_items[static_cast<size_t>(clamped)].disabled()) return;
    if (clamped != m_selected) {
        trigger_slide_anim(m_selected, clamped);
        m_selected = clamped;
        ensure_selected_visible();
        if (m_content_builder) rebuild_active_content();
        mark_needs_layout();
        if (m_on_selected) m_on_selected(m_selected);
    }
}

void RenderPivot::perform_layout() {
    const Theme& theme = ThemeContext::current();
    PivotData d{m_items, m_width, m_height, m_font_size, m_item_spacing, m_equal_width, m_show_divider,
                static_cast<bool>(m_content_builder) || static_cast<bool>(m_active_content_box),
                m_overflow_mode, m_header_height};
    if (m_style) {
        m_strip_layout = m_style->layout_strip(d, m_constraints, theme);
    } else {
        m_strip_layout = PivotStripLayout{};
        m_strip_layout.width = m_constraints.constrain_width(m_width > 0.0f ? m_width : 64.0f);
        m_strip_layout.content_width = m_strip_layout.width;
        m_strip_layout.strip_total_h = 40.0f;
    }
    clamp_scroll();
    const float w = m_strip_layout.width;

    if (m_active_content_box) {
        const float strip_gap = (m_header_height > 0.0f && m_header_height < 34.0f) ? 2.0f : 6.0f;
        float content_top = m_strip_layout.strip_total_h + strip_gap;
        float min_total_h = content_top + 80.0f;
        float eff_m_h = (m_height > 0.0f) ? std::max(m_height, min_total_h) : 0.0f;
        float avail_h = std::isfinite(m_constraints.max_height)
            ? std::max(0.0f, m_constraints.max_height - content_top)
            : std::numeric_limits<float>::infinity();
        if (eff_m_h > 0.0f) {
            avail_h = std::max(0.0f, eff_m_h - content_top);
        }
        const bool fill_h = (eff_m_h > 0.0f) ||
            (std::isfinite(m_constraints.max_height) && m_constraints.min_height >= m_constraints.max_height - 0.5f);
        BoxConstraints cc{
            w, w,
            fill_h ? avail_h : 0.0f, avail_h
        };
        m_active_content_box->layout(cc, true);
        m_active_content_box->set_offset(Vec2{0.0f, content_top});

        float h = (eff_m_h > 0.0f)
            ? eff_m_h
            : (fill_h ? m_constraints.max_height : (content_top + m_active_content_box->size().y));
        set_size(m_constraints.constrain(Vec2{w, h}));
    } else {
        float h = (m_height > 0.0f) ? std::max(m_height, m_strip_layout.strip_total_h) : m_strip_layout.strip_total_h;
        set_size(m_constraints.constrain(Vec2{w, h}));
    }
}

bool RenderPivot::hit_test(HitTestResult& result, PointF local_position) {
    if (local_position.x < 0.0f || local_position.y < 0.0f ||
        local_position.x > size().x || local_position.y > size().y) {
        return false;
    }
    if (m_active_content_box && local_position.y >= m_active_content_box->offset().y) {
        PointF cp = local_position - m_active_content_box->offset();
        if (m_active_content_box->hit_test(result, cp)) {
            result.add(this, local_position);
            return true;
        }
    }
    result.add(this, local_position);
    return true;
}

bool RenderPivot::hit_test_touch(HitTestResult& result, PointF local_position) {
    if (local_position.x < 0.0f || local_position.y < 0.0f ||
        local_position.x > size().x || local_position.y > size().y) {
        return false;
    }
    if (m_active_content_box && local_position.y >= m_active_content_box->offset().y) {
        PointF cp = local_position - m_active_content_box->offset();
        if (m_active_content_box->hit_test_touch(result, cp)) {
            result.add(this, local_position);
            return true;
        }
    }
    result.add(this, local_position);
    return true;
}

void RenderPivot::paint(PaintContext& ctx) {
    if (m_items.empty()) return;
    const Theme& theme = ThemeContext::current();
    const float w = size().x;

    if (m_style) {
        PivotData d{m_items, m_width, m_height, m_font_size, m_item_spacing, m_equal_width, m_show_divider,
                    static_cast<bool>(m_active_content_box), m_overflow_mode, m_header_height};
        PivotInteractiveState st{m_selected, m_hovered, m_pressed, m_scroll_x};
        m_style->paint_strip(ctx, size(), d, st, m_strip_layout, theme, *this);
    }

    if (m_active_content_box) {
        float content_top = m_active_content_box->offset().y;
        Rect content_clip = Rect::from_xywh(0.0f, content_top, w, std::max(0.0f, size().y - content_top));
        ctx.push_clip(content_clip, 0.0f);
        {
            Vec2 off = m_active_content_box->offset();
            if (m_style) {
                off.x += m_style->content_slide_offset_x();
            }
            PaintContext::OffsetScope scope(ctx, off);
            m_active_content_box->paint(ctx);
        }
        ctx.pop_clip();
    }
}

void RenderPivot::rebuild_active_content() {
    clear_active_content();
    if (m_selected >= 0 && m_selected < static_cast<int>(m_items.size()) && m_content_builder) {
        m_active_content_widget = m_content_builder(m_selected);
        if (m_active_content_widget) {
            m_active_content_box = m_active_content_widget->create_render_node();
            if (m_active_content_box) {
                append_child(m_active_content_box.get());
            }
        }
    }
}

void RenderPivot::trigger_slide_anim(int old_idx, int new_idx) noexcept {
    if (m_style) {
        m_style->on_selection_changed(old_idx, new_idx,
                                      static_cast<bool>(m_active_content_box || m_content_builder), *this);
    }
}

void RenderPivot::setup_behavior() {
    m_header_tap.allow_pointer_predicate = [this](const PointerEvent& e) {
        if (e.button != PointerButton::Primary) return false;
        if (hit_scroll_arrow(e.local_position) != 0) return true;
        int idx = hit_item(e.local_position);
        return idx >= 0 && idx < static_cast<int>(m_items.size()) && !m_items[static_cast<size_t>(idx)].disabled();
    };
    m_header_tap.on_tap_down = [this](const PointerEvent& e) {
        m_arena_tap_active = true;
        m_pressed = hit_item(e.local_position);
        mark_needs_paint();
    };
    m_header_tap.on_tap = [this](const PointerEvent& e) {
        m_arena_tap_active = false;
        m_pressed = -1;
        if (e.is_touch()) m_hovered = -1;
        int arrow = hit_scroll_arrow(e.local_position);
        if (arrow != 0) {
            float step = std::max(120.0f, m_strip_layout.width * 0.45f);
            m_scroll_x = std::clamp(m_scroll_x + static_cast<float>(arrow) * step, 0.0f, max_scroll_x());
            mark_needs_paint();
            return;
        }
        int idx = hit_item(e.local_position);
        if (idx >= 0 && idx < static_cast<int>(m_items.size()) && !m_items[static_cast<size_t>(idx)].disabled()) {
            select(idx);
        } else {
            mark_needs_paint();
        }
    };
    m_header_tap.on_tap_cancel = [this]() {
        m_arena_tap_active = false;
        if (m_pressed != -1) {
            m_pressed = -1;
            mark_needs_paint();
        }
    };
    add_recognizer(&m_header_tap);

    m_swipe_drag.touch_only = true;
    m_swipe_drag.allow_pointer_predicate = [this](const PointerEvent& e) {
        return e.button == PointerButton::Primary && e.local_position.y > m_strip_layout.strip_total_h && m_items.size() > 1;
    };
    m_swipe_drag.on_start = [this](const DragStartDetails& d) {
        m_touch_swiping = true;
        m_touch_start_x = d.local_position.x;
    };
    m_swipe_drag.on_end = [this](const DragEndDetails& d) {
        if (!m_touch_swiping) return;
        m_touch_swiping = false;
        if (std::abs(d.primary_velocity) >= touch::kSwipeVelocityPxSec && !m_items.empty()) {
            int dir = (d.primary_velocity < 0.0f) ? 1 : -1;
            int n = static_cast<int>(m_items.size());
            for (int step = 1; step <= n; ++step) {
                int cand = m_selected + dir * step;
                if (cand >= 0 && cand < n && !m_items[static_cast<size_t>(cand)].disabled()) {
                    select(cand);
                    break;
                }
            }
        }
    };
    m_swipe_drag.on_cancel = [this]() {
        m_touch_swiping = false;
    };
    add_recognizer(&m_swipe_drag);

    on_pointer_hover = [this](PointerEvent& e) {
        int arrow = hit_scroll_arrow(e.local_position);
        int h = (arrow != 0) ? -1 : hit_item(e.local_position);
        bool en = (arrow != 0) ||
                  (h >= 0 && h < static_cast<int>(m_items.size()) && !m_items[static_cast<size_t>(h)].disabled());
        cursor_shape = en ? CursorShape::PointingHand : CursorShape::Defer;
        if (h != m_hovered) {
            m_hovered = h;
            mark_needs_paint();
        }
    };
    on_pointer_scroll = [this](PointerEvent& e) {
        if (!is_strip_scrollable()) return;
        if (e.local_position.y < 0.0f || e.local_position.y > m_strip_layout.strip_total_h) return;
        float delta = (std::abs(e.delta.x) > 0.01f) ? -e.delta.x : -e.delta.y;
        if (std::abs(delta) < 0.01f) return;
        float next = std::clamp(m_scroll_x + delta * 48.0f, 0.0f, max_scroll_x());
        if (std::abs(next - m_scroll_x) > 0.1f) {
            m_scroll_x = next;
            mark_needs_paint();
        }
        e.stop_propagation();
    };
    on_pointer_exit = [this](PointerEvent&) {
        if (m_hovered != -1 || m_pressed != -1) {
            m_hovered = -1;
            m_pressed = -1;
            cursor_shape = CursorShape::Defer;
            mark_needs_paint();
        }
    };
    on_pointer_down = [this](PointerEvent& e) {
        if (m_arena_tap_active) return;
        if (e.button != PointerButton::Primary) return;
        int idx = hit_item(e.local_position);
        if (idx >= 0 && idx < static_cast<int>(m_items.size()) && !m_items[static_cast<size_t>(idx)].disabled()) {
            m_pressed = idx;
            select(idx);
            return;
        }
        if (e.is_touch() && e.local_position.y > m_strip_layout.strip_total_h && !m_touch_swiping) {
            m_touch_swiping = true;
            m_touch_start_x = e.local_position.x;
            m_touch_start_y = e.local_position.y;
        }
    };
    on_pointer_up = [this](PointerEvent& e) {
        if (m_arena_tap_active) return;
        if (m_pressed != -1) {
            m_pressed = -1;
            mark_needs_paint();
        }
        if (m_touch_swiping && e.is_touch()) {
            m_touch_swiping = false;
            float dx = e.local_position.x - m_touch_start_x;
            float dy = e.local_position.y - m_touch_start_y;
            if (std::abs(dx) > 40.0f && touch::is_horizontal_drag(dx, dy) && !m_items.empty()) {
                int dir = (dx < 0.0f) ? 1 : -1;
                int n = static_cast<int>(m_items.size());
                for (int step = 1; step <= n; ++step) {
                    int cand = m_selected + dir * step;
                    if (cand >= 0 && cand < n && !m_items[static_cast<size_t>(cand)].disabled()) {
                        select(cand);
                        break;
                    }
                }
            }
        }
    };
    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        m_touch_swiping = false;
        if (m_hovered != -1 || m_pressed != -1) {
            m_hovered = -1;
            m_pressed = -1;
            cursor_shape = CursorShape::Defer;
            mark_needs_paint();
        }
    };
    on_key_event = [this](const KeyEvent& e) -> KeyEventResult {
        if (!e.is_down() || m_items.empty()) return KeyEventResult::Ignored;
        int dir = (e.logical_key == LogicalKey::arrow_right) ? 1
                : (e.logical_key == LogicalKey::arrow_left ? -1 : 0);
        if (dir == 0) return KeyEventResult::Ignored;
        int n = static_cast<int>(m_items.size());
        for (int step = 1; step <= n; ++step) {
            int cand = (m_selected + dir * step % n + n) % n;
            if (!m_items[static_cast<size_t>(cand)].disabled()) {
                select(cand);
                return KeyEventResult::Handled;
            }
        }
        return KeyEventResult::Ignored;
    };
}

} // namespace ktui
