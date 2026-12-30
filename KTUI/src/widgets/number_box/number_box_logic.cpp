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
    const int new_precision = std::clamp(precision, 0, 6);
    const bool precision_changed = (m_precision != new_precision);
    m_precision = new_precision;
    m_accepts_expression = accepts_expression;
    if (m_spin_mode != spin_mode) m_spin_mode = spin_mode;
    if (m_placeholder != placeholder) m_placeholder = placeholder;
    if (m_header != header) { m_header = header; mark_needs_layout(); }
    if (std::abs(m_width - width) > 0.001f) { m_width = width; mark_needs_layout(); }
    if (m_disabled != disabled) m_disabled = disabled;
    m_on_value_changed = std::move(on_value_changed);

    double clamped = clamp_and_round(value);
    if (!m_initialized || std::abs(m_value - clamped) > 1e-9 || precision_changed) {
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
    const Theme& theme = ThemeContext::current();
    NumberBoxData d{m_value, m_minimum, m_maximum, m_small_change, m_large_change,
                    m_precision, m_accepts_expression, m_spin_mode, m_placeholder,
                    m_header, m_width, m_disabled};
    if (m_style) {
        m_metrics = m_style->layout(d, m_constraints, theme);
        set_size(m_metrics.size);
    } else {
        float w = (m_width > 0.0f) ? m_width : 180.0f;
        float header_h = m_header.empty() ? 0.0f : 22.0f;
        Vec2 sz = m_constraints.constrain(Vec2{w, header_h + 32.0f});
        m_metrics.size = sz;
        m_metrics.header_height = header_h;
        m_metrics.input_height = std::max(28.0f, sz.y - header_h);
        m_metrics.box_rect = Rect::from_xywh(0.0f, header_h, sz.x, m_metrics.input_height);
        float half_h = std::floor((m_metrics.box_rect.height() - 4.0f) * 0.5f);
        m_metrics.up_button_rect = Rect::from_xywh(m_metrics.box_rect.max_x - 28.0f, m_metrics.box_rect.min_y + 2.0f, 25.0f, half_h);
        m_metrics.down_button_rect = Rect::from_xywh(m_metrics.box_rect.max_x - 28.0f, m_metrics.box_rect.min_y + 2.0f + half_h, 25.0f, half_h);
        set_size(sz);
    }
    if (m_input) {
        m_input->layout(BoxConstraints::tight(Vec2{size().x, m_metrics.input_height}), false);
        m_input->set_offset(Vec2{0.0f, m_metrics.header_height});
    }
}

