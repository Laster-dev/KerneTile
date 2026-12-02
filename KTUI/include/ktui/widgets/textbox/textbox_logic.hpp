#pragma once

// From Uiverse.io by WhiteNervosa - https://uiverse.io/WhiteNervosa/bad-mole-33
// MIT License, Copyright (c) WhiteNervosa (WhiteNervosa)

#include "textbox_data.hpp"
#include "textbox_style.hpp"
#include <ktui/animation/animation.hpp>
#include <ktui/animation/cubic_bezier.hpp>
#include <ktui/animation/spring_caret.hpp>
#include <ktui/material/material_painter.hpp>
#include <ktui/tree/render_box.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/event/text_input_client.hpp>
#include <ktui/theme/theme.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/pal/clipboard.hpp>
#include <ktui/widgets/common/text_context_menu.hpp>
#include <ktui/widgets/common/touch_selection_handles.hpp>
#include <ktui/widgets/widget.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cwctype>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace ktui {

// 桌面级紧凑单行文本框渲染盒 (RenderTextBox - Logic Layer)
// 职责：文本编辑、IME 输入法集成、撤销/重做、选区管理、剪贴板交互、光标闪烁与 Fluent 底部活动聚焦线驱动
class RenderTextBox : public RenderBox, public ITextInputClient {
public:
    RenderTextBox() noexcept {
        is_focusable = true;
        cursor_shape = CursorShape::IBeam;
        setup_behavior();
    }

    ~RenderTextBox() override {
        m_touch_handles.hide();
    }

    bool hit_test_touch(HitTestResult& result, PointF local_position) override {
        if (!touch::expand_hit_rect(bounds()).contains(local_position)) {
            return false;
        }
        result.add(this, local_position);
        return true;
    }

