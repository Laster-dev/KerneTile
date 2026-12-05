#include <ktui/widgets/text_area/text_area_logic.hpp>

namespace ktui {

void RenderTextArea::paint(PaintContext& ctx) {
    const Theme& theme = ThemeContext::current();
    bool anim_f = FluentInputChrome::step_focus_anim(m_focus_anim, m_focused && !m_disabled);
    bool anim_sb = m_scroll.update_frame(m_hovered);
    if (anim_f || anim_sb) mark_needs_paint();

    Rect box = box_rect();
    // WinUI 3 TextBox / RichEditBox 原生风格底板
    Color text_c = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, m_disabled ? 0.36f : 0.96f}
                                 : Color{0.0f, 0.0f, 0.0f, m_disabled ? 0.36f : 0.90f};
    Color ph_c   = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.54f} : Color{0.0f, 0.0f, 0.0f, 0.54f};
    Color winui_accent = theme.is_dark
        ? Color{96.0f / 255.0f, 205.0f / 255.0f, 255.0f / 255.0f, 1.0f}  // WinUI 3 Dark #60CDFF
        : Color{0.0f, 95.0f / 255.0f, 184.0f / 255.0f, 1.0f};            // WinUI 3 Light #005FB8

    if (!m_header.empty()) {
        ctx.draw_text(m_header, PointF{0.0f, 2.0f}, 13.0f, text_c);
    }

    Color bg, border, bottom_line;
    if (theme.is_dark) {
        bg = m_disabled ? Color{1.0f, 1.0f, 1.0f, 0.03f}
           : (m_focused ? Color{30.0f / 255.0f, 30.0f / 255.0f, 30.0f / 255.0f, 0.96f}
                        : (m_hovered ? Color{1.0f, 1.0f, 1.0f, 0.08f} : Color{1.0f, 1.0f, 1.0f, 0.055f}));
        border      = Color{1.0f, 1.0f, 1.0f, m_disabled ? 0.05f : 0.08f};
        bottom_line = Color{1.0f, 1.0f, 1.0f, m_disabled ? 0.06f : 0.54f};
    } else {
        bg = m_disabled ? Color{0.96f, 0.96f, 0.96f, 0.55f}
           : (m_focused ? Color{1.0f, 1.0f, 1.0f, 1.0f}
                        : (m_hovered ? Color{249.0f / 255.0f, 249.0f / 255.0f, 249.0f / 255.0f, 0.65f}
                                     : Color{1.0f, 1.0f, 1.0f, 0.72f}));
        border      = Color{0.0f, 0.0f, 0.0f, m_disabled ? 0.05f : 0.08f};
        bottom_line = Color{0.0f, 0.0f, 0.0f, m_disabled ? 0.06f : 0.45f};
    }

    ctx.draw_rect(box, bg, 4.0f, 0.0f);
    ctx.draw_rect(box, border, 4.0f, 1.0f);
    ctx.push_clip(box, 4.0f);
    ctx.draw_rect(Rect::from_xywh(box.min_x, box.max_y - 1.0f, box.width(), 1.0f), bottom_line, 0.0f, 0.0f);
    if (m_focus_anim > 0.01f && !m_disabled) {
        float half_w = box.width() * 0.5f * m_focus_anim;
        float cx = (box.min_x + box.max_x) * 0.5f;
        ctx.draw_rect(Rect::from_xywh(cx - half_w, box.max_y - 2.0f, half_w * 2.0f, 2.0f), winui_accent, 0.0f, 0.0f);
    }
    ctx.pop_clip();

    Rect clip = Rect::from_xywh(box.min_x + 2.0f, box.min_y + 2.0f,
                                std::max(0.0f, box.width() - 4.0f),
                                std::max(0.0f, box.height() - 4.0f));
    ctx.push_clip(clip, 3.0f);

    float scroll_y = m_scroll.offset();
    const bool show_sel = has_selection() && m_ime_preedit.empty();
    const size_t s_start = sel_start();
    const size_t s_end = sel_end();
    Color sel_col = FluentInputChrome::selection_bg(theme, m_focused);
    Color sel_txt_col = FluentInputChrome::selection_text(theme);

    if (m_text.empty() && m_ime_preedit.empty()) {
        if (!m_placeholder.empty()) {
            ctx.draw_text(m_placeholder, PointF{box.min_x + 11.0f, box.min_y + 8.0f}, kFontSize, ph_c);
        }
    } else {
        const size_t pre_start = m_caret;
        const size_t pre_end = m_caret + m_ime_preedit.size();
        for (size_t i = 0; i < m_lines.size(); ++i) {
            float ly = box.min_y + 8.0f + static_cast<float>(i) * kLineH - scroll_y;
            if (ly + kLineH < box.min_y || ly > box.max_y) continue;
            const auto& line = m_lines[i];

            // 先绘制常规行文本
            if (!line.text.empty()) {
                ctx.draw_text(line.text, PointF{box.min_x + 11.0f, ly}, kFontSize, text_c);
            }

            // WinUI 3 原生逐行选区：聚焦时实心强调色底块 + 裁剪反白前景文字 (#FFFFFF)
            if (show_sel) {
                size_t ov_s = std::max(s_start, line.start);
                size_t ov_e = std::min(s_end, line.end);
                bool spans_newline = (s_start <= line.end && s_end > line.end);
                if (ov_s < ov_e || spans_newline) {
                    size_t rel_s = (ov_s > line.start) ? std::min(ov_s - line.start, line.text.size()) : 0;
                    size_t rel_e = (ov_e > line.start) ? std::min(ov_e - line.start, line.text.size()) : 0;
                    float x0 = box.min_x + 11.0f + TextMeasure::measure_width(line.text.substr(0, rel_s), kFontSize);
                    float x1 = box.min_x + 11.0f + TextMeasure::measure_width(line.text.substr(0, rel_e), kFontSize);
                    if (spans_newline) x1 += 6.0f;
                    if (x1 > x0) {
                        Rect sel_r = Rect::from_xywh(x0, ly - 1.0f, x1 - x0, kLineH);
                        ctx.draw_rect(sel_r, sel_col, 0.0f, 0.0f);
                        if (m_focused && !line.text.empty()) {
                            ctx.push_clip(sel_r, 0.0f);
                            ctx.draw_text(line.text, PointF{box.min_x + 11.0f, ly}, kFontSize, sel_txt_col);
                            ctx.pop_clip();
                        }
                    }
                }
            }

            // IME 预编辑下划线
            if (!m_ime_preedit.empty()) {
                size_t ps = std::max(pre_start, line.start);
                size_t pe = std::min(pre_end, line.end);
                if (ps < pe) {
                    size_t rel_s = std::min(ps - line.start, line.text.size());
                    size_t rel_e = std::min(pe - line.start, line.text.size());
                    float ux0 = box.min_x + 11.0f + TextMeasure::measure_width(line.text.substr(0, rel_s), kFontSize);
                    float ux1 = box.min_x + 11.0f + TextMeasure::measure_width(line.text.substr(0, rel_e), kFontSize);
                    ctx.draw_rect(Rect::from_xywh(ux0, ly + kLineH - 3.0f, std::max(2.0f, ux1 - ux0), 1.5f),
                                  winui_accent, 0.0f, 0.0f);
                }
            }
        }
    }

    if (m_focused && !m_disabled) {
        PointF cp = caret_local_pos();
        if (m_smooth_caret) {
            auto frame = m_spring_caret.evaluate(std::round(cp.x), std::round(cp.y), 1.5f, kLineH - 3.0f, true, false);
            if (frame.visible) {
                Color c = text_c;
                c.a *= frame.opacity;
                if (c.a > 0.01f) {
                    ctx.draw_rect(frame.rect, c, 0.75f, 0.0f);
                }
            }
            if (frame.animating) mark_needs_paint();
        } else if (m_caret_visible) {
            ctx.draw_rect(Rect::from_xywh(std::round(cp.x), std::round(cp.y), 1.5f, kLineH - 3.0f),
                          text_c, 0.5f, 0.0f);
        }
    } else if (m_smooth_caret) {
        m_spring_caret.reset();
    }

    m_scroll.paint_scrollbar(ctx, theme);
    ctx.pop_clip();
}

