#pragma once

#include "text_data.hpp"
#include "text_style.hpp"
#include <ktui/pal/font_resolver.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <type_traits>

namespace ktui {

// 文本渲染盒 (RenderText - Pure Logic Layer)
class RenderText : public RenderBox, public StyleHost {
public:
    RenderText(std::string text = "", float font_size = 13.0f,
               Color color = Color{0.0f, 0.0f, 0.0f, -1.0f},
               FontWeight weight = FontWeight::Regular,
               TextOverflow overflow = TextOverflow::Ellipsis,
               bool tabular_nums = false,
               std::string font_family = "") noexcept
        : m_style(StyleRegistry::create<ITextStyle, FluentTextStyle>()) {
        m_data.text = std::move(text);
        m_data.font_size = font_size;
        m_data.color = color;
        m_data.font_weight = weight;
        m_data.overflow = overflow;
        m_data.tabular_nums = tabular_nums;
        m_data.font_family = std::move(font_family);
    }

    ~RenderText() override = default;

    // StyleHost 接口实现
    void request_paint() override { mark_needs_paint(); }
    void request_layout() override { mark_needs_layout(); }

    void set_style(std::unique_ptr<ITextStyle> style) {
        m_style = style ? std::move(style) : StyleRegistry::create<ITextStyle, FluentTextStyle>();
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] ITextStyle* style() const noexcept { return m_style.get(); }
    [[nodiscard]] const TextData& data() const noexcept { return m_data; }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_text(std::string text) {
        if (m_data.text != text) {
            m_data.text = std::move(text);
            mark_needs_layout();
        }
    }

    [[nodiscard]] const std::string& text() const noexcept { return m_data.text; }
    [[nodiscard]] float font_size() const noexcept { return m_data.font_size; }
    [[nodiscard]] Color color() const noexcept { return m_data.color; }
    [[nodiscard]] bool tabular_nums() const noexcept { return m_data.tabular_nums; }
    [[nodiscard]] const std::string& font_family() const noexcept { return m_data.font_family; }

    void describe_semantics(SemanticInfo& out) const override {
        if (!m_data.text.empty()) {
            out.role = A11yRole::StaticText;
            out.name = m_data.text;
        }
    }

    void set_font_size(float size) {
        if (m_data.font_size != size) {
            m_data.font_size = size;
            mark_needs_layout();
        }
    }

    void set_color(Color c) {
        if (m_data.color != c) {
            m_data.color = c;
            mark_needs_paint();
        }
    }

    void set_font_weight(FontWeight w) {
        if (m_data.font_weight != w) {
            m_data.font_weight = w;
            mark_needs_layout();
        }
    }

    void set_overflow(TextOverflow ov) {
        if (m_data.overflow != ov) {
            m_data.overflow = ov;
            mark_needs_layout();
        }
    }

    void set_tabular_nums(bool enabled) {
        if (m_data.tabular_nums != enabled) {
            m_data.tabular_nums = enabled;
            mark_needs_layout();
            mark_needs_paint();
        }
    }

    void set_font_family(std::string family) {
        if (m_data.font_family != family) {
            m_data.font_family = std::move(family);
            mark_needs_layout();
            mark_needs_paint();
        }
    }

    void set_role(TextRole role) {
        if (m_data.role != role) {
            m_data.role = role;
            mark_needs_layout();
            mark_needs_paint();
        }
    }

    void set_max_lines(uint32_t max_lines) {
        if (m_data.max_lines != max_lines) {
            m_data.max_lines = max_lines;
            mark_needs_layout();
        }
    }

    void perform_layout() override;
    void paint(PaintContext& context) override;

private:
    TextData m_data;
    std::unique_ptr<ITextStyle> m_style;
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
    std::function<std::unique_ptr<ITextStyle>()> style_factory;
    uintptr_t style_tag{0};
};

// SwiftUI / Flutter 风格流式链式文本控件 (Text)
// 用法: Text("提示信息").font_size(12.5f).overflow(TextOverflow::Wrap).color(...)
class Text : public FluentMixin<Text, RenderText> {
public:
    Text() = default;
    explicit Text(std::string text) { m_props.text = std::move(text); }

    KTUI_FLUENT_PROP(Text, m_props.text, text, std::string) ///< 显示或编辑的文本内容
    KTUI_FLUENT_PROP_NOEXCEPT(Text, m_props.font_size, font_size, float) ///< 文本字号（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Text, m_props.color, color, Color) ///< 前景色 / 文本或分割线颜色
    KTUI_FLUENT_PROP_NOEXCEPT(Text, m_props.font_weight, font_weight, FontWeight) ///< 字体粗细字重
    KTUI_FLUENT_PROP_NOEXCEPT(Text, m_props.overflow, overflow, TextOverflow) ///< 文本超出边界时的处理方式（Clip / Ellipsis / Wrap）
    KTUI_FLUENT_PROP_NOEXCEPT(Text, m_props.tabular_nums, tabular_nums, bool) ///< 是否启用等宽数字（防止实时刷新数字左右抖动）
    KTUI_FLUENT_PROP(Text, m_props.font_family, font_family, std::string) ///< 自定义字体族名称
    KTUI_FLUENT_PROP_NOEXCEPT(Text, m_props.role, role, TextRole) ///< 文本语义排版角色（Title / Body / Caption 等）
    KTUI_FLUENT_PROP_NOEXCEPT(Text, m_props.max_lines, max_lines, uint32_t) ///< 文本最大显示行数（超出按 overflow 裁切）

    // 方式 1: 按样式类型直接替换 (例如 Text("Hello").style<CustomTextStyle>())
    template<typename StyleT>
        requires std::derived_from<StyleT, ITextStyle>
    Text& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<ITextStyle> {
            return std::make_unique<StyleT>();
        };
        m_props.style_tag = style_type_tag<StyleT>();
        return *this;
    }

    template<typename StyleT>
        requires std::derived_from<StyleT, ITextStyle>
    Text&& style() && {
        return std::move(style<StyleT>());
    }

    // 方式 2: 传入带参数的自定义样式原型对象
    template<typename StyleT>
        requires std::derived_from<std::decay_t<StyleT>, ITextStyle>
    Text& style(StyleT&& proto) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        auto shared_proto = std::make_shared<std::decay_t<StyleT>>(std::forward<StyleT>(proto));
        m_props.style_factory = [shared_proto]() -> std::unique_ptr<ITextStyle> {
            return shared_proto->clone();
        };
        m_props.style_tag = next_instance_style_tag();
        return *this;
    }

    template<typename StyleT>
        requires std::derived_from<std::decay_t<StyleT>, ITextStyle>
    Text&& style(StyleT&& proto) && {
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
        apply_style_to_node(node);
        node->set_role(m_desc.role);
        node->set_max_lines(m_desc.max_lines);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto text_box = std::static_pointer_cast<RenderText>(node)) {
            apply_style_to_node(text_box);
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
    void apply_style_to_node(const std::shared_ptr<RenderText>& node) {
        if (m_desc.style_factory && m_desc.style_tag != m_applied_style_tag) {
            node->set_style(m_desc.style_factory());
            m_applied_style_tag = m_desc.style_tag;
        }
    }

    TextProps m_desc;
    uintptr_t m_applied_style_tag{0};
};

KTUI_NOINLINE inline Text::operator WidgetPtr() const& {
    return finalize_widget(make_widget<TextWidget>(m_props));
}
KTUI_NOINLINE inline Text::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<TextWidget>(std::move(m_props)));
}

} // namespace ktui
