#include <ktui/widgets/radio/radio_logic.hpp>
#include <ktui/app/window.hpp>

namespace ktui {

InputMessageResult RenderRadioButton::handle_input_message(const InputMessage& msg) {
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

void RenderRadioButton::set_checked(bool checked, bool animate) {
    if (m_data.checked == checked && m_initialized) return;
    m_data.checked = checked;
    if (!animate || !m_initialized) {
        m_initialized = true;
        m_check_progress = checked ? 1.0f : 0.0f;
    } else {
        m_last_anim_time = std::chrono::steady_clock::now();
    }
    mark_needs_paint();
}

void RenderRadioButton::perform_layout() {
    const Theme& theme = ThemeContext::current();
    auto s = WinUIRadioStyleResolver::resolve(m_data, m_state, theme);
    m_wrapped_lines.clear();
    float w = s.outer_diameter;
    float h = s.row_height;

    if (!m_data.label.empty()) {
        Vec2 label_sz = TextMeasure::measure(m_data.label, s.font_size);
        float avail_label_w = m_constraints.has_bounded_width()
            ? std::max(40.0f, m_constraints.max_width - s.outer_diameter - s.gap - 4.0f)
            : std::numeric_limits<float>::infinity();
        if (std::isfinite(avail_label_w) && label_sz.x > avail_label_w) {
            m_wrapped_lines = TextMeasure::wrap_lines(m_data.label, s.font_size, avail_label_w);
            float max_lw = 0.0f;
            for (const auto& ln : m_wrapped_lines) {
                max_lw = std::max(max_lw, TextMeasure::measure_width(ln, s.font_size));
            }
            float line_h = std::max(s.font_size * 1.35f, label_sz.y);
            w += s.gap + max_lw + 4.0f;
            h = std::max(h, static_cast<float>(m_wrapped_lines.size()) * line_h + 6.0f);
        } else {
            w += s.gap + label_sz.x + 4.0f;
            h = std::max(h, label_sz.y + 6.0f);
        }
    }
    m_size = m_constraints.constrain(Vec2{std::ceil(w), std::ceil(h)});
}

void RenderRadioButton::paint(PaintContext& ctx) {
    update_animations();

    const Theme& theme = ThemeContext::current();
    auto s = WinUIRadioStyleResolver::resolve(m_data, m_state, theme, m_hover_progress, m_press_progress);

    const float d = s.outer_diameter;
    const float r = d * 0.5f;
    const float cy = std::round(size().y * 0.5f);
    const float cx = r;

    Rect outer_rect = Rect::from_xywh(cx - r, cy - r, d, d);

    // 1. 外圆底色 + 未选中 1px 精致描边
    if (s.outer_fill.a > 0.001f) {
        ctx.draw_rect(outer_rect, s.outer_fill, r, 0.0f);
    }
    if (s.outer_border.a > 0.001f && s.border_width > 0.0f) {
        ctx.draw_rect(outer_rect, s.outer_border, r, s.border_width);
    }

    // 2. 选中态同心圆点 (WinUI 3 标志性悬停舒张 / 按下收紧微动效)
    if (m_check_progress > 0.01f && s.inner_dot.a > 0.001f) {
        float ir = s.inner_radius * m_check_progress;
        Rect inner_rect = Rect::from_xywh(cx - ir, cy - ir, ir * 2.0f, ir * 2.0f);
        ctx.draw_rect(inner_rect, s.inner_dot, ir, 0.0f);
    }

    // 3. 整数像素对齐锐利标签文字（窄屏支持自动折行）
    if (!m_data.label.empty()) {
        float tx = std::round(d + s.gap);
        if (m_wrapped_lines.size() > 1) {
            float line_h = std::max(s.font_size * 1.35f, TextMeasure::measure("Hg", s.font_size).y);
            float total_h = static_cast<float>(m_wrapped_lines.size()) * line_h;
            float ty = std::round(std::max(0.0f, (size().y - total_h) * 0.5f));
            for (const auto& ln : m_wrapped_lines) {
                ctx.draw_text(ln, PointF{tx, ty}, s.font_size, s.text);
                ty += line_h;
            }
        } else {
            Vec2 label_sz = TextMeasure::measure(m_data.label, s.font_size);
            float ty = std::round((size().y - label_sz.y) * 0.5f);
            ctx.draw_text(m_data.label, PointF{tx, ty}, s.font_size, s.text);
        }
    }
}

void RenderRadioButton::setup_behavior() {
    m_tap.allow_pointer_predicate = [this](const PointerEvent& ev) {
        return !m_state.is_disabled && ev.button == PointerButton::Primary;
    };
    m_tap.on_tap_down = [this](const PointerEvent&) {
        m_arena_tap_active = true;
        m_state.is_pressed = true;
        m_last_anim_time = std::chrono::steady_clock::now();
        mark_needs_paint();
    };
    m_tap.on_tap = [this](const PointerEvent& ev) {
        m_arena_tap_active = false;
        m_state.is_pressed = false;
        if (ev.is_touch()) {
            m_state.is_hovered = false;
            is_hovered = false;
        }
        m_last_anim_time = std::chrono::steady_clock::now();
        if (!m_state.is_disabled) {
            if (ev.is_touch()) Window::trigger_haptic_global(HapticFeedbackKind::SelectionClick);
            select();
        } else mark_needs_paint();
    };
    m_tap.on_tap_cancel = [this]() {
        m_arena_tap_active = false;
        if (m_state.is_pressed) {
            m_state.is_pressed = false;
            m_last_anim_time = std::chrono::steady_clock::now();
            mark_needs_paint();
        }
    };
    add_recognizer(&m_tap);

    on_pointer_enter = [this](PointerEvent&) {
        if (!m_state.is_disabled) {
            m_state.is_hovered = true;
            is_hovered = true;
            m_last_anim_time = std::chrono::steady_clock::now();
            mark_needs_paint();
        }
    };
    on_pointer_exit = [this](PointerEvent&) {
        if (!m_state.is_disabled) {
            m_state.is_hovered = false;
            m_state.is_pressed = false;
            is_hovered = false;
            m_last_anim_time = std::chrono::steady_clock::now();
            mark_needs_paint();
        }
    };
    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        m_state.is_hovered = false;
        m_state.is_pressed = false;
        is_hovered = false;
        m_last_anim_time = std::chrono::steady_clock::now();
        mark_needs_paint();
    };
    on_pointer_down = [this](PointerEvent& ev) {
        if (m_arena_tap_active) return;
        if (!m_state.is_disabled && ev.button == PointerButton::Primary) {
            m_state.is_pressed = true;
            m_last_anim_time = std::chrono::steady_clock::now();
            mark_needs_paint();
        }
    };
    on_pointer_up = [this](PointerEvent& ev) {
        if (m_arena_tap_active) return;
        if (!m_state.is_disabled && ev.button == PointerButton::Primary && m_state.is_pressed) {
            m_state.is_pressed = false;
            m_last_anim_time = std::chrono::steady_clock::now();
            select();
        }
    };
    on_key_event = [this](const KeyEvent& ev) -> KeyEventResult {
        if (ev.is_down() && !m_state.is_disabled) {
            if (ev.logical_key == LogicalKey::space ||
                ev.logical_key == LogicalKey::enter ||
                ev.logical_key == LogicalKey::numpad_enter) {
                select();
                return KeyEventResult::Handled;
            }
        }
        return KeyEventResult::Ignored;
    };
}

void RenderRadioButton::update_animations() {
    auto now = std::chrono::steady_clock::now();
    float target_hover = m_state.is_hovered ? 1.0f : 0.0f;
    float target_press = m_state.is_pressed ? 1.0f : 0.0f;
    float target_check = m_data.checked ? 1.0f : 0.0f;

    if (m_last_anim_time.time_since_epoch().count() == 0) {
        m_last_anim_time = now;
        if (std::abs(m_hover_progress - target_hover) > 0.005f ||
            std::abs(m_press_progress - target_press) > 0.005f ||
            std::abs(m_check_progress - target_check) > 0.005f) {
            mark_needs_paint();
        }
        return;
    }
    float dt = std::clamp(std::chrono::duration<float>(now - m_last_anim_time).count(), 0.0f, 0.05f);
    m_last_anim_time = now;

    bool animating = false;
    auto step = [&](float& cur, float tgt, float speed) {
        if (std::abs(cur - tgt) > 0.005f) {
            cur += (tgt - cur) * std::min(1.0f, dt * speed);
            animating = true;
        } else {
            cur = tgt;
        }
    };
    step(m_hover_progress, target_hover, 20.0f);
    step(m_press_progress, target_press, 24.0f);
    step(m_check_progress, target_check, 22.0f);

    if (animating) mark_needs_paint();
}

InputMessageResult RenderRadioCard::handle_input_message(const InputMessage& msg) {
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

void RenderRadioCard::set_checked(bool checked, bool animate) {
    if (m_data.checked == checked && m_initialized) return;
    m_data.checked = checked;
    if (!animate || !m_initialized) {
        m_initialized = true;
        sync_targets_immediate();
    } else {
        update_anim_targets();
    }
    mark_needs_paint();
}

void RenderRadioCard::set_disabled(bool disabled) {
    if (m_state.is_disabled != disabled) {
        m_state.is_disabled = disabled;
        m_data.disabled = disabled;
        is_focusable = !disabled;
        cursor_shape = disabled ? CursorShape::Forbidden : CursorShape::PointingHand;
        if (disabled) {
            m_state.is_hovered = false;
            m_state.is_pressed = false;
            m_reveal_active = false;
            is_hovered = false;
        }
        update_anim_targets();
        mark_needs_paint();
    }
}

void RenderRadioCard::paint(PaintContext& ctx) {
    const Theme& theme = ThemeContext::current();
    auto style = RadioStyleResolver::resolve(m_data, m_state, theme);

    auto now = std::chrono::steady_clock::now();
    float dt = 0.0f;
    if (m_last_tick_time.time_since_epoch().count() != 0) {
        dt = std::clamp(std::chrono::duration<float>(now - m_last_tick_time).count(), 0.0f, 0.1f);
    }
    m_last_tick_time = now;

    bool active = false;
    active |= step_track(m_border_from, m_border_to, m_border_val, m_border_elapsed, kBorderDurSec, dt);
    active |= step_track(m_dot_from, m_dot_to, m_dot_val, m_dot_elapsed, kDotDurSec, dt);
    active |= step_track(m_checked_from, m_checked_to, m_checked_val, m_checked_elapsed, kLabelDurSec, dt);
    if (active) mark_needs_paint();

    const Rect b = bounds();

    // 1. 卡片底色与锐利 1.5px 边框 + Fluent Pointer Reveal
    ctx.draw_rect(b, style.background, style.corner_radius, 0.0f);
    const Color border_col = lerp_color(style.border_idle, style.accent, m_border_val);
    ctx.draw_rect(b, border_col, style.corner_radius, style.border_width);
    if (theme.resolve_pointer_reveal(m_enable_pointer_reveal) && m_reveal_active && !m_state.is_disabled) {
        const Color surf = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.09f} : Color{0.0f, 0.0f, 0.0f, 0.05f};
        const Color edge = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.30f} : Color{0.0f, 0.0f, 0.0f, 0.20f};
        ctx.draw_pointer_reveal(b, m_reveal_pos, 72.0f, surf, edge, style.corner_radius, style.border_width);
    }