void RenderTextArea::setup_behavior() {
    m_scroll.attach(*this, ScrollableController::Config{
        .get_viewport = [this]() { return box_rect(); },
        .get_content_height = [this]() {
            return static_cast<float>(std::max<size_t>(1, m_lines.size())) * kLineH + 16.0f;
        },
        .on_scroll_changed = nullptr,
        .can_start_touch_drag = nullptr,
        .line_step = 32.0f,
        .enable_touch_drag = true,
        .allow_touch_drag_without_overflow = false
    });

    m_touch_tap.allow_pointer_predicate = [this](const PointerEvent& e) {
        if (m_disabled || !e.is_touch() || e.button != PointerButton::Primary) return false;
        return !m_scroll.hit_test_scrollbar(e.local_position, e.device_kind);
    };
    m_touch_tap.on_tap_down = [this](const PointerEvent&) {
        m_arena_tap_active = true;
    };
    m_touch_tap.on_tap = [this](const PointerEvent& e) {
        m_arena_tap_active = false;
        if (m_disabled) return;

        if (Window* win = Window::active_window()) {
            win->focus_manager().request_focus(this);
            win->request_show_ime();
        }

        auto now = std::chrono::steady_clock::now();
        const bool has_prev = (m_last_click_time.time_since_epoch().count() != 0);
        const float dt_ms = has_prev
            ? std::chrono::duration<float, std::milli>(now - m_last_click_time).count()
            : 1e6f;
        const float click_dist = std::hypot(e.local_position.x - m_last_click_pos.x,
                                            e.local_position.y - m_last_click_pos.y);
        if (has_prev && dt_ms < 400.0f && click_dist <= 18.0f) {
            m_click_count = (m_click_count % 3) + 1;
        } else {
            m_click_count = 1;
        }
        m_last_click_time = now;
        m_last_click_pos = e.local_position;

        size_t idx = byte_index_at_point(e.local_position);
        if (m_click_count == 2) {
            m_pending_touch_collapse = false;
            select_word_at(idx);
            if (has_selection()) {
                Window::trigger_haptic_global(HapticFeedbackKind::SelectionClick);
                m_show_touch_handles = true;
                sync_touch_handles();
                open_context_menu(e.position, true);
            }
        } else if (m_click_count == 3) {
            m_pending_touch_collapse = false;
            select_line_at(idx);
            if (has_selection()) {
                Window::trigger_haptic_global(HapticFeedbackKind::SelectionClick);
                m_show_touch_handles = true;
                sync_touch_handles();
                open_context_menu(e.position, true);
            }
        } else {
            m_pending_touch_collapse = false;
            m_caret = idx;
            m_sel_anchor = m_caret;
            if (m_focused && !m_text.empty()) {
                m_show_touch_handles = true;
                sync_touch_handles();
            } else {
                m_show_touch_handles = false;
                m_touch_handles.hide();
            }
        }
        reset_blink();
        mark_needs_paint();
    };
    m_touch_tap.on_tap_cancel = [this]() {
        m_arena_tap_active = false;
        m_pending_touch_collapse = false;
    };
    add_recognizer(&m_touch_tap);

    on_pointer_enter = [this](PointerEvent&) {
        if (!m_disabled) { m_hovered = true; mark_needs_paint(); }
    };
    on_pointer_exit = [this](PointerEvent&) {
        m_hovered = false;
        m_scroll.handle_pointer_exit();
    };
    on_pointer_scroll = [this](PointerEvent& e) {
        if (m_scroll.max_scroll() > 0.0f) {
            m_scroll.handle_pointer_wheel(e);
        }
    };
    on_pointer_hover = [this](PointerEvent& e) {
        m_scroll.handle_pointer_hover(e);
    };
    on_pointer_move = [this](PointerEvent& e) {
        if (m_scroll.handle_pointer_move(e)) {
            return;
        }
        if (m_dragging && !m_disabled) {
            if (!m_drag_threshold_passed) {
                float d = std::hypot(e.local_position.x - m_drag_start_local.x,
                                     e.local_position.y - m_drag_start_local.y);
                if (d < 3.5f) {
                    e.stop_propagation();
                    return;
                }
                m_drag_threshold_passed = true;
            }
            m_caret = byte_index_at_point(e.local_position);
            ensure_caret_visible();
            reset_blink();
            mark_needs_paint();
            e.stop_propagation();
        }
    };
    on_pointer_down = [this](PointerEvent& e) {
        if (m_disabled) return;
        if (e.button == PointerButton::Secondary) {
            m_pending_touch_collapse = false;
            m_dragging = false;
            m_drag_threshold_passed = false;
            const bool is_touch = (e.device_kind == PointerDeviceKind::Touch);
            if (is_touch && !has_selection() && !m_text.empty()) {
                select_word_at(byte_index_at_point(e.local_position));
            }
            if (is_touch) {
                m_show_touch_handles = true;
                sync_touch_handles();
            }
            open_context_menu(e.position, is_touch);
            e.stop_propagation();
            return;
        }
        if (e.button != PointerButton::Primary) return;

        if (m_scroll.handle_pointer_down(e)) {
            return;
        }

        const bool is_touch = (e.device_kind == PointerDeviceKind::Touch);
        if (is_touch && m_arena_tap_active) return;
        if (!is_touch) {
            m_show_touch_handles = false;
            m_touch_handles.hide();
        }

        auto now = std::chrono::steady_clock::now();
        const bool has_prev = (m_last_click_time.time_since_epoch().count() != 0);
        const float dt_ms = has_prev
            ? std::chrono::duration<float, std::milli>(now - m_last_click_time).count()
            : 1e6f;
        const float click_dist = std::hypot(e.local_position.x - m_last_click_pos.x,
                                            e.local_position.y - m_last_click_pos.y);
        const float max_multi_dist = is_touch ? 18.0f : 6.0f;
        if (has_prev && dt_ms < 400.0f && click_dist <= max_multi_dist) {
            m_click_count = (m_click_count % 3) + 1;
        } else {
            m_click_count = 1;
        }
        m_last_click_time = now;
        m_last_click_pos = e.local_position;

        size_t idx = byte_index_at_point(e.local_position);
        if (m_click_count == 2) {
            m_pending_touch_collapse = false;
            m_dragging = false;
            m_drag_threshold_passed = false;
            select_word_at(idx);
            if (is_touch && has_selection()) {
                m_show_touch_handles = true;
                sync_touch_handles();
                open_context_menu(e.position, true);
            }
        } else if (m_click_count == 3) {
            m_pending_touch_collapse = false;
            m_dragging = false;
            m_drag_threshold_passed = false;
            select_line_at(idx);
            if (is_touch && has_selection()) {
                m_show_touch_handles = true;
                sync_touch_handles();
                open_context_menu(e.position, true);
            }
        } else {
            if (is_touch) {
                if (has_selection()) {
                    m_pending_touch_collapse = true;
                    m_pending_touch_collapse_idx = idx;
                } else {
                    m_pending_touch_collapse = false;
                    m_caret = idx;
                    m_sel_anchor = m_caret;
                }
                m_dragging = false;
                m_drag_threshold_passed = false;
            } else {
                m_pending_touch_collapse = false;
                m_caret = idx;
                if (!e.modifiers.shift) m_sel_anchor = m_caret;
                m_dragging = true;
                m_drag_start_local = e.local_position;
                m_drag_threshold_passed = false;
            }
        }
        reset_blink();
        mark_needs_paint();
    };
    on_pointer_up = [this](PointerEvent& e) {
        const bool was_dragging = m_dragging;
        m_dragging = false;
        m_drag_threshold_passed = false;
        if (m_pending_touch_collapse) {
            m_pending_touch_collapse = false;
            m_caret = std::min(m_pending_touch_collapse_idx, m_text.size());
            m_sel_anchor = m_caret;
            reset_blink();
            mark_needs_paint();
        }
        if (e.device_kind == PointerDeviceKind::Touch && m_focused && !m_disabled) {
            if (!m_text.empty()) {
                m_show_touch_handles = true;
                sync_touch_handles();
            } else {
                m_show_touch_handles = false;
                m_touch_handles.hide();
            }
        }
        m_scroll.handle_pointer_up(e, false);
        if (was_dragging) e.stop_propagation();
    };
    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        m_hovered = false;
        m_pending_touch_collapse = false;
        m_dragging = false;
        m_drag_threshold_passed = false;
        m_scroll.handle_pointer_cancel();
    };
    on_focus = [this](FocusEvent& e) {
        if (m_disabled) return;
        m_focused = e.gained_focus;
        if (m_focused) {
            reset_blink();
        } else {
            m_dragging = false;
            m_drag_threshold_passed = false;
            m_pending_touch_collapse = false;
            m_click_count = 0;
            m_last_click_time = {};
            m_show_touch_handles = false;
            m_touch_handles.hide();
            m_ime_preedit.clear();
            m_ime_preedit_cursor = 0;
        }
        mark_needs_paint();
    };
    on_key_event = [this](const KeyEvent& e) -> KeyEventResult {
        if (m_disabled) return KeyEventResult::Ignored;
        if (!e.is_down_or_repeat()) return KeyEventResult::Ignored;
        if (m_show_touch_handles) {
            m_show_touch_handles = false;
            m_touch_handles.hide();
        }

        const LogicalKeyboardKey lk = e.logical_key;
        if (e.modifiers.primary_shortcut()) {
            if (lk == LogicalKey::key_a) {
                select_all();
                return KeyEventResult::Handled;
            }
            if (lk == LogicalKey::key_c) {
                if (has_selection()) Clipboard::set_text(selected_text());
                return KeyEventResult::Handled;
            }
            if (lk == LogicalKey::key_x) {
                if (has_selection()) {
                    Clipboard::set_text(selected_text());
                    delete_selection();
                }
                return KeyEventResult::Handled;
            }
            if (lk == LogicalKey::key_v) {
                std::string clip = Clipboard::get_text();
                if (!clip.empty()) insert_text(clip);
                return KeyEventResult::Handled;
            }
            if (lk == LogicalKey::key_z) {
                if (e.modifiers.shift) redo();
                else undo();
                return KeyEventResult::Handled;
            }
            if (lk == LogicalKey::key_y) {
                redo();
                return KeyEventResult::Handled;
            }
            if (lk == LogicalKey::home) { // Ctrl+Home -> 文档首
                m_caret = 0;
                if (!e.modifiers.shift) m_sel_anchor = 0;
                ensure_caret_visible();
                reset_blink();
                mark_needs_paint();
                return KeyEventResult::Handled;
            }
            if (lk == LogicalKey::end) { // Ctrl+End -> 文档尾
                m_caret = m_text.size();
                if (!e.modifiers.shift) m_sel_anchor = m_caret;
                ensure_caret_visible();
                reset_blink();
                mark_needs_paint();
                return KeyEventResult::Handled;
            }
        }

        if (lk == LogicalKey::enter || lk == LogicalKey::numpad_enter) {
            insert_text("\n");
            return KeyEventResult::Handled;
        }
        if (lk == LogicalKey::tab) {
            insert_text("    ");
            return KeyEventResult::Handled;
        }
        if (lk == LogicalKey::arrow_up) {
            move_vertical(-1, e.modifiers.shift);
            return KeyEventResult::Handled;
        }
        if (lk == LogicalKey::arrow_down) {
            move_vertical(1, e.modifiers.shift);
            return KeyEventResult::Handled;
        }
        if (lk == LogicalKey::page_up) {
            move_vertical(-5, e.modifiers.shift);
            return KeyEventResult::Handled;
        }
        if (lk == LogicalKey::page_down) {
            move_vertical(5, e.modifiers.shift);
            return KeyEventResult::Handled;
        }
        if (lk == LogicalKey::backspace) {
            if (has_selection()) {
                delete_selection();
            } else if (m_caret > 0) {
                push_undo_snapshot();
                size_t p = SingleLineTextEditCore::prev_utf8(m_text, m_caret);
                m_text.erase(p, m_caret - p);
                m_caret = p;
                m_sel_anchor = p;
                notify_edited();
            }
            return KeyEventResult::Handled;
        }
        if (lk == LogicalKey::del) {
            if (has_selection()) {
                delete_selection();
            } else if (m_caret < m_text.size()) {
                push_undo_snapshot();
                size_t n = SingleLineTextEditCore::next_utf8(m_text, m_caret);
                m_text.erase(m_caret, n - m_caret);
                notify_edited();
            }
            return KeyEventResult::Handled;
        }
        if (lk == LogicalKey::arrow_left) {
            if (e.modifiers.shift) {
                m_caret = SingleLineTextEditCore::prev_utf8(m_text, m_caret);
            } else if (has_selection()) {
                m_caret = sel_start();
                m_sel_anchor = m_caret;
            } else {
                m_caret = SingleLineTextEditCore::prev_utf8(m_text, m_caret);
                m_sel_anchor = m_caret;
            }
            ensure_caret_visible();
            reset_blink();
            mark_needs_paint();
            return KeyEventResult::Handled;
        }
        if (lk == LogicalKey::arrow_right) {
            if (e.modifiers.shift) {
                m_caret = SingleLineTextEditCore::next_utf8(m_text, m_caret);
            } else if (has_selection()) {
                m_caret = sel_end();
                m_sel_anchor = m_caret;
            } else {
                m_caret = SingleLineTextEditCore::next_utf8(m_text, m_caret);
                m_sel_anchor = m_caret;
            }
            ensure_caret_visible();
            reset_blink();
            mark_needs_paint();
            return KeyEventResult::Handled;
        }
        if (lk == LogicalKey::home) {
            size_t li = caret_line_index();
            if (li < m_lines.size()) m_caret = std::min(m_lines[li].start, m_text.size());
            if (!e.modifiers.shift) m_sel_anchor = m_caret;
            reset_blink();
            mark_needs_paint();
            return KeyEventResult::Handled;
        }
        if (lk == LogicalKey::end) {
            size_t li = caret_line_index();
            if (li < m_lines.size()) m_caret = std::min(m_lines[li].end, m_text.size());
            if (!e.modifiers.shift) m_sel_anchor = m_caret;
            reset_blink();
            mark_needs_paint();
            return KeyEventResult::Handled;
        }
        return KeyEventResult::Ignored;
    };

    m_touch_long_press.touch_only = true;
    m_touch_long_press.on_long_press_start = [this](const PointerEvent& ev) {
        if (m_disabled) return;
        m_arena_tap_active = false;
        m_pending_touch_collapse = false;
        m_dragging = false;
        m_drag_threshold_passed = false;
        if (Window* win = Window::active_window()) {
            win->focus_manager().request_focus(this);
            win->request_show_ime();
        }
        const bool had_selection = has_selection();
        if (!had_selection && !m_text.empty()) {
            select_word_at(byte_index_at_point(ev.local_position));
        }
        m_lp_anchor_start = sel_start();
        m_lp_anchor_end = sel_end();
        m_lp_dragging = !had_selection && !m_text.empty();
        m_lp_moved = false;
        Window::trigger_haptic_global(HapticFeedbackKind::SelectionClick);
        m_show_touch_handles = true;
        sync_touch_handles();
        open_context_menu(ev.position, true);
        mark_needs_paint();
    };
    m_touch_long_press.on_long_press_move_update = [this](const PointerEvent& ev) {
        if (!m_lp_dragging || m_disabled || m_text.empty()) return;
        m_lp_moved = true;
        if (Window* win = Window::active_window()) {
            win->overlay_manager().dismiss_non_modal();
        }
        const size_t saved_anchor = m_sel_anchor;
        const size_t saved_caret = m_caret;
        select_word_at(byte_index_at_point(ev.local_position));
        const size_t ws = sel_start();
        const size_t we = sel_end();
        if (ws < m_lp_anchor_start) {
            m_sel_anchor = m_lp_anchor_end;
            m_caret = ws;
        } else if (we > m_lp_anchor_end) {
            m_sel_anchor = m_lp_anchor_start;
            m_caret = we;
        } else if (ws == we) {
            m_sel_anchor = saved_anchor;
            m_caret = saved_caret;
        } else {
            m_sel_anchor = m_lp_anchor_start;
            m_caret = m_lp_anchor_end;
        }
        sync_touch_handles();
        ensure_caret_visible();
        mark_needs_paint();
    };
    m_touch_long_press.on_long_press_end = [this](const PointerEvent& ev) {
        const bool was_moved = m_lp_moved;
        m_lp_dragging = false;
        m_lp_moved = false;
        if (m_disabled) return;
        if (was_moved && has_selection()) {
            m_show_touch_handles = true;
            sync_touch_handles();
            open_context_menu(ev.position, true);
        }
        mark_needs_paint();
    };
    add_recognizer(&m_touch_long_press);
}

} // namespace ktui

