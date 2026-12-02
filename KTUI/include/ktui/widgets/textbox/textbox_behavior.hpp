#pragma once

namespace ktui {

inline KeyEventResult RenderTextBox::handle_text_key(const KeyEvent& ev) {
    if (!m_state.is_focused || m_state.is_disabled) return KeyEventResult::Ignored;

    if (ev.is_down_or_repeat()) {
        if (m_show_touch_handles) {
            m_show_touch_handles = false;
            m_touch_handles.hide();
        }
        const LogicalKeyboardKey lk = ev.logical_key;

        // Ctrl / macOS Cmd 快捷键
        if (ev.modifiers.primary_shortcut()) {
            if (lk == LogicalKey::key_a) {
                select_all();
                return KeyEventResult::Handled;
            } else if (lk == LogicalKey::key_c) {
                if (has_selection() && (!m_data.is_password || m_data.is_password_revealed)) {
                    Clipboard::set_text(selected_text());
                }
                return KeyEventResult::Handled;
            } else if (lk == LogicalKey::key_x) {
                if (has_selection() && !m_state.is_read_only && (!m_data.is_password || m_data.is_password_revealed)) {
                    push_undo_snapshot();
                    Clipboard::set_text(selected_text());
                    delete_selection_internal();
                    notify_changed();
                }
                return KeyEventResult::Handled;
            } else if (lk == LogicalKey::key_v) {
                if (!m_state.is_read_only) {
                    std::string clip = Clipboard::get_text();
                    std::string filtered;
                    for (char c : clip) {
                        if (c != '\r' && c != '\n') filtered += c;
                    }
                    if (!filtered.empty()) {
                        insert_text_internal(filtered);
                    }
                }
                return KeyEventResult::Handled;
            } else if (lk == LogicalKey::key_z) {
                if (ev.modifiers.shift) redo();
                else undo();
                return KeyEventResult::Handled;
            } else if (lk == LogicalKey::key_y) {
                redo();
                return KeyEventResult::Handled;
            }
        }

        bool consumed = false;
        if (lk == LogicalKey::backspace) {
            consumed = true;
            if (m_state.is_read_only) return KeyEventResult::Handled;
            if (has_selection()) {
                push_undo_snapshot();
                delete_selection_internal();
                notify_changed();
            } else if (m_cursor_index > 0) {
                push_undo_snapshot();
                size_t prev = prev_utf8_char_index(m_data.text, m_cursor_index);
                m_data.text.erase(prev, m_cursor_index - prev);
                m_cursor_index = prev;
                m_selection_anchor = m_cursor_index;
                notify_changed();
            }
        } else if (lk == LogicalKey::del) {
            consumed = true;
            if (m_state.is_read_only) return KeyEventResult::Handled;
            if (has_selection()) {
                push_undo_snapshot();
                delete_selection_internal();
                notify_changed();
            } else if (m_cursor_index < m_data.text.length()) {
                push_undo_snapshot();
                size_t next = next_utf8_char_index(m_data.text, m_cursor_index);
                m_data.text.erase(m_cursor_index, next - m_cursor_index);
                notify_changed();
            }
        } else if (lk == LogicalKey::arrow_left) {
            consumed = true;
            if (ev.modifiers.shift) {
                if (m_cursor_index > 0) {
                    m_cursor_index = prev_utf8_char_index(m_data.text, m_cursor_index);
                }
            } else {
                if (has_selection()) {
                    m_cursor_index = selection_start();
                    m_selection_anchor = m_cursor_index;
                } else if (m_cursor_index > 0) {
                    m_cursor_index = prev_utf8_char_index(m_data.text, m_cursor_index);
                    m_selection_anchor = m_cursor_index;
                }
            }
        } else if (lk == LogicalKey::arrow_right) {
            consumed = true;
            if (ev.modifiers.shift) {
                if (m_cursor_index < m_data.text.length()) {
                    m_cursor_index = next_utf8_char_index(m_data.text, m_cursor_index);
                }
            } else {
                if (has_selection()) {
                    m_cursor_index = selection_end();
                    m_selection_anchor = m_cursor_index;
                } else if (m_cursor_index < m_data.text.length()) {
                    m_cursor_index = next_utf8_char_index(m_data.text, m_cursor_index);
                    m_selection_anchor = m_cursor_index;
                }
            }
        } else if (lk == LogicalKey::home) {
            consumed = true;
            m_cursor_index = 0;
            if (!ev.modifiers.shift) m_selection_anchor = 0;
        } else if (lk == LogicalKey::end) {
            consumed = true;
            m_cursor_index = m_data.text.length();
            if (!ev.modifiers.shift) m_selection_anchor = m_cursor_index;
        } else if (lk == LogicalKey::enter || lk == LogicalKey::numpad_enter) {
            consumed = true;
            if (m_data.on_submit) m_data.on_submit(m_data.text);
        }

        if (consumed) {
            m_blink_visible = true;
            m_last_blink_time = std::chrono::steady_clock::now();
            m_spring_caret.notify_activity();
            if (m_show_touch_handles) {
                m_show_touch_handles = false;
                m_touch_handles.hide();
            }
            ensure_cursor_visible();
            mark_needs_paint();
            return KeyEventResult::Handled;
        }
    }
    return KeyEventResult::Ignored;
}

inline void RenderTextBox::setup_behavior() {
    on_focus = [this](FocusEvent& ev) {
        m_state.is_focused = ev.gained_focus;
        trigger_focus_animations(ev.gained_focus);
        mark_needs_paint();
    };

    on_pointer_enter = [this](PointerEvent&) {
        if (!m_state.is_disabled) {
            m_state.is_hovered = true;
            is_hovered = true;
            mark_needs_paint();
        }
    };

    on_pointer_exit = [this](PointerEvent&) {
        if (!m_state.is_disabled) {
            m_state.is_hovered = false;
            is_hovered = false;
            mark_needs_paint();
        }
    };

    m_touch_tap.allow_pointer_predicate = [this](const PointerEvent& ev) {
        if (m_state.is_disabled || !ev.is_touch() || ev.button != PointerButton::Primary) return false;
        if (m_touch_tap_exclude_predicate && m_touch_tap_exclude_predicate(ev)) return false;
        return true;
    };
    m_touch_tap.on_tap_down = [this](const PointerEvent& ev) {
        m_arena_tap_active = true;
        if (!m_ghost_suggestions.empty() || m_ghost_predictor) {
            m_ghost_touch_swiping = true;
            m_ghost_touch_accepted = false;
            m_ghost_touch_start_x = ev.local_position.x;
            m_ghost_touch_start_y = ev.local_position.y;
        }
    };
    m_touch_tap.on_tap = [this](const PointerEvent& ev) {
        m_arena_tap_active = false;
        m_ghost_touch_swiping = false;
        m_ghost_touch_accepted = false;
        if (m_state.is_disabled) return;

        // 密码显示/隐藏眼睛按钮命中测试
        if (m_data.is_password && m_data.show_reveal_button) {
            float eye_x = bounds().max_x - 40.0f;
            if (ev.local_position.x >= eye_x) {
                m_data.is_password_revealed = !m_data.is_password_revealed;
                mark_needs_paint();
                return;
            }
        }

        // 延迟至手势确认轻点后才请求焦点（防止滑屏经过文本输入框误弹软键盘）
        if (Window* win = Window::active_window()) {
            win->focus_manager().request_focus(this);
            win->request_show_ime();
        }

        auto now = std::chrono::steady_clock::now();
        const bool has_prev = (m_last_click_time.time_since_epoch().count() != 0);
        const float dt_ms = has_prev
            ? std::chrono::duration<float, std::milli>(now - m_last_click_time).count()
            : 1e6f;
        const float click_dist = std::hypot(ev.local_position.x - m_last_click_pos.x,
                                            ev.local_position.y - m_last_click_pos.y);
        if (has_prev && dt_ms < 400.0f && click_dist <= 18.0f) {
            m_click_count = (m_click_count % 3) + 1;
        } else {
            m_click_count = 1;
        }
        m_last_click_time = now;
        m_last_click_pos = ev.local_position;

        auto style = resolve_current_style();
        float start_x = style.padding.left - m_scroll_offset_x;
        float click_x = ev.local_position.x - start_x;
        std::string_view display_text = get_display_text();

        if (m_click_count == 2) {
            m_pending_touch_collapse = false;
            select_word_at(click_x, display_text, style.font_size);
            if (has_selection()) {
                Window::trigger_haptic_global(HapticFeedbackKind::SelectionClick);
                m_show_touch_handles = true;
                sync_touch_handles();
                open_context_menu(ev.position, true);
            }
        } else if (m_click_count == 3) {
            m_pending_touch_collapse = false;
            select_all();
            if (has_selection()) {
                Window::trigger_haptic_global(HapticFeedbackKind::SelectionClick);
                m_show_touch_handles = true;
                sync_touch_handles();
                open_context_menu(ev.position, true);
            }
        } else {
            m_pending_touch_collapse = false;
            m_cursor_index = get_char_index_at(click_x, display_text, style.font_size);
            m_selection_anchor = m_cursor_index;
            if (m_state.is_focused && !m_data.text.empty()) {
                m_show_touch_handles = true;
                sync_touch_handles();
            } else {
                m_show_touch_handles = false;
                m_touch_handles.hide();
            }
        }
        m_blink_visible = true;
        m_last_blink_time = now;
        ensure_cursor_visible();
        mark_needs_paint();
    };
    m_touch_tap.on_tap_cancel = [this]() {
        m_arena_tap_active = false;
        m_pending_touch_collapse = false;
    };
    add_recognizer(&m_touch_tap);

    on_pointer_down = [this](PointerEvent& ev) {
        if (m_state.is_disabled) return;
        if (ev.button == PointerButton::Secondary) {
            m_pending_touch_collapse = false;
            m_state.is_dragging_selection = false;
            m_drag_threshold_passed = false;
            const bool is_touch = (ev.device_kind == PointerDeviceKind::Touch);
            if (is_touch && !has_selection() && !m_data.text.empty()) {
                auto style = resolve_current_style();
                float start_x = style.padding.left - m_scroll_offset_x;
                float click_x = ev.local_position.x - start_x;
                select_word_at(click_x, get_display_text(), style.font_size);
            }
            if (is_touch) {
                m_show_touch_handles = true;
                sync_touch_handles();
            }
            open_context_menu(ev.position, is_touch);
            ev.stop_propagation();
            return;
        }
        if (ev.button != PointerButton::Primary) return;

        const bool is_touch = (ev.device_kind == PointerDeviceKind::Touch);
        if (is_touch && m_arena_tap_active) return; // Touch 由 m_touch_tap / m_touch_long_press 经 GestureArena 处理
        if (is_touch && (!m_ghost_suggestions.empty() || m_ghost_predictor)) {
            m_ghost_touch_swiping = true;
            m_ghost_touch_accepted = false;
            m_ghost_touch_start_x = ev.local_position.x;
            m_ghost_touch_start_y = ev.local_position.y;
        }
        auto now = std::chrono::steady_clock::now();
        const bool has_prev = (m_last_click_time.time_since_epoch().count() != 0);
        const float dt_ms = has_prev
            ? std::chrono::duration<float, std::milli>(now - m_last_click_time).count()
            : 1e6f;
        const float click_dist = std::hypot(ev.local_position.x - m_last_click_pos.x,
                                            ev.local_position.y - m_last_click_pos.y);
        const float max_multi_dist = is_touch ? 18.0f : 6.0f;
        if (has_prev && dt_ms < 400.0f && click_dist <= max_multi_dist) {
            m_click_count = (m_click_count % 3) + 1;
        } else {
            m_click_count = 1;
        }
        m_last_click_time = now;
        m_last_click_pos = ev.local_position;

        // 密码显示/隐藏眼睛按钮命中测试
        if (m_data.is_password && m_data.show_reveal_button) {
            float eye_x = bounds().max_x - (ev.is_touch() ? 40.0f : 24.0f);
            if (ev.local_position.x >= eye_x) {
                m_data.is_password_revealed = !m_data.is_password_revealed;
                mark_needs_paint();
                ev.stop_propagation();
                return;
            }
        }

        auto style = resolve_current_style();
        float start_x = style.padding.left - m_scroll_offset_x;
        float click_x = ev.local_position.x - start_x;
        std::string_view display_text = get_display_text();

        if (!is_touch) {
            m_show_touch_handles = false;
            m_touch_handles.hide();
        }

        if (m_click_count == 2) {
            m_pending_touch_collapse = false;
            m_state.is_dragging_selection = false;
            m_drag_threshold_passed = false;
            select_word_at(click_x, display_text, style.font_size);
            if (is_touch && has_selection()) {
                m_show_touch_handles = true;
                sync_touch_handles();
                open_context_menu(ev.position, true);
            }
        } else if (m_click_count == 3) {
            m_pending_touch_collapse = false;
            m_state.is_dragging_selection = false;
            m_drag_threshold_passed = false;
            select_all();
            if (is_touch && has_selection()) {
                m_show_touch_handles = true;
                sync_touch_handles();
                open_context_menu(ev.position, true);
            }
        } else {
            size_t new_index = get_char_index_at(click_x, display_text, style.font_size);
            if (is_touch) {
                if (has_selection()) {
                    m_pending_touch_collapse = true;
                    m_pending_touch_collapse_index = new_index;
                } else {
                    m_pending_touch_collapse = false;
                    m_cursor_index = new_index;
                    m_selection_anchor = m_cursor_index;
                }
                m_state.is_dragging_selection = false;
                m_drag_threshold_passed = false;
            } else {
                m_pending_touch_collapse = false;
                m_cursor_index = new_index;
                if (!ev.modifiers.shift) {
                    m_selection_anchor = m_cursor_index;
                }
                m_state.is_dragging_selection = true;
                m_drag_start_local = ev.local_position;
                m_drag_threshold_passed = false;
            }
        }

        m_blink_visible = true;
        m_last_blink_time = std::chrono::steady_clock::now();
        ensure_cursor_visible();
        mark_needs_paint();
    };

    on_pointer_move = [this](PointerEvent& ev) {
        if (ev.is_touch() && m_ghost_touch_swiping && !m_ghost_touch_accepted && !m_ghost_suffix.empty()) {
            float dx = ev.local_position.x - m_ghost_touch_start_x;
            float dy = ev.local_position.y - m_ghost_touch_start_y;
            if (dx > 28.0f && touch::is_horizontal_drag(dx, dy)) {
                m_ghost_touch_accepted = accept_next_word();
                if (m_ghost_touch_accepted) {
                    ev.stop_propagation();
                    return;
                }
            }
        }
        if (m_state.is_dragging_selection && !m_state.is_disabled) {
            if (!m_drag_threshold_passed) {
                float d = std::hypot(ev.local_position.x - m_drag_start_local.x,
                                     ev.local_position.y - m_drag_start_local.y);
                if (d < 3.5f) {
                    ev.stop_propagation();
                    return;
                }
                m_drag_threshold_passed = true;
            }
            auto style = resolve_current_style();
            float start_x = style.padding.left - m_scroll_offset_x;
            float click_x = ev.local_position.x - start_x;
            std::string_view display_text = get_display_text();
            m_cursor_index = get_char_index_at(click_x, display_text, style.font_size);
            ensure_cursor_visible();
            mark_needs_paint();
            ev.stop_propagation();
        }
    };

    on_pointer_up = [this](PointerEvent& ev) {
        m_ghost_touch_swiping = false;
        m_ghost_touch_accepted = false;
        const bool was_dragging = m_state.is_dragging_selection;
        m_state.is_dragging_selection = false;
        m_drag_threshold_passed = false;
        if (m_pending_touch_collapse) {
            m_pending_touch_collapse = false;
            m_cursor_index = std::min(m_pending_touch_collapse_index, m_data.text.size());
            m_selection_anchor = m_cursor_index;
            ensure_cursor_visible();
            mark_needs_paint();
        }
        if (ev.device_kind == PointerDeviceKind::Touch && m_state.is_focused && !m_state.is_disabled) {
            if (!m_data.text.empty()) {
                m_show_touch_handles = true;
                sync_touch_handles();
            } else {
                m_show_touch_handles = false;
                m_touch_handles.hide();
            }
        }
        if (was_dragging) {
            ev.stop_propagation();
        }
    };

    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        m_ghost_touch_swiping = false;
        m_ghost_touch_accepted = false;
        m_state.is_hovered = false;
        is_hovered = false;
        m_pending_touch_collapse = false;
        m_state.is_dragging_selection = false;
        m_drag_threshold_passed = false;
        mark_needs_paint();
    };

