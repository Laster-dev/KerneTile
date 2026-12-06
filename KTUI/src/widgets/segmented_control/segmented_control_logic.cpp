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
    if (!m_style) {
        m_style = StyleRegistry::create<ISegmentedControlStyle, FluentSegmentedControlStyle>();
    }
    set_size(m_style->measure(m_data, m_state, m_style_config, m_constraints, ThemeContext::current()));
}

void RenderSegmentedControl::paint(PaintContext& ctx) {
    if (!m_style) {
        m_style = StyleRegistry::create<ISegmentedControlStyle, FluentSegmentedControlStyle>();
    }
    m_style->paint(ctx, bounds(), m_data, m_state, m_style_config, ThemeContext::current(), *this);
}

void RenderSegmentedControl::dispatch_style_event(const SegmentedControlStyleEvent& ev) {
    if (m_style) {
        m_style->on_event(ev, m_data, m_state, m_style_config, ThemeContext::current(), *this);
    }
}

void RenderSegmentedControl::setup_behavior() {
    on_key_event = [this](const KeyEvent& ev) -> KeyEventResult {
        if (m_state.is_disabled) return KeyEventResult::Ignored;
        if (ev.is_down() && !m_data.items.empty()) {
            const int n = static_cast<int>(m_data.items.size());
            if (ev.logical_key == LogicalKey::arrow_left) {
                for (int step = 1; step <= n; ++step) {
                    const int cand = (m_data.selected_index - step + n) % n;
                    if (!m_data.items[static_cast<size_t>(cand)].disabled()) {
                        select(cand);
                        return KeyEventResult::Handled;
                    }
                }
            } else if (ev.logical_key == LogicalKey::arrow_right) {
                for (int step = 1; step <= n; ++step) {
                    const int cand = (m_data.selected_index + step) % n;
                    if (!m_data.items[static_cast<size_t>(cand)].disabled()) {
                        select(cand);
                        return KeyEventResult::Handled;
                    }
                }
            }
        }
        return KeyEventResult::Ignored;
    };

    m_tap.allow_pointer_predicate = [this](const PointerEvent& e) {
        if (m_state.is_disabled || e.button != PointerButton::Primary) return false;
        const int idx = hit_segment(e.local_position);
        return idx >= 0 && static_cast<size_t>(idx) < m_data.items.size() &&
               !m_data.items[static_cast<size_t>(idx)].disabled();
    };
    m_tap.on_tap_down = [this](const PointerEvent& e) {
        m_arena_tap_active = true;
        m_state.pressed_index = hit_segment(e.local_position);
        mark_needs_paint();
    };
    m_tap.on_tap = [this](const PointerEvent& e) {
        m_arena_tap_active = false;
        m_state.pressed_index = -1;
        if (e.is_touch()) {
            m_state.hovered_index = -1;
            dispatch_style_event(SegmentedControlStyleEvent{SegmentedControlStyleEvent::Kind::PointerExit});
        }
        const int idx = hit_segment(e.local_position);
        if (idx >= 0) {
            if (e.is_touch()) Window::trigger_haptic_global(HapticFeedbackKind::SelectionClick);
            select(idx);
        } else {
            mark_needs_paint();
        }
    };
    m_tap.on_tap_cancel = [this]() {
        m_arena_tap_active = false;
        if (m_state.pressed_index != -1) {
            m_state.pressed_index = -1;
            mark_needs_paint();
        }
    };
    add_recognizer(&m_tap);

    m_touch_drag.touch_only = true;
    m_touch_drag.slop_override = 8.0f;
    m_touch_drag.allow_pointer_predicate = [this](const PointerEvent&) { return !m_state.is_disabled; };
    m_touch_drag.on_start = [this](const DragStartDetails&) {
        if (m_state.is_disabled) return;
        m_touch_dragging = true;
    };
    m_touch_drag.on_update = [this](const DragUpdateDetails& d) {
        if (!m_touch_dragging) return;
        const int idx = hit_segment(d.local_position);
        if (idx >= 0 && idx != m_data.selected_index) {
            select(idx);
        }
    };
    m_touch_drag.on_end = [this](const DragEndDetails&) {
        m_touch_dragging = false;
        if (m_state.pressed_index != -1) { m_state.pressed_index = -1; mark_needs_paint(); }
    };
    m_touch_drag.on_cancel = [this]() {
        m_touch_dragging = false;
        m_state.pressed_index = -1;
        mark_needs_paint();
    };
    add_recognizer(&m_touch_drag);

    on_pointer_hover = [this](PointerEvent& e) {
        if (m_state.is_disabled) return;
        int h = hit_segment(e.local_position);
        if (h >= 0 && (static_cast<size_t>(h) >= m_data.items.size() || m_data.items[static_cast<size_t>(h)].disabled())) {
            h = -1;
        }
        const bool dirty = (h != m_state.hovered_index);
        m_state.hovered_index = h;
        dispatch_style_event(SegmentedControlStyleEvent{
            SegmentedControlStyleEvent::Kind::PointerHover,
            e.local_position,
            e.device_kind == PointerDeviceKind::Touch
        });
        if (dirty) mark_needs_paint();
    };
    on_pointer_exit = [this](PointerEvent&) {
        const bool had = (m_state.hovered_index != -1 || m_state.pressed_index != -1);
        m_state.hovered_index = -1;
        m_state.pressed_index = -1;
        dispatch_style_event(SegmentedControlStyleEvent{SegmentedControlStyleEvent::Kind::PointerExit});
        if (had) mark_needs_paint();
    };
    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        m_touch_dragging = false;
        m_state.hovered_index = -1;
        m_state.pressed_index = -1;
        dispatch_style_event(SegmentedControlStyleEvent{SegmentedControlStyleEvent::Kind::PointerCancel});
        mark_needs_paint();
    };
    on_pointer_down = [this](PointerEvent& e) {
        if (m_state.is_disabled || m_arena_tap_active) return;
        if (e.button != PointerButton::Primary) return;
        const int idx = hit_segment(e.local_position);
        if (idx >= 0 && !m_data.items[static_cast<size_t>(idx)].disabled()) {
            m_state.pressed_index = idx;
            if (e.device_kind != PointerDeviceKind::Touch) {
                select(idx);
            } else {
                mark_needs_paint();
            }
        }
    };
    on_pointer_up = [this](PointerEvent& e) {
        if (m_arena_tap_active) return;
        const int prev_pressed = m_state.pressed_index;
        const bool was_drag = m_touch_dragging;
        m_touch_dragging = false;
        if (m_state.pressed_index != -1) { m_state.pressed_index = -1; mark_needs_paint(); }
        if (e.device_kind == PointerDeviceKind::Touch && !was_drag && prev_pressed >= 0) {
            select(prev_pressed);
        }
    };
}

} // namespace ktui
