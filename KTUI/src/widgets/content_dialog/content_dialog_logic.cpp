#include <ktui/widgets/content_dialog/content_dialog_logic.hpp>
#include <ktui/app/window.hpp>

namespace ktui {

InputMessageResult RenderContentDialog::handle_input_message(const InputMessage& msg) {
    switch (msg.kind) {
        case InputMessageKind::Pointer:    return route_pointer_input(msg);
        case InputMessageKind::Keyboard:   return route_keyboard_input(msg);
        case InputMessageKind::TextInput:  return route_text_input(msg);
        case InputMessageKind::Focus:      return route_focus_input(msg);
        case InputMessageKind::Semantics:  return route_semantics_input(msg);
        case InputMessageKind::SystemBack:
            if (on_system_back) {
                const InputMessageResult custom = on_system_back(msg);
                if (custom != InputMessageResult::Ignored) return custom;
            }
            if (msg.back_phase == SystemBackPhase::Commit && !m_state.is_closing) {
                request_dismiss();
                return InputMessageResult::Handled;
            }
            return InputMessageResult::Ignored;
        case InputMessageKind::DragDrop:   return route_drag_drop_input(msg);
    }
    return InputMessageResult::Ignored;
}

Vec2 RenderContentDialog::compute_size() {
    Vec2 win_sz{0.0f, 0.0f};
    if (Window* win = m_host.get(); win && win->size().x > 1.0f) {
        win_sz = win->size();
    }
    if (m_content_box) {
        float max_w = 760.0f;
        if (m_constraints.has_bounded_width()) {
            max_w = std::min(max_w, std::max(220.0f, m_constraints.max_width));
        } else if (win_sz.x > 1.0f) {
            max_w = std::min(max_w, std::max(220.0f, win_sz.x - 24.0f));
        }
        const float min_w = std::min(300.0f, max_w);
        const float dlg_w = std::clamp(m_style_config.width > 0.0f ? m_style_config.width : 420.0f, min_w, max_w);
        const float inner_w = std::max(80.0f, dlg_w - 48.0f);

        // Estimate top offset of custom content below title + optional text content
        ContentDialogStyleConfig text_only_cfg = m_style_config;
        text_only_cfg.content_widget_height = 0.0f;
        float top_y = 24.0f + (m_data.title.empty() ? 0.0f : 32.0f);
        if (!m_data.content.empty() && m_style) {
            const bool has_buttons = !m_data.primary_button_text.empty() ||
                                     !m_data.secondary_button_text.empty() ||
                                     !m_data.close_button_text.empty();
            const Vec2 base_sz = m_style->measure(m_data, text_only_cfg, m_constraints, win_sz, ThemeContext::current());
            const float text_body_h = std::max(0.0f, base_sz.y - (has_buttons ? 72.0f : 0.0f) - (has_buttons ? 22.0f : 24.0f));
            top_y = text_body_h + 10.0f;
        }
        const float max_child_h = (win_sz.y > 1.0f) ? std::max(120.0f, win_sz.y - top_y - 140.0f) : 520.0f;
        m_content_box->layout(BoxConstraints{inner_w, inner_w, 0.0f, max_child_h});
        m_content_box->set_offset(Vec2{24.0f, std::round(top_y)});
        m_style_config.content_widget_height = m_content_box->size().y;
    } else {
        m_style_config.content_widget_height = 0.0f;
    }
    if (m_style) {
        return m_style->measure(m_data, m_style_config, m_constraints, win_sz, ThemeContext::current());
    }
    return Vec2{420.0f, 180.0f};
}

bool RenderContentDialog::hit_test(HitTestResult& result, PointF local_position) {
    if (m_content_box && !m_state.is_closing) {
        const Vec2 off = m_content_box->offset();
        const PointF child_pos{local_position.x - off.x, local_position.y - off.y};
        if (m_content_box->hit_test(result, child_pos)) {
            result.add(this, local_position);
            return true;
        }
    }
    return RenderBox::hit_test(result, local_position);
}

bool RenderContentDialog::hit_test_touch(HitTestResult& result, PointF local_position) {
    if (m_content_box && !m_state.is_closing) {
        const Vec2 off = m_content_box->offset();
        const PointF child_pos{local_position.x - off.x, local_position.y - off.y};
        if (m_content_box->hit_test_touch(result, child_pos)) {
            result.add(this, local_position);
            return true;
        }
    }
    return RenderBox::hit_test_touch(result, local_position);
}

void RenderContentDialog::paint(PaintContext& ctx) {
    if (!m_style) {
        m_style = StyleRegistry::create<IContentDialogStyle, FluentContentDialogStyle>();
    }

    Vec2 live_win_sz = m_smoke_window_size;
    if (Window* active_win = m_host.get()) {
        const Vec2 wsz = active_win->size();
        if (wsz.x > 0.0f && wsz.y > 0.0f) {
            live_win_sz = wsz;
        }
    }
    Vec2 live_pos = offset();
    if (live_pos.x == 0.0f && live_pos.y == 0.0f) {
        live_pos = m_dialog_global_pos;
    }

    const bool finished = m_style->paint(ctx, bounds(), live_pos, live_win_sz,
                                         m_data, m_state, m_style_config,
                                         ThemeContext::current(), m_buttons, *this);
    if (m_content_box && !m_state.is_closing) {
        PaintContext::OffsetScope scope(ctx, m_content_box->offset());
        m_content_box->paint(ctx);
    }
    if (finished && m_on_close_anim_done) {
        auto cb = std::move(m_on_close_anim_done);
        cb();
    }
}

void RenderContentDialog::setup_behavior() {
    auto hit_btn = [this](const PointerEvent& e) -> int {
        for (int i = 0; i < static_cast<int>(m_buttons.size()); ++i) {
            const Rect r = e.is_touch()
                ? touch::expand_hit_rect(m_buttons[static_cast<size_t>(i)].rect, touch::kMinTargetSize)
                : m_buttons[static_cast<size_t>(i)].rect;
            if (r.contains(e.local_position)) return i;
        }
        return -1;
    };

    m_btn_tap.allow_pointer_predicate = [this, hit_btn](const PointerEvent& e) {
        return !m_state.is_closing && e.button == PointerButton::Primary && hit_btn(e) >= 0;
    };
    m_btn_tap.on_tap_down = [this, hit_btn](const PointerEvent& e) {
        m_arena_tap_active = true;
        m_state.pressed_button = hit_btn(e);
        mark_needs_paint();
    };
    m_btn_tap.on_tap = [this, hit_btn](const PointerEvent& e) {
        m_arena_tap_active = false;
        const int pressed = m_state.pressed_button;
        m_state.pressed_button = -1;
        if (e.is_touch()) m_state.hovered_button = -1;
        if (pressed >= 0 && pressed < static_cast<int>(m_buttons.size()) && hit_btn(e) == pressed) {
            const ContentDialogResult res = m_buttons[static_cast<size_t>(pressed)].result;
            if (m_on_close) m_on_close(res);
        }
        mark_needs_paint();
    };
    m_btn_tap.on_tap_cancel = [this]() {
        m_arena_tap_active = false;
        if (m_state.pressed_button != -1) {
            m_state.pressed_button = -1;
            mark_needs_paint();
        }
    };
    add_recognizer(&m_btn_tap);

    on_key_event = [this](const KeyEvent& e) -> KeyEventResult {
        if (!e.is_down() || m_state.is_closing) return KeyEventResult::Ignored;
        if (e.logical_key == LogicalKey::escape) {
            request_dismiss();
            return KeyEventResult::Handled;
        }
        if (e.logical_key == LogicalKey::enter || e.logical_key == LogicalKey::numpad_enter) {
            if (!m_data.primary_button_text.empty()) {
                if (m_on_close) m_on_close(ContentDialogResult::Primary);
                return KeyEventResult::Handled;
            }
            if (!m_data.close_button_text.empty()) {
                request_dismiss();
                return KeyEventResult::Handled;
            }
        }
        return KeyEventResult::Ignored;
    };

    on_pointer_hover = [this](PointerEvent& e) {
        if (m_state.is_closing) return;
        int hov = -1;
        for (int i = 0; i < static_cast<int>(m_buttons.size()); ++i) {
            if (m_buttons[static_cast<size_t>(i)].rect.contains(e.local_position)) {
                hov = i;
                break;
            }
        }
        if (hov != m_state.hovered_button) {
            m_state.hovered_button = hov;
            cursor_shape = (hov >= 0) ? CursorShape::PointingHand : CursorShape::Defer;
            mark_needs_paint();
        }
    };
    on_pointer_exit = [this](PointerEvent&) {
        if (m_state.hovered_button != -1 || m_state.pressed_button != -1) {
            m_state.hovered_button = -1;
            m_state.pressed_button = -1;
            cursor_shape = CursorShape::Defer;
            mark_needs_paint();
        }
    };
    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        if (m_state.hovered_button != -1 || m_state.pressed_button != -1) {
            m_state.hovered_button = -1;
            m_state.pressed_button = -1;
            cursor_shape = CursorShape::Defer;
            mark_needs_paint();
        }
    };
    on_pointer_down = [this](PointerEvent& e) {
        if (m_arena_tap_active) return;
        if (e.button != PointerButton::Primary) return;
        for (int i = 0; i < static_cast<int>(m_buttons.size()); ++i) {
            if (m_buttons[static_cast<size_t>(i)].rect.contains(e.local_position)) {
                m_state.pressed_button = i;
                mark_needs_paint();
                break;
            }
        }
    };
    on_pointer_up = [this](PointerEvent& e) {
        if (m_arena_tap_active) return;
        const int pressed = m_state.pressed_button;
        m_state.pressed_button = -1;
        if (pressed >= 0 && pressed < static_cast<int>(m_buttons.size()) &&
            m_buttons[static_cast<size_t>(pressed)].rect.contains(e.local_position)) {
            const ContentDialogResult res = m_buttons[static_cast<size_t>(pressed)].result;
            if (m_on_close) m_on_close(res);
        }
        mark_needs_paint();
    };
}

} // namespace ktui
