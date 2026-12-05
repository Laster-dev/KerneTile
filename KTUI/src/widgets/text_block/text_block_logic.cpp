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

[[nodiscard]] bool is_tb_cjk_lead(std::string_view sv, size_t pos, size_t next) noexcept {
    if (next <= pos + 2 || pos >= sv.size()) return false;
    const uint8_t b0 = static_cast<uint8_t>(sv[pos]);
    const uint8_t b1 = static_cast<uint8_t>(sv[pos + 1]);
    const uint8_t b2 = static_cast<uint8_t>(sv[pos + 2]);
    const uint32_t cp = ((b0 & 0x0Fu) << 12u) | ((b1 & 0x3Fu) << 6u) | (b2 & 0x3Fu);
    return (cp >= 0x2E80u && cp <= 0x9FFFu) || (cp >= 0xF900u && cp <= 0xFAFFu) ||
           (cp >= 0xFF00u && cp <= 0xFFEFu);
}

[[nodiscard]] std::string elide_line_to_width(const std::string& s, float max_w,
                                                float font_size, FontWeight weight,
                                                bool italic, const std::string& family,
                                                bool tabular_nums) {
    if (s.empty() || max_w <= 0.0f || max_w >= BoxConstraints::kInfinity) return s;
    const float ellipsis_w = TextMeasure::measure_width(
        "...", font_size, weight, italic, family, tabular_nums);
    const float avail_w = std::max(0.0f, max_w - ellipsis_w);
    const auto stops = kernetile::text::grapheme_boundaries(s);
    size_t pos = 0;
    size_t best_end = 0;
    while (pos < s.size()) {
        auto it = std::upper_bound(stops.begin(), stops.end(), pos);
        size_t next = (it != stops.end()) ? *it : s.size();
        const float w = TextMeasure::measure_width(
            std::string_view(s).substr(0, next), font_size, weight, italic, family, tabular_nums);
        if (w > avail_w) break;
        best_end = next;
        pos = next;
    }
    return s.substr(0, best_end) + "...";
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
    if (m_text != text) {
        m_text = std::move(text);
        m_lines_dirty = true;
        m_caret = SingleLineTextEditCore::clamp_utf8(m_text, m_caret);
        m_sel_anchor = SingleLineTextEditCore::clamp_utf8(m_text, m_sel_anchor);
        mark_needs_layout();
        mark_needs_paint();
        notify_selection_changed();
    }
}

void RenderTextBlock::set_is_text_selection_enabled(bool enabled) {
    if (m_selection_enabled == enabled) return;
    m_selection_enabled = enabled;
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
    const size_t n = m_text.size();
    const size_t na = std::min(anchor, n);
    const size_t nc = std::min(caret_pos, n);
    if (m_sel_anchor != na || m_caret != nc) {
        m_sel_anchor = na;
        m_caret = nc;
        mark_needs_paint();
        notify_selection_changed();
    }
}