    on_key_event = [this](const KeyEvent& ev) -> KeyEventResult {
        if (m_key_intercept) {
            const KeyEventResult r = m_key_intercept(ev);
            if (r != KeyEventResult::Ignored) return r;
        }
        if ((!m_ghost_suggestions.empty() || m_ghost_predictor) &&
            !m_ghost_suffix.empty() && ev.is_down_or_repeat()) {
            if (ev.logical_key == LogicalKey::tab) { // Tab 逐词补全
                if (accept_next_word()) {
                    return KeyEventResult::Handled;
                }
            } else if (ev.logical_key == LogicalKey::arrow_right && m_cursor_index >= m_data.text.size()) {
                if (accept_next_word()) {
                    return KeyEventResult::Handled;
                }
            } else if (ev.logical_key == LogicalKey::escape) { // Esc 忽略本次建议
                dismiss_ghost();
                return KeyEventResult::Handled;
            }
        }
        return handle_text_key(ev);
    };

    m_touch_long_press.touch_only = true;
    m_touch_long_press.on_long_press_start = [this](const PointerEvent& ev) {
        if (m_state.is_disabled) return;
        m_arena_tap_active = false;
        m_pending_touch_collapse = false;
        m_state.is_dragging_selection = false;
        m_drag_threshold_passed = false;
        if (Window* win = Window::active_window()) {
            win->focus_manager().request_focus(this);
            win->request_show_ime();
        }
        const bool had_selection = has_selection();
        if (!had_selection && !m_data.text.empty()) {
            auto style = resolve_current_style();
            float start_x = style.padding.left - m_scroll_offset_x;
            float click_x = ev.local_position.x - start_x;
            select_word_at(click_x, get_display_text(), style.font_size);
        }
        m_lp_anchor_start = selection_start();
        m_lp_anchor_end = selection_end();
        m_lp_dragging = !had_selection && !m_data.text.empty();
        m_lp_moved = false;
        Window::trigger_haptic_global(HapticFeedbackKind::SelectionClick);
        m_show_touch_handles = true;
        sync_touch_handles();
        open_context_menu(ev.position, true);
        mark_needs_paint();
    };
    m_touch_long_press.on_long_press_move_update = [this](const PointerEvent& ev) {
        if (!m_lp_dragging || m_state.is_disabled || m_data.text.empty()) return;
        m_lp_moved = true;
        if (Window* win = Window::active_window()) {
            win->overlay_manager().dismiss_non_modal();
        }
        auto style = resolve_current_style();
        float start_x = style.padding.left - m_scroll_offset_x;
        float cur_x = ev.local_position.x - start_x;
        const size_t char_idx = get_char_index_at(cur_x, get_display_text(), style.font_size);
        const auto [ws, we] = find_word_boundaries(char_idx);
        if (ws < m_lp_anchor_start) {
            m_selection_anchor = m_lp_anchor_end;
            m_cursor_index = ws;
        } else if (we > m_lp_anchor_end) {
            m_selection_anchor = m_lp_anchor_start;
            m_cursor_index = we;
        } else {
            m_selection_anchor = m_lp_anchor_start;
            m_cursor_index = m_lp_anchor_end;
        }
        sync_touch_handles();
        ensure_cursor_visible();
        mark_needs_paint();
    };
    m_touch_long_press.on_long_press_end = [this](const PointerEvent& ev) {
        const bool was_moved = m_lp_moved;
        m_lp_dragging = false;
        m_lp_moved = false;
        if (m_state.is_disabled) return;
        if (was_moved && has_selection()) {
            m_show_touch_handles = true;
            sync_touch_handles();
            open_context_menu(ev.position, true);
        }
        mark_needs_paint();
    };
    add_recognizer(&m_touch_long_press);

