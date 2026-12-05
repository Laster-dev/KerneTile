#include <ktui/widgets/password_box/password_box_logic.hpp>
#include <ktui/app/window.hpp>

namespace ktui {

void RenderPasswordBox::set_properties(const std::string& password,
                        const std::string& placeholder,
                        const std::string& header,
                        PasswordRevealMode reveal_mode,
                        size_t max_length,
                        float width,
                        bool disabled,
                        Fn<void(const std::string&)> on_change,
                        Fn<void(const std::string&)> on_submit) {
    m_max_length = max_length;
    std::string clamped = clamp_length(password);
    if (m_password != clamped) m_password = std::move(clamped);
    if (m_placeholder != placeholder) m_placeholder = placeholder;
    if (m_header != header) { m_header = header; mark_needs_layout(); }
    if (m_reveal_mode != reveal_mode) m_reveal_mode = reveal_mode;
    if (std::abs(m_width - width) > 0.001f) { m_width = width; mark_needs_layout(); }
    if (m_disabled != disabled) {
        m_disabled = disabled;
        if (disabled) m_peeking = false;
    }
    m_on_change = std::move(on_change);
    m_on_submit = std::move(on_submit);

    sync_input_properties();
    mark_needs_paint();
}

InputMessageResult RenderPasswordBox::handle_input_message(const InputMessage& msg) {
    switch (msg.kind) {
        case InputMessageKind::Pointer:    return route_pointer_input(msg);
        case InputMessageKind::Keyboard:   return route_keyboard_input(msg);
        case InputMessageKind::TextInput:
            return m_input ? m_input->handle_input_message(msg) : route_text_input(msg);
        case InputMessageKind::Focus:      return route_focus_input(msg);
        case InputMessageKind::Semantics:  return route_semantics_input(msg);
        case InputMessageKind::SystemBack:
            if (msg.back_phase == SystemBackPhase::Commit && m_peeking) {
                m_peeking = false;
                if (m_input) m_input->set_password_revealed(is_revealing());
                mark_needs_paint();
                return InputMessageResult::Handled;
            }
            return route_system_back_input(msg);
        case InputMessageKind::DragDrop:
            return m_input ? m_input->handle_input_message(msg) : route_drag_drop_input(msg);
    }
    return InputMessageResult::Ignored;
}

void RenderPasswordBox::perform_layout() {
    float w = (m_width > 0.0f) ? m_width : 240.0f;
    float header_h = m_header.empty() ? 0.0f : 22.0f;
    set_size(m_constraints.constrain(Vec2{w, header_h + 32.0f}));
    if (m_input) {
        float box_h = std::max(28.0f, size().y - header_h);
        m_input->layout(BoxConstraints::tight(Vec2{size().x, box_h}), false);
        m_input->set_offset(Vec2{0.0f, header_h});
    }
}

void RenderPasswordBox::paint(PaintContext& ctx) {
    const Theme& theme = ThemeContext::current();
    const auto resolved_style = PasswordBoxStyleResolver::resolve(theme);

    if (!m_header.empty()) {
        Color text_col = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, m_disabled ? 0.36f : 0.96f}
                                       : Color{0.0f, 0.0f, 0.0f, m_disabled ? 0.36f : 0.90f};
        ctx.draw_text(m_header, PointF{0.0f, 2.0f}, 13.0f, text_col);
    }

    if (m_input) {
        PaintContext::OffsetScope scope(ctx, m_input->offset());
        m_input->paint(ctx);
    }

    // 右侧眼睛按住窥视按钮 (复用 fluent_icons::kEye)
    if (has_reveal_button()) {
        Rect er = eye_button_rect();
        if (m_peeking) {
            Color bg_p = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.09f} : Color{0.0f, 0.0f, 0.0f, 0.06f};
            ctx.draw_rect(er, bg_p, 4.0f, 0.0f);
        } else if (m_eye_hovered) {
            Color bg_h = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.06f} : Color{0.0f, 0.0f, 0.0f, 0.04f};
            ctx.draw_rect(er, bg_h, 4.0f, 0.0f);
        }
        Color ic = m_peeking
            ? resolved_style.accent
            : (theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.78f} : Color{0.0f, 0.0f, 0.0f, 0.68f});
        fluent_icons::draw_centered(ctx, fluent_icons::kEye, er, 15.0f, ic);
    }
}

std::string RenderPasswordBox::clamp_length(const std::string& raw) const {
    if (m_max_length == 0) return raw;
    size_t count = 0;
    size_t i = 0;
    while (i < raw.size()) {
        if ((static_cast<unsigned char>(raw[i]) & 0xC0) != 0x80) {
            if (count >= m_max_length) return raw.substr(0, i);
            ++count;
        }
        ++i;
    }
    return raw;
}