void RenderNumberBox::paint(PaintContext& ctx) {
    const Theme& theme = ThemeContext::current();
    NumberBoxData d{m_value, m_minimum, m_maximum, m_small_change, m_large_change,
                    m_precision, m_accepts_expression, m_spin_mode, m_placeholder,
                    m_header, m_width, m_disabled};
    NumberBoxInteractiveState st{};
    st.is_disabled = m_disabled;
    st.spin_visible = spin_buttons_visible();
    st.hover_spin = m_hover_spin;
    st.press_spin = m_press_spin;
    st.at_max = (m_value >= m_maximum - 1e-9);
    st.at_min = (m_value <= m_minimum + 1e-9);

    if (m_style) {
        m_style->paint_header(ctx, size(), d, st, theme);
    }

    if (m_input) {
        PaintContext::OffsetScope scope(ctx, m_input->offset());
        m_input->paint(ctx);
    }

    if (m_style && st.spin_visible) {
        m_style->paint_spin_buttons(ctx, m_metrics, d, st, theme);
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
    const WeakBoxRef<RenderNumberBox> self(this);
    m_input->set_properties(
        m_text, m_placeholder,
        32.0f, 4.0f,
        EdgeInsets{6.0f, spin_buttons_visible() ? 34.0f : 10.0f, 6.0f, 10.0f},
        Color{-1, -1, -1, -1}, Color{-1, -1, -1, -1}, Color{-1, -1, -1, -1},
        Color{-1, -1, -1, -1}, Color{-1, -1, -1, -1}, 13.5f,
        [self](const std::string& updated) {
            auto* nb = self.get();
            if (!nb) return;
            std::string filtered = nb->filter_numeric_text(updated);
            if (filtered != updated) {
                nb->m_input->set_text(filtered);
            }
            nb->m_text = std::move(filtered);
            nb->m_editing = true;
            nb->mark_needs_paint();
        },
        [self](const std::string&) {
            if (auto* nb = self.get()) nb->commit_text_if_editing();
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
    const WeakBoxRef<RenderNumberBox> self(this);
    auto orig_enter = m_input->on_pointer_enter;
    auto orig_exit = m_input->on_pointer_exit;
    auto orig_hover = m_input->on_pointer_hover;
    auto orig_scroll = m_input->on_pointer_scroll;
    auto orig_down = m_input->on_pointer_down;
    auto orig_up = m_input->on_pointer_up;
    auto orig_cancel = m_input->on_pointer_cancel;
    auto orig_focus = m_input->on_focus;
    auto orig_key = m_input->on_key_event;

    m_input->on_pointer_enter = [self, orig_enter](PointerEvent& e) {
        if (!self) return;
        if (orig_enter) orig_enter(e);
        if (auto* nb = self.get()) {
            nb->update_input_padding();
            nb->mark_needs_paint();
        }
    };

    m_input->on_pointer_exit = [self, orig_exit](PointerEvent& e) {
        auto* nb = self.get();
        if (!nb) return;
        nb->m_hover_spin = SpinPart::None;
        nb->m_press_spin = SpinPart::None;
        if (orig_exit) orig_exit(e);
        if (auto* cur = self.get()) {
            cur->update_input_padding();
            cur->mark_needs_paint();
        }
    };

    m_input->on_pointer_hover = [self, orig_hover](PointerEvent& e) {
        auto* nb = self.get();
        if (!nb || nb->m_disabled) return;
        SpinPart hp = SpinPart::None;
        if (nb->spin_buttons_visible()) {
            if (nb->input_local_up_rect().contains(e.local_position)) hp = SpinPart::Up;
            else if (nb->input_local_down_rect().contains(e.local_position)) hp = SpinPart::Down;
        }
        if (hp != nb->m_hover_spin) {
            nb->m_hover_spin = hp;
            nb->m_input->cursor_shape = (hp != SpinPart::None) ? CursorShape::PointingHand : CursorShape::IBeam;
            nb->mark_needs_paint();
        }
        if (orig_hover) orig_hover(e);
    };

    m_input->on_pointer_scroll = [self, orig_scroll](PointerEvent& e) {
        auto* nb = self.get();
        if (!nb || nb->m_disabled) return;
        if (nb->m_input->state().is_focused) {
            nb->step(e.delta.y > 0.0f ? -nb->m_small_change : nb->m_small_change);
            e.stop_propagation();
            return;
        }
        if (orig_scroll) orig_scroll(e);
    };

    auto hit_spin = [self](const PointerEvent& e) -> SpinPart {
        auto* nb = self.get();
        if (!nb || nb->m_disabled || e.button != PointerButton::Primary || !nb->spin_buttons_visible()) {
            return SpinPart::None;
        }
        Rect up_hit = e.is_touch()
            ? touch::expand_hit_rect(nb->input_local_up_rect(), touch::kCompactTargetSize)
            : nb->input_local_up_rect();
        Rect down_hit = e.is_touch()
            ? touch::expand_hit_rect(nb->input_local_down_rect(), touch::kCompactTargetSize)
            : nb->input_local_down_rect();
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
    m_spin_tap.on_tap_down = [self, hit_spin](const PointerEvent& e) {
        auto* nb = self.get();
        if (!nb) return;
        nb->m_arena_spin_active = true;
        nb->m_press_spin = hit_spin(e);
        if (!e.is_touch()) {
            if (nb->m_press_spin == SpinPart::Up) nb->step(nb->m_small_change);
            else if (nb->m_press_spin == SpinPart::Down) nb->step(-nb->m_small_change);
        }
        if (auto* cur = self.get()) cur->mark_needs_paint();
    };
    m_spin_tap.on_tap = [self, hit_spin](const PointerEvent& e) {
        auto* nb = self.get();
        if (!nb) return;
        nb->m_arena_spin_active = false;
        SpinPart p = nb->m_press_spin;
        nb->m_press_spin = SpinPart::None;
        if (e.is_touch()) {
            nb->m_hover_spin = SpinPart::None;
            if (p != SpinPart::None && hit_spin(e) == p) {
                Window::trigger_haptic_global(HapticFeedbackKind::SelectionClick);
                nb->step(p == SpinPart::Up ? nb->m_small_change : -nb->m_small_change);
            }
        }
        if (auto* cur = self.get()) cur->mark_needs_paint();
    };
    m_spin_tap.on_tap_cancel = [self]() {
        auto* nb = self.get();
        if (!nb) return;
        nb->m_arena_spin_active = false;
        if (nb->m_press_spin != SpinPart::None) {
            nb->m_press_spin = SpinPart::None;
            nb->mark_needs_paint();
        }
    };
    m_input->add_recognizer(&m_spin_tap);

    m_input->on_pointer_down = [self, orig_down](PointerEvent& e) {
        auto* nb = self.get();
        if (!nb || nb->m_disabled || nb->m_arena_spin_active) return;
        if (e.button == PointerButton::Primary && nb->spin_buttons_visible()) {
            if (nb->input_local_up_rect().contains(e.local_position)) {
                nb->m_press_spin = SpinPart::Up;
                nb->step(nb->m_small_change);
                return;
            }
            if (nb->input_local_down_rect().contains(e.local_position)) {
                nb->m_press_spin = SpinPart::Down;
                nb->step(-nb->m_small_change);
                return;
            }
        }
        if (orig_down) orig_down(e);
    };

    m_input->on_pointer_up = [self, orig_up](PointerEvent& e) {
        auto* nb = self.get();
        if (!nb || nb->m_arena_spin_active) return;
        if (nb->m_press_spin != SpinPart::None) {
            nb->m_press_spin = SpinPart::None;
            nb->mark_needs_paint();
            return;
        }
        if (orig_up) orig_up(e);
    };

    m_input->on_pointer_cancel = [self, orig_cancel](PointerEvent& e) {
        auto* nb = self.get();
        if (!nb) return;
        nb->m_arena_spin_active = false;
        if (nb->m_hover_spin != SpinPart::None || nb->m_press_spin != SpinPart::None) {
            nb->m_hover_spin = SpinPart::None;
            nb->m_press_spin = SpinPart::None;
            nb->mark_needs_paint();
        }
        if (orig_cancel) orig_cancel(e);
    };

    m_input->on_focus = [self, orig_focus](FocusEvent& e) {
        if (!self) return;
        if (orig_focus) orig_focus(e);
        auto* nb = self.get();
        if (!nb) return;
        if (!nb->m_disabled) {
            if (e.gained_focus) {
                nb->m_input->select_all();
            } else {
                nb->commit_text_if_editing();
            }
            if (auto* cur = self.get()) {
                cur->update_input_padding();
                cur->mark_needs_paint();
            }
        }
    };

    m_input->on_key_event = [self, orig_key](const KeyEvent& e) -> KeyEventResult {
        auto* nb = self.get();
        if (!nb || nb->m_disabled) return KeyEventResult::Ignored;
        if (e.is_down_or_repeat()) {
            if (e.logical_key == LogicalKey::arrow_up) {
                nb->step(nb->m_small_change);
                return KeyEventResult::Handled;
            }
            if (e.logical_key == LogicalKey::arrow_down) {
                nb->step(-nb->m_small_change);
                return KeyEventResult::Handled;
            }
            if (e.logical_key == LogicalKey::page_up) {
                nb->step(nb->m_large_change);
                return KeyEventResult::Handled;
            }
            if (e.logical_key == LogicalKey::page_down) {
                nb->step(-nb->m_large_change);
                return KeyEventResult::Handled;
            }
        }
        return orig_key ? orig_key(e) : KeyEventResult::Ignored;
    };
}

} // namespace ktui