    InputMessageResult handle_input_message(const InputMessage& msg) override {
        switch (msg.kind) {
            case InputMessageKind::Pointer:    return route_pointer_input(msg);
            case InputMessageKind::Keyboard:   return route_keyboard_input(msg);
            case InputMessageKind::TextInput: {
                if (msg.text_input_kind == TextInputMessageKind::ViewInsetsChanged) {
                    if (m_state.is_focused) {
                        ensure_cursor_visible();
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
                        m_selection_anchor = m_cursor_index;
                        m_show_touch_handles = false;
                        m_touch_handles.hide();
                        mark_needs_paint();
                        return InputMessageResult::Handled;
                    }
                    if (m_state.is_focused) {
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
                if (msg.drag_event && msg.drag_event->type == DragEventType::Drop &&
                    !m_state.is_read_only && !m_state.is_disabled) {
                    std::string to_insert = msg.drag_event->payload.data;
                    if (to_insert.empty() && !msg.drag_event->payload.files.empty()) {
                        for (size_t i = 0; i < msg.drag_event->payload.files.size(); ++i) {
                            if (i > 0) to_insert += ' ';
                            to_insert += msg.drag_event->payload.files[i];
                        }
                    }
                    std::string filtered;
                    for (char c : to_insert) {
                        if (c != '\r' && c != '\n') filtered += c;
                    }
                    if (!filtered.empty()) {
                        insert_text_internal(filtered);
                        msg.drag_event->accepted = true;
                        return InputMessageResult::Handled;
                    }
                }
                return InputMessageResult::Ignored;
            }
        }
        return InputMessageResult::Ignored;
    }

    // 向后兼容历史接口 (Legacy Setter)
    void set_properties(std::string text, std::string placeholder,
                        float h, float radius, EdgeInsets pad,
                        Color bg, Color border_normal, Color border_focus,
                        Color txt_col, Color ph_col, float font_sz,
                        Fn<void(const std::string&)> on_ch,
                        Fn<void(const std::string&)> on_sub) {
        if (m_data.text != text) {
            m_data.text = std::move(text);
            m_cursor_index = std::min(m_cursor_index, m_data.text.length());
            m_selection_anchor = std::min(m_selection_anchor, m_data.text.length());
        }
        m_data.placeholder = std::move(placeholder);
        m_custom_height = (h > 0.0f) ? std::optional<float>(h) : std::nullopt;
        m_custom_radius = (radius > 0.0f) ? std::optional<float>(radius) : std::nullopt;
        m_custom_padding = (pad.left >= 0.0f) ? std::optional<EdgeInsets>(pad) : std::nullopt;
        m_custom_bg = (bg.r >= 0.0f) ? std::optional<Color>(bg) : std::nullopt;
        m_custom_border = (border_normal.r >= 0.0f) ? std::optional<Color>(border_normal) : std::nullopt;
        m_custom_focused_border = (border_focus.r >= 0.0f) ? std::optional<Color>(border_focus) : std::nullopt;
        m_custom_text = (txt_col.r >= 0.0f) ? std::optional<Color>(txt_col) : std::nullopt;
        m_custom_placeholder = (ph_col.r >= 0.0f) ? std::optional<Color>(ph_col) : std::nullopt;
        m_custom_font_size = (font_sz > 0.0f) ? std::optional<float>(font_sz) : std::nullopt;
        m_data.on_change = std::move(on_ch);
        m_data.on_submit = std::move(on_sub);

        mark_needs_layout();
    }

    // ==================== 数据与状态读写 ====================

    [[nodiscard]] const TextBoxData& data() const noexcept { return m_data; }
    [[nodiscard]] const TextBoxInteractiveState& state() const noexcept { return m_state; }
    [[nodiscard]] ITextInputClient* as_text_input_client() noexcept override { return this; }

    [[nodiscard]] const std::string& text() const noexcept { return m_data.text; }

    [[nodiscard]] bool is_focus_disabled() const noexcept override {
        return m_state.is_disabled;
    }

    void describe_semantics(SemanticInfo& out) const override {
        out.role = m_data.is_password ? A11yRole::PasswordField : A11yRole::TextField;
        out.name = m_data.placeholder;
        out.value = (m_data.is_password && !m_data.is_password_revealed) ? "" : m_data.text;
        if (m_state.is_disabled) out.state |= A11yState_Disabled;
        if (m_state.is_read_only) out.state |= A11yState_ReadOnly;
        if (m_data.is_password) out.state |= A11yState_Password;
        out.selection_start = selection_start();
        out.selection_end = selection_end();
    }

    bool perform_a11y_action(const A11yAction& action) override {
        if (m_state.is_disabled) return false;
        if (action.kind == A11yActionKind::SetValue && !m_state.is_read_only) {
            set_text(action.text_value, true);
            return true;
        }
        if (action.kind == A11yActionKind::SetSelection) {
            m_selection_anchor = std::min(action.selection_start, m_data.text.size());
            m_cursor_index = std::min(action.selection_end, m_data.text.size());
            ensure_cursor_visible();
            mark_needs_paint();
            return true;
        }
        return false;
    }
    void set_text(std::string text, bool notify = false) {
        if (m_data.text != text) {
            m_data.text = std::move(text);
            m_cursor_index = std::min(m_cursor_index, m_data.text.length());
            m_selection_anchor = m_cursor_index;
            ensure_cursor_visible();
            if (m_show_touch_handles) sync_touch_handles();
            if (!m_ghost_suggestions.empty() || m_ghost_predictor) {
                m_ghost_dismissed = false;
                recompute_ghost();
            }
            mark_needs_paint();
            if (notify && m_data.on_change) {
                m_data.on_change(m_data.text);
            }
        }
    }

    void set_input_focused(bool focused) {
        if (m_state.is_focused != focused) {
            m_state.is_focused = focused;
            trigger_focus_animations(focused);
            mark_needs_paint();
        }
    }

    void append_chars(const std::string& str) {
        if (str.empty()) return;
        m_cursor_index = m_data.text.size();
        m_selection_anchor = m_cursor_index;
        insert_text_internal(str);
    }

    [[nodiscard]] bool can_undo() const noexcept {
        return !m_undo_stack.empty();
    }

    [[nodiscard]] bool can_redo() const noexcept {
        return !m_redo_stack.empty();
    }

    [[nodiscard]] bool is_cursor_blink_visible() const noexcept {
        return m_state.is_focused && m_blink_visible;
    }

    [[nodiscard]] std::pair<size_t, size_t> find_word_boundaries(size_t index) const {
        const std::string& str = m_data.text;
        if (str.empty()) return {0, 0};
        if (index >= str.length()) index = str.length() - 1;

        char target = str[index];
        if (target == ' ' || target == '\t') {
            size_t s = index;
            while (s > 0 && (str[s - 1] == ' ' || str[s - 1] == '\t')) s--;
            size_t e = index;
            while (e < str.length() && (str[e] == ' ' || str[e] == '\t')) e++;
            return {s, e};
        }

        if (is_word_char(target)) {
            size_t s = index;
            while (s > 0 && is_word_char(str[s - 1])) s--;
            size_t e = index;
            while (e < str.length() && is_word_char(str[e])) e++;
            return {s, e};
        }

        size_t s = prev_utf8_char_index(str, index + 1);
        size_t e = next_utf8_char_index(str, index);
        return {s, e};
    }

    [[nodiscard]] const std::string& placeholder() const noexcept { return m_data.placeholder; }
    void set_placeholder(std::string ph) {
        if (m_data.placeholder != ph) {
            m_data.placeholder = std::move(ph);
            mark_needs_paint();
        }
    }

    [[nodiscard]] size_t cursor_index() const noexcept { return m_cursor_index; }
    void set_cursor_index(size_t idx) noexcept {
        m_cursor_index = std::min(idx, m_data.text.length());
        m_selection_anchor = m_cursor_index;
        ensure_cursor_visible();
        mark_needs_paint();
    }

    [[nodiscard]] bool disabled() const noexcept { return m_state.is_disabled; }
    void set_disabled(bool disabled) {
        if (m_state.is_disabled != disabled) {
            m_state.is_disabled = disabled;
            m_data.disabled = disabled;
            is_focusable = !m_state.is_disabled;
            cursor_shape = m_state.is_disabled ? CursorShape::Forbidden : CursorShape::IBeam;
            if (m_state.is_disabled) {
                m_state.is_focused = false;
                trigger_focus_animations(false);
            }
            mark_needs_paint();
        }
    }

    [[nodiscard]] bool is_read_only() const noexcept { return m_state.is_read_only; }
    void set_read_only(bool ro) noexcept {
        m_state.is_read_only = ro;
        m_data.is_read_only = ro;
        mark_needs_paint();
    }

    [[nodiscard]] bool is_password() const noexcept { return m_data.is_password; }
    void set_is_password(bool pass) noexcept {
        m_data.is_password = pass;
        mark_needs_paint();
    }

    [[nodiscard]] bool is_password_revealed() const noexcept { return m_data.is_password_revealed; }
    void set_password_revealed(bool revealed) noexcept {
        m_data.is_password_revealed = revealed;
        mark_needs_paint();
    }

    // ==================== 选区 (Selection) 管理 ====================

    [[nodiscard]] bool has_selection() const noexcept {
        return m_selection_anchor != m_cursor_index;
    }

    [[nodiscard]] size_t selection_start() const noexcept {
        return std::min(m_selection_anchor, m_cursor_index);
    }

    [[nodiscard]] size_t selection_end() const noexcept {
        return std::max(m_selection_anchor, m_cursor_index);
    }

    void select_all() noexcept {
        m_selection_anchor = 0;
        m_cursor_index = m_data.text.length();
        ensure_cursor_visible();
        mark_needs_paint();
    }

    void clear_selection() noexcept {
        m_selection_anchor = m_cursor_index;
        mark_needs_paint();
    }

    [[nodiscard]] std::string selected_text() const {
        if (!has_selection()) return "";
        size_t s = selection_start();
        size_t len = selection_end() - s;
        return m_data.text.substr(s, len);
    }

    // ==================== 撤销 / 重做 (Undo / Redo) 栈 ====================

    void undo() {
        if (m_undo_stack.empty() || m_state.is_read_only || m_state.is_disabled) return;
        m_is_undoing = true;
        m_redo_stack.push_back({m_data.text, m_cursor_index, m_selection_anchor});
        auto state = m_undo_stack.back();
        m_undo_stack.pop_back();

        m_data.text = state.text;
        m_cursor_index = std::min(state.cursor_pos, m_data.text.length());
        m_selection_anchor = std::min(state.selection_anchor, m_data.text.length());
        m_is_undoing = false;

        notify_changed();
        ensure_cursor_visible();
        if (m_show_touch_handles) sync_touch_handles();
        mark_needs_paint();
    }

    void redo() {
        if (m_redo_stack.empty() || m_state.is_read_only || m_state.is_disabled) return;
        m_is_undoing = true;
        m_undo_stack.push_back({m_data.text, m_cursor_index, m_selection_anchor});
        auto state = m_redo_stack.back();
        m_redo_stack.pop_back();

        m_data.text = state.text;
        m_cursor_index = std::min(state.cursor_pos, m_data.text.length());
        m_selection_anchor = std::min(state.selection_anchor, m_data.text.length());
        m_is_undoing = false;

        notify_changed();
        ensure_cursor_visible();
        if (m_show_touch_handles) sync_touch_handles();
        mark_needs_paint();
    }

    // ==================== 样式解析辅助 ====================

    [[nodiscard]] ResolvedTextBoxStyle resolve_current_style() const {
        const Theme& theme = ThemeContext::current();
        return TextBoxStyleResolver::resolve(
            m_data, m_state, theme,
            m_custom_bg, m_custom_border, m_custom_focused_border,
            m_custom_text, m_custom_placeholder,
            m_custom_height, m_custom_radius, m_custom_padding, m_custom_font_size
        );
    }

    // ==================== 布局度量 (Layout & Measure) ====================

    void perform_layout() override {
        auto style = resolve_current_style();
        float desired_w = m_preferred_width; // 默认紧凑最小宽度 120px，派生控件可按需指定
        float desired_h = style.height;
        m_size = m_constraints.constrain(Vec2{desired_w, desired_h});
        ensure_cursor_visible();
    }

    // ==================== 绘制管线 (Painting Pipeline) ====================

    void paint(PaintContext& context) override;

    // ==================== ITextInputClient 接口实现 (IME 支持) ====================

    [[nodiscard]] TextInputConfiguration get_text_input_configuration() const noexcept override {
        TextInputConfiguration cfg = m_input_config;
        if (m_data.is_password) {
            cfg.input_type = TextInputType::VisiblePassword;
            cfg.obscure_text = !m_data.is_password_revealed;
            cfg.autocorrect = false;
            cfg.enable_suggestions = false;
        }
        return cfg;
    }

    void set_text_input_configuration(TextInputConfiguration cfg) noexcept {
        m_input_config = cfg;
    }

    [[nodiscard]] TextEditingValue current_editing_value() const override {
        TextEditingValue v;
        v.text = m_data.text;
        v.selection = TextSelection{static_cast<int32_t>(m_selection_anchor),
                                    static_cast<int32_t>(m_cursor_index)};
        if (!m_ime_preedit.empty()) {
            v.composing = TextRange{static_cast<int32_t>(m_cursor_index),
                                    static_cast<int32_t>(m_cursor_index + m_ime_preedit.size())};
        }
        return v;
    }

    void update_editing_value(const TextEditingValue& value) override {
        if (m_state.is_read_only || m_state.is_disabled) return;
        const bool text_changed = (m_data.text != value.text);
        if (text_changed) push_undo_snapshot();
        m_data.text = value.text;
        const size_t n = m_data.text.size();
        m_selection_anchor = value.selection.is_valid()
            ? std::min(static_cast<size_t>(value.selection.base_offset), n) : n;
        m_cursor_index = value.selection.is_valid()
            ? std::min(static_cast<size_t>(value.selection.extent_offset), n) : n;
        m_blink_visible = true;
        m_last_blink_time = std::chrono::steady_clock::now();
        m_spring_caret.notify_activity();
        if (text_changed) notify_changed();
        if (m_show_touch_handles) sync_touch_handles();
        ensure_cursor_visible();
        mark_needs_paint();
    }

    void on_text_input_action(TextInputAction action) override {
        if (m_state.is_disabled) return;
        if (action == TextInputAction::Next || action == TextInputAction::Previous) {
            if (Window* win = Window::active_window()) {
                win->focus_manager().focus_next(win->root_render_box(), action == TextInputAction::Previous);
            }
            return;
        }
        if (action == TextInputAction::Done || action == TextInputAction::Search ||
            action == TextInputAction::Send || action == TextInputAction::Go) {
            if (m_show_touch_handles) {
                m_show_touch_handles = false;
                m_touch_handles.hide();
            }
            if (m_data.on_submit) m_data.on_submit(m_data.text);
        }
    }

    [[nodiscard]] float scroll_offset_x() const noexcept { return m_scroll_offset_x; }

    [[nodiscard]] float compute_max_scroll_x() const {
        if (m_size.x <= 1.0f) return 0.0f;
        auto style = resolve_current_style();
        const float reveal_btn_w = (m_data.is_password && m_data.show_reveal_button) ? 22.0f : 0.0f;
        const float avail_w = std::max(10.0f, m_size.x - style.padding.horizontal() - reveal_btn_w);
        const std::string display_text = composed_display_text();
        return std::max(0.0f, TextMeasure::measure_width(display_text, style.font_size) - avail_w + 12.0f);
    }

    [[nodiscard]] Rect get_ime_cursor_rect() const override {
        auto style = resolve_current_style();
        const std::string display_text = composed_display_text();
        float font_sz = style.font_size;
        float start_x = bounds().min_x + style.padding.left - m_scroll_offset_x;
        const size_t cursor = to_display_offset(m_cursor_index) + std::min(m_ime_preedit_cursor, m_ime_preedit.size());
        float cursor_x = start_x + TextMeasure::cursor_x(display_text, font_sz, cursor);
        float caret_h = font_sz + 2.0f;
        float caret_y = bounds().min_y + (bounds().height() - caret_h) * 0.5f;
        return Rect::from_xywh(cursor_x, caret_y, style.caret_width, caret_h);
    }

    void on_ime_preedit(const std::string& text, size_t cursor_byte_pos) override {
        if (m_state.is_read_only || m_state.is_disabled) return;
        m_ime_preedit = text;
        m_ime_preedit_cursor = cursor_byte_pos;
        if (!m_ime_preedit.empty() && m_show_touch_handles) {
            m_show_touch_handles = false;
            m_touch_handles.hide();
        }
        ensure_cursor_visible();
        mark_needs_paint();
    }

    void on_ime_commit(const std::string& utf8_text) override {
        if (m_state.is_read_only || m_state.is_disabled || utf8_text.empty()) return;
        m_ime_preedit.clear();
        m_ime_preedit_cursor = 0;
        insert_text_internal(utf8_text);
    }

    // 外部或测试按键处理注入 (完整支持选区、快捷键、撤销、Shift导航)
    KeyEventResult handle_text_key(const KeyEvent& ev);

    void apply_custom_overrides(std::optional<Color> bg,
                                std::optional<Color> border,
                                std::optional<Color> focus_border,
                                std::optional<Color> txt,
                                std::optional<Color> ph,
                                std::optional<float> h,
                                std::optional<float> radius,
                                std::optional<EdgeInsets> pad,
                                std::optional<float> font_sz) {
        m_custom_bg = bg;
        m_custom_border = border;
        m_custom_focused_border = focus_border;
        m_custom_text = txt;
        m_custom_placeholder = ph;
        m_custom_height = h;
        m_custom_radius = radius;
        m_custom_padding = pad;
        m_custom_font_size = font_sz;
    }

private:
    void setup_behavior();

    bool tick_cursor_blink() override {
        if (!m_state.is_focused) {
            if (m_blink_visible) {
                m_blink_visible = false;
                mark_needs_paint();
                return true;
            }
            return false;
        }
        auto style = resolve_current_style();
        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - m_last_blink_time).count();
        if (elapsed >= style.caret_blink_ms) {
            m_blink_visible = !m_blink_visible;
            m_last_blink_time = now;
            mark_needs_paint();
            return true;
        }
        if (m_smooth_caret && !m_state.is_disabled) {
            mark_needs_paint();
            return true;
        }
        return false;
    }

    [[nodiscard]] uint32_t time_until_next_blink_ms() const noexcept override {
        if (!m_state.is_focused) return 0;
        if (m_smooth_caret && !m_state.is_disabled) return 16u;
        auto style = resolve_current_style();
        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - m_last_blink_time).count();
        if (elapsed >= style.caret_blink_ms) return 0;
        return static_cast<uint32_t>(style.caret_blink_ms - elapsed);
    }