void RenderPasswordBox::sync_input_properties() {
    if (!m_input) return;
    m_input->set_properties(
        m_password, m_placeholder,
        32.0f, 4.0f,
        EdgeInsets{6.0f, has_reveal_button() ? 36.0f : 10.0f, 6.0f, 10.0f},
        Color{-1, -1, -1, -1}, Color{-1, -1, -1, -1}, Color{-1, -1, -1, -1},
        Color{-1, -1, -1, -1}, Color{-1, -1, -1, -1}, 13.5f,
        [this](const std::string& updated) {
            std::string clamped = clamp_length(updated);
            if (clamped != updated) {
                m_input->set_text(clamped);
            }
            m_password = std::move(clamped);
            update_input_padding();
            mark_needs_paint();
            if (m_on_change) m_on_change(m_password);
        },
        [this](const std::string& submitted) {
            if (m_on_submit) m_on_submit(submitted);
        });
    m_input->set_is_password(true);
    m_input->set_password_revealed(is_revealing());
    m_input->set_show_reveal_button(false);
    m_input->set_disabled(m_disabled);
}

void RenderPasswordBox::setup_input_bridge() {
    auto alive = alive_token();
    auto orig_hover = m_input->on_pointer_hover;
    auto orig_exit = m_input->on_pointer_exit;
    auto orig_down = m_input->on_pointer_down;
    auto orig_up = m_input->on_pointer_up;
    auto orig_cancel = m_input->on_pointer_cancel;
    auto orig_focus = m_input->on_focus;

    auto hit_eye = [this, alive](const PointerEvent& e) -> bool {
        if (alive.expired() || m_disabled || e.button != PointerButton::Primary || !has_reveal_button()) return false;
        Rect eye_hit = e.is_touch()
            ? touch::expand_hit_rect(input_local_eye_rect(), touch::kMinTargetSize)
            : input_local_eye_rect();
        return eye_hit.contains(e.local_position);
    };

    m_input->set_touch_tap_exclude_predicate([hit_eye](const PointerEvent& e) {
        return hit_eye(e);
    });
    m_eye_tap.allow_pointer_predicate = hit_eye;
    m_eye_tap.on_tap_down = [this, alive](const PointerEvent& e) {
        if (alive.expired()) return;
        m_arena_eye_active = true;
        m_peeking = true;
        if (e.is_touch()) Window::trigger_haptic_global(HapticFeedbackKind::SelectionClick);
        m_input->set_password_revealed(true);
        mark_needs_paint();
    };
    m_eye_tap.on_tap = [this, alive](const PointerEvent&) {
        if (alive.expired()) return;
        m_arena_eye_active = false;
        m_peeking = false;
        m_input->set_password_revealed(is_revealing());
        mark_needs_paint();
    };
    m_eye_tap.on_tap_cancel = [this, alive]() {
        if (alive.expired()) return;
        m_arena_eye_active = false;
        if (m_peeking) {
            m_peeking = false;
            m_input->set_password_revealed(is_revealing());
            mark_needs_paint();
        }
    };
    m_input->add_recognizer(&m_eye_tap);

    m_input->on_pointer_hover = [this, alive, orig_hover](PointerEvent& e) {
        if (alive.expired()) return;
        if (!m_disabled && !e.is_touch()) {
            bool eh = has_reveal_button() && input_local_eye_rect().contains(e.local_position);
            if (eh != m_eye_hovered) {
                m_eye_hovered = eh;
                m_input->cursor_shape = eh ? CursorShape::PointingHand : CursorShape::IBeam;
                mark_needs_paint();
            }
        }
        if (orig_hover) orig_hover(e);
    };

    m_input->on_pointer_exit = [this, alive, orig_exit](PointerEvent& e) {
        if (alive.expired()) return;
        if (m_eye_hovered || m_peeking) {
            m_eye_hovered = false;
            m_peeking = false;
            m_input->set_password_revealed(is_revealing());
            mark_needs_paint();
        }
        if (orig_exit) orig_exit(e);
    };

    m_input->on_pointer_down = [this, alive, orig_down](PointerEvent& e) {
        if (alive.expired() || m_disabled) return;
        if (m_arena_eye_active) return;
        Rect eye_hit = e.is_touch()
            ? touch::expand_hit_rect(input_local_eye_rect(), touch::kMinTargetSize)
            : input_local_eye_rect();
        if (e.button == PointerButton::Primary && has_reveal_button() &&
            eye_hit.contains(e.local_position)) {
            m_peeking = true;
            m_input->set_password_revealed(true);
            mark_needs_paint();
            return;
        }
        if (orig_down) orig_down(e);
    };

    m_input->on_pointer_up = [this, alive, orig_up](PointerEvent& e) {
        if (alive.expired()) return;
        if (m_arena_eye_active) return;
        if (m_peeking) {
            m_peeking = false;
            m_input->set_password_revealed(is_revealing());
            mark_needs_paint();
            return;
        }
        if (orig_up) orig_up(e);
    };

    m_input->on_pointer_cancel = [this, alive, orig_cancel](PointerEvent& e) {
        if (alive.expired()) return;
        m_arena_eye_active = false;
        if (m_eye_hovered || m_peeking) {
            m_eye_hovered = false;
            m_peeking = false;
            m_input->set_password_revealed(is_revealing());
            mark_needs_paint();
        }
        if (orig_cancel) orig_cancel(e);
    };

    m_input->on_focus = [this, alive, orig_focus](FocusEvent& e) {
        if (alive.expired()) return;
        if (orig_focus) orig_focus(e);
        if (alive.expired()) return;
        if (!e.gained_focus && m_peeking) {
            m_peeking = false;
            m_input->set_password_revealed(is_revealing());
        }
        mark_needs_paint();
    };
}

} // namespace ktui
