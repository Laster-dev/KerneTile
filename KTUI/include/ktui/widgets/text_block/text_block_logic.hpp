#pragma once

#include "text_block_data.hpp"
#include "text_block_style.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/event/gesture_recognizer.hpp>
#include <ktui/pal/clipboard.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/popup_handle.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace ktui {

// WinUI 3 标准不可编辑显示与可选中复制文本块渲染盒 (RenderTextBlock)
// 职责：支持字体/字号/字重/斜体/下划线/删除线/颜色/语义角色/对齐/折行与省略号，
//       并在开启 IsTextSelectionEnabled 时支持鼠标/触控选中高亮、双击选词、三击选行、Ctrl+C/Ctrl+A 与右键复制菜单。
class RenderTextBlock : public RenderBox {
public:
    RenderTextBlock() noexcept {
        setup_behavior();
    }

    ~RenderTextBlock() override {
        invalidate_alive_token();
        m_context_popup.close();
    }

    void on_unmounted() override {
        m_context_popup.close();
        RenderBox::on_unmounted();
    }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    // ==================== 排版与样式属性 ====================
    void set_text(std::string text);
    [[nodiscard]] const std::string& text() const noexcept { return m_text; }

    void set_font_size(float size) {
        if (std::abs(m_font_size - size) > 0.001f) {
            m_font_size = std::max(1.0f, size);
            m_lines_dirty = true;
            mark_needs_layout();
        }
    }
    [[nodiscard]] float font_size() const noexcept { return m_font_size; }

    void set_color(Color c) {
        if (m_color != c) {
            m_color = c;
            mark_needs_paint();
        }
    }
    [[nodiscard]] Color color() const noexcept { return m_color; }

    void set_selection_highlight_color(Color c) {
        if (m_selection_highlight_color != c) {
            m_selection_highlight_color = c;
            mark_needs_paint();
        }
    }
    [[nodiscard]] Color selection_highlight_color() const noexcept { return m_selection_highlight_color; }

    void set_role(TextRole role) {
        if (m_role != role) {
            m_role = role;
            mark_needs_paint();
        }
    }
    [[nodiscard]] TextRole role() const noexcept { return m_role; }

    void set_font_weight(FontWeight weight) {
        if (m_font_weight != weight) {
            m_font_weight = weight;
            m_lines_dirty = true;
            mark_needs_layout();
        }
    }
    [[nodiscard]] FontWeight font_weight() const noexcept { return m_font_weight; }

    void set_bold(bool bold) {
        if (m_bold != bold) {
            m_bold = bold;
            m_lines_dirty = true;
            mark_needs_layout();
        }
    }
    [[nodiscard]] bool bold() const noexcept { return m_bold; }

    void set_italic(bool italic) {
        if (m_italic != italic) {
            m_italic = italic;
            m_lines_dirty = true;
            mark_needs_layout();
        }
    }
    [[nodiscard]] bool italic() const noexcept { return m_italic; }

    void set_underline(bool underline) {
        if (m_underline != underline) {
            m_underline = underline;
            mark_needs_paint();
        }
    }
    [[nodiscard]] bool underline() const noexcept { return m_underline; }

    void set_strikethrough(bool strikethrough) {
        if (m_strikethrough != strikethrough) {
            m_strikethrough = strikethrough;
            mark_needs_paint();
        }
    }
    [[nodiscard]] bool strikethrough() const noexcept { return m_strikethrough; }

    void set_font_family(std::string family) {
        if (m_font_family != family) {
            m_font_family = std::move(family);
            m_lines_dirty = true;
            mark_needs_layout();
        }
    }
    [[nodiscard]] const std::string& font_family() const noexcept { return m_font_family; }

    void set_tabular_nums(bool enabled) {
        if (m_tabular_nums != enabled) {
            m_tabular_nums = enabled;
            m_lines_dirty = true;
            mark_needs_layout();
        }
    }
    [[nodiscard]] bool tabular_nums() const noexcept { return m_tabular_nums; }

    void set_overflow(TextOverflow ov) {
        if (m_overflow != ov) {
            m_overflow = ov;
            m_lines_dirty = true;
            mark_needs_layout();
        }
    }
    [[nodiscard]] TextOverflow overflow() const noexcept { return m_overflow; }

    void set_max_lines(uint32_t max_lines) {
        if (m_max_lines != max_lines) {
            m_max_lines = max_lines;
            m_lines_dirty = true;
            mark_needs_layout();
        }
    }
    [[nodiscard]] uint32_t max_lines() const noexcept { return m_max_lines; }

    void set_line_height(float lh) {
        if (std::abs(m_line_height - lh) > 0.001f) {
            m_line_height = std::max(0.0f, lh);
            m_lines_dirty = true;
            mark_needs_layout();
        }
    }
    [[nodiscard]] float line_height() const noexcept { return m_line_height; }

    void set_text_alignment(TextAlignment align) {
        if (m_text_alignment != align) {
            m_text_alignment = align;
            mark_needs_paint();
        }
    }
    [[nodiscard]] TextAlignment text_alignment() const noexcept { return m_text_alignment; }

