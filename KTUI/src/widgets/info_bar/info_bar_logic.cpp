#include <ktui/widgets/info_bar/info_bar_logic.hpp>

namespace ktui {

InputMessageResult RenderInfoBar::handle_input_message(const InputMessage& msg) {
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

void RenderInfoBar::set_data(const InfoBarData& data) {
    bool layout_changed = (m_data.is_open != data.is_open) ||
                          (m_data.title != data.title) ||
                          (m_data.message != data.message) ||
                          (m_data.action_text != data.action_text) ||
                          (m_data.is_closable != data.is_closable);
    m_data = data;
    if (layout_changed) mark_needs_layout();
    else mark_needs_paint();
}

void RenderInfoBar::perform_layout() {
    if (!m_style) {
        m_style = StyleRegistry::create<IInfoBarStyle, FluentInfoBarStyle>();
    }
    set_size(m_style->measure(m_data, m_constraints));
}

void RenderInfoBar::paint(PaintContext& ctx) {
    if (!m_data.is_open || size().x <= 1.0f || size().y <= 1.0f) return;
    if (!m_style) {
        m_style = StyleRegistry::create<IInfoBarStyle, FluentInfoBarStyle>();
    }
    InfoBarInteractiveState state{
        .close_hovered = m_close_hovered,
        .action_hovered = m_action_hovered
    };
    m_style->paint(ctx, bounds(), m_data, state, ThemeContext::current(), m_hits);
}

void RenderInfoBar::setup_behavior() {
    m_tap.allow_pointer_predicate = [this](const PointerEvent& e) {
        if (!m_data.is_open || e.button != PointerButton::Primary) return false;
        Rect close_hit = e.is_touch() ? touch::expand_hit_rect(m_hits.close_rect, touch::kMinTargetSize) : m_hits.close_rect;
        Rect act_hit = e.is_touch() ? touch::expand_hit_rect(m_hits.action_rect, touch::kMinTargetSize) : m_hits.action_rect;
        return (m_data.is_closable && close_hit.contains(e.local_position)) ||
               (!m_data.action_text.empty() && act_hit.contains(e.local_position));
    };
    m_tap.on_tap_down = [this](const PointerEvent&) {
        m_arena_tap_active = true;
    };
    m_tap.on_tap = [this](const PointerEvent& e) {
        if (!m_data.is_open) return;
        if (e.is_touch()) {
            m_close_hovered = false;
            m_action_hovered = false;
        }
        Rect close_hit = e.is_touch() ? touch::expand_hit_rect(m_hits.close_rect, touch::kMinTargetSize) : m_hits.close_rect;
        Rect act_hit = e.is_touch() ? touch::expand_hit_rect(m_hits.action_rect, touch::kMinTargetSize) : m_hits.action_rect;
        if (m_data.is_closable && close_hit.contains(e.local_position)) {
            set_open(false);
            if (m_data.on_close) m_data.on_close();
        } else if (!m_data.action_text.empty() && act_hit.contains(e.local_position)) {
            if (m_data.on_action) m_data.on_action();
        }
    };
    m_tap.on_tap_cancel = [this]() {
        m_arena_tap_active = false;
    };
    add_recognizer(&m_tap);

    on_pointer_hover = [this](PointerEvent& e) {
        if (!m_data.is_open) return;
        bool ch = m_data.is_closable && m_hits.close_rect.contains(e.local_position);
        bool ah = !m_data.action_text.empty() && m_hits.action_rect.contains(e.local_position);
        if (ch != m_close_hovered || ah != m_action_hovered) {
            m_close_hovered = ch;
            m_action_hovered = ah;
            cursor_shape = (ch || ah) ? CursorShape::PointingHand : CursorShape::Defer;
            mark_needs_paint();
        }
    };
    on_pointer_exit = [this](PointerEvent&) {
        if (m_close_hovered || m_action_hovered) {
            m_close_hovered = false;
            m_action_hovered = false;
            cursor_shape = CursorShape::Defer;
            mark_needs_paint();
        }
    };
    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        if (m_close_hovered || m_action_hovered) {
            m_close_hovered = false;
            m_action_hovered = false;
            cursor_shape = CursorShape::Defer;
            mark_needs_paint();
        }
    };
    on_pointer_up = [this](PointerEvent& e) {
        if (m_arena_tap_active) {
            m_arena_tap_active = false;
            return;
        }
        if (!m_data.is_open || e.button != PointerButton::Primary) return;
        Rect close_hit = e.is_touch() ? touch::expand_hit_rect(m_hits.close_rect, touch::kMinTargetSize) : m_hits.close_rect;
        Rect act_hit = e.is_touch() ? touch::expand_hit_rect(m_hits.action_rect, touch::kMinTargetSize) : m_hits.action_rect;
        if (m_data.is_closable && close_hit.contains(e.local_position)) {
            set_open(false);
            if (m_data.on_close) m_data.on_close();
        } else if (!m_data.action_text.empty() && act_hit.contains(e.local_position)) {
            if (m_data.on_action) m_data.on_action();
        }
    };
}

} // namespace ktui
