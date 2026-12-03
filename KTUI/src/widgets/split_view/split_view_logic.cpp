#include <ktui/widgets/split_view/split_view_logic.hpp>

namespace ktui {

InputMessageResult RenderSplitView::handle_input_message(const InputMessage& msg) {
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

void RenderSplitView::perform_layout() {
    float w = m_constraints.has_bounded_width() ? m_constraints.max_width : std::max(m_constraints.min_width, 400.0f);
    float h = m_constraints.has_bounded_height() ? m_constraints.max_height : std::max(m_constraints.min_height, 200.0f);
    m_size = m_constraints.constrain(Vec2{w, h});

    const float total_main = m_vertical ? m_size.y : m_size.x;
    const float cross = m_vertical ? m_size.x : m_size.y;
    const float usable = std::max(0.0f, total_main - m_splitter_size);

    float first_len = usable * m_ratio;
    if (usable >= m_min_first + m_min_second) {
        first_len = std::clamp(first_len, m_min_first, usable - m_min_second);
    } else if (m_min_first + m_min_second > 0.0f) {
        first_len = usable * (m_min_first / (m_min_first + m_min_second));
    }
    float second_len = std::max(0.0f, usable - first_len);

    m_first_extent = first_len;
    m_second_extent = second_len;

    if (m_vertical) {
        m_splitter_rect = Rect::from_xywh(0.0f, first_len, cross, m_splitter_size);
        if (m_first) {
            m_first->layout(BoxConstraints::tight(Vec2{cross, first_len}), true);
            m_first->set_offset(Vec2{0.0f, 0.0f});
        }
        if (m_second) {
            m_second->layout(BoxConstraints::tight(Vec2{cross, second_len}), true);
            m_second->set_offset(Vec2{0.0f, first_len + m_splitter_size});
        }
    } else {
        m_splitter_rect = Rect::from_xywh(first_len, 0.0f, m_splitter_size, cross);
        if (m_first) {
            m_first->layout(BoxConstraints::tight(Vec2{first_len, cross}), true);
            m_first->set_offset(Vec2{0.0f, 0.0f});
        }
        if (m_second) {
            m_second->layout(BoxConstraints::tight(Vec2{second_len, cross}), true);
            m_second->set_offset(Vec2{first_len + m_splitter_size, 0.0f});
        }
    }
}

bool RenderSplitView::hit_test(HitTestResult& result, PointF position) {
    if (!bounds().contains(position)) return false;
    // 分隔条优先命中并动态切换光标
    if (m_dragging || m_splitter_rect.contains(position)) {
        cursor_shape = m_vertical ? CursorShape::ResizeNS : CursorShape::ResizeEW;
        result.add(this, position);
        return true;
    }
    cursor_shape = CursorShape::Arrow;
    return RenderBox::hit_test(result, position);
}

void RenderSplitView::paint_splitter(PaintContext& context,
                               Rect splitter_rect,
                               bool vertical,
                               bool hovered,
                               bool dragging,
                               bool draw_resting_hairline) {
    const Theme& t = ThemeContext::current();
    const auto resolved_style = SplitViewStyleResolver::resolve(t);
    const bool active = hovered || dragging;

    if (draw_resting_hairline && !active) {
        Color hairline = t.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.08f} : Color{0.0f, 0.0f, 0.0f, 0.08f};
        if (vertical) {
            context.draw_rect(Rect::from_xywh(splitter_rect.min_x, std::round(splitter_rect.center().y),
                                              splitter_rect.width(), 1.0f), hairline, 0.0f, 0.0f);
        } else {
            context.draw_rect(Rect::from_xywh(std::round(splitter_rect.center().x), splitter_rect.min_y,
                                              1.0f, splitter_rect.height()), hairline, 0.0f, 0.0f);
        }
    }

    Color track_c = active
        ? Color{resolved_style.accent.r, resolved_style.accent.g, resolved_style.accent.b, dragging ? 0.22f : 0.12f}
        : Color::transparent();
    if (track_c.a > 0.001f) {
        context.draw_rect(splitter_rect, track_c, 3.0f, 0.0f);
    }

    Color pill_c = active
        ? resolved_style.accent
        : (t.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.20f} : Color{0.0f, 0.0f, 0.0f, 0.20f});

    if (vertical) {
        float pill_w = std::min(36.0f, std::max(12.0f, splitter_rect.width() * 0.2f));
        float pill_h = active ? 3.0f : 2.0f;
        Rect pill = Rect::from_xywh(
            splitter_rect.min_x + (splitter_rect.width() - pill_w) * 0.5f,
            splitter_rect.min_y + (splitter_rect.height() - pill_h) * 0.5f,
            pill_w, pill_h);
        context.draw_rect(pill, pill_c, pill_h * 0.5f, 0.0f);
    } else {
        float pill_w = active ? 3.0f : 2.0f;
        float pill_h = std::min(36.0f, std::max(12.0f, splitter_rect.height() * 0.2f));
        Rect pill = Rect::from_xywh(
            splitter_rect.min_x + (splitter_rect.width() - pill_w) * 0.5f,
            splitter_rect.min_y + (splitter_rect.height() - pill_h) * 0.5f,
            pill_w, pill_h);
        context.draw_rect(pill, pill_c, pill_w * 0.5f, 0.0f);
    }
}

