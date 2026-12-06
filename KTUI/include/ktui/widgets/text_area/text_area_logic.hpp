#pragma once

#include "text_area_data.hpp"
#include "text_area_style.hpp"
#include <ktui/core/strings.hpp>
#include "../common/text_context_menu.hpp"
#include "../common/text_edit_core.hpp"
#include "../common/touch_selection_handles.hpp"
#include "../scroll/scrollable_controller.hpp"
#include "../widget.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/event/text_input_client.hpp>
#include <ktui/pal/clipboard.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/popup_handle.hpp>
#include <ktui/tree/render_box.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

namespace ktui {

class RenderTextArea : public RenderBox, public ITextInputClient, public StyleHost {
public:
    [[nodiscard]] ITextInputClient* as_text_input_client() noexcept override { return this; }

    // StyleHost 接口实现
    void request_paint() override { mark_needs_paint(); }
    void request_layout() override { mark_needs_layout(); }

    void set_style(std::unique_ptr<ITextAreaStyle> style) {
        m_style = style ? std::move(style) : StyleRegistry::create<ITextAreaStyle, FluentTextAreaStyle>();
        if (m_style) {
            m_style->on_set_smooth_caret(m_smooth_caret);
        }
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] ITextAreaStyle* style() const noexcept { return m_style.get(); }

    InputMessageResult handle_input_message(const InputMessage& msg) override;
    RenderTextArea() noexcept
        : m_style(StyleRegistry::create<ITextAreaStyle, FluentTextAreaStyle>()) {
        is_focusable = true;
        cursor_shape = CursorShape::IBeam;
        setup_behavior();
    }

    ~RenderTextArea() override {
        invalidate_alive_token();
        m_context_popup.close();
        m_touch_handles.hide();
    }

    void on_unmounted() override {
        m_context_popup.close();
        m_touch_handles.hide();
        RenderBox::on_unmounted();
    }

    void set_properties(const std::string& text,
                        const std::string& placeholder,
                        const std::string& header,
                        float width,
                        float height,
                        bool disabled,
                        Fn<void(const std::string&)> on_change);

    void set_text(const std::string& v) { set_text_value(v); }
    void set_text_value(const std::string& v);

    [[nodiscard]] const std::string& text() const noexcept { return m_text; }

    [[nodiscard]] bool is_focus_disabled() const noexcept override { return m_disabled; }

    void describe_semantics(SemanticInfo& out) const override {
        out.role = A11yRole::MultilineTextField;
        out.name = m_placeholder;
        out.value = m_text;
        out.state |= A11yState_Multiline;
        if (m_disabled) out.state |= A11yState_Disabled;
        out.selection_start = sel_start();
        out.selection_end = sel_end();
    }

    bool perform_a11y_action(const A11yAction& action) override {
        if (m_disabled) return false;
        if (action.kind == A11yActionKind::SetValue) {
            set_text_value(action.text_value);
            if (m_on_change) m_on_change(m_text);
            return true;
        }
        return false;
    }
    [[nodiscard]] size_t line_count() const noexcept { return std::max<size_t>(1, m_lines.size()); }
    [[nodiscard]] size_t caret() const noexcept { return m_caret; }

    // ==================== 选区与撤销/重做公共接口 ====================
    [[nodiscard]] bool has_selection() const noexcept { return m_sel_anchor != m_caret; }
    [[nodiscard]] size_t sel_start() const noexcept { return std::min(m_sel_anchor, m_caret); }
    [[nodiscard]] size_t sel_end() const noexcept { return std::max(m_sel_anchor, m_caret); }
    [[nodiscard]] std::string selected_text() const {
        if (!has_selection()) return {};
        size_t s = sel_start();
        size_t e = std::min(sel_end(), m_text.size());
        return (s < e) ? m_text.substr(s, e - s) : std::string{};
    }

    void set_selection(size_t anchor, size_t caret_pos) {
        m_sel_anchor = SingleLineTextEditCore::clamp_utf8(m_text, anchor);
        m_caret = SingleLineTextEditCore::clamp_utf8(m_text, caret_pos);
        reset_blink();
        mark_needs_paint();
    }

    void select_all() {
        m_sel_anchor = 0;
        m_caret = m_text.size();
        reset_blink();
        mark_needs_paint();
    }

    void clear_selection() noexcept { m_sel_anchor = m_caret; }

    [[nodiscard]] bool can_undo() const noexcept { return !m_undo_stack.empty(); }
    [[nodiscard]] bool can_redo() const noexcept { return !m_redo_stack.empty(); }

    void undo();

    void redo();

    void delete_selection() {
        if (!has_selection() || m_disabled) return;
        push_undo_snapshot();
        delete_selection_raw();
        notify_edited();
    }