    void update_blink_state(uint32_t /*blink_rate_ms*/) {
        tick_cursor_blink();
    }

    [[nodiscard]] std::string_view get_display_text() const {
        if (m_data.is_password && !m_data.is_password_revealed) {
            update_password_mask_cache();
            return m_cached_password_mask;
        }
        return m_data.text;
    }

    size_t to_display_offset(size_t offset) const {
        if (!m_data.is_password || m_data.is_password_revealed) return offset;
        const auto stops = kernetile::text::grapheme_boundaries(m_data.text);
        return 3 * (std::upper_bound(stops.begin(), stops.end(), offset) - stops.begin() - 1);
    }

    std::string composed_display_text() const {
        std::string result(get_display_text());
        result.insert(std::min(to_display_offset(m_cursor_index), result.size()), m_ime_preedit);
        return result;
    }

    void update_password_mask_cache() const {
        size_t count = kernetile::text::grapheme_boundaries(m_data.text).size() - 1;
        if (m_cached_password_mask.size() != count * 3) {
            m_cached_password_mask.clear();
            m_cached_password_mask.reserve(count * 3);
            for (size_t i = 0; i < count; ++i) {
                m_cached_password_mask += "\xE2\x80\xA2";
            }
        }
    }

    void insert_text_internal(const std::string& str) {
        push_undo_snapshot();
        delete_selection_internal();
        m_data.text.insert(m_cursor_index, str);
        m_cursor_index += str.length();
        m_selection_anchor = m_cursor_index;
        if (m_show_touch_handles) {
            m_show_touch_handles = false;
            m_touch_handles.hide();
        }
        notify_changed();
        ensure_cursor_visible();
        mark_needs_paint();
    }