    // 2. 左上角圆形选中指示点
    if (m_dot_val > 0.01f) {
        const float full_d = style.dot_diameter;
        const float d = full_d * m_dot_val;
        const float cx = std::round(b.min_x + style.dot_margin + full_d * 0.5f);
        const float cy = std::round(b.min_y + style.dot_margin + full_d * 0.5f);
        const Rect dot_rect = Rect::from_xywh(cx - d * 0.5f, cy - d * 0.5f, d, d);

        Color dot_fill = lerp_color(style.dot_bg, style.accent, m_checked_val);
        dot_fill.a *= m_dot_val;
        ctx.draw_rect(dot_rect, dot_fill, d * 0.5f, 0.0f);
        if (m_checked_val < 0.99f) {
            Color dot_border = lerp_color(style.border_idle, style.accent, m_checked_val);
            dot_border.a *= m_dot_val;
            ctx.draw_rect(dot_rect, dot_border, d * 0.5f, 1.2f);
        }
    }

    // 3. 居中图标与整数像素对齐锐利文字
    const bool has_icon = static_cast<bool>(m_data.icon_painter) || !m_data.icon_text.empty();
    const bool has_label = !m_data.label.empty();
    const Color icon_col = lerp_color(style.icon_idle, style.accent, m_checked_val);
    const Color label_col = lerp_color(style.label_idle, style.accent, m_checked_val);

