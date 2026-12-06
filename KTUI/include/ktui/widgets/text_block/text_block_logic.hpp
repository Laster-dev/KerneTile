#pragma once

#include "text_block_data.hpp"
#include "text_block_style.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/event/gesture_recognizer.hpp>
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

// WinUI 3 标准不可编辑显示与可选中复制文本块渲染盒 (RenderTextBlock - Pure Logic Layer)
class RenderTextBlock : public RenderBox, public StyleHost {
public:
    RenderTextBlock() noexcept
        : m_style(StyleRegistry::create<ITextBlockStyle, FluentTextBlockStyle>()) {
        setup_behavior();
    }

    ~RenderTextBlock() override {
        invalidate_alive_token();
        m_context_popup.close();
    }

    // StyleHost 接口实现
    void request_paint() override { mark_needs_paint(); }
    void request_layout() override { mark_needs_layout(); }

    void set_style(std::unique_ptr<ITextBlockStyle> style) {
        m_style = style ? std::move(style) : StyleRegistry::create<ITextBlockStyle, FluentTextBlockStyle>();
        m_lines_dirty = true;
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] ITextBlockStyle* style() const noexcept { return m_style.get(); }
    [[nodiscard]] const TextBlockData& data() const noexcept { return m_data; }

    void on_unmounted() override {
        m_context_popup.close();
        RenderBox::on_unmounted();
    }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    // ==================== 排版与样式属性 ====================
    void set_text(std::string text);
    [[nodiscard]] const std::string& text() const noexcept { return m_data.text; }

    void set_font_size(float size) {
        if (std::abs(m_data.font_size - size) > 0.001f) {
            m_data.font_size = std::max(1.0f, size);
            m_lines_dirty = true;
            mark_needs_layout();
        }
    }
    [[nodiscard]] float font_size() const noexcept { return m_data.font_size; }

    void set_color(Color c) {
        if (m_data.color != c) {
            m_data.color = c;
            mark_needs_paint();
        }
    }
    [[nodiscard]] Color color() const noexcept { return m_data.color; }

    void set_selection_highlight_color(Color c) {
        if (m_data.selection_highlight_color != c) {
            m_data.selection_highlight_color = c;
            mark_needs_paint();
        }
    }
    [[nodiscard]] Color selection_highlight_color() const noexcept { return m_data.selection_highlight_color; }

    void set_role(TextRole role) {
        if (m_data.role != role) {
            m_data.role = role;
            mark_needs_paint();
        }
    }
    [[nodiscard]] TextRole role() const noexcept { return m_data.role; }

    void set_font_weight(FontWeight weight) {
        if (m_data.font_weight != weight) {
            m_data.font_weight = weight;
            m_lines_dirty = true;
            mark_needs_layout();
        }
    }
    [[nodiscard]] FontWeight font_weight() const noexcept { return m_data.font_weight; }

    void set_bold(bool bold) {
        if (m_data.bold != bold) {
            m_data.bold = bold;
            m_lines_dirty = true;
            mark_needs_layout();
        }
    }
    [[nodiscard]] bool bold() const noexcept { return m_data.bold; }

    void set_italic(bool italic) {
        if (m_data.italic != italic) {
            m_data.italic = italic;
            m_lines_dirty = true;
            mark_needs_layout();
        }
    }
    [[nodiscard]] bool italic() const noexcept { return m_data.italic; }

    void set_underline(bool underline) {
        if (m_data.underline != underline) {
            m_data.underline = underline;
            mark_needs_paint();
        }
    }
    [[nodiscard]] bool underline() const noexcept { return m_data.underline; }

    void set_strikethrough(bool strikethrough) {
        if (m_data.strikethrough != strikethrough) {
            m_data.strikethrough = strikethrough;
            mark_needs_paint();
        }
    }
    [[nodiscard]] bool strikethrough() const noexcept { return m_data.strikethrough; }

    void set_font_family(std::string family) {
        if (m_data.font_family != family) {
            m_data.font_family = std::move(family);
            m_lines_dirty = true;
            mark_needs_layout();
        }
    }
    [[nodiscard]] const std::string& font_family() const noexcept { return m_data.font_family; }

    void set_tabular_nums(bool enabled) {
        if (m_data.tabular_nums != enabled) {
            m_data.tabular_nums = enabled;
            m_lines_dirty = true;
            mark_needs_layout();
        }
    }
    [[nodiscard]] bool tabular_nums() const noexcept { return m_data.tabular_nums; }

    void set_overflow(TextOverflow ov) {
        if (m_data.overflow != ov) {
            m_data.overflow = ov;
            m_lines_dirty = true;
            mark_needs_layout();
        }
    }
    [[nodiscard]] TextOverflow overflow() const noexcept { return m_data.overflow; }

    void set_max_lines(uint32_t max_lines) {
        if (m_data.max_lines != max_lines) {
            m_data.max_lines = max_lines;
            m_lines_dirty = true;
            mark_needs_layout();
        }
    }
    [[nodiscard]] uint32_t max_lines() const noexcept { return m_data.max_lines; }