    void delete_selection_internal() {
        if (!has_selection()) return;
        size_t s = selection_start();
        size_t len = selection_end() - s;
        m_data.text.erase(s, len);
        m_cursor_index = s;
        m_selection_anchor = s;
    }

    void push_undo_snapshot() {
        if (m_is_undoing) return;
        m_undo_stack.push_back({m_data.text, m_cursor_index, m_selection_anchor});
        m_redo_stack.clear();
        if (m_undo_stack.size() > 100) {
            m_undo_stack.erase(m_undo_stack.begin());
        }
    }

    void notify_changed() {
        if (!m_ghost_suggestions.empty() || m_ghost_predictor) {
            m_ghost_dismissed = false;
            recompute_ghost();
        }
        if (m_data.on_change) {
            m_data.on_change(m_data.text);
        }
    }

    void ensure_cursor_visible() {
        auto style = resolve_current_style();
        if (m_size.x <= 1.0f) { m_scroll_offset_x = 0.0f; return; }
        float font_sz = style.font_size;
        float reveal_btn_w = (m_data.is_password && m_data.show_reveal_button) ? 22.0f : 0.0f;
        float avail_w = std::max(10.0f, m_size.x - style.padding.horizontal() - reveal_btn_w);

        const auto display_text = composed_display_text();
        const size_t cursor = to_display_offset(m_cursor_index) + std::min(m_ime_preedit_cursor, m_ime_preedit.size());
        const float max_scroll = std::max(0.0f, TextMeasure::measure_width(display_text, font_sz) - avail_w + 12.0f);
        m_scroll_offset_x = std::clamp(m_scroll_offset_x, 0.0f, max_scroll);
        float cursor_rel_x = TextMeasure::cursor_x(display_text, font_sz, cursor);
        if (cursor_rel_x - m_scroll_offset_x > avail_w - 4.0f) {
            m_scroll_offset_x = cursor_rel_x - avail_w + 12.0f;
        } else if (cursor_rel_x - m_scroll_offset_x < 0.0f) {
            m_scroll_offset_x = std::max(0.0f, cursor_rel_x - 12.0f);
        }
    }