    constexpr float kIconSize = 22.0f;
    constexpr float kIconLabelGap = 4.0f;
    Vec2 label_sz = has_label ? TextMeasure::measure(m_data.label, style.font_size) : Vec2{0.0f, 0.0f};
    float content_h = (has_icon ? kIconSize : 0.0f) +
                      ((has_icon && has_label) ? kIconLabelGap : 0.0f) +
                      (has_label ? label_sz.y : 0.0f);
    float cur_y = std::round(b.min_y + (b.height() - content_h) * 0.5f);

    if (has_icon) {
        Rect icon_rect = Rect::from_xywh(std::round(b.min_x + (b.width() - kIconSize) * 0.5f), cur_y, kIconSize, kIconSize);
        if (m_data.icon_painter) {
            m_data.icon_painter(ctx, icon_rect, icon_col);
        } else {
            Vec2 glyph_sz = TextMeasure::measure(m_data.icon_text, 18.0f);
            ctx.draw_text(m_data.icon_text,
                          PointF{std::round(icon_rect.min_x + (icon_rect.width() - glyph_sz.x) * 0.5f),
                                 std::round(icon_rect.min_y + (icon_rect.height() - glyph_sz.y) * 0.5f)},
                          18.0f, icon_col);
        }
        cur_y = std::round(cur_y + kIconSize + kIconLabelGap);
    }

