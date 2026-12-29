#include <ktui/widgets/radio/radio_logic.hpp>
#include <ktui/app/window.hpp>

namespace ktui {
namespace {

void describe_radio(const RadioButtonData& data, SemanticInfo& out) {
    out.role = A11yRole::RadioButton;
    out.name = data.label;
    if (data.disabled) out.state |= A11yState_Disabled;
    if (data.checked) out.state |= A11yState_Checked | A11yState_Selected;
}

bool activate_radio(auto& radio, const A11yAction& action) {
    if (radio.disabled()) return false;
    if (action.kind != A11yActionKind::Select && action.kind != A11yActionKind::Invoke) return false;
    radio.select();
    return true;
}

} // namespace

// ==============================================================================
// 1. RenderRadioButton (Pure Logic)
// ==============================================================================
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

void RenderRadioButton::describe_semantics(SemanticInfo& out) const {
    describe_radio(m_data, out);
}

bool RenderRadioButton::perform_a11y_action(const A11yAction& action) {
    return activate_radio(*this, action);
}

void RenderRadioButton::set_checked(bool checked, bool animate) {
    if (m_data.checked == checked && m_checked_initialized) return;
    m_data.checked = checked;
    const bool should_anim = animate && m_checked_initialized;
    m_checked_initialized = true;
    dispatch_style_event(RadioStyleEvent{RadioStyleEvent::Kind::CheckedChanged, checked, should_anim, false, {}});
    mark_needs_paint();
}

void RenderRadioButton::perform_layout() {
    if (!m_style) {
        m_style = StyleRegistry::create<IRadioButtonStyle, FluentRadioButtonStyle>();
    }
    m_size = m_style->measure(m_data, m_state, m_style_config, m_constraints, ThemeContext::current());
}

void RenderRadioButton::paint(PaintContext& ctx) {
    if (!m_style) {
        m_style = StyleRegistry::create<IRadioButtonStyle, FluentRadioButtonStyle>();
    }
    m_style->paint(ctx, bounds(), m_data, m_state, m_style_config, ThemeContext::current(), *this);
}

void RenderRadioButton::dispatch_style_event(const RadioStyleEvent& ev) {
    if (m_style) {
        m_style->on_event(ev, m_data, m_state, m_style_config, ThemeContext::current(), *this);
    }
}

void RenderRadioButton::setup_behavior() {
    m_tap.allow_pointer_predicate = [this](const PointerEvent& ev) {
        return !m_state.is_disabled && ev.button == PointerButton::Primary;
    };
    m_tap.on_tap_down = [this](const PointerEvent& ev) {
        m_arena_tap_active = true;
        m_state.is_pressed = true;
        dispatch_style_event(RadioStyleEvent{RadioStyleEvent::Kind::PressDown, m_data.checked, true, ev.is_touch(), ev.local_position});
        mark_needs_paint();
    };
    m_tap.on_tap = [this](const PointerEvent& ev) {
        m_arena_tap_active = false;
        m_state.is_pressed = false;
        if (ev.is_touch()) {
            m_state.is_hovered = false;
            is_hovered = false;
        }
        dispatch_style_event(RadioStyleEvent{RadioStyleEvent::Kind::PressUp, m_data.checked, true, ev.is_touch(), ev.local_position});
        if (!m_state.is_disabled) {
            if (ev.is_touch()) Window::trigger_haptic_global(HapticFeedbackKind::SelectionClick);
            select();
        } else {
            mark_needs_paint();
        }
    };
    m_tap.on_tap_cancel = [this]() {
        m_arena_tap_active = false;
        if (m_state.is_pressed) {
            m_state.is_pressed = false;
            dispatch_style_event(RadioStyleEvent{RadioStyleEvent::Kind::PointerCancel, m_data.checked, true, false, {}});
            mark_needs_paint();
        }
    };
    add_recognizer(&m_tap);

    on_pointer_enter = [this](PointerEvent& ev) {
        if (!m_state.is_disabled) {
            m_state.is_hovered = true;
            is_hovered = true;
            dispatch_style_event(RadioStyleEvent{RadioStyleEvent::Kind::PointerEnter, m_data.checked, true, ev.is_touch(), ev.local_position});
            mark_needs_paint();
        }
    };
    on_pointer_exit = [this](PointerEvent&) {
        if (!m_state.is_disabled) {
            m_state.is_hovered = false;
            m_state.is_pressed = false;
            is_hovered = false;
            dispatch_style_event(RadioStyleEvent{RadioStyleEvent::Kind::PointerExit, m_data.checked, true, false, {}});
            mark_needs_paint();
        }
    };
    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        m_state.is_hovered = false;
        m_state.is_pressed = false;
        is_hovered = false;
        dispatch_style_event(RadioStyleEvent{RadioStyleEvent::Kind::PointerCancel, m_data.checked, true, false, {}});
        mark_needs_paint();
    };
    on_pointer_down = [this](PointerEvent& ev) {
        if (m_arena_tap_active) return;
        if (!m_state.is_disabled && ev.button == PointerButton::Primary) {
            m_state.is_pressed = true;
            dispatch_style_event(RadioStyleEvent{RadioStyleEvent::Kind::PressDown, m_data.checked, true, ev.is_touch(), ev.local_position});
            mark_needs_paint();
        }
    };
    on_pointer_up = [this](PointerEvent& ev) {
        if (m_arena_tap_active) return;
        if (!m_state.is_disabled && ev.button == PointerButton::Primary && m_state.is_pressed) {
            m_state.is_pressed = false;
            dispatch_style_event(RadioStyleEvent{RadioStyleEvent::Kind::PressUp, m_data.checked, true, ev.is_touch(), ev.local_position});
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

// ==============================================================================
// 2. RenderRadioCard (Pure Logic)
// ==============================================================================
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

void RenderRadioCard::describe_semantics(SemanticInfo& out) const {
    describe_radio(m_data, out);
}

bool RenderRadioCard::perform_a11y_action(const A11yAction& action) {
    return activate_radio(*this, action);
}

void RenderRadioCard::set_checked(bool checked, bool animate) {
    if (m_data.checked == checked && m_checked_initialized) return;
    m_data.checked = checked;
    const bool should_anim = animate && m_checked_initialized;
    m_checked_initialized = true;
    dispatch_style_event(RadioStyleEvent{RadioStyleEvent::Kind::CheckedChanged, checked, should_anim, false, {}});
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
            is_hovered = false;
        }
        dispatch_style_event(RadioStyleEvent{RadioStyleEvent::Kind::DisabledChanged, m_data.checked, true, false, {}});
        mark_needs_paint();
    }
}

void RenderRadioCard::perform_layout() {
    if (!m_style) {
        m_style = StyleRegistry::create<IRadioCardStyle, FluentRadioCardStyle>();
    }
    m_size = m_style->measure(m_data, m_state, m_style_config, m_constraints, ThemeContext::current());
}

void RenderRadioCard::paint(PaintContext& ctx) {
    if (!m_style) {
        m_style = StyleRegistry::create<IRadioCardStyle, FluentRadioCardStyle>();
    }
    m_style->paint(ctx, bounds(), m_data, m_state, m_style_config, ThemeContext::current(), *this);
}

void RenderRadioCard::dispatch_style_event(const RadioStyleEvent& ev) {
    if (m_style) {
        m_style->on_event(ev, m_data, m_state, m_style_config, ThemeContext::current(), *this);
    }
}

void RenderRadioCard::setup_behavior() {
    m_tap.allow_pointer_predicate = [this](const PointerEvent& ev) {
        return !m_state.is_disabled && ev.button == PointerButton::Primary;
    };
    m_tap.on_tap_down = [this](const PointerEvent& ev) {
        m_arena_tap_active = true;
        m_state.is_pressed = true;
        dispatch_style_event(RadioStyleEvent{RadioStyleEvent::Kind::PressDown, m_data.checked, true, ev.is_touch(), ev.local_position});
        mark_needs_paint();
    };
    m_tap.on_tap = [this](const PointerEvent& ev) {
        m_arena_tap_active = false;
        m_state.is_pressed = false;
        if (ev.is_touch()) {
            m_state.is_hovered = false;
            is_hovered = false;
        }
        dispatch_style_event(RadioStyleEvent{RadioStyleEvent::Kind::PressUp, m_data.checked, true, ev.is_touch(), ev.local_position});
        if (!m_state.is_disabled) {
            if (ev.is_touch()) Window::trigger_haptic_global(HapticFeedbackKind::SelectionClick);
            select();
        } else {
            mark_needs_paint();
        }
    };
    m_tap.on_tap_cancel = [this]() {
        m_arena_tap_active = false;
        if (m_state.is_pressed) {
            m_state.is_pressed = false;
            dispatch_style_event(RadioStyleEvent{RadioStyleEvent::Kind::PointerCancel, m_data.checked, true, false, {}});
            mark_needs_paint();
        }
    };
    add_recognizer(&m_tap);

    on_pointer_enter = [this](PointerEvent& ev) {
        if (!m_state.is_disabled) {
            m_state.is_hovered = true;
            is_hovered = true;
            dispatch_style_event(RadioStyleEvent{RadioStyleEvent::Kind::PointerEnter, m_data.checked, true, ev.is_touch(), ev.local_position});
            mark_needs_paint();
        }
    };
    on_pointer_hover = [this](PointerEvent& ev) {
        if (!m_state.is_disabled) {
            dispatch_style_event(RadioStyleEvent{
                RadioStyleEvent::Kind::PointerHover,
                m_data.checked,
                true,
                ev.device_kind == PointerDeviceKind::Touch,
                ev.local_position
            });
        }
    };
    on_pointer_exit = [this](PointerEvent&) {
        if (!m_state.is_disabled) {
            m_state.is_hovered = false;
            m_state.is_pressed = false;
            is_hovered = false;
            dispatch_style_event(RadioStyleEvent{RadioStyleEvent::Kind::PointerExit, m_data.checked, true, false, {}});
            mark_needs_paint();
        }
    };
    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        m_state.is_hovered = false;
        m_state.is_pressed = false;
        is_hovered = false;
        dispatch_style_event(RadioStyleEvent{RadioStyleEvent::Kind::PointerCancel, m_data.checked, true, false, {}});
        mark_needs_paint();
    };
    on_pointer_down = [this](PointerEvent& ev) {
        if (m_arena_tap_active) return;
        if (!m_state.is_disabled && ev.button == PointerButton::Primary) {
            m_state.is_pressed = true;
            dispatch_style_event(RadioStyleEvent{RadioStyleEvent::Kind::PressDown, m_data.checked, true, ev.is_touch(), ev.local_position});
            mark_needs_paint();
        }
    };
    on_pointer_up = [this](PointerEvent& ev) {
        if (m_arena_tap_active) return;
        if (!m_state.is_disabled && ev.button == PointerButton::Primary && m_state.is_pressed) {
            m_state.is_pressed = false;
            dispatch_style_event(RadioStyleEvent{RadioStyleEvent::Kind::PressUp, m_data.checked, true, ev.is_touch(), ev.local_position});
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