    void set_line_height(float lh) {
        if (std::abs(m_data.line_height - lh) > 0.001f) {
            m_data.line_height = std::max(0.0f, lh);
            m_lines_dirty = true;
            mark_needs_layout();
        }
    }
    [[nodiscard]] float line_height() const noexcept { return m_data.line_height; }

    void set_text_alignment(TextAlignment align) {
        if (m_data.text_alignment != align) {
            m_data.text_alignment = align;
            mark_needs_paint();
        }
    }
    [[nodiscard]] TextAlignment text_alignment() const noexcept { return m_data.text_alignment; }

    void set_padding(EdgeInsets pad) {
        if (!(m_data.padding == pad)) {
            m_data.padding = pad;
            m_lines_dirty = true;
            mark_needs_layout();
        }
    }
    [[nodiscard]] EdgeInsets padding() const noexcept { return m_data.padding; }

    void set_is_text_selection_enabled(bool enabled);
    void set_selectable(bool enabled) { set_is_text_selection_enabled(enabled); }
    [[nodiscard]] bool is_text_selection_enabled() const noexcept { return m_data.selection_enabled; }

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
        const size_t e = std::min(sel_end(), m_data.text.size());
        return (s < e) ? m_data.text.substr(s, e - s) : std::string{};
    }

    void set_selection(size_t anchor, size_t caret_pos);
    void select_all();
    void clear_selection();
    bool copy_selection() const;

    void describe_semantics(SemanticInfo& out) const override {
        if (!m_data.text.empty()) {
            out.role = A11yRole::StaticText;
            out.name = m_data.text;
            if (m_data.selection_enabled && has_selection()) {
                out.selection_start = sel_start();
                out.selection_end = sel_end();
            }
        }
    }

    void perform_layout() override;
    void paint(PaintContext& ctx) override;

private:
    void setup_behavior();
    [[nodiscard]] float line_start_x(float line_width) const noexcept;
    [[nodiscard]] size_t byte_index_at_point(PointF local) const;
    [[nodiscard]] size_t line_index_for_byte(size_t byte_idx, bool prefer_prev = false) const noexcept;
    void select_word_at(size_t idx);
    void select_line_at(size_t idx);
    void move_caret_vertical(int delta, bool keep_selection);
    void open_context_menu(Vec2 client_pos);
    void notify_selection_changed();

    TextBlockData m_data;
    PopupHandle m_context_popup;
    Fn<void(const std::string&)> m_on_selection_changed{nullptr};

    float m_resolved_line_height{20.0f};
    std::vector<TextBlockVisualLine> m_lines;
    bool m_lines_dirty{true};

    size_t m_caret{0};
    size_t m_sel_anchor{0};
    bool m_dragging{false};
    int m_click_count{0};
    PointF m_last_click_pos{0.0f, 0.0f};
    std::chrono::steady_clock::time_point m_last_click_time{};
    std::string m_last_notified_selection;

    LongPressGestureRecognizer m_touch_long_press;
    std::unique_ptr<ITextBlockStyle> m_style;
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
    std::function<std::unique_ptr<ITextBlockStyle>()> style_factory;
    uintptr_t style_tag{0};
};

// SwiftUI / Flutter 风格流式链式 WinUI 3 TextBlock
class TextBlock : public FluentMixin<TextBlock, RenderTextBlock> {
public:
    TextBlock() = default;
    explicit TextBlock(std::string text) { m_props.text = std::move(text); }

    KTUI_FLUENT_PROP(TextBlock, m_props.text, text, std::string) ///< 显示或编辑的文本内容
    KTUI_FLUENT_PROP_NOEXCEPT(TextBlock, m_props.font_size, font_size, float) ///< 文本字号（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(TextBlock, m_props.color, color, Color) ///< 前景色 / 文本或分割线颜色
    KTUI_FLUENT_PROP_NOEXCEPT(TextBlock, m_props.selection_highlight_color, selection_highlight_color, Color) ///< 选中文本的高亮背景色
    KTUI_FLUENT_PROP_NOEXCEPT(TextBlock, m_props.role, role, TextRole) ///< 文本语义排版角色（Title / Body / Caption 等）
    KTUI_FLUENT_PROP_NOEXCEPT(TextBlock, m_props.font_weight, font_weight, FontWeight) ///< 字体粗细字重
    KTUI_FLUENT_PROP_NOEXCEPT(TextBlock, m_props.bold, bold, bool) ///< 是否以粗体显示文本
    KTUI_FLUENT_PROP_NOEXCEPT(TextBlock, m_props.italic, italic, bool) ///< 是否以斜体显示文本
    KTUI_FLUENT_PROP_NOEXCEPT(TextBlock, m_props.underline, underline, bool) ///< 是否添加下划线
    KTUI_FLUENT_PROP_NOEXCEPT(TextBlock, m_props.strikethrough, strikethrough, bool) ///< 是否添加删除线
    KTUI_FLUENT_PROP(TextBlock, m_props.font_family, font_family, std::string) ///< 自定义字体族名称
    KTUI_FLUENT_PROP_NOEXCEPT(TextBlock, m_props.tabular_nums, tabular_nums, bool) ///< 是否启用等宽数字（防止实时刷新数字左右抖动）
    KTUI_FLUENT_PROP_NOEXCEPT(TextBlock, m_props.overflow, overflow, TextOverflow) ///< 文本超出边界时的处理方式（Clip / Ellipsis / Wrap）
    KTUI_FLUENT_PROP_NOEXCEPT(TextBlock, m_props.max_lines, max_lines, uint32_t) ///< 文本最大显示行数（超出按 overflow 裁切）
    KTUI_FLUENT_PROP_NOEXCEPT(TextBlock, m_props.line_height, line_height, float) ///< 文本行高倍率
    KTUI_FLUENT_PROP_NOEXCEPT(TextBlock, m_props.text_alignment, text_alignment, TextAlignment) ///< 多行文本水平对齐方式
    KTUI_FLUENT_PROP_NOEXCEPT(TextBlock, m_props.is_text_selection_enabled, is_text_selection_enabled, bool) ///< 是否允许鼠标拖拽选中并复制文本
    KTUI_FLUENT_PROP_NOEXCEPT(TextBlock, m_props.is_text_selection_enabled, selectable, bool) ///< 是否启用文本拖拽选中与复制功能
    KTUI_FLUENT_PROP(TextBlock, m_props.on_selection_changed, on_selection_changed, Fn<void(const std::string&)>) ///< 选中项/选区发生变化时触发的回调