    void select_word_at(float click_x, std::string_view str, float font_sz) {
        size_t idx = get_char_index_at(click_x, str, font_sz);
        str = m_data.text;
        if (str.empty()) return;
        if (idx >= str.length() && idx > 0) {
            idx = prev_utf8_char_index(str, idx);
        }

        size_t start = idx;
        while (start > 0 && is_word_char(str[start - 1])) {
            start--;
        }
        size_t end = idx;
        while (end < str.length() && is_word_char(str[end])) {
            end++;
        }
        if (start == end && idx < str.length()) {
            end = next_utf8_char_index(str, idx);
        }
        m_selection_anchor = start;
        m_cursor_index = end;
    }

    [[nodiscard]] size_t get_char_index_at(float x, std::string_view str, float font_sz) const {
        const auto offset = TextMeasure::hit_test_cursor(str, font_sz, x);
        if (!m_data.is_password || m_data.is_password_revealed) return offset;
        const auto stops = kernetile::text::grapheme_boundaries(m_data.text);
        return stops[std::min(offset / 3, stops.size() - 1)];
    }

    static bool is_word_char(char c) noexcept {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
    }

    static size_t prev_utf8_char_index(std::string_view str, size_t index) {
        const auto stops = kernetile::text::grapheme_boundaries(str);
        const auto stop = std::lower_bound(stops.begin(), stops.end(), index);
        return stop == stops.begin() ? 0 : *std::prev(stop);
    }

    static size_t next_utf8_char_index(std::string_view str, size_t index) {
        const auto stops = kernetile::text::grapheme_boundaries(str);
        const auto stop = std::upper_bound(stops.begin(), stops.end(), index);
        return stop == stops.end() ? str.size() : *stop;
    }

    mutable std::string m_cached_password_mask{};
    TextBoxData m_data;
    TextBoxInteractiveState m_state;

    // 状态与测量
    size_t m_cursor_index{0};
    size_t m_selection_anchor{0};
    std::string m_ime_preedit{""};
    size_t m_ime_preedit_cursor{0};
    float m_scroll_offset_x{0.0f};

    std::chrono::steady_clock::time_point m_last_blink_time;
    bool m_blink_visible{true};

    std::chrono::steady_clock::time_point m_last_click_time{};
    PointF m_last_click_pos{0.0f, 0.0f};
    int m_click_count{0};
    PointF m_drag_start_local{0.0f, 0.0f};
    bool m_drag_threshold_passed{false};

    std::vector<TextBoxUndoState> m_undo_stack;
    std::vector<TextBoxUndoState> m_redo_stack;
    bool m_is_undoing{false};

    static Color lerp_color(const Color& a, const Color& b, float t) noexcept {
        float c = std::clamp(t, 0.0f, 1.0f);
        return Color{
            a.r + (b.r - a.r) * c,
            a.g + (b.g - a.g) * c,
            a.b + (b.b - a.b) * c,
            a.a + (b.a - a.a) * c
        };
    }

    void trigger_focus_animations(bool focused) {
        if (focused) {
            m_blink_visible = true;
            m_last_blink_time = std::chrono::steady_clock::now();
            m_focus_line_tween.start(m_focus_line_tween.current_value(), 1.0f, kAfterDurationSec, Easing::EaseOutCubic);
            m_before_from = m_before_progress;
            m_before_to = 1.0f;
            m_before_elapsed = 0.0f;
            m_after_from = m_after_scale;
            m_after_to = 1.0f;
            m_after_elapsed = 0.0f;
            m_placeholder_from = m_placeholder_opacity;
            m_placeholder_to = 0.0f;
            m_placeholder_elapsed = 0.0f;
        } else {
            m_blink_visible = false;
            m_ime_preedit.clear();
            m_show_touch_handles = false;
            m_touch_handles.hide();
            m_state.is_dragging_selection = false;
            m_drag_threshold_passed = false;
            m_pending_touch_collapse = false;
            m_click_count = 0;
            m_last_click_time = {};
            m_focus_line_tween.start(m_focus_line_tween.current_value(), 0.0f, kBeforeDurationSec, Easing::EaseOutCubic);
            m_before_from = m_before_progress;
            m_before_to = 0.0f;
            m_before_elapsed = 0.0f;
            m_after_from = m_after_scale;
            m_after_to = 0.0f;
            m_after_elapsed = 0.0f;
            m_placeholder_from = m_placeholder_opacity;
            m_placeholder_to = 1.0f;
            m_placeholder_elapsed = 0.0f;
        }
        m_last_tick_time = std::chrono::steady_clock::now();
    }

    // Uiverse (WhiteNervosa/bad-mole-33) 动画曲线与时长常量
    static constexpr float kBeforeDurationSec = 0.20f;      // 200ms
    static constexpr float kAfterDurationSec = 0.25f;       // 250ms
    static constexpr float kPlaceholderDurationSec = 0.25f; // 250ms
    static constexpr float kBgDurationSec = 0.20f;          // 200ms
    static constexpr CubicBezier kCurveBefore{0.4f, 0.0f, 0.2f, 1.0f};
    static constexpr CubicBezier kCurveAfter{0.0f, 0.0f, 0.2f, 1.0f};
    static constexpr CubicBezier kCurveBg{0.25f, 0.8f, 0.25f, 1.0f};