    // ==================== ITextInputClient ====================
    [[nodiscard]] bool accepts_text_input() const noexcept override { return !m_disabled; }

    [[nodiscard]] TextInputConfiguration get_text_input_configuration() const noexcept override {
        TextInputConfiguration cfg;
        cfg.input_type = TextInputType::Multiline;
        cfg.input_action = TextInputAction::Newline;
        return cfg;
    }

    [[nodiscard]] TextEditingValue current_editing_value() const override;

    void update_editing_value(const TextEditingValue& value) override;

    void on_text_input_action(TextInputAction action) override;

    [[nodiscard]] Rect get_ime_cursor_rect() const override {
        Vec2 g = global_offset();
        Rect b = box_rect();
        PointF cp = caret_local_pos();
        return Rect::from_xywh(g.x + cp.x, g.y + std::clamp(cp.y, b.min_y + 4.0f, b.max_y - 20.0f), 2.0f, 18.0f);
    }

    void on_ime_preedit(const std::string& text, size_t cursor_byte_pos) override;

    void on_ime_commit(const std::string& utf8_text) override;

    bool tick_cursor_blink() override;

    [[nodiscard]] uint32_t time_until_next_blink_ms() const noexcept override {
        if (!m_focused || m_disabled) return 1000;
        if (m_smooth_caret) return 16u;
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - m_blink_time).count();
        return (ms >= 530) ? 16 : static_cast<uint32_t>(530 - ms);
    }

    void perform_layout() override {
        const Theme& theme = ThemeContext::current();
        if (m_style) {
            TextAreaData d{m_text, m_placeholder, m_header, m_width, m_height, m_disabled};
            set_size(m_style->measure(d, m_constraints, theme));
        } else {
            float header_h = m_header.empty() ? 0.0f : 22.0f;
            float w = (m_width > 0.0f) ? m_width : (std::isfinite(m_constraints.max_width) ? m_constraints.max_width : 360.0f);
            float h = (m_height > 0.0f) ? m_height : 120.0f;
            set_size(m_constraints.constrain(Vec2{w, header_h + h}));
        }
        rebuild_lines();
    }

    void paint(PaintContext& ctx) override;

private:
    static constexpr float kFontSize = 13.5f;
    static constexpr float kLineH = 20.0f;

    using VisualLine = TextAreaVisualLine;

    struct UndoSnapshot {
        std::string text;
        size_t caret{0};
        size_t anchor{0};
    };

    Rect box_rect() const noexcept {
        float top = m_header.empty() ? 0.0f : 22.0f;
        return Rect::from_xywh(0.0f, top, size().x, std::max(48.0f, size().y - top));
    }

    void reset_blink() noexcept {
        m_caret_visible = true;
        m_blink_time = std::chrono::steady_clock::now();
    }

    void push_undo_snapshot() {
        m_undo_stack.push_back(UndoSnapshot{m_text, m_caret, m_sel_anchor});
        m_redo_stack.clear();
        if (m_undo_stack.size() > 100) {
            m_undo_stack.erase(m_undo_stack.begin());
        }
    }

    void delete_selection_raw() {
        if (!has_selection()) return;
        size_t s = sel_start();
        size_t e = std::min(sel_end(), m_text.size());
        if (s < e) m_text.erase(s, e - s);
        m_caret = s;
        m_sel_anchor = s;
    }

    static std::string normalize_newlines(const std::string& raw);

    static bool is_word_char(unsigned char c) noexcept {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c >= 0x80;
    }

    std::string composed_text() const {
        if (m_ime_preedit.empty()) return m_text;
        std::string out = m_text;
        size_t pos = std::min(m_caret, out.size());
        out.insert(pos, m_ime_preedit);
        return out;
    }

    void rebuild_lines();

    size_t caret_line_index() const noexcept;

    PointF caret_local_pos() const;

    void ensure_caret_visible() {
        Rect b = box_rect();
        size_t li = caret_line_index();
        float top = static_cast<float>(li) * kLineH;
        float bot = top + kLineH + 12.0f;
        float cur = m_scroll.offset();
        if (top < cur) m_scroll.scroll_to(top);
        else if (bot > cur + b.height()) m_scroll.scroll_to(bot - b.height());
    }

    size_t byte_index_at_point(Vec2 local) const;

    void select_word_at(size_t idx);

    void select_line_at(size_t idx);

    void notify_edited() {
        rebuild_lines();
        ensure_caret_visible();
        reset_blink();
        if (m_show_touch_handles) sync_touch_handles();
        mark_needs_paint();
        if (m_on_change) m_on_change(m_text);
    }