void RenderTextBlock::select_all() {
    set_selection(0, m_text.size());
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
        if (!m_selection_enabled) return;

        if (e.button == PointerButton::Secondary) {
            m_dragging = false;
            const size_t idx = byte_index_at_point(e.local_position);
            if (!has_selection() || idx < sel_start() || idx > sel_end()) {
                m_caret = idx;
                m_sel_anchor = idx;
                notify_selection_changed();
                mark_needs_paint();
            }
            if (Window* win = Window::active_window()) {
                win->focus_manager().request_focus(this);
            }
            open_context_menu(e.position);
            e.stop_propagation();
            return;
        }

        if (e.button != PointerButton::Primary) return;

        const bool is_touch = (e.device_kind == PointerDeviceKind::Touch);
        if (is_touch) return;

        if (Window* win = Window::active_window()) {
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
        if (!m_selection_enabled || !m_dragging) return;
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
        if (!m_selection_enabled || !e.is_down_or_repeat()) return KeyEventResult::Ignored;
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
                m_caret = SingleLineTextEditCore::prev_utf8(m_text, m_caret);
            } else if (has_selection()) {
                m_caret = sel_start();
                m_sel_anchor = m_caret;
            } else {
                m_caret = SingleLineTextEditCore::prev_utf8(m_text, m_caret);
                m_sel_anchor = m_caret;
            }
            notify_selection_changed();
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
        if (!m_selection_enabled || m_text.empty()) return;
        if (Window* win = Window::active_window()) {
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

float RenderTextBlock::rebuild_lines(float avail_w) {
    m_lines.clear();
    m_lines_dirty = false;

    const FontWeight eff_w = effective_weight();
    const float metric_h = TextMeasure::measure(
        "Ag", m_font_size, eff_w, m_italic, m_font_family, m_tabular_nums).y;
    m_resolved_line_height = (m_line_height > 0.0f)
        ? m_line_height
        : std::round(std::max(metric_h, m_font_size * 1.38f));

    if (m_text.empty()) {
        m_lines.push_back(VisualLine{0, 0, "", 0.0f, false});
        return 0.0f;
    }

    const bool soft_wrap = (m_overflow == TextOverflow::Wrap && avail_w < BoxConstraints::kInfinity);
    float max_line_w = 0.0f;

    auto push_line = [&](size_t s, size_t e, std::string txt) {
        float w = txt.empty()
            ? 0.0f
            : TextMeasure::measure_width(txt, m_font_size, eff_w, m_italic, m_font_family, m_tabular_nums);
        max_line_w = std::max(max_line_w, w);
        m_lines.push_back(VisualLine{s, e, std::move(txt), w, false});
    };

    size_t pos = 0;
    while (pos <= m_text.size()) {
        size_t nl = m_text.find_first_of("\r\n", pos);
        size_t p_end = (nl == std::string::npos) ? m_text.size() : nl;

        if (!soft_wrap || p_end == pos) {
            push_line(pos, p_end, m_text.substr(pos, p_end - pos));
        } else {
            const float whole_w = TextMeasure::measure_width(
                std::string_view(m_text).substr(pos, p_end - pos),
                m_font_size, eff_w, m_italic, m_font_family, m_tabular_nums);
            if (whole_w <= avail_w + 0.25f) {
                push_line(pos, p_end, m_text.substr(pos, p_end - pos));
            } else {
                const std::string_view para(m_text.data() + pos, p_end - pos);
                const auto stops = kernetile::text::grapheme_boundaries(para);
                size_t line_local_start = 0;
                size_t last_break_end = 0;
                size_t g_pos = 0;
                while (g_pos < para.size()) {
                    auto it = std::upper_bound(stops.begin(), stops.end(), g_pos);
                    size_t next = (it != stops.end()) ? *it : para.size();
                    const std::string_view candidate = para.substr(line_local_start, next - line_local_start);
                    const float w = TextMeasure::measure_width(
                        candidate, m_font_size, eff_w, m_italic, m_font_family, m_tabular_nums);

                    if (g_pos > line_local_start && w > avail_w) {
                        size_t split = (last_break_end > line_local_start) ? last_break_end : g_pos;
                        std::string seg(para.substr(line_local_start, split - line_local_start));
                        while (!seg.empty() && (seg.back() == ' ' || seg.back() == '\t')) {
                            seg.pop_back();
                        }
                        push_line(pos + line_local_start, pos + split, std::move(seg));
                        line_local_start = split;
                        while (line_local_start < para.size() &&
                               (para[line_local_start] == ' ' || para[line_local_start] == '\t')) {
                            ++line_local_start;
                        }
                        g_pos = std::max(g_pos, line_local_start);
                        last_break_end = line_local_start;
                        continue;
                    }

                    const bool is_space = (next == g_pos + 1) && (para[g_pos] == ' ' || para[g_pos] == '\t');
                    if (is_space || is_tb_cjk_lead(para, g_pos, next)) {
                        last_break_end = next;
                    }
                    g_pos = next;
                }
                if (line_local_start < para.size()) {
                    push_line(pos + line_local_start, pos + para.size(), std::string(para.substr(line_local_start)));
                } else if (line_local_start == para.size()) {
                    // Paragraph ended cleanly at break boundary; no orphan blank line needed.
                }
            }
        }

        if (nl == std::string::npos) break;
        pos = nl + 1;
        if (m_text[nl] == '\r' && pos < m_text.size() && m_text[pos] == '\n') {
            ++pos;
        }
        if (pos == m_text.size()) break;
    }

    if (m_lines.empty()) {
        m_lines.push_back(VisualLine{0, 0, "", 0.0f, false});
    }

    if (m_max_lines > 0 && m_lines.size() > m_max_lines) {
        m_lines.resize(m_max_lines);
        VisualLine& last = m_lines.back();
        last.text = elide_line_to_width(last.text, avail_w, m_font_size, eff_w, m_italic, m_font_family, m_tabular_nums);
        last.width = TextMeasure::measure_width(last.text, m_font_size, eff_w, m_italic, m_font_family, m_tabular_nums);
        last.elided = true;
    }

    return max_line_w;
}

void RenderTextBlock::perform_layout() {
    const FontWeight eff_w = effective_weight();
    const float pad_w = m_padding.horizontal();
    const float pad_h = m_padding.vertical();
    const float avail_w = (m_constraints.max_width < BoxConstraints::kInfinity)
        ? std::max(0.0f, m_constraints.max_width - pad_w)
        : BoxConstraints::kInfinity;

    const float max_line_w = rebuild_lines(avail_w);
    if (m_text.empty()) {
        m_size = m_constraints.constrain(Vec2{pad_w, m_resolved_line_height + pad_h});
        return;
    }

    const bool soft_wrap = (m_overflow == TextOverflow::Wrap && avail_w < BoxConstraints::kInfinity);
    const float avail_h = (m_constraints.max_height < BoxConstraints::kInfinity)
        ? std::max(0.0f, m_constraints.max_height - pad_h)
        : BoxConstraints::kInfinity;
    if (avail_h < BoxConstraints::kInfinity && m_lines.size() > 1 && m_resolved_line_height > 0.0f) {
        const size_t fit_lines = static_cast<size_t>(std::floor((avail_h + 1.0f) / m_resolved_line_height));
        if (fit_lines >= 1 && fit_lines < m_lines.size()) {
            m_lines.resize(fit_lines);
            VisualLine& last = m_lines.back();
            last.text = elide_line_to_width(last.text, avail_w, m_font_size, eff_w, m_italic, m_font_family, m_tabular_nums);
            last.width = TextMeasure::measure_width(last.text, m_font_size, eff_w, m_italic, m_font_family, m_tabular_nums);
            last.elided = true;
        }
    }

    float desired_w = max_line_w;
    if (soft_wrap && m_lines.size() > 1) {
        desired_w = avail_w;
    }
    const float desired_h = m_resolved_line_height * static_cast<float>(m_lines.size());
    m_size = m_constraints.constrain(Vec2{desired_w + pad_w, desired_h + pad_h});

    const float final_inner_w = std::max(0.0f, m_size.x - pad_w);
    if (m_overflow == TextOverflow::Ellipsis && m_lines.size() == 1 && !m_lines[0].elided &&
        m_lines[0].width > final_inner_w + 0.5f) {
        m_lines[0].text = elide_line_to_width(
            m_lines[0].text, final_inner_w, m_font_size, eff_w, m_italic, m_font_family, m_tabular_nums);
        m_lines[0].width = TextMeasure::measure_width(
            m_lines[0].text, m_font_size, eff_w, m_italic, m_font_family, m_tabular_nums);
        m_lines[0].elided = true;
    }
}

float RenderTextBlock::line_start_x(float line_width) const noexcept {
    const float inner_w = std::max(0.0f, m_size.x - m_padding.horizontal());
    switch (m_text_alignment) {
        case TextAlignment::Center:
            return m_padding.left + std::max(0.0f, (inner_w - line_width) * 0.5f);
        case TextAlignment::Right:
            return m_padding.left + std::max(0.0f, inner_w - line_width);
        case TextAlignment::Left:
        default:
            return m_padding.left;
    }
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
    const FontWeight eff_w = effective_weight();
    int li = static_cast<int>(std::floor((local.y - m_padding.top) / std::max(1.0f, m_resolved_line_height)));
    li = std::clamp(li, 0, static_cast<int>(m_lines.size()) - 1);
    const VisualLine& line = m_lines[static_cast<size_t>(li)];
    const float sx = line_start_x(line.width);
    const float rel_x = std::max(0.0f, local.x - sx);
    const std::string_view raw = std::string_view(m_text).substr(
        line.start, (line.end >= line.start && line.end <= m_text.size()) ? (line.end - line.start) : 0);
    const size_t local_byte = TextMeasure::hit_test_cursor(
        raw, m_font_size, rel_x, eff_w, m_italic, m_font_family, m_tabular_nums);
    return std::min(line.start + local_byte, m_text.size());
}

void RenderTextBlock::select_word_at(size_t idx) {
    if (m_text.empty()) return;
    idx = SingleLineTextEditCore::clamp_utf8(m_text, idx);
    if (idx == m_text.size() && idx > 0) idx = SingleLineTextEditCore::prev_utf8(m_text, idx);
    if (m_text[idx] == '\n' || m_text[idx] == '\r') {
        m_sel_anchor = idx;
        m_caret = idx;
        return;
    }
    size_t s = idx;
    size_t e = idx;
    if (is_tb_word_char(static_cast<unsigned char>(m_text[idx]))) {
        while (s > 0 && is_tb_word_char(static_cast<unsigned char>(m_text[s - 1]))) {
            s = SingleLineTextEditCore::prev_utf8(m_text, s);
        }
        while (e < m_text.size() && is_tb_word_char(static_cast<unsigned char>(m_text[e]))) {
            e = SingleLineTextEditCore::next_utf8(m_text, e);
        }
    } else {
        e = SingleLineTextEditCore::next_utf8(m_text, idx);
    }
    m_sel_anchor = s;
    m_caret = e;
}

void RenderTextBlock::select_line_at(size_t idx) {
    if (m_lines.empty()) return;
    const size_t li = line_index_for_byte(idx);
    m_sel_anchor = std::min(m_lines[li].start, m_text.size());
    m_caret = std::min(m_lines[li].end, m_text.size());
}

void RenderTextBlock::move_caret_vertical(int delta, bool keep_selection) {
    if (m_lines.empty()) return;
    const FontWeight eff_w = effective_weight();
    const size_t li = line_index_for_byte(m_caret);
    const int target = std::clamp(static_cast<int>(li) + delta, 0, static_cast<int>(m_lines.size()) - 1);
    if (static_cast<size_t>(target) != li) {
        const VisualLine& src = m_lines[li];
        const size_t rel = (m_caret > src.start) ? std::min(m_caret - src.start, src.end - src.start) : 0;
        const float cur_x = TextMeasure::cursor_x(
            std::string_view(m_text).substr(src.start, src.end - src.start),
            m_font_size, rel, eff_w, m_italic, m_font_family, m_tabular_nums);
        const VisualLine& dst = m_lines[static_cast<size_t>(target)];
        const size_t dst_byte = TextMeasure::hit_test_cursor(
            std::string_view(m_text).substr(dst.start, dst.end - dst.start),
            m_font_size, cur_x, eff_w, m_italic, m_font_family, m_tabular_nums);
        m_caret = std::min(dst.start + dst_byte, m_text.size());
    } else {
        m_caret = (delta < 0) ? 0 : m_text.size();
    }
    if (!keep_selection) m_sel_anchor = m_caret;
    notify_selection_changed();
    mark_needs_paint();
}

void RenderTextBlock::open_context_menu(Vec2 client_pos) {
    m_click_count = 0;
    m_last_click_time = {};
    const std::string copy_snapshot = selected_text();

    TextContextMenuActions actions;
    actions.owner_alive = alive_token();
    actions.read_only = true;
    actions.can_copy = !copy_snapshot.empty();
    actions.can_select_all = !m_text.empty();
    actions.on_copy = [copy_snapshot]() {
        if (!copy_snapshot.empty()) {
            Clipboard::set_text(copy_snapshot);
        }
    };
    actions.on_select_all = [this]() {
        if (Window* win = Window::active_window()) {
            win->focus_manager().request_focus(this);
        }
        select_all();
    };
    m_context_popup.close();
    auto alive = alive_token();
    Window* win = Window::active_window();
    uint64_t overlay_id = show_winui_text_context_menu(client_pos, actions, [this, alive]() {
        if (alive.expired()) return;
        m_context_popup.reset_tracking();
    });
    if (overlay_id != 0 && win) {
        m_context_popup.attach_external(win, overlay_id);
    }
}

void RenderTextBlock::paint(PaintContext& ctx) {
    const Theme& theme = ThemeContext::current();
    const ResolvedTextBlockStyle st = TextBlockStyleResolver::resolve(
        theme, m_role, m_color, m_selection_highlight_color);
    if (m_text.empty() || st.text_color.a <= 0.001f) return;
    if (ctx.has_clip() && m_size.x > 0.0f && m_size.y > 0.0f &&
        !ctx.is_rect_visible(bounds(), 4.0f)) {
        return;
    }

    const FontWeight eff_w = effective_weight();
    if (m_lines_dirty || m_lines.empty()) {
        const float pad_w = m_padding.horizontal();
        const float avail_w = (m_size.x > 0.0f)
            ? std::max(0.0f, m_size.x - pad_w)
            : ((m_constraints.max_width < BoxConstraints::kInfinity)
                   ? std::max(0.0f, m_constraints.max_width - pad_w)
                   : BoxConstraints::kInfinity);
        rebuild_lines(avail_w);
        if (m_overflow == TextOverflow::Ellipsis && m_lines.size() == 1 && !m_lines[0].elided &&
            avail_w < BoxConstraints::kInfinity && m_lines[0].width > avail_w + 0.5f) {
            m_lines[0].text = elide_line_to_width(
                m_lines[0].text, avail_w, m_font_size, eff_w, m_italic, m_font_family, m_tabular_nums);
            m_lines[0].width = TextMeasure::measure_width(
                m_lines[0].text, m_font_size, eff_w, m_italic, m_font_family, m_tabular_nums);
            m_lines[0].elided = true;
        }
    }
    const bool draw_sel = m_selection_enabled && has_selection();
    const size_t ss = draw_sel ? sel_start() : 0;
    const size_t se = draw_sel ? sel_end() : 0;

    ctx.push_clip(bounds(), 0.0f);
    float y = m_padding.top;
    for (size_t i = 0; i < m_lines.size(); ++i) {
        const VisualLine& line = m_lines[i];
        const float sx = std::round(line_start_x(line.width));
        const float ry = std::round(y);

        if (draw_sel) {
            const bool overlaps = (ss < line.end && se > line.start) ||
                                  (se > line.end && ss <= line.end && (i + 1 < m_lines.size()));
            if (overlaps) {
                const std::string_view raw = std::string_view(m_text).substr(
                    line.start, (line.end >= line.start && line.end <= m_text.size()) ? (line.end - line.start) : 0);
                const size_t local_s = (ss > line.start) ? std::min(ss - line.start, raw.size()) : 0;
                const size_t local_e = (se > line.start) ? std::min(se - line.start, raw.size()) : 0;
                const float hx1 = sx + TextMeasure::cursor_x(
                    raw, m_font_size, local_s, eff_w, m_italic, m_font_family, m_tabular_nums);
                float hx2 = sx + TextMeasure::cursor_x(
                    raw, m_font_size, local_e, eff_w, m_italic, m_font_family, m_tabular_nums);
                if (se > line.end && (i + 1 < m_lines.size())) {
                    hx2 += 6.0f;
                }
                const float hw = std::max(0.0f, hx2 - hx1);
                if (hw > 0.5f) {
                    ctx.draw_rect(Rect::from_xywh(hx1, ry, hw, m_resolved_line_height),
                                  st.selection_bg, 2.0f, 0.0f);
                }
            }
        }

        if (!line.text.empty()) {
            const float text_h = TextMeasure::measure(
                line.text, m_font_size, eff_w, m_italic, m_font_family, m_tabular_nums).y;
            const float ty = std::round(ry + std::max(0.0f, (m_resolved_line_height - text_h) * 0.5f));
            ctx.draw_text(line.text, PointF{sx, ty}, m_font_size, st.text_color,
                          eff_w, m_italic, m_font_family, m_tabular_nums);
            if (m_underline) {
                const float uy = std::round(ty + text_h - 1.5f);
                ctx.draw_rect(Rect::from_xywh(sx, uy, line.width, 1.0f), st.text_color, 0.0f, 0.0f);
            }
            if (m_strikethrough) {
                const float sy = std::round(ty + text_h * 0.52f);
                ctx.draw_rect(Rect::from_xywh(sx, sy, line.width, 1.0f), st.text_color, 0.0f, 0.0f);
            }
        }

        y += m_resolved_line_height;
    }
    ctx.pop_clip();
}

} // namespace ktui
