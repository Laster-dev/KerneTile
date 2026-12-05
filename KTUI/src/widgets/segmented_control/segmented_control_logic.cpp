#include <ktui/widgets/segmented_control/segmented_control_logic.hpp>
#include <ktui/app/window.hpp>

namespace ktui {

InputMessageResult RenderSegmentedControl::handle_input_message(const InputMessage& msg) {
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

void RenderSegmentedControl::perform_layout() {
    m_item_rects.clear();
    if (m_items.empty()) {
        set_size(m_constraints.constrain(Vec2{120.0f, 32.0f}));
        return;
    }

    std::vector<float> item_widths;
    item_widths.reserve(m_items.size());
    float ideal_w = 4.0f;
    for (const auto& it : m_items) {
        const bool has_label = !it.label().empty();
        const bool has_icon = !it.svg_path().empty();
        float w_item = 40.0f;
        if (has_label) {
            float iw = 28.0f + TextMeasure::measure_width(it.label(), 13.0f);
            if (has_icon) iw += 20.0f;
            w_item = std::max(64.0f, std::ceil(iw));
        } else if (has_icon) {
            w_item = 40.0f;
        }
        item_widths.push_back(w_item);
        ideal_w += w_item;
    }

    const float max_avail = std::isfinite(m_constraints.max_width)
        ? m_constraints.constrain_width(m_constraints.max_width)
        : std::max(120.0f, std::ceil(ideal_w));
    const float target_w = (m_width > 0.0f)
        ? m_constraints.constrain_width(m_width)
        : max_avail;

    // 单行放得下（或仅有 1 项）时保持标准 WinUI 3 等分单行形态
    if (m_items.size() <= 1 || ideal_w <= target_w + 1.0f) {
        float w = (m_width > 0.0f) ? target_w : std::max(120.0f, std::ceil(ideal_w));
        Vec2 final_sz = m_constraints.constrain(Vec2{w, 32.0f});
        set_size(final_sz);
        float inner_w = std::max(1.0f, final_sz.x - 4.0f);
        float seg_w = inner_w / static_cast<float>(m_items.size());
        for (size_t i = 0; i < m_items.size(); ++i) {
            m_item_rects.push_back(Rect::from_xywh(
                2.0f + static_cast<float>(i) * seg_w, 2.0f,
                seg_w, std::max(24.0f, final_sz.y - 4.0f)));
        }
    } else {
        // 横向空间不足时按行自动折行，每行段等分铺满可用宽度
        constexpr float kRowH = 28.0f;
        constexpr float kRowGap = 2.0f;
        float container_w = std::max(88.0f, target_w);
        float inner_w = std::max(60.0f, container_w - 4.0f);

        std::vector<std::pair<size_t, size_t>> rows;
        size_t row_start = 0;
        float cur_w = 0.0f;
        for (size_t i = 0; i < m_items.size(); ++i) {
            float iw = std::min(item_widths[i], inner_w);
            if (i > row_start && cur_w + iw > inner_w + 0.5f) {
                rows.emplace_back(row_start, i);
                row_start = i;
                cur_w = iw;
            } else {
                cur_w += iw;
            }
        }
        if (row_start < m_items.size()) {
            rows.emplace_back(row_start, m_items.size());
        }

        float total_h = 4.0f + static_cast<float>(rows.size()) * kRowH +
                        static_cast<float>(rows.size() > 1 ? rows.size() - 1 : 0) * kRowGap;
        Vec2 final_sz = m_constraints.constrain(Vec2{container_w, total_h});
        set_size(final_sz);

        float actual_inner_w = std::max(1.0f, final_sz.x - 4.0f);
        float y = 2.0f;
        for (const auto& [rs, re] : rows) {
            size_t count = re - rs;
            float seg_w = actual_inner_w / static_cast<float>(count);
            for (size_t i = rs; i < re; ++i) {
                m_item_rects.push_back(Rect::from_xywh(
                    2.0f + static_cast<float>(i - rs) * seg_w, y, seg_w, kRowH));
            }
            y += kRowH + kRowGap;
        }
    }

    if (!m_pill_init && !m_item_rects.empty()) {
        Rect sr = segment_rect(m_selected);
        m_pill_x = sr.min_x;
        m_pill_y = sr.min_y;
        m_pill_w = sr.width();
        m_pill_h = sr.height();
        m_pill_init = true;
    }
}

void RenderSegmentedControl::paint(PaintContext& ctx) {
    if (m_items.empty()) return;
    const Theme& theme = ThemeContext::current();
    const float w = size().x;
    const float h = size().y;

    // 1. Fluent 2 轻质凹槽底板 (单层极简凹槽，可选解析高斯内阴影)
    Color track_bg = theme.is_dark ? Color{0.0f, 0.0f, 0.0f, 0.24f} : Color{0.0f, 0.0f, 0.0f, 0.045f};
    Color track_border = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.06f} : Color{0.0f, 0.0f, 0.0f, 0.065f};
    const Rect track_r = Rect::from_xywh(0.0f, 0.0f, w, h);
    ctx.draw_box(track_r, track_bg, track_border, 6.0f, 1.0f);
    if (m_inset_shadow) {
        const Color sh = theme.is_dark ? Color{0.0f, 0.0f, 0.0f, 0.40f} : Color{0.0f, 0.04f, 0.12f, 0.18f};
        ctx.draw_inset_shadow(track_r, sh, 6.0f, 4.0f, 0.3f, Vec2{0.0f, 1.4f});
    }
    if (!m_disabled && ThemeContext::current().resolve_pointer_reveal(m_pointer_reveal) && m_reveal_active) {
        const Color surf = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.08f} : Color{0.0f, 0.0f, 0.0f, 0.04f};
        const Color edge = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.26f} : Color{0.0f, 0.0f, 0.0f, 0.18f};
        ctx.draw_pointer_reveal(track_r, m_reveal_pos, 72.0f, surf, edge, 6.0f, 1.0f);
    }

    // 2. 独立 steady_clock 指数阻尼平滑滑块 (消除 FrameClock 抖动与取整跳帧)
    auto now = std::chrono::steady_clock::now();
    float dt = 1.0f / 60.0f;
    if (m_has_last_frame) {
        dt = std::clamp(std::chrono::duration<float>(now - m_last_frame).count(), 0.001f, 0.05f);
    }
    m_last_frame = now;
    m_has_last_frame = true;

    Rect target = segment_rect(m_selected);
    if (!m_pill_init) {
        m_pill_x = target.min_x;
        m_pill_y = target.min_y;
        m_pill_w = target.width();
        m_pill_h = target.height();
        m_pill_init = true;
    } else if (std::abs(m_pill_x - target.min_x) > 0.15f || std::abs(m_pill_y - target.min_y) > 0.15f ||
               std::abs(m_pill_w - target.width()) > 0.15f || std::abs(m_pill_h - target.height()) > 0.15f) {
        float k = 1.0f - std::exp(-dt * 24.0f);
        m_pill_x += (target.min_x - m_pill_x) * k;
        m_pill_y += (target.min_y - m_pill_y) * k;
        m_pill_w += (target.width() - m_pill_w) * k;
        m_pill_h += (target.height() - m_pill_h) * k;
        mark_needs_paint();
    } else {
        m_pill_x = target.min_x;
        m_pill_y = target.min_y;
        m_pill_w = target.width();
        m_pill_h = target.height();
        m_has_last_frame = false;
    }

    // 3. 非激活相邻分段之间的柔和分隔竖线（仅同一行相邻段）
    Color sep_col = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.08f} : Color{0.0f, 0.0f, 0.0f, 0.08f};
    for (int i = 1; i < static_cast<int>(m_items.size()); ++i) {
        if (i == m_selected || i - 1 == m_selected || i == m_hovered || i - 1 == m_hovered) continue;
        Rect prev_sr = segment_rect(i - 1);
        Rect sr = segment_rect(i);
        if (std::abs(sr.min_y - prev_sr.min_y) > 1.0f) continue;
        ctx.draw_rect(Rect::from_xywh(std::round(sr.min_x), std::round(sr.min_y + (sr.height() - 14.0f) * 0.5f), 1.0f, 14.0f),
                      sep_col, 0.0f, 0.0f);
    }

    // 4. Hover / Press 柔和背景反馈
    if (!m_disabled && m_hovered >= 0 && m_hovered != m_selected && m_hovered < static_cast<int>(m_items.size()) &&
        !m_items[static_cast<size_t>(m_hovered)].disabled()) {
        Color hbg = (m_pressed == m_hovered) ? theme.colors.subtle_fill_tertiary : theme.colors.subtle_fill_secondary;
        ctx.draw_rect(segment_rect(m_hovered), hbg, 4.0f, 0.0f);
    }

    // 5. Fluent 2 轻质悬浮滑块
    Color pill_bg = theme.is_dark
        ? (m_disabled ? Color{1.0f, 1.0f, 1.0f, 0.06f}
                      : (m_pressed == m_selected ? Color{1.0f, 1.0f, 1.0f, 0.095f} : Color{1.0f, 1.0f, 1.0f, 0.125f}))
        : (m_disabled ? Color{1.0f, 1.0f, 1.0f, 0.55f}
                      : (m_pressed == m_selected ? Color{1.0f, 1.0f, 1.0f, 0.90f}  : Color{1.0f, 1.0f, 1.0f, 0.99f}));
    Color pill_border = theme.is_dark
        ? Color{1.0f, 1.0f, 1.0f, m_disabled ? 0.04f : 0.08f}
        : Color{0.0f, 0.0f, 0.0f, m_disabled ? 0.04f : 0.06f};

    constexpr float kRestRadius = 4.5f;
    Rect pill = Rect::from_xywh(m_pill_x, m_pill_y, m_pill_w, std::max(8.0f, m_pill_h));
    if (!theme.is_dark && !m_disabled) {
        ctx.draw_rect(Rect::from_xywh(pill.min_x, pill.min_y + 1.0f, pill.width(), pill.height()),
                      Color{0.0f, 0.0f, 0.0f, 0.06f}, kRestRadius, 0.0f);
    }
    ctx.draw_box(pill, pill_bg, pill_border, kRestRadius, 1.0f);
    if (theme.is_dark && !m_disabled) {
        ctx.draw_rect(Rect::from_xywh(pill.min_x + 4.0f, pill.min_y + 0.5f,
                                      std::max(0.0f, pill.width() - 8.0f), 1.0f),
                      Color{1.0f, 1.0f, 1.0f, 0.10f}, 0.0f, 0.0f);
    }

    Color active_c   = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.96f} : Color{0.0f, 0.0f, 0.0f, 0.92f};
    Color hover_c    = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.84f} : Color{0.0f, 0.0f, 0.0f, 0.80f};
    Color idle_c     = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.64f} : Color{0.0f, 0.0f, 0.0f, 0.60f};
    Color disabled_c = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.34f} : Color{0.0f, 0.0f, 0.0f, 0.34f};

    for (size_t i = 0; i < m_items.size(); ++i) {
        int idx = static_cast<int>(i);
        Rect sr = segment_rect(idx);
        const auto& it = m_items[i];
        bool is_sel = (idx == m_selected);
        bool item_dis = m_disabled || it.disabled();
        Color tc = item_dis ? disabled_c : (is_sel ? active_c : (idx == m_hovered ? hover_c : idle_c));
        const bool has_icon = !it.svg_path().empty();
        const bool has_label = !it.label().empty();
        Vec2 ts = has_label ? TextMeasure::measure(it.label(), 13.0f) : Vec2{0.0f, 0.0f};
        float content_w = ts.x + (has_icon ? (has_label ? 20.0f : 14.0f) : 0.0f);
        float sx = std::round(sr.min_x + std::max(4.0f, (sr.width() - content_w) * 0.5f));
        ctx.push_clip(sr, 4.0f);
        if (has_icon) {
            Rect ir = Rect::from_xywh(sx, std::round(sr.min_y + (sr.height() - 14.0f) * 0.5f), 14.0f, 14.0f);
            SvgEngine::draw_svg_path(ctx, it.svg_path(), 24.0f, 24.0f, ir, tc);
            sx += 20.0f;
        }
        if (has_label) {
            ctx.draw_text(it.label(), PointF{sx, std::round(sr.min_y + (sr.height() - ts.y) * 0.5f)}, 13.0f, tc,
                          is_sel ? FontWeight::SemiBold : FontWeight::Regular);
        }
        ctx.pop_clip();
    }
}