    void insert_text(const std::string& incoming);

    [[nodiscard]] size_t line_index_for_byte(size_t byte_idx, bool prefer_prev_on_wrap) const noexcept;

    struct ByteLocalSpan {
        float x{0.0f};
        float top_y{0.0f};
        float bot_y{0.0f};
    };

    [[nodiscard]] ByteLocalSpan local_span_for_byte(size_t byte_idx, bool prefer_prev_on_wrap) const;

    [[nodiscard]] TouchSelectionHandlesState query_touch_handles_state() const;

    void sync_touch_handles();

    void move_vertical(int delta, bool keep_selection);

    void open_context_menu(Vec2 client_pos, bool is_touch = false);

    void setup_behavior();

    std::string m_text;
    std::string m_placeholder{FrameworkStrings::current().multiline_placeholder};
    std::string m_header;
    std::string m_ime_preedit;
    size_t m_ime_preedit_cursor{0};
    float m_width{0.0f};
    float m_height{120.0f};
    bool m_disabled{false};
    bool m_hovered{false};
    bool m_focused{false};
    bool m_dragging{false};
    bool m_drag_threshold_passed{false};
    PointF m_drag_start_local{0.0f, 0.0f};
    bool m_pending_touch_collapse{false};
    size_t m_pending_touch_collapse_idx{0};
    bool m_show_touch_handles{false};
    size_t m_handle_fixed_index{0};
    TouchSelectionHandleController m_touch_handles;
    PopupHandle m_context_popup;
    bool m_caret_visible{true};
    size_t m_caret{0};
    size_t m_sel_anchor{0};
    int m_click_count{0};
    PointF m_last_click_pos{0.0f, 0.0f};
    std::chrono::steady_clock::time_point m_blink_time{std::chrono::steady_clock::now()};
    std::chrono::steady_clock::time_point m_last_click_time{};
    std::vector<VisualLine> m_lines;
    std::vector<UndoSnapshot> m_undo_stack;
    std::vector<UndoSnapshot> m_redo_stack;
    ScrollableController m_scroll;
    bool m_smooth_caret{true};
    LongPressGestureRecognizer m_touch_long_press;
    TapGestureRecognizer m_touch_tap{nullptr};
    bool m_arena_tap_active{false};
    size_t m_lp_anchor_start{0};
    size_t m_lp_anchor_end{0};
    bool m_lp_dragging{false};
    bool m_lp_moved{false};
    Fn<void(const std::string&)> m_on_change;
    std::unique_ptr<ITextAreaStyle> m_style;

public:
    void set_smooth_caret(bool enabled) noexcept {
        if (m_smooth_caret != enabled) {
            m_smooth_caret = enabled;
            if (m_style) m_style->on_set_smooth_caret(enabled);
            mark_needs_paint();
        }
    }
    void set_disabled(bool disabled) noexcept {
        if (m_disabled != disabled) {
            m_disabled = disabled;
            if (disabled) {
                m_focused = false;
                m_touch_handles.hide();
            }
            mark_needs_paint();
        }
    }
    void wrap_on_change(Fn<void(const std::string&)> extra) {
        auto prev = std::move(m_on_change);
        m_on_change = [prev = std::move(prev), extra = std::move(extra)](const std::string& v) {
            if (extra) extra(v);
            if (prev) prev(v);
        };
    }
};

} // namespace ktui

namespace ktui {

struct TextAreaProps {
    std::string text{std::string{}};
    std::string placeholder{FrameworkStrings::current().multiline_placeholder};
    std::string header;
    float width{0.0f};
    float height{120.0f};
    bool disabled{false};
    bool smooth_caret{true};
    Fn<void(const std::string&)> on_change{nullptr};
    std::function<std::unique_ptr<ITextAreaStyle>()> style_factory;
    uintptr_t style_tag{0};
};

// SwiftUI / Flutter 风格流式链式 WinUI 3 TextArea
class TextArea : public FluentMixin<TextArea, RenderTextArea> {
public:
    TextArea() = default;
    explicit TextArea(std::string text) { m_props.text = std::move(text); }

    KTUI_FLUENT_PROP(TextArea, m_props.text, text, std::string) ///< 显示或编辑的文本内容
    KTUI_FLUENT_PROP(TextArea, m_props.placeholder, placeholder, std::string) ///< 输入为空时显示的占位提示文本
    KTUI_FLUENT_PROP(TextArea, m_props.header, header, std::string) ///< 控件上方的标题文案或头部自定义控件
    KTUI_FLUENT_PROP_NOEXCEPT(TextArea, m_props.width, width, float) ///< 显式宽度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(TextArea, m_props.height, height, float) ///< 显式高度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(TextArea, m_props.disabled, disabled, bool) ///< 是否禁用控件（禁用后不响应输入并降低对比度）
    KTUI_FLUENT_PROP_NOEXCEPT(TextArea, m_props.smooth_caret, smooth_caret, bool) ///< 是否启用二阶弹簧平滑移动输入光标
    KTUI_FLUENT_PROP(TextArea, m_props.on_change, on_change, Fn<void(const std::string&)>) ///< 值或选中状态发生变化时触发的回调