    TextBlock& padding(EdgeInsets pad) & noexcept { m_props.padding = pad; return *this; } ///< 设置内边距（支持单值、双值及四边）
    TextBlock&& padding(EdgeInsets pad) && noexcept { m_props.padding = pad; return std::move(*this); }
    TextBlock& padding(float all) & noexcept { m_props.padding = EdgeInsets(all); return *this; } ///< 设置内边距（支持单值、双值及四边）
    TextBlock&& padding(float all) && noexcept { m_props.padding = EdgeInsets(all); return std::move(*this); }
    TextBlock& padding(float v, float h) & noexcept { m_props.padding = EdgeInsets(v, h); return *this; } ///< 设置内边距（支持单值、双值及四边）
    TextBlock&& padding(float v, float h) && noexcept { m_props.padding = EdgeInsets(v, h); return std::move(*this); }
    TextBlock& padding(float t, float r, float b, float l) & noexcept { m_props.padding = EdgeInsets(t, r, b, l); return *this; } ///< 设置内边距（支持单值、双值及四边）
    TextBlock&& padding(float t, float r, float b, float l) && noexcept { m_props.padding = EdgeInsets(t, r, b, l); return std::move(*this); }

    // 方式 1: 按样式类型直接替换 (例如 TextBlock("Hi").style<CustomTextBlockStyle>())
    template<typename StyleT>
        requires std::derived_from<StyleT, ITextBlockStyle>
    TextBlock& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<ITextBlockStyle> {
            return std::make_unique<StyleT>();
        };
        m_props.style_tag = style_type_tag<StyleT>();
        return *this;
    }

    template<typename StyleT>
        requires std::derived_from<StyleT, ITextBlockStyle>
    TextBlock&& style() && {
        return std::move(style<StyleT>());
    }

    // 方式 2: 传入带参数的自定义样式原型对象
    template<typename StyleT>
        requires std::derived_from<std::decay_t<StyleT>, ITextBlockStyle>
    TextBlock& style(StyleT&& proto) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        auto shared_proto = std::make_shared<std::decay_t<StyleT>>(std::forward<StyleT>(proto));
        m_props.style_factory = [shared_proto]() -> std::unique_ptr<ITextBlockStyle> {
            return shared_proto->clone();
        };
        m_props.style_tag = next_instance_style_tag();
        return *this;
    }

    template<typename StyleT>
        requires std::derived_from<std::decay_t<StyleT>, ITextBlockStyle>
    TextBlock&& style(StyleT&& proto) && {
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

    TextBlockProps m_props;
};

class TextBlockWidget : public Widget {
public:
    explicit TextBlockWidget(const TextBlockProps& desc) : m_desc(desc) {}
    explicit TextBlockWidget(TextBlockProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~TextBlockWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderTextBlock>();
        apply_style_to_node(node);
        apply_props(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto tb = std::static_pointer_cast<RenderTextBlock>(node)) {
            apply_style_to_node(tb);
            apply_props(tb);
        }
        apply_bindings(node);
    }

    [[nodiscard]] const TextBlockProps& desc() const noexcept { return m_desc; }

private:
    void apply_style_to_node(const std::shared_ptr<RenderTextBlock>& node) {
        if (m_desc.style_factory && m_desc.style_tag != m_applied_style_tag) {
            node->set_style(m_desc.style_factory());
            m_applied_style_tag = m_desc.style_tag;
        }
    }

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
    uintptr_t m_applied_style_tag{0};
};

KTUI_NOINLINE inline TextBlock::operator WidgetPtr() const& {
    return finalize_widget(make_widget<TextBlockWidget>(m_props));
}
KTUI_NOINLINE inline TextBlock::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<TextBlockWidget>(std::move(m_props)));
}

} // namespace ktui
