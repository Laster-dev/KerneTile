#include <ktui/widgets/combobox/combobox_logic.hpp>

namespace ktui {

// ==============================================================================
// RenderComboBoxPopup (Logic + Scroll/Open Lifecycle)
// ==============================================================================
InputMessageResult RenderComboBoxPopup::handle_input_message(const InputMessage& msg) {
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

void RenderComboBoxPopup::perform_layout() {
    float w = m_constraints.max_width;
    float h = m_constraints.max_height;
    if (!std::isfinite(w)) w = 180.0f;
    if (!std::isfinite(h)) h = compute_ideal_height();
    set_size(Vec2{w, h});
    const float view_h = std::max(1.0f, h - 8.0f);
    const float total_h = static_cast<float>(m_items.size()) * m_item_height;
    m_scroll_ctrl.physics().set_viewport_extent(view_h);
    m_scroll_ctrl.physics().set_max_scroll(std::max(0.0f, total_h - view_h));
    if (!m_initialized_scroll) {
        m_initialized_scroll = true;
        ensure_selected_visible(view_h);
    }
}

void RenderComboBoxPopup::paint(PaintContext& ctx) {
    update_open_animation();
    if (m_scroll_ctrl.update_frame(m_popup_hovered)) {
        mark_needs_paint();
    }

    if (!m_style) {
        m_style = std::shared_ptr<IComboBoxStyle>(StyleRegistry::create<IComboBoxStyle, FluentComboBoxStyle>());
    }

    ComboBoxPopupPaintState ps;
    ps.items = &m_items;
    ps.selected_index = m_selected_index;
    ps.hovered_index = m_hovered_index;
    ps.pressed_index = m_pressed_index;
    ps.item_height = m_item_height;
    ps.font_size = m_font_size;
    ps.open_upward = m_open_upward;
    ps.open_progress = m_open_progress;
    ps.scroll_offset = m_scroll_ctrl.offset();
    ps.scrollbar_active = m_scroll_ctrl.scrollbar().is_hovered() || m_scroll_ctrl.is_scrollbar_dragging();
    ps.scrollbar = &m_scroll_ctrl.scrollbar();

    m_style->paint_popup(ctx, bounds(), ps, m_style_cfg, ThemeContext::current());
}

void RenderComboBoxPopup::ensure_selected_visible(float view_h) {
    const float total_h = static_cast<float>(m_items.size()) * m_item_height;
    if (total_h <= view_h + 0.5f || m_selected_index < 0) {
        m_scroll_ctrl.physics().jump_to(0.0f);
        return;
    }
    const float item_top = static_cast<float>(m_selected_index) * m_item_height;
    const float target = item_top - (view_h - m_item_height) * 0.5f;
    m_scroll_ctrl.physics().jump_to(target);
}

void RenderComboBoxPopup::setup_behavior() {
    m_scroll_ctrl.attach(*this, ScrollableController::Config{
        .get_viewport = [this]() { return scrollbar_viewport(); },
        .get_content_height = [this]() { return static_cast<float>(m_items.size()) * m_item_height; },
        .on_scroll_changed = nullptr,
        .can_start_touch_drag = [this](const PointerEvent& e) {
            return !m_closing && scrollbar_viewport().contains(e.local_position);
        },
        .line_step = m_item_height,
        .enable_touch_drag = true,
        .allow_touch_drag_without_overflow = false
    });

    m_item_tap.allow_pointer_predicate = [this](const PointerEvent& e) {
        if (e.button != PointerButton::Primary || m_closing) return false;
        if (m_scroll_ctrl.hit_test_scrollbar(e.local_position, e.device_kind)) return false;
        const int idx = hit_test_item_index(e.local_position.y);
        return idx >= 0 && !m_items[static_cast<size_t>(idx)].disabled();
    };
    m_item_tap.on_tap_down = [this](const PointerEvent& e) {
        m_arena_tap_active = true;
        m_pressed_index = hit_test_item_index(e.local_position.y);
        mark_needs_paint();
    };
    m_item_tap.on_tap = [this](const PointerEvent& e) {
        m_arena_tap_active = false;
        const int pressed = m_pressed_index;
        m_pressed_index = -1;
        if (e.is_touch()) m_hovered_index = -1;
        const int idx = hit_test_item_index(e.local_position.y);
        if (idx >= 0 && idx == pressed && !m_items[static_cast<size_t>(idx)].disabled()) {
            if (m_on_select) m_on_select(idx);
        } else {
            mark_needs_paint();
        }
    };
    m_item_tap.on_tap_cancel = [this]() {
        m_arena_tap_active = false;
        if (m_pressed_index != -1) {
            m_pressed_index = -1;
            mark_needs_paint();
        }
    };
    add_recognizer(&m_item_tap);

    on_pointer_hover = [this](PointerEvent& e) {
        m_popup_hovered = true;
        bool sb_consumed = false;
        m_scroll_ctrl.handle_pointer_hover(e, &sb_consumed);
        if (sb_consumed) {
            if (m_hovered_index != -1) {
                m_hovered_index = -1;
                mark_needs_paint();
            }
            e.stop_propagation();
            return;
        }

        const int idx = hit_test_item_index(e.local_position.y);
        if (idx != m_hovered_index) {
            m_hovered_index = idx;
            mark_needs_paint();
        }
        e.stop_propagation();
    };

    on_pointer_move = [this](PointerEvent& e) {
        m_popup_hovered = true;
        if (m_scroll_ctrl.is_touch_dragging() && e.device_kind == PointerDeviceKind::Touch) {
            m_pressed_index = -1;
            e.stop_propagation();
            return;
        }
        if (m_scroll_ctrl.handle_pointer_move(e)) {
            return;
        }
        e.stop_propagation();
    };

    on_pointer_scroll = [this](PointerEvent& e) {
        if (m_scroll_ctrl.max_scroll() > 0.0f) {
            m_scroll_ctrl.handle_pointer_wheel(e);
            m_hovered_index = hit_test_item_index(e.local_position.y);
        }
        e.stop_propagation();
    };

    on_pointer_exit = [this](PointerEvent&) {
        m_popup_hovered = false;
        m_scroll_ctrl.handle_pointer_exit();
        if (m_hovered_index != -1 || m_pressed_index != -1) {
            m_hovered_index = -1;
            m_pressed_index = -1;
            mark_needs_paint();
        }
    };

    on_pointer_down = [this](PointerEvent& e) {
        if (m_scroll_ctrl.handle_pointer_down(e)) {
            m_pressed_index = -1;
            return;
        }
        if (m_arena_tap_active) return;
        if (m_scroll_ctrl.is_touch_dragging()) {
            m_pressed_index = -1;
            mark_needs_paint();
            return;
        }
        const int idx = hit_test_item_index(e.local_position.y);
        if (idx >= 0 && !m_items[static_cast<size_t>(idx)].disabled()) {
            m_pressed_index = idx;
            mark_needs_paint();
        }
    };

    on_pointer_up = [this](PointerEvent& e) {
        const bool suppress_tap = m_scroll_ctrl.consume_touch_scroll_ended();
        if (m_scroll_ctrl.handle_pointer_up(e) || suppress_tap) {
            m_pressed_index = -1;
            mark_needs_paint();
            return;
        }
        if (m_arena_tap_active) return;
        const int idx = hit_test_item_index(e.local_position.y);
        const int pressed = m_pressed_index;
        m_pressed_index = -1;
        if (idx >= 0 && idx == pressed && !m_items[static_cast<size_t>(idx)].disabled()) {
            if (m_on_select) {
                m_on_select(idx);
            }
        }
        mark_needs_paint();
    };

    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        m_scroll_ctrl.handle_pointer_cancel();
        m_hovered_index = -1;
        m_pressed_index = -1;
        mark_needs_paint();
    };
}

void RenderComboBoxPopup::update_open_animation() {
    if (!MotionSettings::animations_enabled()) {
        if (m_closing) {
            m_open_progress = 0.0f;
            if (auto cb = std::move(m_on_close_finished)) {
                cb();
            }
        } else {
            m_open_progress = 1.0f;
        }
        return;
    }
    const auto now = std::chrono::steady_clock::now();
    if (m_closing) {
        const float elapsed = std::chrono::duration<float>(now - m_close_start).count();
        const float t = std::clamp(elapsed / 0.11f, 0.0f, 1.0f);
        m_open_progress = m_close_from * (1.0f - t);
        if (t < 1.0f) {
            mark_needs_paint();
        } else {
            m_open_progress = 0.0f;
            if (auto cb = std::move(m_on_close_finished)) {
                cb();
            }
        }
        return;
    }
    if (m_open_progress >= 1.0f) return;
    const float elapsed = std::chrono::duration<float>(now - m_open_start).count();
    m_open_progress = std::clamp(elapsed / 0.14f, 0.0f, 1.0f);
    if (m_open_progress < 1.0f) {
        mark_needs_paint();
    }
}

// ==============================================================================
// RenderComboBox (Pure Logic)
// ==============================================================================
InputMessageResult RenderComboBox::handle_input_message(const InputMessage& msg) {
    switch (msg.kind) {
        case InputMessageKind::Pointer:    return route_pointer_input(msg);
        case InputMessageKind::Keyboard:   return route_keyboard_input(msg);
        case InputMessageKind::TextInput:  return route_text_input(msg);
        case InputMessageKind::Focus:      return route_focus_input(msg);
        case InputMessageKind::Semantics:  return route_semantics_input(msg);
        case InputMessageKind::SystemBack:
            if (msg.back_phase == SystemBackPhase::Commit && m_state.is_open) {
                close_popup(false);
                return InputMessageResult::Handled;
            }
            return route_system_back_input(msg);
        case InputMessageKind::DragDrop:   return route_drag_drop_input(msg);
    }
    return InputMessageResult::Ignored;
}

void RenderComboBox::set_selected_index(int idx, bool notify) {
    int clamped = idx;
    if (clamped < -1 || clamped >= static_cast<int>(m_data.items.size())) {
        clamped = m_data.items.empty() ? -1 : std::clamp(clamped, -1, static_cast<int>(m_data.items.size()) - 1);
    }
    if (clamped >= 0 && m_data.items[static_cast<size_t>(clamped)].disabled()) {
        return;
    }
    const bool idx_changed = (m_data.selected_index != clamped);
    m_data.selected_index = clamped;

    bool text_changed = false;
    if (m_data.is_editable && clamped >= 0) {
        const std::string& lbl = m_data.items[static_cast<size_t>(clamped)].label();
        if (m_data.text != lbl) {
            m_data.text = lbl;
            text_changed = true;
        }
        if (m_input) {
            m_input->set_text(m_data.text);
            m_input->set_cursor_index(m_data.text.size());
        }
    }

    if (idx_changed && notify && m_on_change) {
        m_on_change(m_data.selected_index, selected_label());
    }
    if (text_changed && notify && m_on_text_changed) {
        m_on_text_changed(m_data.text);
    }
    if (idx_changed || text_changed) {
        mark_needs_paint();
    }
}

void RenderComboBox::set_text(const std::string& text, bool notify) {
    if (m_data.text == text) {
        if (m_data.is_editable && m_input && m_input->text() != text) {
            m_input->set_text(text);
        }
        return;
    }
    m_data.text = text;
    if (m_data.is_editable && m_input) {
        m_input->set_text(m_data.text);
        m_input->set_cursor_index(m_data.text.size());
    }
    int matched = -1;
    for (size_t i = 0; i < m_data.items.size(); ++i) {
        if (m_data.items[i].label() == m_data.text) {
            matched = static_cast<int>(i);
            break;
        }
    }
    m_data.selected_index = matched;
    if (notify && m_on_text_changed) {
        m_on_text_changed(m_data.text);
    }
    mark_needs_paint();
}

void RenderComboBox::set_editable(bool editable) {
    if (m_data.is_editable == editable) return;
    m_data.is_editable = editable;
    m_state.is_editable = editable;
    if (editable) {
        if (m_data.text.empty() && m_data.selected_index >= 0 &&
            m_data.selected_index < static_cast<int>(m_data.items.size())) {
            m_data.text = m_data.items[static_cast<size_t>(m_data.selected_index)].label();
        }
        is_focusable = false;
        cursor_shape = CursorShape::IBeam;
        attach_editable_input();
    } else {
        detach_editable_input();
        m_state.is_chevron_hovered = false;
        m_state.is_chevron_pressed = false;
        is_focusable = !m_state.is_disabled;
        cursor_shape = m_state.is_disabled ? CursorShape::Forbidden : CursorShape::PointingHand;
    }
    mark_needs_layout();
    mark_needs_paint();
}

void RenderComboBox::attach_editable_input() {
    if (!m_input) {
        m_input = make_render_node<RenderTextBox>();
        append_child(m_input.get());
        setup_editable_input_bridge();
    }
    sync_editable_input();
}

void RenderComboBox::detach_editable_input() {
    if (m_input) {
        m_input->remove_recognizer(&m_chevron_tap);
        m_input->set_touch_tap_exclude_predicate(nullptr);
        m_input->set_on_change(nullptr);
        m_input->on_pointer_hover = nullptr;
        m_input->on_pointer_exit = nullptr;
        m_input->on_pointer_down = nullptr;
        m_input->on_pointer_up = nullptr;
        m_input->on_pointer_cancel = nullptr;
        m_input->on_focus = nullptr;
        m_input->on_key_event = nullptr;
        detach_owned_child(m_input);
        m_input.reset();
    }
}

void RenderComboBox::sync_editable_input() {
    if (!m_input) return;
    const WeakBoxRef<RenderComboBox> self(this);
    const float h = (m_style_config.height > 0.0f) ? m_style_config.height : 32.0f;
    const float fsz = (m_style_config.font_size > 0.0f) ? m_style_config.font_size : 13.0f;
    m_input->set_properties(
        m_data.text, m_data.placeholder,
        h, 4.0f,
        EdgeInsets{6.0f, 34.0f, 6.0f, 10.0f},
        Color{-1, -1, -1, -1}, Color{-1, -1, -1, -1}, Color{-1, -1, -1, -1},
        Color{-1, -1, -1, -1}, Color{-1, -1, -1, -1}, fsz,
        [self](const std::string& updated) {
            auto* cb = self.get();
            if (!cb) return;
            cb->m_data.text = updated;
            int matched = -1;
            for (size_t i = 0; i < cb->m_data.items.size(); ++i) {
                if (cb->m_data.items[i].label() == cb->m_data.text) {
                    matched = static_cast<int>(i);
                    break;
                }
            }
            cb->m_data.selected_index = matched;
            if (cb->m_on_text_changed) {
                cb->m_on_text_changed(cb->m_data.text);
            }
        },
        [self](const std::string& submitted) {
            auto* cb = self.get();
            if (!cb) return;
            cb->m_data.text = submitted;
            cb->close_popup(true);
            if (auto* cur = self.get(); cur && cur->m_on_submit) {
                cur->m_on_submit(cur->m_data.text);
            }
        });
    m_input->set_disabled(m_state.is_disabled);
}

void RenderComboBox::setup_editable_input_bridge() {
    if (!m_input) return;
    const WeakBoxRef<RenderComboBox> self(this);
    auto orig_hover = m_input->on_pointer_hover;
    auto orig_exit = m_input->on_pointer_exit;
    auto orig_down = m_input->on_pointer_down;
    auto orig_up = m_input->on_pointer_up;
    auto orig_cancel = m_input->on_pointer_cancel;
    auto orig_focus = m_input->on_focus;
    auto orig_key = m_input->on_key_event;

    auto hit_chevron = [self](const PointerEvent& e) -> bool {
        auto* cb = self.get();
        if (!cb || cb->m_state.is_disabled || e.button != PointerButton::Primary) return false;
        const Rect hit = e.is_touch()
            ? touch::expand_hit_rect(cb->chevron_btn_rect(), touch::kCompactTargetSize)
            : cb->chevron_btn_rect();
        return hit.contains(e.local_position);
    };

    m_input->on_pointer_hover = [self, orig_hover](PointerEvent& e) {
        auto* cb = self.get();
        if (!cb) return;
        if (!cb->m_state.is_disabled && !e.is_touch()) {
            const bool hc = cb->chevron_btn_rect().contains(e.local_position);
            cb->m_input->cursor_shape = hc ? CursorShape::PointingHand : CursorShape::IBeam;
            if (cb->m_state.is_chevron_hovered != hc) {
                cb->m_state.is_chevron_hovered = hc;
                cb->mark_needs_paint();
            }
        }
        if (orig_hover) orig_hover(e);
    };

    m_input->on_pointer_exit = [self, orig_exit](PointerEvent& e) {
        auto* cb = self.get();
        if (!cb) return;
        if (cb->m_state.is_chevron_hovered || cb->m_state.is_chevron_pressed) {
            cb->m_state.is_chevron_hovered = false;
            cb->m_state.is_chevron_pressed = false;
            cb->mark_needs_paint();
        }
        if (orig_exit) orig_exit(e);
    };

    m_input->set_touch_tap_exclude_predicate([hit_chevron](const PointerEvent& e) {
        return hit_chevron(e);
    });
    m_chevron_tap.allow_pointer_predicate = [hit_chevron](const PointerEvent& e) {
        return hit_chevron(e);
    };
    m_chevron_tap.on_tap_down = [self](const PointerEvent& e) {
        auto* cb = self.get();
        if (!cb) return;
        cb->m_arena_chevron_active = true;
        const auto now = std::chrono::steady_clock::now();
        if (cb->m_last_dismiss_time.time_since_epoch().count() != 0 &&
            std::chrono::duration<float>(now - cb->m_last_dismiss_time).count() < 0.06f) {
            cb->m_suppress_next_open = true;
            return;
        }
        cb->m_suppress_next_open = false;
        cb->m_state.is_chevron_pressed = true;
        if (!e.is_touch()) {
            cb->toggle_popup();
        }
        if (auto* cur = self.get()) cur->mark_needs_paint();
    };
    m_chevron_tap.on_tap = [self](const PointerEvent& e) {
        auto* cb = self.get();
        if (!cb) return;
        cb->m_arena_chevron_active = false;
        cb->m_state.is_chevron_pressed = false;
        if (e.is_touch() && !cb->m_suppress_next_open && !cb->m_state.is_disabled) {
            cb->toggle_popup();
        }
        if (auto* cur = self.get()) {
            cur->m_suppress_next_open = false;
            cur->mark_needs_paint();
        }
    };
    m_chevron_tap.on_tap_cancel = [self]() {
        auto* cb = self.get();
        if (!cb) return;
        cb->m_arena_chevron_active = false;
        cb->m_suppress_next_open = false;
        cb->m_state.is_chevron_pressed = false;
        cb->mark_needs_paint();
    };
    m_input->add_recognizer(&m_chevron_tap);

    m_input->on_pointer_down = [self, orig_down, hit_chevron](PointerEvent& e) {
        auto* cb = self.get();
        if (!cb || cb->m_state.is_disabled || cb->m_arena_chevron_active) return;
        if (e.button == PointerButton::Primary && !e.is_touch() && hit_chevron(e)) {
            const auto now = std::chrono::steady_clock::now();
            if (cb->m_last_dismiss_time.time_since_epoch().count() != 0 &&
                std::chrono::duration<float>(now - cb->m_last_dismiss_time).count() < 0.06f) {
                return;
            }
            cb->m_state.is_chevron_pressed = true;
            cb->toggle_popup();
            if (auto* cur = self.get()) cur->mark_needs_paint();
            return;
        }
        if (orig_down) orig_down(e);
    };

    m_input->on_pointer_up = [self, orig_up](PointerEvent& e) {
        auto* cb = self.get();
        if (!cb) return;
        if (cb->m_state.is_chevron_pressed) {
            cb->m_state.is_chevron_pressed = false;
            cb->mark_needs_paint();
        }
        if (orig_up) orig_up(e);
    };

    m_input->on_pointer_cancel = [self, orig_cancel](PointerEvent& e) {
        auto* cb = self.get();
        if (!cb) return;
        cb->m_arena_chevron_active = false;
        cb->m_state.is_chevron_hovered = false;
        cb->m_state.is_chevron_pressed = false;
        cb->mark_needs_paint();
        if (orig_cancel) orig_cancel(e);
    };

    m_input->on_focus = [self, orig_focus](FocusEvent& e) {
        if (!self) return;
        if (orig_focus) orig_focus(e);
        auto* cb = self.get();
        if (!cb) return;
        cb->m_state.is_focused = e.gained_focus;
        if (!e.gained_focus && cb->m_state.is_open) {
            cb->close_popup();
        }
        if (auto* cur = self.get()) cur->mark_needs_paint();
    };

    m_input->on_key_event = [self, orig_key](const KeyEvent& e) -> KeyEventResult {
        auto* cb = self.get();
        if (!cb || cb->m_state.is_disabled) return KeyEventResult::Ignored;
        if (e.is_down_or_repeat()) {
            if (e.logical_key == LogicalKey::f4 ||
                (e.modifiers.alt && (e.logical_key == LogicalKey::arrow_down || e.logical_key == LogicalKey::arrow_up))) {
                cb->toggle_popup();
                return KeyEventResult::Handled;
            }
            if (e.logical_key == LogicalKey::arrow_down) {
                if (!cb->m_state.is_open) {
                    cb->open_popup();
                } else {
                    cb->step_selection(+1);
                }
                return KeyEventResult::Handled;
            }
            if (e.logical_key == LogicalKey::arrow_up) {
                if (cb->m_state.is_open) {
                    cb->step_selection(-1);
                    return KeyEventResult::Handled;
                }
                if (!cb->m_data.items.empty()) {
                    cb->step_selection(-1);
                    return KeyEventResult::Handled;
                }
            }
            if (e.logical_key == LogicalKey::escape && cb->m_state.is_open) {
                cb->close_popup();
                return KeyEventResult::Handled;
            }
            if (e.logical_key == LogicalKey::tab && cb->m_state.is_open) {
                cb->close_popup();
                return KeyEventResult::Ignored;
            }
        }
        return orig_key ? orig_key(e) : KeyEventResult::Ignored;
    };
}

void RenderComboBox::set_dimensions(float w, float h, float item_h, float font_sz, int max_vis, float max_dd_h) {
    bool layout_changed = false;
    if (w >= 0.0f && std::abs(m_style_config.width - w) > 0.001f) {
        m_style_config.width = w;
        layout_changed = true;
    }
    if (h > 0.0f && std::abs(m_style_config.height - h) > 0.001f) {
        m_style_config.height = h;
        layout_changed = true;
    }
    if (item_h > 0.0f) m_style_config.item_height = item_h;
    if (font_sz > 0.0f) m_style_config.font_size = font_sz;
    if (max_vis > 0) m_style_config.max_visible_items = max_vis;
    if (max_dd_h > 0.0f) m_style_config.max_dropdown_height = max_dd_h;
    if (m_data.is_editable && m_input) {
        sync_editable_input();
    }
    if (layout_changed) {
        mark_needs_layout();
    }
}

void RenderComboBox::set_disabled(bool disabled) {
    if (m_state.is_disabled != disabled) {
        m_state.is_disabled = disabled;
        m_data.disabled = disabled;
        is_focusable = !disabled && !m_data.is_editable;
        cursor_shape = disabled ? CursorShape::Forbidden
                                : (m_data.is_editable ? CursorShape::IBeam : CursorShape::PointingHand);
        if (m_input) {
            m_input->set_disabled(disabled);
        }
        if (disabled) {
            close_popup(true);
            dispatch_style_event(ComboBoxStyleEvent{ComboBoxStyleEvent::Kind::StateReset});
        }
        mark_needs_paint();
    }
}

void RenderComboBox::open_popup() {
    if (m_state.is_disabled || m_state.is_open || m_data.items.empty()) return;
    m_state.is_open = true;
    dispatch_style_event(ComboBoxStyleEvent{ComboBoxStyleEvent::Kind::OpenChanged});

    Window* win = Window::for_node(this);
    if (win) {
        const int visible_count = std::min(static_cast<int>(m_data.items.size()), std::max(1, m_style_config.max_visible_items));
        const float ideal_h = static_cast<float>(visible_count) * m_style_config.item_height + 8.0f;
        const float max_dd_h = m_style_config.max_dropdown_height > 0.0f ? m_style_config.max_dropdown_height : 280.0f;
        float popup_h = std::min(ideal_h, max_dd_h);
        const float popup_w = std::max(size().x, 120.0f);

        Vec2 anchor = global_offset();
        bool in_client_tree = false;
        for (RenderNode* p = this; p != nullptr; p = p->parent()) {
            if (p == win->root_render_box()) {
                in_client_tree = true;
                break;
            }
        }
        if (in_client_tree) {
            anchor.y += win->titlebar_height();
        }
        const bool use_os = win->should_use_os_popup(m_data.popup_mode);
        const Rect bounds = use_os
            ? win->monitor_work_area_in_window_coords()
            : Rect::from_xywh(0.0f, win->titlebar_height(), win->size().x, std::max(0.0f, win->size().y - win->titlebar_height()));

        const float space_below = std::max(0.0f, bounds.max_y - (anchor.y + size().y + 4.0f) - 4.0f);
        const float space_above = std::max(0.0f, anchor.y - 4.0f - bounds.min_y - 4.0f);
        const bool open_upward = (space_below < popup_h && space_above > space_below);
        const float avail_space = open_upward ? space_above : space_below;
        if (avail_space >= m_style_config.item_height + 8.0f) {
            popup_h = std::min(popup_h, avail_space);
        }

        const float popup_y = open_upward
            ? std::max(bounds.min_y + 4.0f, anchor.y - popup_h - 4.0f)
            : (anchor.y + size().y + 4.0f);
        const float popup_x = std::clamp(anchor.x, bounds.min_x + 4.0f,
                                         std::max(bounds.min_x + 4.0f, bounds.max_x - popup_w - 4.0f));

        const auto host = win->ref();
        const MountedBoxRef self(this);
        auto entry_id_box = std::make_shared<uint64_t>(0);
        auto popup = make_render_node<RenderComboBoxPopup>(
            m_data.items,
            m_data.selected_index,
            m_style_config,
            m_style,
            open_upward,
            [self, host, entry_id_box](int chosen_idx) {
                if (!host || !self || !*entry_id_box || self->m_overlay_id != *entry_id_box) return;
                self->set_selected_index(chosen_idx, true);
                if (!host || !self || self->m_overlay_id != *entry_id_box) return;
                self->close_popup(false);
                if (host && self && self->m_data.is_editable && self->m_input) {
                    host.get()->focus_manager().request_focus(self->m_input.get(), false);
                }
            });

        m_popup_weak = popup;
        m_closing_popup = false;

        OverlayEntry entry;
        entry.content = popup;
        entry.global_pos = Vec2{popup_x, popup_y};
        entry.size = Vec2{popup_w, popup_h};
        entry.dismiss_on_outside_click = true;
        entry.is_modal = false;
        entry.allow_os_popup = true;
        entry.presentation_mode = m_data.popup_mode;
        entry.on_request_dismiss = [self, entry_id_box]() -> bool {
            auto* cb = self.get();
            if (!cb) return false;
            if (cb->m_overlay_id == *entry_id_box && cb->m_overlay_id != 0) {
                cb->m_last_dismiss_time = std::chrono::steady_clock::now();
                cb->close_popup(false);
                return true;
            }
            return false;
        };
        entry.on_dismiss = [self, entry_id_box]() {
            auto* cb = self.get();
            if (!cb) return;
            if (cb->m_overlay_id == *entry_id_box) {
                cb->m_overlay_id = 0;
                cb->m_overlay_win = {};
                cb->m_closing_popup = false;
                cb->m_popup_weak.reset();
                cb->m_state.is_open = false;
                cb->m_last_dismiss_time = std::chrono::steady_clock::now();
                cb->dispatch_style_event(ComboBoxStyleEvent{ComboBoxStyleEvent::Kind::OpenChanged});
                cb->mark_needs_paint();
            }
        };

        m_overlay_win = host;
        m_overlay_id = win->show_overlay(std::move(entry));
        *entry_id_box = m_overlay_id;
    }

    mark_needs_paint();
}

void RenderComboBox::close_popup(bool immediate) {
    if (m_overlay_id != 0) {
        const uint64_t id = m_overlay_id;
        const auto host = m_overlay_win;
        auto popup = m_popup_weak.lock();
        if (!immediate && popup && !popup->is_closing() && !m_closing_popup) {
            m_closing_popup = true;
            m_popup_weak.reset();
            popup->start_close([self = MountedBoxRef(this), host, id]() {
                if (self && self->m_overlay_id == id && self->m_overlay_win.get() == host.get()) {
                    self->m_overlay_id = 0;
                    self->m_overlay_win = {};
                    self->m_closing_popup = false;
                }
                if (auto* owner = host.get()) owner->hide_overlay(id);
            });
        } else {
            m_overlay_id = 0;
            m_overlay_win = {};
            m_closing_popup = false;
            m_popup_weak.reset();
            if (auto* owner = host.get()) owner->hide_overlay(id);
        }
    }
    if (m_state.is_open) {
        m_state.is_open = false;
        dispatch_style_event(ComboBoxStyleEvent{ComboBoxStyleEvent::Kind::OpenChanged});
        mark_needs_paint();
    }
}

void RenderComboBox::perform_layout() {
    if (!m_style) {
        m_style = std::shared_ptr<IComboBoxStyle>(StyleRegistry::create<IComboBoxStyle, FluentComboBoxStyle>());
    }
    set_size(m_style->measure(m_data, m_state, m_style_config, m_constraints, ThemeContext::current()));
    if (m_data.is_editable && m_input) {
        m_input->layout(BoxConstraints::tight(size()), false);
        m_input->set_offset(Vec2{0.0f, 0.0f});
    }
}

void RenderComboBox::paint(PaintContext& ctx) {
    if (!m_style) {
        m_style = std::shared_ptr<IComboBoxStyle>(StyleRegistry::create<IComboBoxStyle, FluentComboBoxStyle>());
    }
    if (m_data.is_editable && m_input) {
        PaintContext::OffsetScope scope(ctx, m_input->offset());
        m_input->paint(ctx);
    }
    m_style->paint_trigger(ctx, bounds(), m_data, m_state, m_style_config, ThemeContext::current(), *this);
}

void RenderComboBox::dispatch_style_event(const ComboBoxStyleEvent& ev) {
    if (m_style) {
        m_style->on_event(ev, m_data, m_state, m_style_config, ThemeContext::current(), *this);
    }
}

void RenderComboBox::step_selection(int delta) {
    const int count = static_cast<int>(m_data.items.size());
    if (count == 0) return;
    int cur = m_data.selected_index;
    for (int tries = 0; tries < count; ++tries) {
        cur = std::clamp(cur + delta, 0, count - 1);
        if (!m_data.items[static_cast<size_t>(cur)].disabled()) {
            set_selected_index(cur, true);
            return;
        }
        if ((delta < 0 && cur == 0) || (delta > 0 && cur == count - 1)) break;
    }
}

void RenderComboBox::setup_behavior() {
    on_pointer_enter = [this](PointerEvent&) {
        if (m_data.is_editable) return;
        m_state.is_hovered = true;
        mark_needs_paint();
    };

    on_pointer_hover = [this](PointerEvent& e) {
        if (m_data.is_editable) return;
        if (!m_state.is_disabled) {
            dispatch_style_event(ComboBoxStyleEvent{
                ComboBoxStyleEvent::Kind::PointerHover,
                e.local_position,
                e.device_kind == PointerDeviceKind::Touch
            });
        }
    };

    on_pointer_exit = [this](PointerEvent&) {
        if (m_data.is_editable) return;
        m_state.is_hovered = false;
        m_state.is_pressed = false;
        dispatch_style_event(ComboBoxStyleEvent{ComboBoxStyleEvent::Kind::PointerExit});
        mark_needs_paint();
    };

    m_tap.allow_pointer_predicate = [this](const PointerEvent& e) {
        return !m_state.is_disabled && !m_data.is_editable && e.button == PointerButton::Primary;
    };
    m_tap.on_tap_down = [this](const PointerEvent& e) {
        m_arena_tap_active = true;
        const auto now = std::chrono::steady_clock::now();
        if (m_last_dismiss_time.time_since_epoch().count() != 0 &&
            std::chrono::duration<float>(now - m_last_dismiss_time).count() < 0.06f) {
            m_suppress_next_open = true;
            return;
        }
        m_suppress_next_open = false;
        m_state.is_pressed = true;
        dispatch_style_event(ComboBoxStyleEvent{ComboBoxStyleEvent::Kind::InteractionChanged});
        if (!e.is_touch()) {
            toggle_popup();
        }
        mark_needs_paint();
    };
    m_tap.on_tap = [this](const PointerEvent& e) {
        m_arena_tap_active = false;
        m_state.is_pressed = false;
        if (e.is_touch()) {
            m_state.is_hovered = false;
            dispatch_style_event(ComboBoxStyleEvent{ComboBoxStyleEvent::Kind::PointerExit});
            if (!m_suppress_next_open && !m_state.is_disabled) {
                toggle_popup();
            }
        } else {
            dispatch_style_event(ComboBoxStyleEvent{ComboBoxStyleEvent::Kind::InteractionChanged});
        }
        m_suppress_next_open = false;
        mark_needs_paint();
    };
    m_tap.on_tap_cancel = [this]() {
        m_arena_tap_active = false;
        m_suppress_next_open = false;
        if (m_state.is_pressed) {
            m_state.is_pressed = false;
            dispatch_style_event(ComboBoxStyleEvent{ComboBoxStyleEvent::Kind::InteractionChanged});
            mark_needs_paint();
        }
    };
    add_recognizer(&m_tap);

    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        m_suppress_next_open = false;
        m_state.is_hovered = false;
        m_state.is_pressed = false;
        dispatch_style_event(ComboBoxStyleEvent{ComboBoxStyleEvent::Kind::PointerCancel});
        mark_needs_paint();
    };

