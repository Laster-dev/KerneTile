#include <ktui/widgets/toggle_switch/toggle_switch_logic.hpp>
#include <ktui/app/window.hpp>

namespace ktui {

InputMessageResult RenderToggleSwitch::handle_input_message(const InputMessage& msg) {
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

void RenderToggleSwitch::set_checked(bool checked, bool animate) {
    if (m_data.checked == checked && m_anim_initialized) return;
    m_data.checked = checked;
    const float target = checked ? 1.0f : 0.0f;
    if (!animate || !m_anim_initialized) {
        m_anim_initialized = true;
        m_from = target;
        m_to = target;
        m_bounce_val = target;
        m_effect_val = target;
        m_elapsed = kDurationSec;
    } else {
        m_from = std::clamp(m_bounce_val, 0.0f, 1.0f);
        m_to = target;
        m_elapsed = 0.0f;
        m_last_tick_time = std::chrono::steady_clock::now();
    }
    mark_needs_paint();
}

void RenderToggleSwitch::set_track_size(float width, float height) {
    bool changed = false;
    if (width > 0.0f && m_data.track_width != width) {
        m_data.track_width = width;
        changed = true;
    }
    if (height > 0.0f && m_data.track_height != height) {
        m_data.track_height = height;
        changed = true;
    }
    if (changed) mark_needs_layout();
}

void RenderToggleSwitch::perform_layout() {
    const Theme& theme = ThemeContext::current();
    auto style = ToggleSwitchStyleResolver::resolve(m_data, m_state, theme);
    float row_w = style.track_width;
    float row_h = style.track_height;
    m_wrapped_lines.clear();

    const bool has_state_content = m_data.label.empty() && (!m_data.on_content.empty() || !m_data.off_content.empty());
    if (!m_data.label.empty()) {
        Vec2 txt_sz = TextMeasure::measure(m_data.label, style.font_size);
        float avail_label_w = m_constraints.has_bounded_width()
            ? std::max(40.0f, m_constraints.max_width - style.track_width - style.gap)
            : std::numeric_limits<float>::infinity();
        if (std::isfinite(avail_label_w) && txt_sz.x > avail_label_w) {
            m_wrapped_lines = TextMeasure::wrap_lines(m_data.label, style.font_size, avail_label_w);
            float max_lw = 0.0f;
            for (const auto& ln : m_wrapped_lines) {
                max_lw = std::max(max_lw, TextMeasure::measure_width(ln, style.font_size));
            }
            float line_h = std::max(style.font_size * 1.35f, txt_sz.y);
            row_w += style.gap + max_lw;
            row_h = std::max(row_h, static_cast<float>(m_wrapped_lines.size()) * line_h);
        } else {
            row_w += style.gap + txt_sz.x;
            row_h = std::max(row_h, txt_sz.y);
        }
    } else if (has_state_content) {
        Vec2 on_sz = m_data.on_content.empty() ? Vec2{0.0f, 0.0f} : TextMeasure::measure(m_data.on_content, style.font_size);
        Vec2 off_sz = m_data.off_content.empty() ? Vec2{0.0f, 0.0f} : TextMeasure::measure(m_data.off_content, style.font_size);
        row_w += style.gap + std::max(on_sz.x, off_sz.x);
        row_h = std::max(row_h, std::max(on_sz.y, off_sz.y));
    }

    float desired_w = row_w;
    float desired_h = row_h;
    if (!m_data.header.empty()) {
        Vec2 hdr_sz = TextMeasure::measure(m_data.header, style.font_size);
        desired_w = std::max(desired_w, hdr_sz.x);
        desired_h = hdr_sz.y + 6.0f + row_h;
    }

    m_size = m_constraints.constrain(Vec2{desired_w, desired_h});
}

void RenderToggleSwitch::paint(PaintContext& ctx) {
    const Theme& theme = ThemeContext::current();
    auto style = ToggleSwitchStyleResolver::resolve(m_data, m_state, theme);

    // 1. 推进 200ms 弹性曲线与尾随 ease-in-out 曲线
    auto now = std::chrono::steady_clock::now();
    float dt = 0.0f;
    if (m_last_tick_time.time_since_epoch().count() != 0) {
        dt = std::clamp(std::chrono::duration<float>(now - m_last_tick_time).count(), 0.0f, 0.1f);
    }
    m_last_tick_time = now;

    if (!m_touch_dragging) {
        if (m_elapsed < kDurationSec) {
            m_elapsed = std::min(kDurationSec, m_elapsed + dt);
            const float norm = m_elapsed / kDurationSec;
            const float b_t = kBounceCurve.evaluate(norm);
            const float e_t = kEffectCurve.evaluate(norm);
            m_bounce_val = m_from + (m_to - m_from) * b_t;
            m_effect_val = m_from + (m_to - m_from) * e_t;
            if (m_elapsed < kDurationSec) {
                mark_needs_paint();
            }
        } else {
            m_bounce_val = m_to;
            m_effect_val = m_to;
        }
    }

    const Rect b = bounds();
    float row_top = b.min_y;
    float row_h = b.height();
    if (!m_data.header.empty()) {
        Vec2 hdr_sz = TextMeasure::measure(m_data.header, style.font_size);
        ctx.draw_text(m_data.header, PointF{b.min_x, b.min_y}, style.font_size, style.label_color);
        const float hdr_offset = hdr_sz.y + 6.0f;
        row_top += hdr_offset;
        row_h = std::max(style.track_height, b.height() - hdr_offset);
    }

    const float track_x = b.min_x;
    const float track_y = row_top + (row_h - style.track_height) * 0.5f;
    const float track_r = style.track_height * 0.5f;

    // 2. 绘制胶囊轨道 (背景色按弹性进度平滑过渡，可选解析高斯内阴影呈现凹槽纵深)
    const Color track_col = lerp_color(style.track_off, style.track_on, std::clamp(m_bounce_val, 0.0f, 1.0f));
    const Rect track_rect = Rect::from_xywh(track_x, track_y, style.track_width, style.track_height);
    ctx.draw_rect(track_rect, track_col, track_r, 0.0f);
    if (m_data.inset_shadow) {
        const Color inner_shadow = theme.is_dark ? Color{0.0f, 0.0f, 0.0f, 0.28f} : Color{0.0f, 0.04f, 0.12f, 0.16f};
        ctx.draw_inset_shadow(track_rect, inner_shadow, track_r, 1.8f, -0.2f, Vec2{0.0f, 1.5f});
    }

    // 3. 绘制尾随拉伸小条 (::before, 200ms ease-in-out 略微滞后于圆球产生弹性拖尾感)
    const float effect_w = style.thumb_diameter * 0.5f;
    const float effect_h = std::max(2.0f, effect_w * 0.5f - 1.0f);
    const float effect_left_off = style.thumb_offset + effect_w * 0.5f;
    const float effect_left_on = style.track_width - effect_w - effect_w * 0.5f - style.thumb_offset;
    const float effect_x = track_x + effect_left_off + (effect_left_on - effect_left_off) * m_effect_val;
    const float effect_y = track_y + (style.track_height - effect_h) * 0.5f;

    // 4. 绘制弹性滑动圆球 (.circle, 200ms cubic-bezier(0.27, 0.2, 0.25, 1.51))
    const float thumb_left_off = style.thumb_offset;
    const float thumb_left_on = style.track_width - style.thumb_diameter - style.thumb_offset;
    const float thumb_x = track_x + thumb_left_off + (thumb_left_on - thumb_left_off) * m_bounce_val;
    const float thumb_y = track_y + style.thumb_offset;
    const float thumb_r = style.thumb_diameter * 0.5f;
    const Rect thumb_rect = Rect::from_xywh(thumb_x, thumb_y, style.thumb_diameter, style.thumb_diameter);

    ctx.draw_rect(Rect::from_xywh(effect_x, effect_y, effect_w, effect_h), style.thumb, 1.0f, 0.0f);
    ctx.draw_rect(thumb_rect, style.thumb, thumb_r, 0.0f);

    // 5. 圆球内部 × 与 ✓ 缩放交替动画 (跟随弹性曲线回弹缩放)
    const float cx = thumb_x + thumb_r;
    const float cy = thumb_y + thumb_r;

    // 5.1 关闭态 × (scale: 1 -> 0)
    const float cross_scale = std::max(0.0f, 1.0f - m_bounce_val);
    if (cross_scale > 0.04f) {
        const float half = (style.thumb_diameter * 0.17f) * cross_scale;
        const float stroke = std::max(1.0f, 1.35f * std::min(1.1f, cross_scale));
        if (cross_scale >= 0.999f) {
            PaintContext::OffsetScope scope(ctx, Vec2{cx, cy});
            Path path;
            path.move_to(-half, -half);
            path.line_to(half, half);
            path.move_to(half, -half);
            path.line_to(-half, half);
            ctx.draw_path_stroke(path, style.cross_color, stroke);
        } else {
            ctx.draw_line(PointF{cx - half, cy - half}, PointF{cx + half, cy + half}, style.cross_color, stroke);
            ctx.draw_line(PointF{cx + half, cy - half}, PointF{cx - half, cy + half}, style.cross_color, stroke);
        }
    }

    // 5.2 开启态 ✓ (scale: 0 -> 1，带轻微过冲弹跳)
    const float check_scale = std::max(0.0f, m_bounce_val);
    if (check_scale > 0.04f) {
        const float s = (style.thumb_diameter * 0.26f) * check_scale;
        const float stroke = std::max(1.1f, 1.45f * std::min(1.15f, check_scale));
        if (std::abs(check_scale - 1.0f) < 0.001f) {
            PaintContext::OffsetScope scope(ctx, Vec2{cx, cy});
            Path path;
            path.move_to(-s * 0.95f, s * 0.05f);
            path.line_to(-s * 0.20f, s * 0.80f);
            path.line_to(s * 1.05f, -s * 0.72f);
            ctx.draw_path_stroke(path, style.check_color, stroke);
        } else {
            const PointF p0{cx - s * 0.95f, cy + s * 0.05f};
            const PointF p1{cx - s * 0.20f, cy + s * 0.80f};
            const PointF p2{cx + s * 1.05f, cy - s * 0.72f};
            ctx.draw_line(p0, p1, style.check_color, stroke);
            ctx.draw_line(p1, p2, style.check_color, stroke);
        }
    }

    // 6. 可选右侧标签文字（支持静态 label 窄屏折行，或 WinUI 3 on_content / off_content 动态状态文案）
    const std::string& active_label = !m_data.label.empty()
        ? m_data.label
        : (m_data.checked ? m_data.on_content : m_data.off_content);
    if (!active_label.empty()) {
        float label_x = track_x + style.track_width + style.gap;
        if (!m_data.label.empty() && m_wrapped_lines.size() > 1) {
            float line_h = std::max(style.font_size * 1.35f, TextMeasure::measure("Hg", style.font_size).y);
            float total_h = static_cast<float>(m_wrapped_lines.size()) * line_h;
            float y = row_top + std::max(0.0f, (row_h - total_h) * 0.5f);
            for (const auto& ln : m_wrapped_lines) {
                ctx.draw_text(ln, PointF{label_x, y}, style.font_size, style.label_color);
                y += line_h;
            }
        } else {
            Vec2 txt_sz = TextMeasure::measure(active_label, style.font_size);
            float label_y = row_top + (row_h - txt_sz.y) * 0.5f;
            ctx.draw_text(active_label, PointF{label_x, label_y}, style.font_size, style.label_color);
        }
    }
}

void RenderToggleSwitch::setup_behavior() {
    on_pointer_enter = [this](PointerEvent&) {
        if (!m_state.is_disabled) {
            m_state.is_hovered = true;
            is_hovered = true;
            mark_needs_paint();
        }
    };

    on_pointer_exit = [this](PointerEvent&) {
        if (!m_state.is_disabled) {
            m_state.is_hovered = false;
            m_state.is_pressed = false;
            is_hovered = false;
            mark_needs_paint();
        }
    };

    m_touch_drag.touch_only = true;
    m_touch_drag.slop_override = 8.0f;
    m_touch_drag.allow_pointer_predicate = [this](const PointerEvent&) { return !m_state.is_disabled; };
    m_touch_drag.on_start = [this](const DragStartDetails& d) {
        m_touch_dragging = true;
        m_touch_start_x = d.global_position.x;
        m_state.is_pressed = true;
        mark_needs_paint();
    };
    m_touch_drag.on_update = [this](const DragUpdateDetails& d) {
        if (m_state.is_disabled || !m_touch_dragging) return;
        float dx = d.global_position.x - m_touch_start_x;
        float base = m_data.checked ? 1.0f : 0.0f;
        float norm = std::clamp(base + dx / 22.0f, 0.0f, 1.0f);
        m_bounce_val = norm;
        m_effect_val = norm;
        mark_needs_paint();
    };
    m_touch_drag.on_end = [this](const DragEndDetails&) {
        if (!m_touch_dragging) return;
        m_touch_dragging = false;
        m_state.is_pressed = false;
        m_state.is_hovered = false;
        is_hovered = false;
        bool want = (m_bounce_val >= 0.5f);
        if (want != m_data.checked) {
            toggle();
        } else {
            set_checked(m_data.checked, true);
        }
    };
    m_touch_drag.on_cancel = [this]() {
        m_touch_dragging = false;
        m_state.is_pressed = false;
        m_bounce_val = m_data.checked ? 1.0f : 0.0f;
        m_effect_val = m_bounce_val;
        mark_needs_paint();
    };
    add_recognizer(&m_touch_drag);

    m_tap.allow_pointer_predicate = [this](const PointerEvent&) { return !m_state.is_disabled; };
    m_tap.on_tap_down = [this](const PointerEvent&) {
        if (m_state.is_disabled) return;
        m_state.is_pressed = true;
        mark_needs_paint();
    };
    m_tap.on_tap = [this](const PointerEvent& ev) {
        m_state.is_pressed = false;
        if (ev.device_kind == PointerDeviceKind::Touch) {
            m_state.is_hovered = false;
            is_hovered = false;
        }
        if (!m_state.is_disabled) {
            if (ev.is_touch()) Window::trigger_haptic_global(HapticFeedbackKind::SelectionClick);
            toggle();
        }
    };
    m_tap.on_tap_cancel = [this]() {
        m_state.is_pressed = false;
        mark_needs_paint();
    };
    add_recognizer(&m_tap);

    on_pointer_cancel = [this](PointerEvent&) {
        m_touch_dragging = false;
        m_state.is_hovered = false;
        m_state.is_pressed = false;
        is_hovered = false;
        m_bounce_val = m_data.checked ? 1.0f : 0.0f;
        m_effect_val = m_bounce_val;
        mark_needs_paint();
    };

    on_focus = [this](FocusEvent& ev) {
        m_state.is_focused = ev.gained_focus;
        mark_needs_paint();
    };

    on_key_event = [this](const KeyEvent& ev) -> KeyEventResult {
        if (ev.is_down() && !m_state.is_disabled) {
            if (ev.logical_key == LogicalKey::space ||
                ev.logical_key == LogicalKey::enter ||
                ev.logical_key == LogicalKey::numpad_enter) {
                toggle();
                return KeyEventResult::Handled;
            }
        }
        return KeyEventResult::Ignored;
    };
}

} // namespace ktui