    if (has_label) {
        float label_x = std::round(b.min_x + (b.width() - label_sz.x) * 0.5f);
        ctx.draw_text(m_data.label, PointF{label_x, cur_y}, style.font_size, label_col);
    }
}

bool RenderRadioCard::step_track(float from, float to, float& val, float& elapsed, float dur, float dt) noexcept {
    if (elapsed < dur) {
        elapsed = std::min(dur, elapsed + dt);
        float t = kEaseCurve.evaluate(elapsed / dur);
        val = from + (to - from) * t;
        return elapsed < dur;
    }
    val = to;
    return false;
}

void RenderRadioCard::sync_targets_immediate() noexcept {
    const float b_target = (!m_state.is_disabled && (m_data.checked || m_state.is_hovered)) ? 1.0f : 0.0f;
    const float c_target = m_data.checked ? 1.0f : 0.0f;
    m_border_from = m_border_to = m_border_val = b_target;
    m_border_elapsed = kBorderDurSec;
    m_dot_from = m_dot_to = m_dot_val = b_target;
    m_dot_elapsed = kDotDurSec;
    m_checked_from = m_checked_to = m_checked_val = c_target;
    m_checked_elapsed = kLabelDurSec;
}

void RenderRadioCard::setup_behavior() {
    m_tap.allow_pointer_predicate = [this](const PointerEvent& ev) {
        return !m_state.is_disabled && ev.button == PointerButton::Primary;
    };
    m_tap.on_tap_down = [this](const PointerEvent&) {
        m_arena_tap_active = true;
        m_state.is_pressed = true;
        mark_needs_paint();
    };
    m_tap.on_tap = [this](const PointerEvent& ev) {
        m_arena_tap_active = false;
        m_state.is_pressed = false;
        if (ev.is_touch()) {
            m_state.is_hovered = false;
            is_hovered = false;
            m_reveal_active = false;
        }
        if (!m_state.is_disabled) {
            if (ev.is_touch()) Window::trigger_haptic_global(HapticFeedbackKind::SelectionClick);
            select();
        } else mark_needs_paint();
    };
    m_tap.on_tap_cancel = [this]() {
        m_arena_tap_active = false;
        if (m_state.is_pressed) {
            m_state.is_pressed = false;
            mark_needs_paint();
        }
    };
    add_recognizer(&m_tap);

    on_pointer_enter = [this](PointerEvent&) {
        if (!m_state.is_disabled) {
            m_state.is_hovered = true;
            is_hovered = true;
            update_anim_targets();
            mark_needs_paint();
        }
    };
    on_pointer_hover = [this](PointerEvent& ev) {
        if (!m_state.is_disabled &&
            ev.device_kind != PointerDeviceKind::Touch &&
            ThemeContext::current().resolve_pointer_reveal(m_enable_pointer_reveal)) {
            m_reveal_pos = ev.local_position;
            m_reveal_active = true;
            mark_needs_paint();
        }
    };
    on_pointer_exit = [this](PointerEvent&) {
        if (!m_state.is_disabled) {
            m_state.is_hovered = false;
            m_state.is_pressed = false;
            m_reveal_active = false;
            is_hovered = false;
            update_anim_targets();
            mark_needs_paint();
        }
    };
    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        m_state.is_hovered = false;
        m_state.is_pressed = false;
        m_reveal_active = false;
        is_hovered = false;
        update_anim_targets();
        mark_needs_paint();
    };
    on_pointer_down = [this](PointerEvent& ev) {
        if (m_arena_tap_active) return;
        if (!m_state.is_disabled && ev.button == PointerButton::Primary) {
            m_state.is_pressed = true;
            mark_needs_paint();
        }
    };
    on_pointer_up = [this](PointerEvent& ev) {
        if (m_arena_tap_active) return;
        if (!m_state.is_disabled && ev.button == PointerButton::Primary && m_state.is_pressed) {
            m_state.is_pressed = false;
            select();
        }
    };
    on_key_event = [this](const KeyEvent& ev) -> KeyEventResult {
        if (ev.is_down() && !m_state.is_disabled) {
            if (ev.logical_key == LogicalKey::space ||
                ev.logical_key == LogicalKey::enter ||
                ev.logical_key == LogicalKey::numpad_enter) {
                select();
                return KeyEventResult::Handled;
            }
        }
        return KeyEventResult::Ignored;
    };
}

} // namespace ktui
