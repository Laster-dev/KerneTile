#include <ktui/widgets/text_block/text_block_logic.hpp>
#include <ktui/widgets/common/text_context_menu.hpp>
#include <ktui/widgets/common/text_edit_core.hpp>
#include <ktui/app/window.hpp>
#include <cctype>

namespace ktui {

namespace {

[[nodiscard]] bool is_tb_word_char(unsigned char c) noexcept {
    return std::isalnum(c) || c == '_' || c >= 0x80;
}

} // namespace

InputMessageResult RenderTextBlock::handle_input_message(const InputMessage& msg) {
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

void RenderTextBlock::set_text(std::string text) {
    if (m_data.text != text) {
        m_data.text = std::move(text);
        m_lines_dirty = true;
        m_caret = SingleLineTextEditCore::clamp_utf8(m_data.text, m_caret);
        m_sel_anchor = SingleLineTextEditCore::clamp_utf8(m_data.text, m_sel_anchor);
        mark_needs_layout();
        mark_needs_paint();
        notify_selection_changed();
    }
}

void RenderTextBlock::set_is_text_selection_enabled(bool enabled) {
    if (m_data.selection_enabled == enabled) return;
    m_data.selection_enabled = enabled;
    is_focusable = enabled;
    cursor_shape = enabled ? CursorShape::IBeam : CursorShape::Arrow;
    if (!enabled) {
        m_dragging = false;
        m_click_count = 0;
        if (has_selection()) {
            m_sel_anchor = m_caret;
            notify_selection_changed();
        }
        mark_needs_paint();
    }
}

void RenderTextBlock::set_selection(size_t anchor, size_t caret_pos) {
    const size_t na = SingleLineTextEditCore::clamp_utf8(m_data.text, anchor);
    const size_t nc = SingleLineTextEditCore::clamp_utf8(m_data.text, caret_pos);
    if (m_sel_anchor != na || m_caret != nc) {
        m_sel_anchor = na;
        m_caret = nc;
        mark_needs_paint();
        notify_selection_changed();
    }
}

void RenderTextBlock::select_all() {
    set_selection(0, m_data.text.size());
}

void RenderTextBlock::clear_selection() {
    if (m_sel_anchor != m_caret) {
        m_sel_anchor = m_caret;
        mark_needs_paint();
        notify_selection_changed();
    }
}

bool RenderTextBlock::copy_selection() const {
    const std::string sel = selected_text();
    if (sel.empty()) return false;
    Clipboard::set_text(sel);
    return true;
}

void RenderTextBlock::notify_selection_changed() {
    std::string cur = selected_text();
    if (cur != m_last_notified_selection) {
        m_last_notified_selection = cur;
        if (m_on_selection_changed) {
            m_on_selection_changed(cur);
        }
    }
}

void RenderTextBlock::setup_behavior() {
    on_pointer_down = [this](PointerEvent& e) {
        if (!m_data.selection_enabled) return;

        if (e.button == PointerButton::Secondary) {
            m_dragging = false;
            const size_t idx = byte_index_at_point(e.local_position);
            if (!has_selection() || idx < sel_start() || idx > sel_end()) {
                m_caret = idx;
                m_sel_anchor = idx;
                notify_selection_changed();
                mark_needs_paint();
            }
            if (Window* win = Window::for_node(this)) {
                win->focus_manager().request_focus(this);
            }
            open_context_menu(e.position);
            e.stop_propagation();
            return;
        }

        if (e.button != PointerButton::Primary) return;

        const bool is_touch = (e.device_kind == PointerDeviceKind::Touch);
        if (is_touch) return;

        if (Window* win = Window::for_node(this)) {
            win->focus_manager().request_focus(this);
        }

        const auto now = std::chrono::steady_clock::now();
        const bool has_prev = (m_last_click_time.time_since_epoch().count() != 0);
        const float dt_ms = has_prev
            ? std::chrono::duration<float, std::milli>(now - m_last_click_time).count()
            : 1e6f;
        const float dist = std::hypot(e.local_position.x - m_last_click_pos.x,
                                      e.local_position.y - m_last_click_pos.y);
        if (has_prev && dt_ms < 400.0f && dist <= 6.0f) {
            m_click_count = (m_click_count % 3) + 1;
        } else {
            m_click_count = 1;
        }
        m_last_click_time = now;
        m_last_click_pos = e.local_position;

        const size_t idx = byte_index_at_point(e.local_position);
        if (m_click_count == 2) {
            m_dragging = false;
            select_word_at(idx);
        } else if (m_click_count == 3) {
            m_dragging = false;
            select_line_at(idx);
        } else {
            m_caret = idx;
            if (!e.modifiers.shift) {
                m_sel_anchor = m_caret;
            }
            m_dragging = true;
        }
        notify_selection_changed();
        mark_needs_paint();
        e.stop_propagation();
    };

    on_pointer_move = [this](PointerEvent& e) {
        if (!m_data.selection_enabled || !m_dragging) return;
        const size_t idx = byte_index_at_point(e.local_position);
        if (m_caret != idx) {
            m_caret = idx;
            notify_selection_changed();
            mark_needs_paint();
        }
        e.stop_propagation();
    };

    on_pointer_up = [this](PointerEvent& e) {
        if (m_dragging) {
            m_dragging = false;
            e.stop_propagation();
        }
    };

    on_pointer_cancel = [this](PointerEvent&) {
        m_dragging = false;
    };

    on_focus = [this](FocusEvent& e) {
        if (!e.gained_focus) {
            m_dragging = false;
            m_click_count = 0;
            m_last_click_time = {};
            clear_selection();
        }
    };

    on_key_event = [this](const KeyEvent& e) -> KeyEventResult {
        if (!m_data.selection_enabled || !e.is_down_or_repeat()) return KeyEventResult::Ignored;
        const LogicalKeyboardKey lk = e.logical_key;

        if (e.modifiers.primary_shortcut()) {
            if (lk == LogicalKey::key_c) {
                copy_selection();
                return KeyEventResult::Handled;
            }
            if (lk == LogicalKey::key_a) {
                select_all();
                return KeyEventResult::Handled;
            }
        }

        if (lk == LogicalKey::escape && has_selection()) {
            clear_selection();
            return KeyEventResult::Handled;
        }

        if (lk == LogicalKey::arrow_left) {
            if (e.modifiers.shift) {
                m_caret = SingleLineTextEditCore::prev_utf8(m_data.text, m_caret);
            } else if (has_selection()) {
                m_caret = sel_start();
                m_sel_anchor = m_caret;
            } else {
                m_caret = SingleLineTextEditCore::prev_utf8(m_data.text, m_caret);
                m_sel_anchor = m_caret;
            }
            notify_selection_changed();
            mark_needs_paint();
            return KeyEventResult::Handled;
        }
        if (lk == LogicalKey::arrow_right) {
            if (e.modifiers.shift) {
                m_caret = SingleLineTextEditCore::next_utf8(m_data.text, m_caret);
            } else if (has_selection()) {
                m_caret = sel_end();
                m_sel_anchor = m_caret;
            } else {
                m_caret = SingleLineTextEditCore::next_utf8(m_data.text, m_caret);
                m_sel_anchor = m_caret;
            }
            notify_selection_changed();
            mark_needs_paint();
            return KeyEventResult::Handled;
        }
        if (lk == LogicalKey::arrow_up) {
            move_caret_vertical(-1, e.modifiers.shift);
            return KeyEventResult::Handled;
        }
        if (lk == LogicalKey::arrow_down) {
            move_caret_vertical(1, e.modifiers.shift);
            return KeyEventResult::Handled;
        }
        if (lk == LogicalKey::home) {
            const size_t li = line_index_for_byte(m_caret);
            if (li < m_lines.size()) m_caret = m_lines[li].start;
            if (!e.modifiers.shift) m_sel_anchor = m_caret;
            notify_selection_changed();
            mark_needs_paint();
            return KeyEventResult::Handled;
        }
        if (lk == LogicalKey::end) {
            const size_t li = line_index_for_byte(m_caret, true);
            if (li < m_lines.size()) m_caret = m_lines[li].end;
            if (!e.modifiers.shift) m_sel_anchor = m_caret;
            notify_selection_changed();
            mark_needs_paint();
            return KeyEventResult::Handled;
        }

        return KeyEventResult::Ignored;
    };

    m_touch_long_press.touch_only = true;
    m_touch_long_press.on_long_press_start = [this](const PointerEvent& ev) {
        if (!m_data.selection_enabled || m_data.text.empty()) return;
        if (Window* win = Window::for_node(this)) {
            win->focus_manager().request_focus(this);
        }
        if (!has_selection()) {
            select_word_at(byte_index_at_point(ev.local_position));
            notify_selection_changed();
            mark_needs_paint();
        }
        Window::trigger_haptic_global(HapticFeedbackKind::SelectionClick);
        open_context_menu(ev.position);
    };
    add_recognizer(&m_touch_long_press);
}

void RenderTextBlock::perform_layout() {
    if (!m_style) {
        m_size = m_constraints.constrain(Vec2{0.0f, 0.0f});
        m_lines.clear();
        m_lines_dirty = false;
        return;
    }
    const Theme& theme = ThemeContext::current();
    auto res = m_style->layout(m_data, m_constraints, theme);
    m_size = res.size;
    m_resolved_line_height = res.resolved_line_height;
    m_lines = std::move(res.lines);
    m_lines_dirty = false;
}

float RenderTextBlock::line_start_x(float line_width) const noexcept {
    if (m_style) {
        return m_style->line_start_x(m_size, m_data, line_width);
    }
    return m_data.padding.left;
}

size_t RenderTextBlock::line_index_for_byte(size_t byte_idx, bool prefer_prev) const noexcept {
    for (size_t i = 0; i < m_lines.size(); ++i) {
        const bool is_last = (i + 1 == m_lines.size());
        if (byte_idx >= m_lines[i].start && (byte_idx <= m_lines[i].end || is_last)) {
            if (!prefer_prev && !is_last &&
                byte_idx == m_lines[i + 1].start && m_lines[i].end == byte_idx) {
                return i + 1;
            }
            return i;
        }
    }
    return m_lines.empty() ? 0 : (m_lines.size() - 1);
}

size_t RenderTextBlock::byte_index_at_point(PointF local) const {
    if (m_lines.empty()) return 0;
    const FontWeight eff_w = m_data.effective_weight();
    int li = static_cast<int>(std::floor((local.y - m_data.padding.top) / std::max(1.0f, m_resolved_line_height)));
    li = std::clamp(li, 0, static_cast<int>(m_lines.size()) - 1);
    const TextBlockVisualLine& line = m_lines[static_cast<size_t>(li)];
    const float sx = line_start_x(line.width);
    const float rel_x = std::max(0.0f, local.x - sx);
    const std::string_view raw = std::string_view(m_data.text).substr(
        line.start, (line.end >= line.start && line.end <= m_data.text.size()) ? (line.end - line.start) : 0);
    const size_t local_byte = TextMeasure::hit_test_cursor(
        raw, m_data.font_size, rel_x, eff_w, m_data.italic, m_data.font_family, m_data.tabular_nums);
    return std::min(line.start + local_byte, m_data.text.size());
}

void RenderTextBlock::select_word_at(size_t idx) {
    if (m_data.text.empty()) return;
    idx = SingleLineTextEditCore::clamp_utf8(m_data.text, idx);
    if (idx == m_data.text.size() && idx > 0) idx = SingleLineTextEditCore::prev_utf8(m_data.text, idx);
    if (m_data.text[idx] == '\n' || m_data.text[idx] == '\r') {
        m_sel_anchor = idx;
        m_caret = idx;
        return;
    }
    size_t s = idx;
    size_t e = idx;
    if (is_tb_word_char(static_cast<unsigned char>(m_data.text[idx]))) {
        while (s > 0 && is_tb_word_char(static_cast<unsigned char>(m_data.text[s - 1]))) {
            s = SingleLineTextEditCore::prev_utf8(m_data.text, s);
        }
        while (e < m_data.text.size() && is_tb_word_char(static_cast<unsigned char>(m_data.text[e]))) {
            e = SingleLineTextEditCore::next_utf8(m_data.text, e);
        }
    } else {
        e = SingleLineTextEditCore::next_utf8(m_data.text, idx);
    }
    m_sel_anchor = s;
    m_caret = e;
}

void RenderTextBlock::select_line_at(size_t idx) {
    if (m_lines.empty()) return;
    const size_t li = line_index_for_byte(idx);
    m_sel_anchor = std::min(m_lines[li].start, m_data.text.size());
    m_caret = std::min(m_lines[li].end, m_data.text.size());
}

void RenderTextBlock::move_caret_vertical(int delta, bool keep_selection) {
    if (m_lines.empty()) return;
    const FontWeight eff_w = m_data.effective_weight();
    const size_t li = line_index_for_byte(m_caret);
    const int target = std::clamp(static_cast<int>(li) + delta, 0, static_cast<int>(m_lines.size()) - 1);
    if (static_cast<size_t>(target) != li) {
        const TextBlockVisualLine& src = m_lines[li];
        const size_t rel = (m_caret > src.start) ? std::min(m_caret - src.start, src.end - src.start) : 0;
        const float cur_x = TextMeasure::cursor_x(
            std::string_view(m_data.text).substr(src.start, src.end - src.start),
            m_data.font_size, rel, eff_w, m_data.italic, m_data.font_family, m_data.tabular_nums);
        const TextBlockVisualLine& dst = m_lines[static_cast<size_t>(target)];
        const size_t dst_byte = TextMeasure::hit_test_cursor(
            std::string_view(m_data.text).substr(dst.start, dst.end - dst.start),
            m_data.font_size, cur_x, eff_w, m_data.italic, m_data.font_family, m_data.tabular_nums);
        m_caret = std::min(dst.start + dst_byte, m_data.text.size());
    } else {
        m_caret = (delta < 0) ? 0 : m_data.text.size();
    }
    if (!keep_selection) m_sel_anchor = m_caret;
    notify_selection_changed();
    mark_needs_paint();
}

void RenderTextBlock::open_context_menu(Vec2 client_pos) {
    Window* win = Window::for_node(this);
    if (!win) return;
    m_click_count = 0;
    m_last_click_time = {};
    const std::string copy_snapshot = selected_text();

    const MountedBoxRef<RenderTextBlock> self(this);
    TextContextMenuActions actions;
    actions.owner_alive = alive_token();
    actions.owner_mount = MountedBoxRef<>(this);
    actions.read_only = true;
    actions.can_copy = !copy_snapshot.empty();
    actions.can_select_all = !m_data.text.empty();
    actions.on_copy = [copy_snapshot]() {
        if (!copy_snapshot.empty()) {
            Clipboard::set_text(copy_snapshot);
        }
    };
    actions.on_select_all = [self]() {
        auto* tb = self.get();
        if (!tb) return;
        if (Window* host_win = Window::for_node(tb)) {
            host_win->focus_manager().request_focus(tb);
        }
        if (auto* cur = self.get()) cur->select_all();
    };
    m_context_popup.close();
    uint64_t overlay_id = show_winui_text_context_menu(client_pos, actions, [self]() {
        if (auto* tb = self.get()) tb->m_context_popup.reset_tracking();
    }, win);
    if (overlay_id != 0) {
        m_context_popup.attach_external(win, overlay_id);
    }
}

void RenderTextBlock::paint(PaintContext& ctx) {
    if (!m_style) {
        return;
    }
    const Theme& theme = ThemeContext::current();
    if (m_lines_dirty || m_lines.empty()) {
        BoxConstraints c = (m_size.x > 0.0f)
            ? BoxConstraints{0.0f, m_size.x, 0.0f, BoxConstraints::kInfinity}
            : m_constraints;
        auto res = m_style->layout(m_data, c, theme);
        m_resolved_line_height = res.resolved_line_height;
        m_lines = std::move(res.lines);
        m_lines_dirty = false;
    }

    TextBlockSelectionState sel{};
    sel.has_selection = has_selection();
    sel.sel_start = sel_start();
    sel.sel_end = sel_end();

    m_style->paint(ctx, m_size, m_data, sel, m_lines, m_resolved_line_height, theme);
}

} // namespace ktui