void RenderSegmentedControl::setup_behavior() {
    m_tap.allow_pointer_predicate = [this](const PointerEvent& e) {
        if (m_disabled || e.button != PointerButton::Primary) return false;
        int idx = hit_segment(e.local_position);
        return idx >= 0 && static_cast<size_t>(idx) < m_items.size() &&
               !m_items[static_cast<size_t>(idx)].disabled();
    };
    m_tap.on_tap_down = [this](const PointerEvent& e) {
        m_arena_tap_active = true;
        m_pressed = hit_segment(e.local_position);
        mark_needs_paint();
    };
    m_tap.on_tap = [this](const PointerEvent& e) {
        m_arena_tap_active = false;
        m_pressed = -1;
        if (e.is_touch()) {
            m_hovered = -1;
            m_reveal_active = false;
        }
        int idx = hit_segment(e.local_position);
        if (idx >= 0) {
            if (e.is_touch()) Window::trigger_haptic_global(HapticFeedbackKind::SelectionClick);
            select(idx);
        } else {
            mark_needs_paint();
        }
    };
    m_tap.on_tap_cancel = [this]() {
        m_arena_tap_active = false;
        if (m_pressed != -1) {
            m_pressed = -1;
            mark_needs_paint();
        }
    };
    add_recognizer(&m_tap);

    m_touch_drag.touch_only = true;
    m_touch_drag.slop_override = 8.0f;
    m_touch_drag.on_start = [this](const DragStartDetails&) {
        m_touch_dragging = true;
    };
    m_touch_drag.on_update = [this](const DragUpdateDetails& d) {
        if (!m_touch_dragging) return;
        int idx = hit_segment(d.local_position);
        if (idx >= 0 && idx != m_selected) {
            select(idx);
        }
    };
    m_touch_drag.on_end = [this](const DragEndDetails&) {
        m_touch_dragging = false;
        if (m_pressed != -1) { m_pressed = -1; mark_needs_paint(); }
    };
    m_touch_drag.on_cancel = [this]() {
        m_touch_dragging = false;
        m_pressed = -1;
        mark_needs_paint();
    };
    add_recognizer(&m_touch_drag);

    on_pointer_hover = [this](PointerEvent& e) {
        if (m_disabled) return;
        int h = hit_segment(e.local_position);
        if (h >= 0 && (static_cast<size_t>(h) >= m_items.size() || m_items[static_cast<size_t>(h)].disabled())) {
            h = -1;
        }
        bool dirty = (h != m_hovered);
        m_hovered = h;
        if (e.device_kind != PointerDeviceKind::Touch &&
            ThemeContext::current().resolve_pointer_reveal(m_pointer_reveal)) {
            m_reveal_pos = e.local_position;
            m_reveal_active = true;
            dirty = true;
        }
        if (dirty) mark_needs_paint();
    };
    on_pointer_exit = [this](PointerEvent&) {
        if (m_hovered != -1 || m_pressed != -1 || m_reveal_active) {
            m_hovered = -1;
            m_pressed = -1;
            m_reveal_active = false;
            mark_needs_paint();
        }
    };
    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        m_touch_dragging = false;
        m_hovered = -1;
        m_pressed = -1;
        m_reveal_active = false;
        mark_needs_paint();
    };
    on_pointer_down = [this](PointerEvent& e) {
        if (m_disabled || m_arena_tap_active) return;
        if (e.button != PointerButton::Primary) return;
        int idx = hit_segment(e.local_position);
        if (idx >= 0 && !m_items[static_cast<size_t>(idx)].disabled()) {
            m_pressed = idx;
            if (e.device_kind != PointerDeviceKind::Touch) {
                select(idx);
            } else {
                mark_needs_paint();
            }
        }
    };
    on_pointer_up = [this](PointerEvent& e) {
        if (m_arena_tap_active) return;
        const int prev_pressed = m_pressed;
        const bool was_drag = m_touch_dragging;
        m_touch_dragging = false;
        if (m_pressed != -1) { m_pressed = -1; mark_needs_paint(); }
        if (e.device_kind == PointerDeviceKind::Touch && !was_drag && prev_pressed >= 0) {
            select(prev_pressed);
        }
    };
}

} // namespace ktui
