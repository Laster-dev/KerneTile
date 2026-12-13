#include <ktui/widgets/settings_card/settings_card_logic.hpp>

namespace ktui {

InputMessageResult RenderSettingsCard::handle_input_message(const InputMessage& msg) {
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

void RenderSettingsCard::set_properties(std::string header,
                                        std::string description,
                                        std::string header_icon_svg,
                                        std::string action_icon_svg,
                                        bool is_click_enabled,
                                        bool disabled,
                                        bool is_nested,
                                        Fn<void()> on_click) {
    m_data.header = std::move(header);
    m_data.description = std::move(description);
    m_data.header_icon_svg = std::move(header_icon_svg);
    m_data.action_icon_svg = std::move(action_icon_svg);
    m_data.is_click_enabled = is_click_enabled;
    m_data.disabled = disabled;
    m_data.is_nested = is_nested;
    m_on_click = std::move(on_click);
    if (m_data.disabled) {
        m_pointer_active = false;
        m_hovered = false;
        m_pressed = false;
    }
    cursor_shape = (m_data.is_click_enabled && !m_data.disabled) ? CursorShape::PointingHand : CursorShape::Arrow;
    mark_needs_layout();
}

void RenderSettingsCard::set_content_box(std::shared_ptr<RenderBox> content) {
    if (m_content_box == content) return;
    if (m_content_box && m_content_box->parent() == this) {
        remove_child(m_content_box.get());
    }
    m_content_box = std::move(content);
    if (m_content_box) {
        append_child(m_content_box.get());
    }
    mark_needs_layout();
}

void RenderSettingsCard::perform_layout() {
    if (!m_style) {
        m_style = StyleRegistry::create<ISettingsCardStyle, FluentSettingsCardStyle>();
    }
    m_metrics = m_style->layout(m_data, m_style_config, m_constraints, m_content_box.get());
    set_size(m_metrics.total_size);
}

bool RenderSettingsCard::hit_test(HitTestResult& result, PointF local_position) {
    if (!bounds().contains(local_position)) return false;
    if (m_content_box) {
        PointF cp = local_position - m_content_box->offset();
        if (m_content_box->hit_test(result, cp)) {
            result.add(this, local_position);
            return true;
        }
    }
    result.add(this, local_position);
    return true;
}

bool RenderSettingsCard::hit_test_touch(HitTestResult& result, PointF local_position) {
    if (!bounds().contains(local_position)) return false;
    if (m_content_box) {
        PointF cp = local_position - m_content_box->offset();
        if (m_content_box->hit_test_touch(result, cp)) {
            result.add(this, local_position);
            return true;
        }
    }
    result.add(this, local_position);
    return true;
}

bool RenderSettingsCard::take_local_dirty_rect_logical(Rect& out_local_rect) noexcept {
    if (!m_reveal_only_dirty || !m_pointer_active || !m_had_prev_paint_pointer) {
        return false;
    }
    constexpr float kRevealPad = 144.0f;
    const float x0 = std::max(0.0f, std::floor(std::min(m_prev_paint_pointer_pos.x, m_pointer_pos.x) - kRevealPad));
    const float y0 = std::max(0.0f, std::floor(std::min(m_prev_paint_pointer_pos.y, m_pointer_pos.y) - kRevealPad));
    const float x1 = std::min(size().x, std::ceil(std::max(m_prev_paint_pointer_pos.x, m_pointer_pos.x) + kRevealPad));
    const float y1 = std::min(size().y, std::ceil(std::max(m_prev_paint_pointer_pos.y, m_pointer_pos.y) + kRevealPad));
    if (x1 <= x0 || y1 <= y0) return false;
    out_local_rect = Rect::from_xywh(x0, y0, x1 - x0, y1 - y0);
    return true;
}

void RenderSettingsCard::paint(PaintContext& ctx) {
    if (!is_repaint_boundary()) {
        set_repaint_boundary(true);
    }
    m_reveal_only_dirty = false;
    m_had_prev_paint_pointer = m_pointer_active;
    m_prev_paint_pointer_pos = m_pointer_pos;
    const size_t pre_prims = ctx.recorded_primitive_count();
    if (!m_style) {
        m_style = StyleRegistry::create<ISettingsCardStyle, FluentSettingsCardStyle>();
    }
    SettingsCardInteractiveState state{
        .is_hovered = m_hovered,
        .is_pressed = m_pressed,
        .is_focused = false,
        .is_disabled = m_data.disabled,
        .pointer_active = m_pointer_active,
        .pointer_local_pos = m_pointer_pos
    };
    m_style->paint(ctx, bounds(), m_data, state, m_style_config, m_metrics, m_content_box.get(), ThemeContext::current());
    ctx.register_local_widget_repaint(this, bounds(), pre_prims, ctx.recorded_primitive_count());
}

void RenderSettingsCard::setup_behavior() {
    m_tap.allow_pointer_predicate = [this](const PointerEvent& e) {
        return m_data.is_click_enabled && !m_data.disabled && e.button == PointerButton::Primary;
    };
    m_tap.on_tap_down = [this](const PointerEvent&) {
        m_arena_tap_active = true;
        m_pressed = true;
        mark_needs_paint();
    };
    m_tap.on_tap = [this](const PointerEvent& e) {
        m_arena_tap_active = false;
        m_pressed = false;
        if (e.is_touch()) {
            m_hovered = false;
            m_pointer_active = false;
        }
        mark_needs_paint();
        if (m_data.is_click_enabled && !m_data.disabled && bounds().contains(e.local_position) && m_on_click) {
            m_on_click();
        }
    };
    m_tap.on_tap_cancel = [this]() {
        m_arena_tap_active = false;
        if (m_pressed) {
            m_pressed = false;
            mark_needs_paint();
        }
    };
    add_recognizer(&m_tap);

    on_pointer_enter = [this](PointerEvent&) {
        if (m_data.is_click_enabled && !m_data.disabled) {
            m_hovered = true;
            m_reveal_only_dirty = false;
            mark_needs_paint();
        }
    };
    on_pointer_hover = [this](PointerEvent& e) {
        if (e.device_kind != PointerDeviceKind::Touch &&
            ThemeContext::current().resolve_pointer_reveal(m_style_config.enable_pointer_reveal) && !m_data.disabled) {
            const bool was_active = m_pointer_active;
            if (!was_active ||
                std::abs(m_pointer_pos.x - e.local_position.x) >= 1.5f ||
                std::abs(m_pointer_pos.y - e.local_position.y) >= 1.5f) {
                m_pointer_active = true;
                m_pointer_pos = e.local_position;
                m_reveal_only_dirty = was_active;
                mark_needs_paint();
            }
        }
    };
    on_pointer_exit = [this](PointerEvent&) {
        bool need_paint = m_pointer_active;
        m_pointer_active = false;
        m_reveal_only_dirty = false;
        if (m_hovered || m_pressed) {
            m_hovered = false;
            m_pressed = false;
            need_paint = true;
        }
        if (need_paint) {
            mark_needs_paint();
        }
    };
    on_pointer_down = [this](PointerEvent& e) {
        if (m_arena_tap_active) return;
        if (!m_data.is_click_enabled || m_data.disabled || e.button != PointerButton::Primary) return;
        m_pressed = true;
        mark_needs_paint();
    };
    on_pointer_up = [this](PointerEvent& e) {
        if (m_arena_tap_active) return;
        if (!m_pressed) return;
        m_pressed = false;
        mark_needs_paint();
        if (m_data.is_click_enabled && !m_data.disabled && bounds().contains(e.local_position) && m_on_click) {
            m_on_click();
        }
    };
    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        if (m_hovered || m_pressed || m_pointer_active) {
            m_hovered = false;
            m_pressed = false;
            m_pointer_active = false;
            mark_needs_paint();
        }
    };
}

InputMessageResult RenderSettingsExpander::handle_input_message(const InputMessage& msg) {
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

void RenderSettingsExpander::set_properties(std::string header,
                                            std::string description,
                                            std::string header_icon_svg,
                                            bool expanded,
                                            bool disabled,
                                            Fn<void(bool)> on_expanded_changed) {
    m_data.header = std::move(header);
    m_data.description = std::move(description);
    m_data.header_icon_svg = std::move(header_icon_svg);
    m_data.disabled = disabled;
    is_focusable = !m_data.disabled;
    if (m_data.disabled) {
        m_pointer_in_header = false;
        m_header_hovered = false;
        m_pressed = false;
    }
    m_on_expanded_changed = std::move(on_expanded_changed);
    if (!m_style) {
        m_style = StyleRegistry::create<ISettingsExpanderStyle, FluentSettingsExpanderStyle>();
    }
    if (!m_initialized) {
        m_initialized = true;
        m_data.is_expanded = expanded;
        m_style->sync_expanded(expanded, true, *this);
    } else if (m_data.is_expanded != expanded) {
        m_data.is_expanded = expanded;
        m_style->sync_expanded(expanded, false, *this);
    }
    mark_needs_layout();
}

void RenderSettingsExpander::set_item_boxes(std::vector<std::shared_ptr<RenderBox>> boxes) {
    for (auto& it : m_item_boxes) {
        if (it && it->parent() == this) remove_child(it.get());
    }
    m_item_boxes = std::move(boxes);
    for (auto& it : m_item_boxes) {
        if (it) {
            it->set_nested_in_expander(true);
            append_child(it.get());
        }
    }
    mark_needs_layout();
}

void RenderSettingsExpander::perform_layout() {
    if (!m_style) {
        m_style = StyleRegistry::create<ISettingsExpanderStyle, FluentSettingsExpanderStyle>();
    }
    m_metrics = m_style->layout(m_data, m_style_config, m_constraints, m_header_content_box.get(), m_item_boxes);
    set_size(m_metrics.total_size);
}

bool RenderSettingsExpander::hit_test(HitTestResult& result, PointF local_position) {
    if (!bounds().contains(local_position)) return false;
    if (m_header_content_box && local_position.y < m_metrics.header_h) {
        PointF cp = local_position - m_header_content_box->offset();
        if (m_header_content_box->hit_test(result, cp)) {
            return true;
        }
    }
    const float progress = m_style ? m_style->expand_progress() : (m_data.is_expanded ? 1.0f : 0.0f);
    if (progress > 0.5f && local_position.y >= m_metrics.header_h) {
        for (auto& it : m_item_boxes) {
            if (!it) continue;
            PointF cp = local_position - it->offset();
            if (it->hit_test(result, cp)) {
                result.add(this, local_position);
                return true;
            }
        }
    }
    result.add(this, local_position);
    return true;
}

bool RenderSettingsExpander::hit_test_touch(HitTestResult& result, PointF local_position) {
    if (!bounds().contains(local_position)) return false;
    if (m_header_content_box && local_position.y < m_metrics.header_h) {
        PointF cp = local_position - m_header_content_box->offset();
        if (m_header_content_box->hit_test_touch(result, cp)) {
            return true;
        }
    }
    const float progress = m_style ? m_style->expand_progress() : (m_data.is_expanded ? 1.0f : 0.0f);
    if (progress > 0.5f && local_position.y >= m_metrics.header_h) {
        for (auto& it : m_item_boxes) {
            if (!it) continue;
            PointF cp = local_position - it->offset();
            if (it->hit_test_touch(result, cp)) {
                result.add(this, local_position);
                return true;
            }
        }
    }
    result.add(this, local_position);
    return true;
}

void RenderSettingsExpander::paint(PaintContext& ctx) {
    if (!m_style) {
        m_style = StyleRegistry::create<ISettingsExpanderStyle, FluentSettingsExpanderStyle>();
    }
    SettingsExpanderInteractiveState state{
        .is_hovered = m_header_hovered,
        .is_pressed = m_pressed,
        .is_focused = false,
        .is_disabled = m_data.disabled,
        .pointer_in_header = m_pointer_in_header,
        .pointer_local_pos = m_pointer_pos
    };
    m_style->paint(ctx, bounds(), m_data, state, m_style_config, m_metrics,
                   m_header_content_box.get(), m_item_boxes, ThemeContext::current(), *this);
}

void RenderSettingsExpander::setup_behavior() {
    m_header_tap.allow_pointer_predicate = [this](const PointerEvent& e) {
        return !m_data.disabled && e.button == PointerButton::Primary && e.local_position.y < m_metrics.header_h;
    };
    m_header_tap.on_tap_down = [this](const PointerEvent&) {
        m_arena_tap_active = true;
        m_pressed = true;
        mark_needs_paint();
    };
    m_header_tap.on_tap = [this](const PointerEvent& e) {
        m_arena_tap_active = false;
        m_pressed = false;
        if (e.is_touch()) {
            m_header_hovered = false;
            m_pointer_in_header = false;
        }
        if (!m_data.disabled && e.local_position.y < m_metrics.header_h && bounds().contains(e.local_position)) {
            toggle();
        } else {
            mark_needs_paint();
        }
    };
    m_header_tap.on_tap_cancel = [this]() {
        m_arena_tap_active = false;
        if (m_pressed) {
            m_pressed = false;
            mark_needs_paint();
        }
    };
    add_recognizer(&m_header_tap);

    on_pointer_hover = [this](PointerEvent& e) {
        bool over_hdr = (!m_data.disabled && e.local_position.y < m_metrics.header_h);
        cursor_shape = over_hdr ? CursorShape::PointingHand : CursorShape::Defer;
        bool need_paint = (over_hdr != m_header_hovered);
        m_header_hovered = over_hdr;
        if (ThemeContext::current().resolve_pointer_reveal(m_style_config.enable_pointer_reveal) &&
            e.device_kind != PointerDeviceKind::Touch) {
            if (over_hdr) {
                if (!m_pointer_in_header ||
                    std::abs(m_pointer_pos.x - e.local_position.x) >= 1.5f ||
                    std::abs(m_pointer_pos.y - e.local_position.y) >= 1.5f) {
                    m_pointer_in_header = true;
                    m_pointer_pos = e.local_position;
                    need_paint = true;
                }
            } else if (m_pointer_in_header) {
                m_pointer_in_header = false;
                need_paint = true;
            }
        }
        if (need_paint) {
            mark_needs_paint();
        }
    };
    on_pointer_exit = [this](PointerEvent&) {
        bool need_paint = m_pointer_in_header;
        m_pointer_in_header = false;
        if (m_header_hovered || m_pressed) {
            m_header_hovered = false;
            m_pressed = false;
            need_paint = true;
        }
        if (need_paint) {
            mark_needs_paint();
        }
    };
    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        if (m_header_hovered || m_pressed || m_pointer_in_header) {
            m_header_hovered = false;
            m_pressed = false;
            m_pointer_in_header = false;
            mark_needs_paint();
        }
    };
    on_pointer_down = [this](PointerEvent& e) {
        if (m_arena_tap_active) return;
        if (!m_data.disabled && e.button == PointerButton::Primary && e.local_position.y < m_metrics.header_h) {
            m_pressed = true;
            mark_needs_paint();
        }
    };
    on_pointer_up = [this](PointerEvent& e) {
        if (m_arena_tap_active) return;
        if (!m_pressed) return;
        m_pressed = false;
        if (!m_data.disabled && e.local_position.y < m_metrics.header_h && bounds().contains(e.local_position)) {
            toggle();
        } else {
            mark_needs_paint();
        }
    };
    on_key_event = [this](const KeyEvent& e) -> KeyEventResult {
        if (m_data.disabled || !e.is_down_or_repeat()) return KeyEventResult::Ignored;
        if (e.logical_key == LogicalKey::space || e.logical_key == LogicalKey::enter) {
            toggle();
            return KeyEventResult::Handled;
        }
        return KeyEventResult::Ignored;
    };
}

} // namespace ktui