    // 动效管理器托管的底部活动高亮线驱动器 + Uiverse 四路平滑过渡状态
    MotionTween<float> m_focus_line_tween;
    std::chrono::steady_clock::time_point m_last_tick_time{};

    float m_before_from{0.0f};
    float m_before_to{0.0f};
    float m_before_progress{0.0f};
    float m_before_elapsed{kBeforeDurationSec};

    float m_after_from{0.0f};
    float m_after_to{0.0f};
    float m_after_scale{0.0f};
    float m_after_elapsed{kAfterDurationSec};

    float m_placeholder_from{1.0f};
    float m_placeholder_to{1.0f};
    float m_placeholder_opacity{1.0f};
    float m_placeholder_elapsed{kPlaceholderDurationSec};

    bool m_bg_initialized{false};
    Color m_bg_from{};
    Color m_bg_to{};
    Color m_bg_current{};
    float m_bg_elapsed{kBgDurationSec};

    // 自定义覆盖属性
    std::optional<Color> m_custom_bg;
    std::optional<Color> m_custom_border;
    std::optional<Color> m_custom_focused_border;
    std::optional<Color> m_custom_text;
    std::optional<Color> m_custom_placeholder;
    std::optional<float> m_custom_height;
    std::optional<float> m_custom_radius;

    [[nodiscard]] TouchSelectionHandlesState query_touch_handles_state() const {
        TouchSelectionHandlesState st;
        if (!m_show_touch_handles || !m_state.is_focused || m_state.is_disabled ||
            !m_ime_preedit.empty() || m_data.text.empty()) {
            return st;
        }
        Window* win = Window::active_window();
        if (!win) return st;

        auto style = resolve_current_style();
        float reveal_btn_w = (m_data.is_password && m_data.show_reveal_button) ? 22.0f : 0.0f;
        Rect content_rect = Rect::from_xywh(
            bounds().min_x + style.padding.left,
            bounds().min_y + style.padding.top,
            std::max(0.0f, bounds().width() - style.padding.horizontal() - reveal_btn_w),
            std::max(0.0f, bounds().height() - style.padding.vertical())
        );
        const std::string_view display_text = get_display_text();
        const float font_sz = style.font_size;
        const float line_h = TextMeasure::measure(display_text, font_sz).y;
        const float sel_h = std::min(content_rect.height(), std::max(line_h + 2.0f, font_sz + 4.0f));
        const float sel_y = content_rect.min_y + (content_rect.height() - sel_h) * 0.5f;
        const float start_x = content_rect.min_x - m_scroll_offset_x;

        const Vec2 g = global_offset();
        const float tb = win->titlebar_height();
        auto to_win = [&](PointF lp) -> PointF {
            return PointF{g.x + lp.x, g.y + lp.y + tb};
        };
        auto in_view = [&](float lx, float ly) -> bool {
            return lx >= content_rect.min_x - 2.0f && lx <= content_rect.max_x + 2.0f &&
                   is_local_point_visible_in_ancestors(this, PointF{lx, ly});
        };

        st.active = true;
        st.has_selection = has_selection();
        if (st.has_selection) {
            const float x1 = start_x + TextMeasure::cursor_x(display_text, font_sz, to_display_offset(selection_start()));
            const float x2 = start_x + TextMeasure::cursor_x(display_text, font_sz, to_display_offset(selection_end()));
            const float bot_y = std::max(sel_y + sel_h, bounds().max_y - 2.0f);
            st.start_top = to_win(PointF{x1, sel_y});
            st.start_bottom = to_win(PointF{x1, bot_y});
            st.end_top = to_win(PointF{x2, sel_y});
            st.end_bottom = to_win(PointF{x2, bot_y});
            st.show_start = in_view(x1, bot_y);
            st.show_end = in_view(x2, bot_y);
        } else {
            const float cx = start_x + TextMeasure::cursor_x(display_text, font_sz, to_display_offset(m_cursor_index));
            const float bot_y = std::max(sel_y + sel_h, bounds().max_y - 2.0f);
            st.caret_top = to_win(PointF{cx, sel_y});
            st.caret_bottom = to_win(PointF{cx, bot_y});
            st.show_caret = in_view(cx, bot_y);
        }
        return st;
    }

    void sync_touch_handles() {
        const bool should_show = m_show_touch_handles && m_state.is_focused && !m_state.is_disabled &&
                                 m_ime_preedit.empty() && !m_data.text.empty();
        if (!should_show) {
            m_touch_handles.hide();
            return;
        }
        m_touch_handles.ensure_shown(
            [this]() { return query_touch_handles_state(); },
            [this](TouchHandleKind kind, PointF) {
                m_pending_touch_collapse = false;
                m_state.is_dragging_selection = false;
                m_click_count = 0;
                if (kind == TouchHandleKind::Start) {
                    m_handle_fixed_index = selection_end();
                } else if (kind == TouchHandleKind::End) {
                    m_handle_fixed_index = selection_start();
                } else {
                    m_handle_fixed_index = m_cursor_index;
                }
            },
            [this](TouchHandleKind kind, PointF win_pos) {
                if (m_state.is_disabled) return;
                auto style = resolve_current_style();
                const Vec2 g = global_offset();
                const float local_x = win_pos.x - g.x;
                const float start_x = style.padding.left - m_scroll_offset_x;
                const float click_x = local_x - start_x;
                const size_t idx = get_char_index_at(click_x, get_display_text(), style.font_size);
                if (kind == TouchHandleKind::Caret) {
                    m_cursor_index = idx;
                    m_selection_anchor = idx;
                } else if (idx != m_handle_fixed_index) {
                    m_selection_anchor = m_handle_fixed_index;
                    m_cursor_index = idx;
                }
                m_blink_visible = true;
                m_last_blink_time = std::chrono::steady_clock::now();
                ensure_cursor_visible();
                mark_needs_paint();
            },
            [this](TouchHandleKind) {
                mark_needs_paint();
            });
    }