void RenderSplitView::paint(PaintContext& context) {
    // 1. 绘制左右/上下两个子面板 (分别施加裁剪严防拖拽收缩时内容溢出)
    if (m_first) {
        context.push_clip(Rect::from_xywh(m_first->offset().x, m_first->offset().y, m_first->size().x, m_first->size().y), 0.0f);
        {
            PaintContext::OffsetScope sc(context, m_first->offset());
            m_first->paint(context);
        }
        context.pop_clip();
    }
    if (m_second) {
        context.push_clip(Rect::from_xywh(m_second->offset().x, m_second->offset().y, m_second->size().x, m_second->size().y), 0.0f);
        {
            PaintContext::OffsetScope sc(context, m_second->offset());
            m_second->paint(context);
        }
        context.pop_clip();
    }

    // 2. 绘制分隔条底座与拖拽胶囊把手
    paint_splitter(context, m_splitter_rect, m_vertical, m_hovered, m_dragging, false);
}

void RenderSplitView::apply_drag_pos(PointF local_pos) {
    const float total_main = m_vertical ? m_size.y : m_size.x;
    const float usable = std::max(1.0f, total_main - m_splitter_size);
    float coord = (m_vertical ? local_pos.y : local_pos.x) - m_splitter_size * 0.5f;
    if (usable >= m_min_first + m_min_second) {
        coord = std::clamp(coord, m_min_first, usable - m_min_second);
    } else {
        coord = std::clamp(coord, 0.0f, usable);
    }
    float next_ratio = std::clamp(coord / usable, 0.05f, 0.95f);
    if (std::abs(next_ratio - m_ratio) > 0.0005f) {
        m_ratio = next_ratio;
        mark_needs_layout();
        if (m_on_ratio_changed) m_on_ratio_changed(m_ratio);
    }
}

void RenderSplitView::setup_behavior() {
    auto config_splitter_drag = [this](DragGestureRecognizer& drag, bool is_vert) {
        drag.allow_pointer_predicate = [this, is_vert](const PointerEvent& ev) -> bool {
            if (m_vertical != is_vert || ev.button != PointerButton::Primary) return false;
            Rect hit_r = ev.is_touch()
                ? touch::expand_hit_rect(m_splitter_rect, touch::kSplitterTargetSize)
                : m_splitter_rect;
            return hit_r.contains(ev.local_position);
        };
        drag.should_eager_accept_on_down = [this](const PointerEvent& ev) {
            return !ev.is_touch();
        };
        drag.on_start = [this](const DragStartDetails&) {
            m_dragging = true;
            mark_needs_paint();
        };
        drag.on_update = [this](const DragUpdateDetails& d) {
            if (m_dragging) apply_drag_pos(d.local_position);
        };
        drag.on_end = [this](const DragEndDetails& d) {
            if (m_dragging) {
                m_dragging = false;
                if (d.device_kind == PointerDeviceKind::Touch) m_hovered = false;
                mark_needs_paint();
            }
        };
        drag.on_cancel = [this]() {
            if (m_dragging) { m_dragging = false; mark_needs_paint(); }
        };
        add_recognizer(&drag);
    };
    config_splitter_drag(m_h_splitter_drag, false);
    config_splitter_drag(m_v_splitter_drag, true);

    m_splitter_tap.allow_pointer_predicate = [this](const PointerEvent& ev) {
        if (ev.button != PointerButton::Primary) return false;
        Rect hit_r = ev.is_touch()
            ? touch::expand_hit_rect(m_splitter_rect, touch::kSplitterTargetSize)
            : m_splitter_rect;
        return hit_r.contains(ev.local_position);
    };
    m_splitter_tap.on_tap = [this](const PointerEvent&) {
        auto now = std::chrono::steady_clock::now();
        auto dt_ms = std::chrono::duration_cast<std::chrono::milliseconds>(now - m_last_click_time).count();
        m_last_click_time = now;
        if (dt_ms > 0 && dt_ms < 320) {
            set_ratio(m_default_ratio);
            if (m_on_ratio_changed) m_on_ratio_changed(m_ratio);
        }
    };
    add_recognizer(&m_splitter_tap);

    on_pointer_enter = [this](PointerEvent&) {
        if (!m_hovered) { m_hovered = true; mark_needs_paint(); }
    };
    on_pointer_exit = [this](PointerEvent&) {
        if (m_hovered) { m_hovered = false; mark_needs_paint(); }
    };
    on_pointer_hover = [this](PointerEvent& ev) {
        bool on_handle = m_splitter_rect.contains(ev.local_position);
        cursor_shape = on_handle ? (m_vertical ? CursorShape::ResizeNS : CursorShape::ResizeEW) : CursorShape::Defer;
        if (m_hovered != on_handle) {
            m_hovered = on_handle;
            mark_needs_paint();
        }
    };
    on_pointer_cancel = [this](PointerEvent&) {
        if (m_dragging || m_hovered) {
            m_dragging = false;
            m_hovered = false;
            mark_needs_paint();
        }
    };
}

} // namespace ktui