    on_pointer_down = [this](PointerEvent&) {
        if (m_data.is_editable) return;
        if (m_arena_tap_active) return;
        if (m_state.is_disabled) return;
        const auto now = std::chrono::steady_clock::now();
        if (m_last_dismiss_time.time_since_epoch().count() != 0 &&
            std::chrono::duration<float>(now - m_last_dismiss_time).count() < 0.06f) {
            return;
        }
        m_state.is_pressed = true;
        dispatch_style_event(ComboBoxStyleEvent{ComboBoxStyleEvent::Kind::InteractionChanged});
        toggle_popup();
        mark_needs_paint();
    };

    on_pointer_up = [this](PointerEvent&) {
        if (m_data.is_editable) return;
        if (m_arena_tap_active) return;
        if (m_state.is_pressed) {
            m_state.is_pressed = false;
            dispatch_style_event(ComboBoxStyleEvent{ComboBoxStyleEvent::Kind::InteractionChanged});
            mark_needs_paint();
        }
    };

    on_focus = [this](FocusEvent& e) {
        m_state.is_focused = e.gained_focus;
        if (!e.gained_focus && m_state.is_open) {
            close_popup();
        }
        mark_needs_paint();
    };

    on_key_event = [this](const KeyEvent& e) -> KeyEventResult {
        if (!e.is_down() || m_state.is_disabled) return KeyEventResult::Ignored;
        if (e.logical_key == LogicalKey::arrow_up) {
            step_selection(-1);
            return KeyEventResult::Handled;
        } else if (e.logical_key == LogicalKey::arrow_down) {
            step_selection(+1);
            return KeyEventResult::Handled;
        } else if (e.logical_key == LogicalKey::home) {
            for (size_t i = 0; i < m_data.items.size(); ++i) {
                if (!m_data.items[i].disabled()) { set_selected_index(static_cast<int>(i), true); break; }
            }
            return KeyEventResult::Handled;
        } else if (e.logical_key == LogicalKey::end) {
            for (size_t i = m_data.items.size(); i > 0; --i) {
                if (!m_data.items[i - 1].disabled()) { set_selected_index(static_cast<int>(i - 1), true); break; }
            }
            return KeyEventResult::Handled;
        } else if (e.logical_key == LogicalKey::enter ||
                   e.logical_key == LogicalKey::numpad_enter ||
                   e.logical_key == LogicalKey::space) {
            toggle_popup();
            return KeyEventResult::Handled;
        } else if (e.logical_key == LogicalKey::escape && m_state.is_open) {
            close_popup();
            return KeyEventResult::Handled;
        }
        return KeyEventResult::Ignored;
    };
}

} // namespace ktui