    void set_padding(EdgeInsets pad) {
        if (!(m_padding == pad)) {
            m_padding = pad;
            m_lines_dirty = true;
            mark_needs_layout();
        }
    }
    [[nodiscard]] EdgeInsets padding() const noexcept { return m_padding; }

    void set_is_text_selection_enabled(bool enabled);
    void set_selectable(bool enabled) { set_is_text_selection_enabled(enabled); }
    [[nodiscard]] bool is_text_selection_enabled() const noexcept { return m_selection_enabled; }

    void set_on_selection_changed(Fn<void(const std::string&)> cb) {
        m_on_selection_changed = std::move(cb);
    }

    // ==================== 选区读写接口 ====================
    [[nodiscard]] bool has_selection() const noexcept { return m_sel_anchor != m_caret; }
    [[nodiscard]] size_t sel_start() const noexcept { return std::min(m_sel_anchor, m_caret); }
    [[nodiscard]] size_t sel_end() const noexcept { return std::max(m_sel_anchor, m_caret); }
    [[nodiscard]] std::string selected_text() const {
        if (!has_selection()) return {};
        const size_t s = sel_start();
        const size_t e = std::min(sel_end(), m_text.size());
        return (s < e) ? m_text.substr(s, e - s) : std::string{};
    }

    void set_selection(size_t anchor, size_t caret_pos);
    void select_all();
    void clear_selection();
    bool copy_selection() const;

    void describe_semantics(SemanticInfo& out) const override {
        if (!m_text.empty()) {
            out.role = A11yRole::StaticText;
            out.name = m_text;
            if (m_selection_enabled && has_selection()) {
                out.selection_start = sel_start();
                out.selection_end = sel_end();
            }
        }
    }

    void perform_layout() override;
    void paint(PaintContext& ctx) override;

private:
    struct VisualLine {
        size_t start{0};
        size_t end{0};
        std::string text;
        float width{0.0f};
        bool elided{false};
    };

    void setup_behavior();
    float rebuild_lines(float avail_w);
    [[nodiscard]] FontWeight effective_weight() const noexcept {
        return m_bold ? FontWeight::Bold : m_font_weight;
    }
    [[nodiscard]] float line_start_x(float line_width) const noexcept;
    [[nodiscard]] size_t byte_index_at_point(PointF local) const;
    [[nodiscard]] size_t line_index_for_byte(size_t byte_idx, bool prefer_prev = false) const noexcept;
    void select_word_at(size_t idx);
    void select_line_at(size_t idx);
    void move_caret_vertical(int delta, bool keep_selection);
    void open_context_menu(Vec2 client_pos);
    void notify_selection_changed();

    std::string m_text;
    PopupHandle m_context_popup;
    float m_font_size{13.5f};
    Color m_color{0.0f, 0.0f, 0.0f, -1.0f};
    Color m_selection_highlight_color{0.0f, 0.0f, 0.0f, -1.0f};
    TextRole m_role{TextRole::Primary};
    FontWeight m_font_weight{FontWeight::Regular};
    bool m_bold{false};
    bool m_italic{false};
    bool m_underline{false};
    bool m_strikethrough{false};
    std::string m_font_family;
    bool m_tabular_nums{false};
    TextOverflow m_overflow{TextOverflow::Wrap};
    uint32_t m_max_lines{0};
    float m_line_height{0.0f};
    TextAlignment m_text_alignment{TextAlignment::Left};
    EdgeInsets m_padding{EdgeInsets::zero()};
    bool m_selection_enabled{false};
    Fn<void(const std::string&)> m_on_selection_changed{nullptr};

    float m_resolved_line_height{20.0f};
    std::vector<VisualLine> m_lines;
    bool m_lines_dirty{true};

    size_t m_caret{0};
    size_t m_sel_anchor{0};
    bool m_dragging{false};
    int m_click_count{0};
    PointF m_last_click_pos{0.0f, 0.0f};
    std::chrono::steady_clock::time_point m_last_click_time{};
    std::string m_last_notified_selection;

    LongPressGestureRecognizer m_touch_long_press;
};

struct TextBlockProps {
    std::string text{""};
    float font_size{13.5f};
    Color color{Color{0.0f, 0.0f, 0.0f, -1.0f}};
    Color selection_highlight_color{Color{0.0f, 0.0f, 0.0f, -1.0f}};
    TextRole role{TextRole::Primary};
    FontWeight font_weight{FontWeight::Regular};
    bool bold{false};
    bool italic{false};
    bool underline{false};
    bool strikethrough{false};
    std::string font_family{""};
    bool tabular_nums{false};
    TextOverflow overflow{TextOverflow::Wrap};
    uint32_t max_lines{0};
    float line_height{0.0f};
    TextAlignment text_alignment{TextAlignment::Left};
    EdgeInsets padding{EdgeInsets::zero()};
    bool is_text_selection_enabled{false};
    Fn<void(const std::string&)> on_selection_changed{nullptr};
};

