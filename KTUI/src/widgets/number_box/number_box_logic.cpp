#include <ktui/widgets/number_box/number_box_logic.hpp>
#include <ktui/app/window.hpp>

namespace ktui {

InputMessageResult RenderNumberBox::handle_input_message(const InputMessage& msg) {
    switch (msg.kind) {
        case InputMessageKind::Pointer:    return route_pointer_input(msg);
        case InputMessageKind::Keyboard:   return route_keyboard_input(msg);
        case InputMessageKind::TextInput:
            return m_input ? m_input->handle_input_message(msg) : route_text_input(msg);
        case InputMessageKind::Focus:      return route_focus_input(msg);
        case InputMessageKind::Semantics:  return route_semantics_input(msg);
        case InputMessageKind::SystemBack: return route_system_back_input(msg);
        case InputMessageKind::DragDrop:
            return m_input ? m_input->handle_input_message(msg) : route_drag_drop_input(msg);
    }
    return InputMessageResult::Ignored;
}

void RenderNumberBox::set_properties(double value,
                        double minimum,
                        double maximum,
                        double small_change,
                        double large_change,
                        int precision,
                        bool accepts_expression,
                        NumberBoxSpinButtonPlacementMode spin_mode,
                        const std::string& placeholder,
                        const std::string& header,
                        float width,
                        bool disabled,
                        Fn<void(double)> on_value_changed) {
    m_minimum = minimum;
    m_maximum = std::max(minimum, maximum);
    m_small_change = std::max(1e-6, small_change);
    m_large_change = std::max(m_small_change, large_change);
    m_precision = std::clamp(precision, 0, 6);
    m_accepts_expression = accepts_expression;
    if (m_spin_mode != spin_mode) m_spin_mode = spin_mode;
    if (m_placeholder != placeholder) m_placeholder = placeholder;
    if (m_header != header) { m_header = header; mark_needs_layout(); }
    if (std::abs(m_width - width) > 0.001f) { m_width = width; mark_needs_layout(); }
    if (m_disabled != disabled) m_disabled = disabled;
    m_on_value_changed = std::move(on_value_changed);

    double clamped = clamp_and_round(value);
    if (!m_initialized || std::abs(m_value - clamped) > 1e-9) {
        m_initialized = true;
        m_value = clamped;
        if (!m_editing) {
            m_text = format_value(m_value);
        }
    }
    sync_input_properties();
    mark_needs_paint();
}

void RenderNumberBox::set_numeric_value(double v) {
    double clamped = clamp_and_round(v);
    if (std::abs(m_value - clamped) > 1e-9) {
        m_value = clamped;
        m_editing = false;
        m_text = format_value(m_value);
        if (m_input) {
            m_input->set_text(m_text);
            m_input->set_cursor_index(m_text.size());
        }
        mark_needs_paint();
    }
}

void RenderNumberBox::perform_layout() {
    float w = (m_width > 0.0f) ? m_width : 180.0f;
    float header_h = m_header.empty() ? 0.0f : 22.0f;
    set_size(m_constraints.constrain(Vec2{w, header_h + 32.0f}));
    if (m_input) {
        float box_h = std::max(28.0f, size().y - header_h);
        m_input->layout(BoxConstraints::tight(Vec2{size().x, box_h}), false);
        m_input->set_offset(Vec2{0.0f, header_h});
    }
}

void RenderNumberBox::paint(PaintContext& ctx) {
    const Theme& theme = ThemeContext::current();

    if (!m_header.empty()) {
        Color text_col = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, m_disabled ? 0.36f : 0.96f}
                                       : Color{0.0f, 0.0f, 0.0f, m_disabled ? 0.36f : 0.90f};
        ctx.draw_text(m_header, PointF{0.0f, 2.0f}, 13.0f, text_col);
    }

    if (m_input) {
        PaintContext::OffsetScope scope(ctx, m_input->offset());
        m_input->paint(ctx);
    }