    void open_context_menu(Vec2 client_pos, bool is_touch) {
        m_click_count = 0;
        m_last_click_time = {};
        if (is_touch && has_selection()) {
            m_show_touch_handles = true;
            sync_touch_handles();
        }
        const bool allow_copy_secret = (!m_data.is_password || m_data.is_password_revealed);
        TextContextMenuActions actions;
        actions.can_undo = can_undo() && !m_state.is_read_only;
        actions.can_redo = can_redo() && !m_state.is_read_only;
        actions.can_cut = has_selection() && !m_state.is_read_only && allow_copy_secret;
        actions.can_copy = has_selection() && allow_copy_secret;
        actions.can_paste = !m_state.is_read_only && !Clipboard::get_text().empty();
        actions.can_delete = has_selection() && !m_state.is_read_only;
        actions.can_select_all = !m_data.text.empty();
        actions.on_undo = [this]() { undo(); };
        actions.on_redo = [this]() { redo(); };
        actions.on_cut = [this]() {
            if (has_selection() && !m_state.is_read_only) {
                push_undo_snapshot();
                Clipboard::set_text(selected_text());
                delete_selection_internal();
                notify_changed();
                ensure_cursor_visible();
                sync_touch_handles();
                mark_needs_paint();
            }
        };
        actions.on_copy = [this]() {
            if (has_selection()) Clipboard::set_text(selected_text());
        };
        actions.on_paste = [this]() {
            if (!m_state.is_read_only) {
                std::string clip = Clipboard::get_text();
                std::string filtered;
                for (char c : clip) {
                    if (c != '\r' && c != '\n') filtered += c;
                }
                if (!filtered.empty()) insert_text_internal(filtered);
            }
        };
        actions.on_delete = [this]() {
            if (has_selection() && !m_state.is_read_only) {
                push_undo_snapshot();
                delete_selection_internal();
                notify_changed();
                ensure_cursor_visible();
                sync_touch_handles();
                mark_needs_paint();
            }
        };
        actions.on_select_all = [this, client_pos, is_touch]() {
            select_all();
            // Telegram 风格：移动端点击“全选”后直接刷新弹出菜单（此时剪切/复制/删除全部可用），无需再次长按
            if (is_touch && has_selection()) {
                m_show_touch_handles = true;
                sync_touch_handles();
                open_context_menu(client_pos, true);
            }
        };
        Vec2 menu_pos = client_pos;
        if (is_touch) {
            const Vec2 g = global_offset();
            const float handles_clear_y = g.y + bounds().max_y + 26.0f;
            menu_pos.y = std::max(menu_pos.y, handles_clear_y);
        }
        show_winui_text_context_menu(menu_pos, actions);
    }

    bool m_pending_touch_collapse{false};
    size_t m_pending_touch_collapse_index{0};
    bool m_show_touch_handles{false};
    size_t m_handle_fixed_index{0};
    TouchSelectionHandleController m_touch_handles;
    std::optional<EdgeInsets> m_custom_padding;
    std::optional<float> m_custom_font_size;

public:
    void set_custom_background(Color c) { m_custom_bg = (c.r >= 0.0f) ? std::optional<Color>(c) : std::nullopt; mark_needs_paint(); }
    void set_custom_border_color(Color c) { m_custom_border = (c.r >= 0.0f) ? std::optional<Color>(c) : std::nullopt; mark_needs_paint(); }
    void set_custom_focused_border_color(Color c) { m_custom_focused_border = (c.r >= 0.0f) ? std::optional<Color>(c) : std::nullopt; mark_needs_paint(); }
    void set_custom_text_color(Color c) { m_custom_text = (c.r >= 0.0f) ? std::optional<Color>(c) : std::nullopt; mark_needs_paint(); }
    void set_custom_placeholder_color(Color c) { m_custom_placeholder = (c.r >= 0.0f) ? std::optional<Color>(c) : std::nullopt; mark_needs_paint(); }
    void set_custom_height(float h) { m_custom_height = (h > 0.0f) ? std::optional<float>(h) : std::nullopt; mark_needs_layout(); }
    void set_custom_corner_radius(float r) { m_custom_radius = (r > 0.0f) ? std::optional<float>(r) : std::nullopt; mark_needs_paint(); }
    void set_custom_padding(EdgeInsets pad) { m_custom_padding = (pad.left >= 0.0f) ? std::optional<EdgeInsets>(pad) : std::nullopt; mark_needs_layout(); }
    void set_custom_font_size(float fs) { m_custom_font_size = (fs > 0.0f) ? std::optional<float>(fs) : std::nullopt; mark_needs_layout(); }
    void set_show_reveal_button(bool show) { m_data.show_reveal_button = show; mark_needs_paint(); }
    void set_on_change(Fn<void(const std::string&)> cb) { m_data.on_change = std::move(cb); }
    void set_preferred_width(float w) { m_preferred_width = std::max(40.0f, w); mark_needs_layout(); }
    void set_ghost_suffix(std::string suffix) { if (m_ghost_suffix != suffix) { m_ghost_suffix = std::move(suffix); mark_needs_paint(); } }
    void set_ghost_badge(std::string badge) { if (m_ghost_badge != badge) { m_ghost_badge = std::move(badge); mark_needs_paint(); } }
    [[nodiscard]] const std::string& ghost_suffix() const noexcept { return m_ghost_suffix; }

    void set_ghost_suggestions(std::vector<std::string> suggestions) {
        m_ghost_suggestions = std::move(suggestions);
        if (!m_ghost_suggestions.empty() && m_ghost_badge.empty()) {
            m_ghost_badge = FrameworkStrings::current().ghost_tab_badge;
        }
        m_ghost_dismissed = false;
        recompute_ghost();
    }
    void set_ghost_predictor(Fn<std::string(const std::string&)> predictor) {
        m_ghost_predictor = std::move(predictor);
        if (m_ghost_predictor && m_ghost_badge.empty()) {
            m_ghost_badge = FrameworkStrings::current().ghost_tab_badge;
        }
        m_ghost_dismissed = false;
        recompute_ghost();
    }
    void set_on_ghost_accepted(Fn<void(const std::string&)> cb) { m_on_ghost_accepted = std::move(cb); }

