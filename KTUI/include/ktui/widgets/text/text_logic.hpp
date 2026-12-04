#pragma once

#include "text_data.hpp"
#include "text_style.hpp"
#include <ktui/pal/font_resolver.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/theme/theme_scope.hpp>

namespace ktui {

// 文本渲染盒 (RenderText)
class RenderText : public RenderBox {
public:
    RenderText(std::string text = "", float font_size = 13.0f,
               Color color = Color{0.0f, 0.0f, 0.0f, -1.0f},
               FontWeight weight = FontWeight::Regular,
               TextOverflow overflow = TextOverflow::Ellipsis,
               bool tabular_nums = false,
               std::string font_family = "") noexcept
        : m_text(std::move(text)), m_font_size(font_size), m_color(color),
          m_font_weight(weight), m_overflow(overflow),
          m_tabular_nums(tabular_nums), m_font_family(std::move(font_family)) {}

    ~RenderText() override = default;

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_text(std::string text) {
        if (m_text != text) {
            m_text = std::move(text);
            mark_needs_layout();
        }
    }

    [[nodiscard]] const std::string& text() const noexcept { return m_text; }
    [[nodiscard]] float font_size() const noexcept { return m_font_size; }
    [[nodiscard]] Color color() const noexcept { return m_color; }
    [[nodiscard]] bool tabular_nums() const noexcept { return m_tabular_nums; }
    [[nodiscard]] const std::string& font_family() const noexcept { return m_font_family; }

    void describe_semantics(SemanticInfo& out) const override {
        if (!m_text.empty()) {
            out.role = A11yRole::StaticText;
            out.name = m_text;
        }
    }

    void set_font_size(float size) {
        if (m_font_size != size) {
            m_font_size = size;
            mark_needs_layout();
        }
    }

    void set_color(Color c) {
        if (m_color != c) {
            m_color = c;
            mark_needs_paint();
        }
    }

    void set_font_weight(FontWeight w) {
        if (m_font_weight != w) {
            m_font_weight = w;
            mark_needs_layout();
        }
    }

    void set_overflow(TextOverflow ov) {
        if (m_overflow != ov) {
            m_overflow = ov;
            mark_needs_layout();
        }
    }

    void set_tabular_nums(bool enabled) {
        if (m_tabular_nums != enabled) {
            m_tabular_nums = enabled;
            mark_needs_layout();
            mark_needs_paint();
        }
    }

    void set_font_family(std::string family) {
        if (m_font_family != family) {
            m_font_family = std::move(family);
            mark_needs_layout();
            mark_needs_paint();
        }
    }

    void perform_layout() override;

    void set_role(TextRole role) {
        if (m_role != role) {
            m_role = role;
            mark_needs_paint();
        }
    }

    void set_max_lines(uint32_t max_lines) {
        if (m_max_lines != max_lines) {
            m_max_lines = max_lines;
            mark_needs_layout();
        }
    }

    void paint(PaintContext& context) override;

private:
    float m_cached_line_height{0.0f};
    std::string m_text;
    std::string m_elided_text;
    std::vector<std::string> m_wrapped_lines;
    float m_font_size{13.0f}; // 桌面基准 13px
    Color m_color{0.0f, 0.0f, 0.0f, -1.0f};
    FontWeight m_font_weight{FontWeight::Regular};
    TextOverflow m_overflow{TextOverflow::Ellipsis};
    bool m_tabular_nums{false};
    std::string m_font_family{""};
    TextRole m_role{TextRole::Primary};
    uint32_t m_max_lines{0};
};

class TextWidget;

struct TextProps {
    std::string text{""};
    float font_size{13.0f}; // 桌面 IDE 基准字阶 (13px)
    Color color{Color{0.0f, 0.0f, 0.0f, -1.0f}};
    FontWeight font_weight{FontWeight::Regular};
    TextOverflow overflow{TextOverflow::Ellipsis};
    bool tabular_nums{false};
    std::string font_family{""};
    TextRole role{TextRole::Primary};
    uint32_t max_lines{0};
};

// SwiftUI / Flutter 风格流式链式文本控件 (Text)
// 用法: Text("提示信息").font_size(12.5f).overflow(TextOverflow::Wrap).color(...)
class Text : public FluentMixin<Text, RenderText> {
public:
    Text() = default;
    explicit Text(std::string text) { m_props.text = std::move(text); }

    KTUI_FLUENT_PROP(Text, m_props.text, text, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(Text, m_props.font_size, font_size, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Text, m_props.color, color, Color)
    KTUI_FLUENT_PROP_NOEXCEPT(Text, m_props.font_weight, font_weight, FontWeight)
    KTUI_FLUENT_PROP_NOEXCEPT(Text, m_props.overflow, overflow, TextOverflow)
    KTUI_FLUENT_PROP_NOEXCEPT(Text, m_props.tabular_nums, tabular_nums, bool)
    KTUI_FLUENT_PROP(Text, m_props.font_family, font_family, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(Text, m_props.role, role, TextRole)
    KTUI_FLUENT_PROP_NOEXCEPT(Text, m_props.max_lines, max_lines, uint32_t)

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    TextProps m_props;
};

// TextWidget 包装实现
class TextWidget : public Widget {
public:
    explicit TextWidget(const TextProps& desc) : m_desc(desc) {}
    explicit TextWidget(TextProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~TextWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderText>(
            m_desc.text, m_desc.font_size, m_desc.color,
            m_desc.font_weight, m_desc.overflow,
            m_desc.tabular_nums, m_desc.font_family);
        node->set_role(m_desc.role);
        node->set_max_lines(m_desc.max_lines);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto text_box = std::static_pointer_cast<RenderText>(node)) {
            text_box->set_text(m_desc.text);
            text_box->set_font_size(m_desc.font_size);
            text_box->set_color(m_desc.color);
            text_box->set_font_weight(m_desc.font_weight);
            text_box->set_overflow(m_desc.overflow);
            text_box->set_tabular_nums(m_desc.tabular_nums);
            text_box->set_font_family(m_desc.font_family);
            text_box->set_role(m_desc.role);
            text_box->set_max_lines(m_desc.max_lines);
        }
        apply_bindings(node);
    }

    [[nodiscard]] const TextProps& desc() const noexcept { return m_desc; }

private:
    TextProps m_desc;
};

KTUI_NOINLINE inline Text::operator WidgetPtr() const& {
    return finalize_widget(make_widget<TextWidget>(m_props));
}
KTUI_NOINLINE inline Text::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<TextWidget>(std::move(m_props)));
}
} // namespace ktui
 // namespace ktui