    m_text_scroll_drag.touch_only = true;
    m_text_scroll_drag.allow_pointer_predicate = [this](const PointerEvent& ev) {
        if (m_state.is_disabled || !ev.is_touch() || ev.button != PointerButton::Primary) return false;
        if (!m_ghost_suggestions.empty() || m_ghost_predictor) return false;
        if (m_touch_tap_exclude_predicate && m_touch_tap_exclude_predicate(ev)) return false;
        return compute_max_scroll_x() > 0.5f;
    };
    m_text_scroll_drag.on_start = [this](const DragStartDetails&) {
        m_arena_tap_active = false;
        m_ghost_touch_swiping = false;
        if (m_show_touch_handles) {
            m_show_touch_handles = false;
            m_touch_handles.hide();
        }
    };
    m_text_scroll_drag.on_update = [this](const DragUpdateDetails& d) {
        const float max_s = compute_max_scroll_x();
        if (max_s <= 0.0f) return;
        const float next = std::clamp(m_scroll_offset_x - d.delta.x, 0.0f, max_s);
        if (std::abs(next - m_scroll_offset_x) > 0.01f) {
            m_scroll_offset_x = next;
            mark_needs_paint();
        }
    };
    add_recognizer(&m_text_scroll_drag);
}

} // namespace ktui