    bool accept_next_word() {
        if (m_ghost_suffix.empty()) return false;
        size_t pos = 0;
        const size_t n = m_ghost_suffix.size();
        while (pos < n && m_ghost_suffix[pos] == ' ') ++pos;
        while (pos < n && m_ghost_suffix[pos] != ' ') ++pos;
        if (pos < n && m_ghost_suffix[pos] == ' ') ++pos;
        std::string next_text = m_data.text + m_ghost_suffix.substr(0, pos);
        set_text(next_text);
        set_cursor_index(next_text.size());
        m_ghost_dismissed = false;
        recompute_ghost();
        if (m_data.on_change) m_data.on_change(next_text);
        if (m_on_ghost_accepted) m_on_ghost_accepted(next_text);
        return true;
    }

    bool accept_ghost() {
        if (m_ghost_suffix.empty()) return false;
        std::string next_text = m_data.text + m_ghost_suffix;
        set_text(next_text);
        set_cursor_index(next_text.size());
        m_ghost_dismissed = false;
        recompute_ghost();
        if (m_data.on_change) m_data.on_change(next_text);
        if (m_on_ghost_accepted) m_on_ghost_accepted(next_text);
        return true;
    }

    void dismiss_ghost() {
        if (!m_ghost_suffix.empty()) {
            m_ghost_dismissed = true;
            set_ghost_suffix("");
        }
    }

    void recompute_ghost() {
        if (m_ghost_suggestions.empty() && !m_ghost_predictor) return;
        auto starts_with_icase = [](const std::string& full, const std::string& prefix) -> bool {
            if (prefix.empty() || full.size() <= prefix.size()) return false;
            for (size_t i = 0; i < prefix.size(); ++i) {
                unsigned char a = static_cast<unsigned char>(full[i]);
                unsigned char b = static_cast<unsigned char>(prefix[i]);
                if (a >= 'A' && a <= 'Z') a = static_cast<unsigned char>(a - 'A' + 'a');
                if (b >= 'A' && b <= 'Z') b = static_cast<unsigned char>(b - 'A' + 'a');
                if (a != b) return false;
            }
            return true;
        };
        std::string next_ghost;
        if (!m_ghost_dismissed && !m_data.text.empty()) {
            if (m_ghost_predictor) {
                std::string pred = m_ghost_predictor(m_data.text);
                if (starts_with_icase(pred, m_data.text)) {
                    next_ghost = pred.substr(m_data.text.size());
                } else if (!pred.empty() && pred != m_data.text) {
                    next_ghost = std::move(pred);
                }
            }
            if (next_ghost.empty()) {
                for (const auto& s : m_ghost_suggestions) {
                    if (starts_with_icase(s, m_data.text)) {
                        next_ghost = s.substr(m_data.text.size());
                        break;
                    }
                }
            }
        }
        set_ghost_suffix(std::move(next_ghost));
    }
    void set_status_dot(bool show, Color color = Color{0.10f, 0.72f, 0.45f, 1.0f}) {
        m_show_status_dot = show;
        m_status_dot_color = color;
        mark_needs_paint();
    }
    void set_key_intercept(Fn<KeyEventResult(const KeyEvent&)> cb) { m_key_intercept = std::move(cb); }
    void set_touch_tap_exclude_predicate(Fn<bool(const PointerEvent&)> fn) {
        m_touch_tap_exclude_predicate = std::move(fn);
    }
    void set_borderless_inline(bool v) { if (m_borderless_inline != v) { m_borderless_inline = v; mark_needs_paint(); } }
    void set_smooth_caret(bool enabled) noexcept {
        if (m_smooth_caret != enabled) {
            m_smooth_caret = enabled;
            if (!enabled) m_spring_caret.reset();
            mark_needs_paint();
        }
    }
    void set_inset_shadow(bool enabled) noexcept {
        if (m_inset_shadow != enabled) {
            m_inset_shadow = enabled;
            mark_needs_paint();
        }
    }
    void jump_caret_to(size_t index) noexcept {
        m_cursor_index = std::min(index, m_data.text.size());
        m_selection_anchor = m_cursor_index;
        m_state.is_focused = true;
        m_blink_visible = true;
        m_spring_caret.notify_activity();
        ensure_cursor_visible();
        mark_needs_paint();
    }

private:
    bool m_borderless_inline{false};
    bool m_smooth_caret{true};
    bool m_inset_shadow{false};
    SpringCaretSolver m_spring_caret;
    float m_preferred_width{120.0f};
    std::string m_ghost_suffix;
    std::string m_ghost_badge;
    std::vector<std::string> m_ghost_suggestions;
    Fn<std::string(const std::string&)> m_ghost_predictor;
    Fn<void(const std::string&)> m_on_ghost_accepted;
    bool m_ghost_dismissed{false};
    bool m_ghost_touch_swiping{false};
    bool m_ghost_touch_accepted{false};
    float m_ghost_touch_start_x{0.0f};
    float m_ghost_touch_start_y{0.0f};
    bool m_show_status_dot{false};
    Color m_status_dot_color{0.10f, 0.72f, 0.45f, 1.0f};
    LongPressGestureRecognizer m_touch_long_press;
    TapGestureRecognizer m_touch_tap{nullptr};
    HorizontalDragGestureRecognizer m_text_scroll_drag{nullptr};
    bool m_arena_tap_active{false};
    size_t m_lp_anchor_start{0};
    size_t m_lp_anchor_end{0};
    bool m_lp_dragging{false};
    bool m_lp_moved{false};
    TextInputConfiguration m_input_config{};
    Fn<bool(const PointerEvent&)> m_touch_tap_exclude_predicate;
    Fn<KeyEventResult(const KeyEvent&)> m_key_intercept;
};

} // namespace ktui

#include "textbox_paint.hpp"
#include "textbox_behavior.hpp"
#include "textbox_widget.hpp"