namespace ktui {

InputMessageResult RenderTextArea::handle_input_message(const InputMessage& msg) {
    switch (msg.kind) {
        case InputMessageKind::Pointer:    return route_pointer_input(msg);
        case InputMessageKind::Keyboard:   return route_keyboard_input(msg);
        case InputMessageKind::TextInput: {
            if (msg.text_input_kind == TextInputMessageKind::ViewInsetsChanged) {
                if (m_focused) {
                    ensure_caret_visible();
                    for (RenderNode* p = parent(); p != nullptr; p = p->parent()) {
                        if (auto* pbox = p->as_render_box()) pbox->scroll_child_into_view(this);
                    }
                    return InputMessageResult::Handled;
                }
                return InputMessageResult::Ignored;
            }
            return route_text_input(msg);
        }
        case InputMessageKind::Focus:      return route_focus_input(msg);
        case InputMessageKind::Semantics:  return route_semantics_input(msg);
        case InputMessageKind::SystemBack: {
            if (on_system_back) {
                const InputMessageResult custom = on_system_back(msg);
                if (custom != InputMessageResult::Ignored) return custom;
            }
            if (msg.back_phase == SystemBackPhase::Commit) {
                if (has_selection() || m_show_touch_handles) {
                    m_sel_anchor = m_caret;
                    m_show_touch_handles = false;
                    m_touch_handles.hide();
                    mark_needs_paint();
                    return InputMessageResult::Handled;
                }
                if (m_focused) {
                    if (Window* win = Window::active_window()) {
                        win->focus_manager().clear_focus();
                    }
                    return InputMessageResult::Handled;
                }
            }
            return InputMessageResult::Ignored;
        }
        case InputMessageKind::DragDrop: {
            const InputMessageResult base = route_drag_drop_input(msg);
            if (base != InputMessageResult::Ignored) return base;
            if (msg.drag_event && msg.drag_event->type == DragEventType::Drop && !m_disabled) {
                std::string to_insert = msg.drag_event->payload.data;
                if (to_insert.empty() && !msg.drag_event->payload.files.empty()) {
                    for (size_t i = 0; i < msg.drag_event->payload.files.size(); ++i) {
                        if (i > 0) to_insert += '\n';
                        to_insert += msg.drag_event->payload.files[i];
                    }
                }
                if (!to_insert.empty()) {
                    insert_text(to_insert);
                    msg.drag_event->accepted = true;
                    return InputMessageResult::Handled;
                }
            }
            return InputMessageResult::Ignored;
        }
    }
    return InputMessageResult::Ignored;
}

void RenderTextArea::set_properties(const std::string& text,
                        const std::string& placeholder,
                        const std::string& header,
                        float width,
                        float height,
                        bool disabled,
                        Fn<void(const std::string&)> on_change) {
    if (m_text != text) {
        m_text = text;
        m_caret = std::min(m_caret, m_text.size());
        m_sel_anchor = m_caret;
        rebuild_lines();
        if (m_show_touch_handles) sync_touch_handles();
        mark_needs_paint();
    }
    if (m_placeholder != placeholder) { m_placeholder = placeholder; mark_needs_paint(); }
    if (m_header != header) { m_header = header; mark_needs_layout(); }
    if (std::abs(m_width - width) > 0.001f || std::abs(m_height - height) > 0.001f) {
        m_width = width;
        m_height = height;
        mark_needs_layout();
    }
    if (m_disabled != disabled) {
        m_disabled = disabled;
        is_focusable = !disabled;
        cursor_shape = disabled ? CursorShape::Arrow : CursorShape::IBeam;
        if (disabled) {
            m_focused = false;
            m_dragging = false;
            m_drag_threshold_passed = false;
            m_pending_touch_collapse = false;
            m_click_count = 0;
            m_last_click_time = {};
            m_show_touch_handles = false;
            m_touch_handles.hide();
        }
        mark_needs_paint();
    }
    m_on_change = std::move(on_change);
}

void RenderTextArea::set_text_value(const std::string& v) {
    if (m_text != v) {
        m_text = v;
        m_caret = std::min(m_caret, m_text.size());
        m_sel_anchor = m_caret;
        rebuild_lines();
        if (m_show_touch_handles) sync_touch_handles();
        mark_needs_paint();
    }
}

void RenderTextArea::undo() {
    if (m_undo_stack.empty() || m_disabled) return;
    m_redo_stack.push_back(UndoSnapshot{m_text, m_caret, m_sel_anchor});
    if (m_redo_stack.size() > 100) m_redo_stack.erase(m_redo_stack.begin());
    auto snap = std::move(m_undo_stack.back());
    m_undo_stack.pop_back();
    m_text = std::move(snap.text);
    m_caret = std::min(snap.caret, m_text.size());
    m_sel_anchor = std::min(snap.anchor, m_text.size());
    notify_edited();
}

void RenderTextArea::redo() {
    if (m_redo_stack.empty() || m_disabled) return;
    m_undo_stack.push_back(UndoSnapshot{m_text, m_caret, m_sel_anchor});
    if (m_undo_stack.size() > 100) m_undo_stack.erase(m_undo_stack.begin());
    auto snap = std::move(m_redo_stack.back());
    m_redo_stack.pop_back();
    m_text = std::move(snap.text);
    m_caret = std::min(snap.caret, m_text.size());
    m_sel_anchor = std::min(snap.anchor, m_text.size());
    notify_edited();
}

TextEditingValue RenderTextArea::current_editing_value() const {
    TextEditingValue v;
    v.text = m_text;
    v.selection = TextSelection{static_cast<int32_t>(m_sel_anchor), static_cast<int32_t>(m_caret)};
    if (!m_ime_preedit.empty()) {
        v.composing = TextRange{static_cast<int32_t>(m_caret),
                                static_cast<int32_t>(m_caret + m_ime_preedit.size())};
    }
    return v;
}

void RenderTextArea::update_editing_value(const TextEditingValue& value) {
    if (m_disabled) return;
    const bool text_changed = (m_text != value.text);
    if (text_changed) push_undo_snapshot();
    m_text = value.text;
    const size_t n = m_text.size();
    m_sel_anchor = value.selection.is_valid()
        ? std::min(static_cast<size_t>(value.selection.base_offset), n) : n;
    m_caret = value.selection.is_valid()
        ? std::min(static_cast<size_t>(value.selection.extent_offset), n) : n;
    m_caret_visible = true;
    m_blink_time = std::chrono::steady_clock::now();
    m_spring_caret.notify_activity();
    if (text_changed) notify_edited();
    else { rebuild_lines(); mark_needs_paint(); }
    if (m_show_touch_handles) sync_touch_handles();
}

void RenderTextArea::on_text_input_action(TextInputAction action) {
    if (m_disabled) return;
    if (action == TextInputAction::Newline) {
        insert_text("\n");
    } else if (action == TextInputAction::Next || action == TextInputAction::Previous) {
        if (Window* win = Window::active_window()) {
            win->focus_manager().focus_next(win->root_render_box(), action == TextInputAction::Previous);
        }
    }
}

void RenderTextArea::on_ime_preedit(const std::string& text, size_t cursor_byte_pos) {
    if (m_disabled) return;
    m_ime_preedit = text;
    m_ime_preedit_cursor = std::min(cursor_byte_pos, text.size());
    if (!m_ime_preedit.empty() && m_show_touch_handles) {
        m_show_touch_handles = false;
        m_touch_handles.hide();
    }
    rebuild_lines();
    ensure_caret_visible();
    mark_needs_paint();
}

void RenderTextArea::on_ime_commit(const std::string& utf8_text) {
    if (m_disabled) return;
    m_ime_preedit.clear();
    m_ime_preedit_cursor = 0;
    if (!utf8_text.empty()) {
        insert_text(utf8_text);
    } else {
        rebuild_lines();
        mark_needs_paint();
    }
}

bool RenderTextArea::tick_cursor_blink() {
    if (!m_focused || m_disabled) return false;
    auto now = std::chrono::steady_clock::now();
    if (std::chrono::duration_cast<std::chrono::milliseconds>(now - m_blink_time).count() >= 530) {
        m_caret_visible = !m_caret_visible;
        m_blink_time = now;
        mark_needs_paint();
        return true;
    }
    return false;
}

std::string RenderTextArea::normalize_newlines(const std::string& raw) {
    std::string out;
    out.reserve(raw.size());
    for (size_t i = 0; i < raw.size(); ++i) {
        if (raw[i] == '\r') {
            if (i + 1 < raw.size() && raw[i + 1] == '\n') continue;
            out.push_back('\n');
        } else {
            out.push_back(raw[i]);
        }
    }
    return out;
}

void RenderTextArea::rebuild_lines() {
    m_lines.clear();
    Rect b = box_rect();
    float max_w = std::max(40.0f, b.width() - 28.0f);
    std::string src = composed_text();
    size_t i = 0;
    size_t line_start = 0;
    std::string cur;

    while (i < src.size()) {
        if (src[i] == '\n') {
            m_lines.push_back(VisualLine{line_start, i, cur});
            cur.clear();
            ++i;
            line_start = i;
            continue;
        }
        size_t next = SingleLineTextEditCore::next_utf8(src, i);
        std::string ch = src.substr(i, next - i);
        if (!cur.empty() && TextMeasure::measure_width(cur + ch, kFontSize) > max_w) {
            m_lines.push_back(VisualLine{line_start, i, cur});
            cur = ch;
            line_start = i;
        } else {
            cur += ch;
        }
        i = next;
    }
    m_lines.push_back(VisualLine{line_start, src.size(), cur});

    float content_h = static_cast<float>(m_lines.size()) * kLineH + 16.0f;
    m_scroll.physics().set_viewport_extent(b.height());
    m_scroll.physics().set_max_scroll(std::max(0.0f, content_h - b.height()));
}

size_t RenderTextArea::caret_line_index() const noexcept {
    size_t eff_caret = m_caret + m_ime_preedit_cursor;
    for (size_t i = 0; i < m_lines.size(); ++i) {
        bool is_last = (i + 1 == m_lines.size());
        if (eff_caret >= m_lines[i].start && (eff_caret <= m_lines[i].end || is_last)) {
            if (!is_last && eff_caret == m_lines[i + 1].start && m_lines[i].end == eff_caret) {
                return i + 1;
            }
            return i;
        }
    }
    return m_lines.empty() ? 0 : (m_lines.size() - 1);
}

PointF RenderTextArea::caret_local_pos() const {
    Rect b = box_rect();
    if (m_lines.empty()) return PointF{b.min_x + 11.0f, b.min_y + 8.0f};
    size_t eff_caret = m_caret + m_ime_preedit_cursor;
    size_t li = caret_line_index();
    const auto& line = m_lines[li];
    size_t rel = (eff_caret > line.start) ? std::min(eff_caret - line.start, line.text.size()) : 0;
    float cx = b.min_x + 11.0f + TextMeasure::measure_width(line.text.substr(0, rel), kFontSize);
    float cy = b.min_y + 8.0f + static_cast<float>(li) * kLineH - m_scroll.offset();
    return PointF{cx, cy};
}

size_t RenderTextArea::byte_index_at_point(Vec2 local) const {
    Rect b = box_rect();
    if (m_lines.empty()) return 0;
    int li = static_cast<int>(std::floor((local.y - (b.min_y + 8.0f) + m_scroll.offset()) / kLineH));
    li = std::clamp(li, 0, static_cast<int>(m_lines.size()) - 1);
    const auto& line = m_lines[static_cast<size_t>(li)];
    float target_x = std::max(0.0f, local.x - (b.min_x + 11.0f));
    size_t best = 0;
    float prev_w = 0.0f;
    size_t pos = 0;
    while (pos < line.text.size()) {
        size_t next = SingleLineTextEditCore::next_utf8(line.text, pos);
        float w = TextMeasure::measure_width(line.text.substr(0, next), kFontSize);
        if (target_x < (prev_w + w) * 0.5f) return std::min(line.start + pos, m_text.size());
        prev_w = w;
        best = next;
        pos = next;
    }
    return std::min(line.start + best, m_text.size());
}

void RenderTextArea::select_word_at(size_t idx) {
    if (m_text.empty()) return;
    idx = std::min(idx, m_text.size());
    if (idx == m_text.size() && idx > 0) idx = SingleLineTextEditCore::prev_utf8(m_text, idx);
    size_t s = idx;
    size_t e = idx;
    if (m_text[idx] == '\n') {
        m_sel_anchor = idx;
        m_caret = idx;
        return;
    }
    if (is_word_char(static_cast<unsigned char>(m_text[idx]))) {
        while (s > 0 && is_word_char(static_cast<unsigned char>(m_text[s - 1]))) {
            s = SingleLineTextEditCore::prev_utf8(m_text, s);
        }
        while (e < m_text.size() && is_word_char(static_cast<unsigned char>(m_text[e]))) {
            e = SingleLineTextEditCore::next_utf8(m_text, e);
        }
    } else {
        e = SingleLineTextEditCore::next_utf8(m_text, idx);
    }
    m_sel_anchor = s;
    m_caret = e;
}

void RenderTextArea::select_line_at(size_t idx) {
    if (m_lines.empty()) return;
    for (const auto& line : m_lines) {
        if (idx >= line.start && idx <= line.end) {
            m_sel_anchor = std::min(line.start, m_text.size());
            m_caret = std::min(line.end, m_text.size());
            return;
        }
    }
}

void RenderTextArea::insert_text(const std::string& incoming) {
    std::string norm = normalize_newlines(incoming);
    if (norm.empty()) return;
    push_undo_snapshot();
    delete_selection_raw();
    m_caret = SingleLineTextEditCore::clamp_utf8(m_text, m_caret);
    m_text.insert(m_caret, norm);
    m_caret += norm.size();
    m_sel_anchor = m_caret;
    if (m_show_touch_handles) {
        m_show_touch_handles = false;
        m_touch_handles.hide();
    }
    notify_edited();
}

size_t RenderTextArea::line_index_for_byte(size_t byte_idx, bool prefer_prev_on_wrap) const noexcept {
    for (size_t i = 0; i < m_lines.size(); ++i) {
        const bool is_last = (i + 1 == m_lines.size());
        if (byte_idx >= m_lines[i].start && (byte_idx <= m_lines[i].end || is_last)) {
            if (!prefer_prev_on_wrap && !is_last &&
                byte_idx == m_lines[i + 1].start && m_lines[i].end == byte_idx) {
                return i + 1;
            }
            return i;
        }
    }
    return m_lines.empty() ? 0 : (m_lines.size() - 1);
}

RenderTextArea::ByteLocalSpan RenderTextArea::local_span_for_byte(size_t byte_idx, bool prefer_prev_on_wrap) const {
    Rect b = box_rect();
    if (m_lines.empty()) {
        const float ty = b.min_y + 8.0f - m_scroll.offset();
        return ByteLocalSpan{b.min_x + 11.0f, ty, ty + kLineH};
    }
    const size_t li = line_index_for_byte(byte_idx, prefer_prev_on_wrap);
    const auto& line = m_lines[li];
    const size_t rel = (byte_idx > line.start) ? std::min(byte_idx - line.start, line.text.size()) : 0;
    const float x = b.min_x + 11.0f + TextMeasure::measure_width(line.text.substr(0, rel), kFontSize);
    const float top_y = b.min_y + 8.0f + static_cast<float>(li) * kLineH - m_scroll.offset();
    return ByteLocalSpan{x, top_y, top_y + kLineH};
}

TouchSelectionHandlesState RenderTextArea::query_touch_handles_state() const {
    TouchSelectionHandlesState st;
    if (!m_show_touch_handles || !m_focused || m_disabled ||
        !m_ime_preedit.empty() || m_text.empty()) {
        return st;
    }
    Window* win = Window::active_window();
    if (!win) return st;

    const Rect b = box_rect();
    const Vec2 g = global_offset();
    const float tb = win->titlebar_height();
    auto to_win = [&](PointF lp) -> PointF {
        return PointF{g.x + lp.x, g.y + lp.y + tb};
    };
    auto in_view = [&](const ByteLocalSpan& sp) -> bool {
        return sp.x >= b.min_x + 2.0f && sp.x <= b.max_x - 2.0f &&
               sp.bot_y >= b.min_y + 2.0f && sp.top_y <= b.max_y - 2.0f &&
               is_local_point_visible_in_ancestors(this, PointF{sp.x, std::clamp(sp.bot_y, b.min_y, b.max_y)});
    };

    st.active = true;
    st.has_selection = has_selection();
    if (st.has_selection) {
        const ByteLocalSpan s_sp = local_span_for_byte(sel_start(), false);
        const ByteLocalSpan e_sp = local_span_for_byte(sel_end(), true);
        st.start_top = to_win(PointF{s_sp.x, s_sp.top_y});
        st.start_bottom = to_win(PointF{s_sp.x, s_sp.bot_y});
        st.end_top = to_win(PointF{e_sp.x, e_sp.top_y});
        st.end_bottom = to_win(PointF{e_sp.x, e_sp.bot_y});
        st.show_start = in_view(s_sp);
        st.show_end = in_view(e_sp);
    } else {
        const ByteLocalSpan c_sp = local_span_for_byte(m_caret, false);
        st.caret_top = to_win(PointF{c_sp.x, c_sp.top_y});
        st.caret_bottom = to_win(PointF{c_sp.x, c_sp.bot_y});
        st.show_caret = in_view(c_sp);
    }
    return st;
}

void RenderTextArea::sync_touch_handles() {
    const bool should_show = m_show_touch_handles && m_focused && !m_disabled &&
                             m_ime_preedit.empty() && !m_text.empty();
    if (!should_show) {
        m_touch_handles.hide();
        return;
    }
    m_touch_handles.ensure_shown(
        [this]() { return query_touch_handles_state(); },
        [this](TouchHandleKind kind, PointF) {
            m_pending_touch_collapse = false;
            m_dragging = false;
            m_drag_threshold_passed = false;
            m_click_count = 0;
            if (kind == TouchHandleKind::Start) {
                m_handle_fixed_index = sel_end();
            } else if (kind == TouchHandleKind::End) {
                m_handle_fixed_index = sel_start();
            } else {
                m_handle_fixed_index = m_caret;
            }
        },
        [this](TouchHandleKind kind, PointF win_pos) {
            if (m_disabled) return;
            Window* win = Window::active_window();
            const float tb = win ? win->titlebar_height() : 0.0f;
            const Vec2 g = global_offset();
            const Vec2 local_pt{win_pos.x - g.x, win_pos.y - g.y - tb};
            const size_t idx = byte_index_at_point(local_pt);
            if (kind == TouchHandleKind::Caret) {
                m_caret = idx;
                m_sel_anchor = idx;
            } else if (idx != m_handle_fixed_index) {
                m_sel_anchor = m_handle_fixed_index;
                m_caret = idx;
            }
            ensure_caret_visible();
            reset_blink();
            mark_needs_paint();
        },
        [this](TouchHandleKind) {
            mark_needs_paint();
        });
}

void RenderTextArea::move_vertical(int delta, bool keep_selection) {
    if (m_lines.empty()) return;
    size_t li = caret_line_index();
    int target = std::clamp(static_cast<int>(li) + delta, 0, static_cast<int>(m_lines.size()) - 1);
    if (static_cast<size_t>(target) != li) {
        size_t rel = (m_caret > m_lines[li].start) ? (m_caret - m_lines[li].start) : 0;
        float cur_x = TextMeasure::measure_width(
            m_lines[li].text.substr(0, std::min(rel, m_lines[li].text.size())), kFontSize);
        const auto& dst = m_lines[static_cast<size_t>(target)];
        size_t best = 0;
        float prev_w = 0.0f;
        size_t pos = 0;
        while (pos < dst.text.size()) {
            size_t next = SingleLineTextEditCore::next_utf8(dst.text, pos);
            float w = TextMeasure::measure_width(dst.text.substr(0, next), kFontSize);
            if (cur_x < (prev_w + w) * 0.5f) { best = pos; break; }
            prev_w = w;
            best = next;
            pos = next;
        }
        m_caret = std::min(dst.start + best, m_text.size());
    } else if (delta < 0) {
        m_caret = 0;
    } else {
        m_caret = m_text.size();
    }
    if (!keep_selection) m_sel_anchor = m_caret;
    ensure_caret_visible();
    reset_blink();
    mark_needs_paint();
}

void RenderTextArea::open_context_menu(Vec2 client_pos, bool is_touch) {
    m_click_count = 0;
    m_last_click_time = {};
    if (is_touch && has_selection()) {
        m_show_touch_handles = true;
        sync_touch_handles();
    }
    TextContextMenuActions actions;
    actions.owner_alive = alive_token();
    actions.can_undo = can_undo();
    actions.can_redo = can_redo();
    actions.can_cut = has_selection();
    actions.can_copy = has_selection();
    actions.can_paste = !Clipboard::get_text().empty();
    actions.can_delete = has_selection();
    actions.can_select_all = !m_text.empty();

    actions.on_undo = [this]() { undo(); };
    actions.on_redo = [this]() { redo(); };
    actions.on_cut = [this]() {
        if (has_selection()) {
            Clipboard::set_text(selected_text());
            delete_selection();
        }
    };
    actions.on_copy = [this]() {
        if (has_selection()) Clipboard::set_text(selected_text());
    };
    actions.on_paste = [this]() {
        std::string clip = Clipboard::get_text();
        if (!clip.empty()) insert_text(clip);
    };
    actions.on_delete = [this]() { delete_selection(); };
    actions.on_select_all = [this, client_pos, is_touch]() {
        select_all();
        if (is_touch && has_selection()) {
            m_show_touch_handles = true;
            sync_touch_handles();
            open_context_menu(client_pos, true);
        }
    };

    Vec2 menu_pos = client_pos;
    if (is_touch) {
        const Vec2 g = global_offset();
        const ByteLocalSpan anchor_sp = has_selection()
            ? local_span_for_byte(sel_end(), true)
            : local_span_for_byte(m_caret, false);
        const float handles_clear_y = g.y + anchor_sp.bot_y + 26.0f;
        menu_pos.y = std::max(menu_pos.y, handles_clear_y);
    }
    m_context_popup.close();
    auto alive = alive_token();
    Window* win = Window::active_window();
    uint64_t overlay_id = show_winui_text_context_menu(menu_pos, actions, [this, alive]() {
        if (alive.expired()) return;
        m_context_popup.reset_tracking();
    });
    if (overlay_id != 0 && win) {
        m_context_popup.attach_external(win, overlay_id);
    }
}

} // namespace ktui
