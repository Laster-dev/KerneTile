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
    m_data.max_length = max_length;
    std::string clamped = clamp_length(password);
    if (m_data.password != clamped) m_data.password = std::move(clamped);
    if (m_data.placeholder != placeholder) m_data.placeholder = placeholder;
    if (m_data.header != header) { m_data.header = header; mark_needs_layout(); }
    if (m_data.reveal_mode != reveal_mode) m_data.reveal_mode = reveal_mode;
    if (std::abs(m_data.width - width) > 0.001f) { m_data.width = width; mark_needs_layout(); }
    if (m_data.disabled != disabled) {
        m_data.disabled = disabled;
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
    const Theme& theme = ThemeContext::current();
    if (m_style) {
        m_metrics = m_style->layout(m_data, m_constraints, theme);
        set_size(m_metrics.size);
    } else {
        float w = (m_data.width > 0.0f) ? m_data.width : 240.0f;
        float header_h = m_data.header.empty() ? 0.0f : 22.0f;
        Vec2 sz = m_constraints.constrain(Vec2{w, header_h + 32.0f});
        m_metrics.size = sz;
        m_metrics.header_height = header_h;
        m_metrics.input_height = std::max(28.0f, sz.y - header_h);
        m_metrics.eye_button_rect = Rect::from_xywh(sz.x - 30.0f, header_h + 3.0f, 26.0f, std::max(0.0f, m_metrics.input_height - 6.0f));
        set_size(sz);
    }
    if (m_input) {
        m_input->layout(BoxConstraints::tight(Vec2{size().x, m_metrics.input_height}), false);
        m_input->set_offset(Vec2{0.0f, m_metrics.header_height});
    }
}

void RenderPasswordBox::paint(PaintContext& ctx) {
    const Theme& theme = ThemeContext::current();
    PasswordBoxInteractiveState st{};
    st.is_disabled = m_data.disabled;
    st.is_eye_hovered = m_eye_hovered;
    st.is_peeking = m_peeking;
    st.has_reveal_button = has_reveal_button();

    if (m_style) {
        m_style->paint_header(ctx, size(), m_data, st, theme);
    }

    if (m_input) {
        PaintContext::OffsetScope scope(ctx, m_input->offset());
        m_input->paint(ctx);
    }

    if (m_style && st.has_reveal_button) {
        m_style->paint_reveal_button(ctx, eye_button_rect(), m_data, st, theme);
    }
}

std::string RenderPasswordBox::clamp_length(const std::string& raw) const {
    if (m_data.max_length == 0) return raw;
    size_t count = 0;
    size_t i = 0;
    while (i < raw.size()) {
        if ((static_cast<unsigned char>(raw[i]) & 0xC0) != 0x80) {
            if (count >= m_data.max_length) return raw.substr(0, i);
            ++count;
        }
        ++i;
    }
    return raw;
}

void RenderPasswordBox::sync_input_properties() {
    if (!m_input) return;
    const WeakBoxRef<RenderPasswordBox> self(this);
    m_input->set_properties(
        m_data.password, m_data.placeholder,
        32.0f, 4.0f,
        EdgeInsets{6.0f, has_reveal_button() ? 36.0f : 10.0f, 6.0f, 10.0f},
        Color{-1, -1, -1, -1}, Color{-1, -1, -1, -1}, Color{-1, -1, -1, -1},
        Color{-1, -1, -1, -1}, Color{-1, -1, -1, -1}, 13.5f,
        [self](const std::string& updated) {
            auto* pb = self.get();
            if (!pb) return;
            std::string clamped = pb->clamp_length(updated);
            if (clamped != updated) {
                pb->m_input->set_text(clamped);
            }
            pb->m_data.password = std::move(clamped);
            pb->update_input_padding();
            pb->mark_needs_paint();
            if (pb->m_on_change) pb->m_on_change(pb->m_data.password);
        },
        [self](const std::string& submitted) {
            if (auto* pb = self.get(); pb && pb->m_on_submit) pb->m_on_submit(submitted);
        });
    m_input->set_is_password(true);
    m_input->set_password_revealed(is_revealing());
    m_input->set_show_reveal_button(false);
    m_input->set_disabled(m_data.disabled);
}