    // 右侧上下步进按钮 (Fluent Chevron Up / Down SVG)
    if (spin_buttons_visible()) {
        Rect box = box_rect();
        Rect up_r = up_button_rect();
        Rect dn_r = down_button_rect();
        Color div = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.08f} : Color{0.0f, 0.0f, 0.0f, 0.08f};
        ctx.draw_rect(Rect::from_xywh(up_r.min_x - 1.0f, box.min_y + 4.0f, 1.0f, box.height() - 8.0f), div, 0.0f, 0.0f);

        auto paint_spin = [&](Rect r, SpinPart part, bool at_limit, const char* svg) {
            bool hov = (m_hover_spin == part && !at_limit);
            bool prs = (m_press_spin == part && !at_limit);
            float r_top = (part == SpinPart::Up) ? 4.0f : 0.0f;
            float r_bot = (part == SpinPart::Down) ? 4.0f : 0.0f;
            if (prs) {
                Color bg = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.09f} : Color{0.0f, 0.0f, 0.0f, 0.06f};
                ctx.draw_rounded_rect(r, bg, r_top, r_top, r_bot, r_bot);
            } else if (hov) {
                Color bg = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.06f} : Color{0.0f, 0.0f, 0.0f, 0.04f};
                ctx.draw_rounded_rect(r, bg, r_top, r_top, r_bot, r_bot);
            }
            Color ic = theme.is_dark
                ? Color{1.0f, 1.0f, 1.0f, at_limit ? 0.25f : 0.80f}
                : Color{0.0f, 0.0f, 0.0f, at_limit ? 0.25f : 0.72f};
            fluent_icons::draw_centered(ctx, svg, r, 11.0f, ic);
        };

        paint_spin(up_r, SpinPart::Up, m_value >= m_maximum - 1e-9, fluent_icons::kChevronUp);
        paint_spin(dn_r, SpinPart::Down, m_value <= m_minimum + 1e-9, fluent_icons::kChevronDown);
    }
}

