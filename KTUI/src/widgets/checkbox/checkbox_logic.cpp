#include <ktui/widgets/checkbox/checkbox_logic.hpp>
#include <ktui/app/window.hpp>

namespace ktui {

InputMessageResult RenderCheckbox::handle_input_message(const InputMessage& msg) {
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

void RenderCheckbox::set_properties(bool is_chk, std::string lbl, float box_sz, float radius,
                        Color bg_norm, Color bg_chk, Color border_c,
                        Color mark_c, Color txt_c, float font_sz,
                        Fn<void(bool)> on_ch) {
    m_data.label = std::move(lbl);
    m_data.box_size = (box_sz > 0.0f) ? box_sz : 18.0f;
    m_data.corner_radius = (radius >= 0.0f) ? radius : 3.0f;
    m_data.font_size = (font_sz > 0.0f) ? font_sz : 13.0f;
    m_data.on_change = std::move(on_ch);

    m_custom_bg_normal = (bg_norm.r >= 0.0f) ? std::optional<Color>(bg_norm) : std::nullopt;
    m_custom_bg_checked = (bg_chk.r >= 0.0f) ? std::optional<Color>(bg_chk) : std::nullopt;
    m_custom_border = (border_c.r >= 0.0f) ? std::optional<Color>(border_c) : std::nullopt;
    m_custom_check_mark = (mark_c.r >= 0.0f) ? std::optional<Color>(mark_c) : std::nullopt;
    m_custom_text = (txt_c.r >= 0.0f) ? std::optional<Color>(txt_c) : std::nullopt;

    set_checked_internal(is_chk, false);
    mark_needs_layout();
}

void RenderCheckbox::cycle_state() {
    if (m_state.is_disabled) return;

    CheckState next;
    if (m_data.is_three_state) {
        if (m_data.state == CheckState::Unchecked) next = CheckState::Checked;
        else if (m_data.state == CheckState::Checked) next = CheckState::Indeterminate;
        else next = CheckState::Unchecked;
    } else {
        next = (m_data.state == CheckState::Checked) ? CheckState::Unchecked : CheckState::Checked;
    }

    set_state_internal(next, true);

    if (m_data.on_change) {
        m_data.on_change(m_data.state == CheckState::Checked);
    }
    if (m_data.on_state_change) {
        m_data.on_state_change(m_data.state);
    }
}

void RenderCheckbox::perform_layout() {
    auto style = resolve_current_style();
    m_wrapped_lines.clear();
    float label_w = 0.0f;
    float label_h = style.font_size * 1.35f;

    if (!m_data.label.empty()) {
        Vec2 label_sz = TextMeasure::measure(m_data.label, style.font_size);
        float avail_label_w = m_constraints.has_bounded_width()
            ? std::max(40.0f, m_constraints.max_width - style.box_size - style.gap)
            : std::numeric_limits<float>::infinity();
        if (std::isfinite(avail_label_w) && label_sz.x > avail_label_w) {
            m_wrapped_lines = TextMeasure::wrap_lines(m_data.label, style.font_size, avail_label_w);
            float max_lw = 0.0f;
            for (const auto& ln : m_wrapped_lines) {
                max_lw = std::max(max_lw, TextMeasure::measure_width(ln, style.font_size));
            }
            float line_h = std::max(style.font_size * 1.35f, label_sz.y);
            label_w = max_lw + style.gap;
            label_h = static_cast<float>(m_wrapped_lines.size()) * line_h;
        } else {
            label_w = label_sz.x + style.gap;
            label_h = label_sz.y > 0.0f ? label_sz.y : style.font_size * 1.35f;
        }
    }
    float desired_w = style.box_size + label_w;
    float desired_h = std::max(style.box_size, label_h);

    m_size = m_constraints.constrain(Vec2{desired_w, desired_h});
}

void RenderCheckbox::paint(PaintContext& context) {
    // 1. 步进由动效管理器托管的补间驱动器 (无控件私有硬编码算法)
    bool has_active = m_fill_tween.is_active() || m_check_tween.is_active() || m_indeterminate_tween.is_active();
    if (has_active) {
        auto now = std::chrono::steady_clock::now();
        float dt = std::chrono::duration<float>(now - m_last_tick_time).count();
        m_last_tick_time = now;
        if (dt > 0.0f) {
            dt = std::min(dt, 0.1f);
            if (m_fill_tween.is_active()) m_fill_tween.tick(dt);
            if (m_check_tween.is_active()) m_check_tween.tick(dt);
            if (m_indeterminate_tween.is_active()) m_indeterminate_tween.tick(dt);
        }
        if (m_fill_tween.is_active() || m_check_tween.is_active() || m_indeterminate_tween.is_active()) {
            mark_needs_paint();
        }
    }

    auto style = resolve_current_style();

    // 2. 绘制方框
    float box_y = (m_size.y - style.box_size) * 0.5f;
    Rect box_rect = Rect::from_xywh(0.0f, box_y, style.box_size, style.box_size);

    if (style.box_background.a > 0.001f) {
        context.draw_rect(box_rect, style.box_background, style.corner_radius, 0.0f);
    }
    if (style.box_border.a > 0.001f && style.border_width > 0.0f) {
        context.draw_rect(box_rect, style.box_border, style.corner_radius, style.border_width);
    }

    // 3. 绘制对勾生长动效 (Checkmark Path Tracing 严格遵循 CUI 几何比例与 EaseOutCubic 曲线)
    float check_factor = m_check_tween.current_value();
    if (check_factor > 0.001f) {
        float scale = style.box_size / 18.0f;
        PointF p1{box_rect.min_x + 4.6f * scale, box_rect.min_y + 9.4f * scale};
        PointF p2{box_rect.min_x + 7.6f * scale, box_rect.min_y + 12.3f * scale};
        PointF p3{box_rect.min_x + 13.4f * scale, box_rect.min_y + 6.0f * scale};

        float len1 = std::hypot(p2.x - p1.x, p2.y - p1.y);
        float len2 = std::hypot(p3.x - p2.x, p3.y - p2.y);
        float total = len1 + len2;
        float draw_len = total * check_factor;

        if (check_factor >= 0.999f) {
            PaintContext::OffsetScope scope(context, Vec2{box_rect.min_x, box_rect.min_y});
            Path path;
            path.move_to(4.6f * scale, 9.4f * scale);
            path.line_to(7.6f * scale, 12.3f * scale);
            path.line_to(13.4f * scale, 6.0f * scale);
            context.draw_path_stroke(path, style.check_mark, style.stroke_width);
        } else if (draw_len <= len1) {
            float seg_t = len1 > 0.0f ? draw_len / len1 : 1.0f;
            PointF cur_pt{p1.x + (p2.x - p1.x) * seg_t, p1.y + (p2.y - p1.y) * seg_t};
            context.draw_line(p1, cur_pt, style.check_mark, style.stroke_width);
        } else {
            context.draw_line(p1, p2, style.check_mark, style.stroke_width);
            float remain = draw_len - len1;
            float seg_t = len2 > 0.0f ? remain / len2 : 1.0f;
            PointF cur_pt{p2.x + (p3.x - p2.x) * seg_t, p2.y + (p3.y - p2.y) * seg_t};
            context.draw_line(p2, cur_pt, style.check_mark, style.stroke_width);
        }
    }

    // 4. 绘制半选横杠动效 (Indeterminate Bar: 从中心向两侧平滑展开)
    float ind_factor = m_indeterminate_tween.current_value();
    if (ind_factor > 0.001f) {
        float scale = style.box_size / 18.0f;
        float half_w = 4.5f * scale * ind_factor;
        float cx = box_rect.min_x + box_rect.width() * 0.5f;
        float cy = box_rect.min_y + box_rect.height() * 0.5f;
        float bar_h = std::max(2.0f, 3.0f * scale);
        context.draw_rect(Rect::from_xywh(cx - half_w, cy - bar_h * 0.5f, half_w * 2.0f, bar_h),
                          style.check_mark, 1.0f, 0.0f);
    }

    // 5. 绘制标签文字 (窄屏支持自动折行，并施加裁剪防止溢出边界)
    if (!m_data.label.empty()) {
        float text_x = style.box_size + style.gap;
        context.push_clip(bounds(), 0.0f);
        if (m_wrapped_lines.size() > 1) {
            float line_h = std::max(style.font_size * 1.35f, TextMeasure::measure("Hg", style.font_size).y);
            float total_h = static_cast<float>(m_wrapped_lines.size()) * line_h;
            float y = std::max(0.0f, (m_size.y - total_h) * 0.5f);
            for (const auto& ln : m_wrapped_lines) {
                context.draw_text(ln, PointF{text_x, y}, style.font_size, style.text);
                y += line_h;
            }
        } else {
            float text_y = std::max(0.0f, (m_size.y - style.font_size * 1.35f) * 0.5f);
            context.draw_text(m_data.label, PointF{text_x, text_y}, style.font_size, style.text);
        }
        context.pop_clip();
    }
}

void RenderCheckbox::apply_custom_overrides(std::optional<Color> bg_normal,
                                std::optional<Color> bg_checked,
                                std::optional<Color> border,
                                std::optional<Color> check_mark,
                                std::optional<Color> txt,
                                std::optional<float> box_sz,
                                std::optional<float> radius,
                                std::optional<float> font_sz) {
    m_custom_bg_normal = bg_normal;
    m_custom_bg_checked = bg_checked;
    m_custom_border = border;
    m_custom_check_mark = check_mark;
    m_custom_text = txt;
    m_custom_box_size = box_sz;
    m_custom_radius = radius;
    m_custom_font_size = font_sz;
}

void RenderCheckbox::set_state_internal(CheckState st, bool animate) {
    if (m_data.state == st) return;
    m_data.state = st;

    if (animate) {
        float fill_target = (st == CheckState::Unchecked) ? 0.0f : 1.0f;
        float check_target = (st == CheckState::Checked) ? 1.0f : 0.0f;
        float ind_target = (st == CheckState::Indeterminate) ? 1.0f : 0.0f;

        m_fill_tween.start(m_fill_tween.current_value(), fill_target, 0.16f, Easing::EaseOutQuad);
        m_check_tween.start(m_check_tween.current_value(), check_target, 0.22f, Easing::EaseOutCubic);
        m_indeterminate_tween.start(m_indeterminate_tween.current_value(), ind_target, 0.18f, Easing::EaseOutQuad);
    } else {
        float fill_val = (st == CheckState::Unchecked) ? 0.0f : 1.0f;
        float check_val = (st == CheckState::Checked) ? 1.0f : 0.0f;
        float ind_val = (st == CheckState::Indeterminate) ? 1.0f : 0.0f;
        m_fill_tween.start(fill_val, fill_val, 0.0001f); m_fill_tween.stop();
        m_check_tween.start(check_val, check_val, 0.0001f); m_check_tween.stop();
        m_indeterminate_tween.start(ind_val, ind_val, 0.0001f); m_indeterminate_tween.stop();
    }

    m_last_tick_time = std::chrono::steady_clock::now();
    mark_needs_paint();
}

void RenderCheckbox::setup_behavior() {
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
        }
        if (!m_state.is_disabled) {
            if (ev.is_touch()) Window::trigger_haptic_global(HapticFeedbackKind::SelectionClick);
            cycle_state();
        } else {
            mark_needs_paint();
        }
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
            mark_needs_paint();
        }
    };

    on_pointer_exit = [this](PointerEvent&) {
        m_state.is_hovered = false;
        m_state.is_pressed = false;
        mark_needs_paint();
    };

    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        m_state.is_hovered = false;
        m_state.is_pressed = false;
        mark_needs_paint();
    };

    on_pointer_down = [this](PointerEvent& ev) {
        if (m_arena_tap_active) return;
        if (ev.button == PointerButton::Primary && !m_state.is_disabled) {
            m_state.is_pressed = true;
            if (ev.device_kind != PointerDeviceKind::Touch) {
                cycle_state();
            } else {
                mark_needs_paint();
            }
        }
    };

    on_pointer_up = [this](PointerEvent& ev) {
        if (m_arena_tap_active) return;
        if (ev.button == PointerButton::Primary && !m_state.is_disabled) {
            const bool was_pressed = m_state.is_pressed;
            m_state.is_pressed = false;
            if (ev.device_kind == PointerDeviceKind::Touch && was_pressed) {
                m_state.is_hovered = false;
                cycle_state();
            } else {
                mark_needs_paint();
            }
        }
    };

    on_focus = [this](FocusEvent& ev) {
        m_state.is_focused = ev.gained_focus;
        mark_needs_paint();
    };

    on_key_event = [this](const KeyEvent& ev) -> KeyEventResult {
        if (!m_state.is_disabled && ev.is_down()) {
            // 空格键或回车键切换
            if (ev.logical_key == LogicalKey::space ||
                ev.logical_key == LogicalKey::enter ||
                ev.logical_key == LogicalKey::numpad_enter) {
                cycle_state();
                return KeyEventResult::Handled;
            }
        }
        return KeyEventResult::Ignored;
    };
}

} // namespace ktui