    TextArea& size(float w, float h) & noexcept { m_props.width = w; m_props.height = h; return *this; } ///< 同时设置控件宽高或预设尺寸规格
    TextArea&& size(float w, float h) && noexcept { m_props.width = w; m_props.height = h; return std::move(*this); }

    // 方式 1: 按样式类型直接替换 (例如 TextArea().style<CustomTextAreaStyle>())
    template<typename StyleT>
        requires std::derived_from<StyleT, ITextAreaStyle>
    TextArea& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<ITextAreaStyle> {
            return std::make_unique<StyleT>();
        };
        m_props.style_tag = style_type_tag<StyleT>();
        return *this;
    }

    template<typename StyleT>
        requires std::derived_from<StyleT, ITextAreaStyle>
    TextArea&& style() && {
        return std::move(style<StyleT>());
    }

    // 方式 2: 传入带参数的自定义样式原型对象
    template<typename StyleT>
        requires std::derived_from<std::decay_t<StyleT>, ITextAreaStyle>
    TextArea& style(StyleT&& proto) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        auto shared_proto = std::make_shared<std::decay_t<StyleT>>(std::forward<StyleT>(proto));
        m_props.style_factory = [shared_proto]() -> std::unique_ptr<ITextAreaStyle> {
            return shared_proto->clone();
        };
        m_props.style_tag = next_instance_style_tag();
        return *this;
    }

    template<typename StyleT>
        requires std::derived_from<std::decay_t<StyleT>, ITextAreaStyle>
    TextArea&& style(StyleT&& proto) && {
        return std::move(style(std::forward<StyleT>(proto)));
    }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    template<typename T>
    static uintptr_t style_type_tag() noexcept {
        static const char s_anchor = 0;
        return reinterpret_cast<uintptr_t>(&s_anchor);
    }

    static uintptr_t next_instance_style_tag() noexcept {
        static std::atomic<uintptr_t> s_counter{1};
        return (s_counter.fetch_add(1, std::memory_order_relaxed) << 1) | 1u;
    }

    TextAreaProps m_props;
};

inline void ktui_bind_two_way(const std::shared_ptr<RenderTextArea>& node, Property<std::string>& prop, BindingGroup& bg) {
    auto guard = std::make_shared<bool>(false);
    node->set_text_value(prop.get());
    std::weak_ptr<RenderTextArea> weak = node;
    bg.subscribe(prop, [weak, guard](const std::string& v) {
        if (!*guard) {
            if (auto n = weak.lock()) n->set_text_value(v);
        }
    });
    Property<std::string>* p = &prop;
    auto alive = prop.alive_token();
    node->wrap_on_change([p, guard, alive](const std::string& v) {
        *guard = true;
        if (auto ag = alive.lock(); ag && *ag) { p->set(v); }
        *guard = false;
    });
}

class TextAreaWidget : public Widget {
public:
    explicit TextAreaWidget(const TextAreaProps& desc) : m_desc(desc) {}
    explicit TextAreaWidget(TextAreaProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~TextAreaWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderTextArea>();
        apply_style_to_node(node);
        apply(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto n = std::static_pointer_cast<RenderTextArea>(node)) {
            apply_style_to_node(n);
            apply(n);
        }
        apply_bindings(node);
    }

private:
    void apply_style_to_node(const std::shared_ptr<RenderTextArea>& node) {
        if (m_desc.style_factory && m_desc.style_tag != m_applied_style_tag) {
            node->set_style(m_desc.style_factory());
            m_applied_style_tag = m_desc.style_tag;
        }
    }

    void apply(const std::shared_ptr<RenderTextArea>& node) {
        node->set_properties(
            m_desc.text, m_desc.placeholder, m_desc.header,
            m_desc.width, m_desc.height, m_desc.disabled, m_desc.on_change);
        node->set_smooth_caret(m_desc.smooth_caret);
    }

    TextAreaProps m_desc;
    uintptr_t m_applied_style_tag{0};
};

inline TextArea::operator WidgetPtr() const& {
    return finalize_widget(make_widget<TextAreaWidget>(m_props));
}
inline TextArea::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<TextAreaWidget>(std::move(m_props)));
}

} // namespace ktui