// SwiftUI / Flutter 风格流式链式 WinUI 3 TextBlock
// 支持基础文本显示与可选中复制 (IsTextSelectionEnabled)
class TextBlock : public FluentMixin<TextBlock, RenderTextBlock> {
public:
    TextBlock() = default;
    explicit TextBlock(std::string text) { m_props.text = std::move(text); }

    KTUI_FLUENT_PROP(TextBlock, m_props.text, text, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(TextBlock, m_props.font_size, font_size, float)
    KTUI_FLUENT_PROP_NOEXCEPT(TextBlock, m_props.color, color, Color)
    KTUI_FLUENT_PROP_NOEXCEPT(TextBlock, m_props.selection_highlight_color, selection_highlight_color, Color)
    KTUI_FLUENT_PROP_NOEXCEPT(TextBlock, m_props.role, role, TextRole)
    KTUI_FLUENT_PROP_NOEXCEPT(TextBlock, m_props.font_weight, font_weight, FontWeight)
    KTUI_FLUENT_PROP_NOEXCEPT(TextBlock, m_props.bold, bold, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(TextBlock, m_props.italic, italic, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(TextBlock, m_props.underline, underline, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(TextBlock, m_props.strikethrough, strikethrough, bool)
    KTUI_FLUENT_PROP(TextBlock, m_props.font_family, font_family, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(TextBlock, m_props.tabular_nums, tabular_nums, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(TextBlock, m_props.overflow, overflow, TextOverflow)
    KTUI_FLUENT_PROP_NOEXCEPT(TextBlock, m_props.max_lines, max_lines, uint32_t)
    KTUI_FLUENT_PROP_NOEXCEPT(TextBlock, m_props.line_height, line_height, float)
    KTUI_FLUENT_PROP_NOEXCEPT(TextBlock, m_props.text_alignment, text_alignment, TextAlignment)
    KTUI_FLUENT_PROP_NOEXCEPT(TextBlock, m_props.is_text_selection_enabled, is_text_selection_enabled, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(TextBlock, m_props.is_text_selection_enabled, selectable, bool)
    KTUI_FLUENT_PROP(TextBlock, m_props.on_selection_changed, on_selection_changed, Fn<void(const std::string&)>)

    TextBlock& padding(EdgeInsets pad) & noexcept { m_props.padding = pad; return *this; }
    TextBlock&& padding(EdgeInsets pad) && noexcept { m_props.padding = pad; return std::move(*this); }
    TextBlock& padding(float all) & noexcept { m_props.padding = EdgeInsets(all); return *this; }
    TextBlock&& padding(float all) && noexcept { m_props.padding = EdgeInsets(all); return std::move(*this); }
    TextBlock& padding(float v, float h) & noexcept { m_props.padding = EdgeInsets(v, h); return *this; }
    TextBlock&& padding(float v, float h) && noexcept { m_props.padding = EdgeInsets(v, h); return std::move(*this); }
    TextBlock& padding(float t, float r, float b, float l) & noexcept { m_props.padding = EdgeInsets(t, r, b, l); return *this; }
    TextBlock&& padding(float t, float r, float b, float l) && noexcept { m_props.padding = EdgeInsets(t, r, b, l); return std::move(*this); }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    TextBlockProps m_props;
};

class TextBlockWidget : public Widget {
public:
    explicit TextBlockWidget(const TextBlockProps& desc) : m_desc(desc) {}
    explicit TextBlockWidget(TextBlockProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~TextBlockWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderTextBlock>();
        apply_props(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto tb = std::static_pointer_cast<RenderTextBlock>(node)) {
            apply_props(tb);
        }
        apply_bindings(node);
    }

    [[nodiscard]] const TextBlockProps& desc() const noexcept { return m_desc; }

private:
    void apply_props(const std::shared_ptr<RenderTextBlock>& tb) const {
        tb->set_text(m_desc.text);
        tb->set_font_size(m_desc.font_size);
        tb->set_color(m_desc.color);
        tb->set_selection_highlight_color(m_desc.selection_highlight_color);
        tb->set_role(m_desc.role);
        tb->set_font_weight(m_desc.font_weight);
        tb->set_bold(m_desc.bold);
        tb->set_italic(m_desc.italic);
        tb->set_underline(m_desc.underline);
        tb->set_strikethrough(m_desc.strikethrough);
        tb->set_font_family(m_desc.font_family);
        tb->set_tabular_nums(m_desc.tabular_nums);
        tb->set_overflow(m_desc.overflow);
        tb->set_max_lines(m_desc.max_lines);
        tb->set_line_height(m_desc.line_height);
        tb->set_text_alignment(m_desc.text_alignment);
        tb->set_padding(m_desc.padding);
        tb->set_is_text_selection_enabled(m_desc.is_text_selection_enabled);
        tb->set_on_selection_changed(m_desc.on_selection_changed);
    }

    TextBlockProps m_desc;
};

KTUI_NOINLINE inline TextBlock::operator WidgetPtr() const& {
    return finalize_widget(make_widget<TextBlockWidget>(m_props));
}
KTUI_NOINLINE inline TextBlock::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<TextBlockWidget>(std::move(m_props)));
}

} // namespace ktui