void RenderPasswordBox::setup_input_bridge() {
    const WeakBoxRef<RenderPasswordBox> self(this);
    auto orig_hover = m_input->on_pointer_hover;
    auto orig_exit = m_input->on_pointer_exit;
    auto orig_down = m_input->on_pointer_down;
    auto orig_up = m_input->on_pointer_up;
    auto orig_cancel = m_input->on_pointer_cancel;
    auto orig_focus = m_input->on_focus;

    auto hit_eye = [self](const PointerEvent& e) -> bool {
        auto* pb = self.get();
        if (!pb || pb->m_data.disabled || e.button != PointerButton::Primary || !pb->has_reveal_button()) return false;
        Rect eye_hit = e.is_touch()
            ? touch::expand_hit_rect(pb->input_local_eye_rect(), touch::kMinTargetSize)
            : pb->input_local_eye_rect();
        return eye_hit.contains(e.local_position);
    };

    m_input->set_touch_tap_exclude_predicate([hit_eye](const PointerEvent& e) {
        return hit_eye(e);
    });
    m_eye_tap.allow_pointer_predicate = hit_eye;
    m_eye_tap.on_tap_down = [self](const PointerEvent& e) {
        auto* pb = self.get();
        if (!pb) return;
        pb->m_arena_eye_active = true;
        pb->m_peeking = true;
        if (e.is_touch()) Window::trigger_haptic_global(HapticFeedbackKind::SelectionClick);
        pb->m_input->set_password_revealed(true);
        pb->mark_needs_paint();
    };
    m_eye_tap.on_tap = [self](const PointerEvent&) {
        auto* pb = self.get();
        if (!pb) return;
        pb->m_arena_eye_active = false;
        pb->m_peeking = false;
        pb->m_input->set_password_revealed(pb->is_revealing());
        pb->mark_needs_paint();
    };
    m_eye_tap.on_tap_cancel = [self]() {
        auto* pb = self.get();
        if (!pb) return;
        pb->m_arena_eye_active = false;
        if (pb->m_peeking) {
            pb->m_peeking = false;
            pb->m_input->set_password_revealed(pb->is_revealing());
            pb->mark_needs_paint();
        }
    };
    m_input->add_recognizer(&m_eye_tap);

    m_input->on_pointer_hover = [self, orig_hover](PointerEvent& e) {
        auto* pb = self.get();
        if (!pb) return;
        if (!pb->m_data.disabled && !e.is_touch()) {
            bool eh = pb->has_reveal_button() && pb->input_local_eye_rect().contains(e.local_position);
            if (eh != pb->m_eye_hovered) {
                pb->m_eye_hovered = eh;
                pb->m_input->cursor_shape = eh ? CursorShape::PointingHand : CursorShape::IBeam;
                pb->mark_needs_paint();
            }
        }
        if (orig_hover) orig_hover(e);
    };

    m_input->on_pointer_exit = [self, orig_exit](PointerEvent& e) {
        auto* pb = self.get();
        if (!pb) return;
        if (pb->m_eye_hovered || pb->m_peeking) {
            pb->m_eye_hovered = false;
            pb->m_peeking = false;
            pb->m_input->set_password_revealed(pb->is_revealing());
            pb->mark_needs_paint();
        }
        if (orig_exit) orig_exit(e);
    };

    m_input->on_pointer_down = [self, orig_down](PointerEvent& e) {
        auto* pb = self.get();
        if (!pb || pb->m_data.disabled || pb->m_arena_eye_active) return;
        Rect eye_hit = e.is_touch()
            ? touch::expand_hit_rect(pb->input_local_eye_rect(), touch::kMinTargetSize)
            : pb->input_local_eye_rect();
        if (e.button == PointerButton::Primary && pb->has_reveal_button() &&
            eye_hit.contains(e.local_position)) {
            pb->m_peeking = true;
            pb->m_input->set_password_revealed(true);
            pb->mark_needs_paint();
            return;
        }
        if (orig_down) orig_down(e);
    };

    m_input->on_pointer_up = [self, orig_up](PointerEvent& e) {
        auto* pb = self.get();
        if (!pb || pb->m_arena_eye_active) return;
        if (pb->m_peeking) {
            pb->m_peeking = false;
            pb->m_input->set_password_revealed(pb->is_revealing());
            pb->mark_needs_paint();
            return;
        }
        if (orig_up) orig_up(e);
    };

    m_input->on_pointer_cancel = [self, orig_cancel](PointerEvent& e) {
        auto* pb = self.get();
        if (!pb) return;
        pb->m_arena_eye_active = false;
        if (pb->m_eye_hovered || pb->m_peeking) {
            pb->m_eye_hovered = false;
            pb->m_peeking = false;
            pb->m_input->set_password_revealed(pb->is_revealing());
            pb->mark_needs_paint();
        }
        if (orig_cancel) orig_cancel(e);
    };

    m_input->on_focus = [self, orig_focus](FocusEvent& e) {
        if (!self) return;
        if (orig_focus) orig_focus(e);
        auto* pb = self.get();
        if (!pb) return;
        if (!e.gained_focus && pb->m_peeking) {
            pb->m_peeking = false;
            pb->m_input->set_password_revealed(pb->is_revealing());
        }
        pb->mark_needs_paint();
    };
}

} // namespace ktui