std::string RenderNumberBox::filter_numeric_text(const std::string& raw) const {
    std::string allowed;
    allowed.reserve(raw.size());
    for (char c : raw) {
        bool ok = (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '+';
        if (m_accepts_expression && (c == '*' || c == '/' || c == '(' || c == ')' || c == ' ')) ok = true;
        if (ok) allowed.push_back(c);
    }
    return allowed;
}

void RenderNumberBox::sync_input_properties() {
    if (!m_input) return;
    m_input->set_properties(
        m_text, m_placeholder,
        32.0f, 4.0f,
        EdgeInsets{6.0f, spin_buttons_visible() ? 34.0f : 10.0f, 6.0f, 10.0f},
        Color{-1, -1, -1, -1}, Color{-1, -1, -1, -1}, Color{-1, -1, -1, -1},
        Color{-1, -1, -1, -1}, Color{-1, -1, -1, -1}, 13.5f,
        [this](const std::string& updated) {
            std::string filtered = filter_numeric_text(updated);
            if (filtered != updated) {
                m_input->set_text(filtered);
            }
            m_text = std::move(filtered);
            m_editing = true;
            mark_needs_paint();
        },
        [this](const std::string&) {
            commit_text_if_editing();
        });
    m_input->set_disabled(m_disabled);
    TextInputConfiguration cfg;
    cfg.input_type = TextInputType::Number;
    cfg.input_action = TextInputAction::Done;
    cfg.autocorrect = false;
    cfg.enable_suggestions = false;
    m_input->set_text_input_configuration(cfg);
}

void RenderNumberBox::apply_new_value(double raw, bool fire_cb) {
    double next = clamp_and_round(raw);
    bool changed = (std::abs(next - m_value) > 1e-9);
    m_value = next;
    m_editing = false;
    m_text = format_value(m_value);
    if (m_input) {
        m_input->set_text(m_text);
        m_input->set_cursor_index(m_text.size());
    }
    mark_needs_paint();
    if (changed && fire_cb && m_on_value_changed) {
        m_on_value_changed(m_value);
    }
}

void RenderNumberBox::commit_text_if_editing() {
    if (!m_editing) return;
    std::optional<double> parsed;
    if (m_accepts_expression) {
        parsed = detail::NumberBoxExprParser::evaluate(m_text);
    } else {
        char* end = nullptr;
        double v = std::strtod(m_text.c_str(), &end);
        if (end != m_text.c_str() && *end == '\0' && std::isfinite(v)) parsed = v;
    }
    if (parsed.has_value()) {
        apply_new_value(*parsed, true);
    } else {
        // 非法输入回滚到当前有效值
        m_editing = false;
        m_text = format_value(m_value);
        if (m_input) {
            m_input->set_text(m_text);
            m_input->set_cursor_index(m_text.size());
        }
        mark_needs_paint();
    }
}

void RenderNumberBox::setup_input_bridge() {
    auto alive = alive_token();
    auto orig_enter = m_input->on_pointer_enter;
    auto orig_exit = m_input->on_pointer_exit;
    auto orig_hover = m_input->on_pointer_hover;
    auto orig_scroll = m_input->on_pointer_scroll;
    auto orig_down = m_input->on_pointer_down;
    auto orig_up = m_input->on_pointer_up;
    auto orig_cancel = m_input->on_pointer_cancel;
    auto orig_focus = m_input->on_focus;
    auto orig_key = m_input->on_key_event;

    m_input->on_pointer_enter = [this, alive, orig_enter](PointerEvent& e) {
        if (alive.expired()) return;
        if (orig_enter) orig_enter(e);
        if (alive.expired()) return;
        update_input_padding();
        mark_needs_paint();
    };

    m_input->on_pointer_exit = [this, alive, orig_exit](PointerEvent& e) {
        if (alive.expired()) return;
        m_hover_spin = SpinPart::None;
        m_press_spin = SpinPart::None;
        if (orig_exit) orig_exit(e);
        if (alive.expired()) return;
        update_input_padding();
        mark_needs_paint();
    };

    m_input->on_pointer_hover = [this, alive, orig_hover](PointerEvent& e) {
        if (alive.expired() || m_disabled) return;
        SpinPart hp = SpinPart::None;
        if (spin_buttons_visible()) {
            if (input_local_up_rect().contains(e.local_position)) hp = SpinPart::Up;
            else if (input_local_down_rect().contains(e.local_position)) hp = SpinPart::Down;
        }
        if (hp != m_hover_spin) {
            m_hover_spin = hp;
            m_input->cursor_shape = (hp != SpinPart::None) ? CursorShape::PointingHand : CursorShape::IBeam;
            mark_needs_paint();
        }
        if (orig_hover) orig_hover(e);
    };

    m_input->on_pointer_scroll = [this, alive, orig_scroll](PointerEvent& e) {
        if (alive.expired() || m_disabled) return;
        if (m_input->state().is_focused) {
            step(e.delta.y > 0.0f ? -m_small_change : m_small_change);
            e.stop_propagation();
            return;
        }
        if (orig_scroll) orig_scroll(e);
    };

    auto hit_spin = [this, alive](const PointerEvent& e) -> SpinPart {
        if (alive.expired() || m_disabled || e.button != PointerButton::Primary || !spin_buttons_visible()) {
            return SpinPart::None;
        }
        Rect up_hit = e.is_touch()
            ? touch::expand_hit_rect(input_local_up_rect(), touch::kCompactTargetSize)
            : input_local_up_rect();
        Rect down_hit = e.is_touch()
            ? touch::expand_hit_rect(input_local_down_rect(), touch::kCompactTargetSize)
            : input_local_down_rect();
        if (up_hit.contains(e.local_position)) return SpinPart::Up;
        if (down_hit.contains(e.local_position)) return SpinPart::Down;
        return SpinPart::None;
    };

    m_input->set_touch_tap_exclude_predicate([hit_spin](const PointerEvent& e) {
        return hit_spin(e) != SpinPart::None;
    });
    m_spin_tap.allow_pointer_predicate = [hit_spin](const PointerEvent& e) {
        return hit_spin(e) != SpinPart::None;
    };
    m_spin_tap.on_tap_down = [this, alive, hit_spin](const PointerEvent& e) {
        if (alive.expired()) return;
        m_arena_spin_active = true;
        m_press_spin = hit_spin(e);
        if (!e.is_touch()) {
            if (m_press_spin == SpinPart::Up) step(m_small_change);
            else if (m_press_spin == SpinPart::Down) step(-m_small_change);
        }
        mark_needs_paint();
    };
    m_spin_tap.on_tap = [this, alive, hit_spin](const PointerEvent& e) {
        if (alive.expired()) return;
        m_arena_spin_active = false;
        SpinPart p = m_press_spin;
        m_press_spin = SpinPart::None;
        if (e.is_touch()) {
            m_hover_spin = SpinPart::None;
            if (p != SpinPart::None && hit_spin(e) == p) {
                Window::trigger_haptic_global(HapticFeedbackKind::SelectionClick);
                step(p == SpinPart::Up ? m_small_change : -m_small_change);
            }
        }
        mark_needs_paint();
    };
    m_spin_tap.on_tap_cancel = [this, alive]() {
        if (alive.expired()) return;
        m_arena_spin_active = false;
        if (m_press_spin != SpinPart::None) {
            m_press_spin = SpinPart::None;
            mark_needs_paint();
        }
    };
    m_input->add_recognizer(&m_spin_tap);

    m_input->on_pointer_down = [this, alive, orig_down](PointerEvent& e) {
        if (alive.expired() || m_disabled) return;
        if (m_arena_spin_active) return;
        if (e.button == PointerButton::Primary && spin_buttons_visible()) {
            if (input_local_up_rect().contains(e.local_position)) {
                m_press_spin = SpinPart::Up;
                step(m_small_change);
                return;
            }
            if (input_local_down_rect().contains(e.local_position)) {
                m_press_spin = SpinPart::Down;
                step(-m_small_change);
                return;
            }
        }
        if (orig_down) orig_down(e);
    };

    m_input->on_pointer_up = [this, alive, orig_up](PointerEvent& e) {
        if (alive.expired()) return;
        if (m_arena_spin_active) return;
        if (m_press_spin != SpinPart::None) {
            m_press_spin = SpinPart::None;
            mark_needs_paint();
            return;
        }
        if (orig_up) orig_up(e);
    };

    m_input->on_pointer_cancel = [this, alive, orig_cancel](PointerEvent& e) {
        if (alive.expired()) return;
        m_arena_spin_active = false;
        if (m_hover_spin != SpinPart::None || m_press_spin != SpinPart::None) {
            m_hover_spin = SpinPart::None;
            m_press_spin = SpinPart::None;
            mark_needs_paint();
        }
        if (orig_cancel) orig_cancel(e);
    };

    m_input->on_focus = [this, alive, orig_focus](FocusEvent& e) {
        if (alive.expired()) return;
        if (orig_focus) orig_focus(e);
        if (alive.expired()) return;
        if (!m_disabled) {
            if (e.gained_focus) {
                m_input->select_all();
            } else {
                commit_text_if_editing();
            }
            update_input_padding();
            mark_needs_paint();
        }
    };

    m_input->on_key_event = [this, alive, orig_key](const KeyEvent& e) -> KeyEventResult {
        if (alive.expired() || m_disabled) return KeyEventResult::Ignored;
        if (e.is_down_or_repeat()) {
            if (e.logical_key == LogicalKey::arrow_up) {
                step(m_small_change);
                return KeyEventResult::Handled;
            }
            if (e.logical_key == LogicalKey::arrow_down) {
                step(-m_small_change);
                return KeyEventResult::Handled;
            }
            if (e.logical_key == LogicalKey::page_up) {
                step(m_large_change);
                return KeyEventResult::Handled;
            }
            if (e.logical_key == LogicalKey::page_down) {
                step(-m_large_change);
                return KeyEventResult::Handled;
            }
        }
        return orig_key ? orig_key(e) : KeyEventResult::Ignored;
    };
}

} // namespace ktui
