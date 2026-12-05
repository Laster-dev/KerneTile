#pragma once

#include "label_data.hpp"
#include "label_style.hpp"
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/svg_engine.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <cmath>

namespace ktui {

// WinUI 3 语义标签渲染盒 (RenderLabel)
// 支持纯文本标签、必填红星 (*)、前置 NanoSVG 图标以及 Fluent 2 语义胶囊标签 (pill = true)
class RenderLabel : public RenderBox {
public:
    RenderLabel() noexcept = default;
    ~RenderLabel() override = default;

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_properties(const std::string& text,
                        LabelVariant variant,
                        bool pill,
                        bool required,
                        const std::string& svg_path,
                        float font_size_override,
                        bool disabled,
                        FontWeight font_weight = FontWeight::Regular,
                        bool bold = false,
                        bool italic = false,
                        bool underline = false,
                        bool strikethrough = false);

    void set_text(const std::string& t) { set_text_value(t); }
    void set_text_value(const std::string& t) {
        if (m_text != t) {
            m_text = t;
            mark_needs_layout();
        }
    }

    void set_variant(LabelVariant v) {
        if (m_variant != v) {
            m_variant = v;
            mark_needs_layout();
        }
    }
    void set_pill(bool p) {
        if (m_pill != p) {
            m_pill = p;
            mark_needs_layout();
        }
    }
    void set_required(bool r) {
        if (m_required != r) {
            m_required = r;
            mark_needs_layout();
        }
    }
    void set_disabled(bool d) {
        if (m_disabled != d) {
            m_disabled = d;
            mark_needs_paint();
        }
    }
    void set_font_weight(FontWeight w) {
        if (m_font_weight != w) {
            m_font_weight = w;
            mark_needs_layout();
        }
    }
    void set_bold(bool b) { set_font_weight(b ? FontWeight::Bold : FontWeight::Regular); }
    void set_italic(bool it) {
        if (m_italic != it) {
            m_italic = it;
            mark_needs_layout();
        }
    }
    void set_underline(bool ul) {
        if (m_underline != ul) {
            m_underline = ul;
            mark_needs_paint();
        }
    }
    void set_strikethrough(bool st) {
        if (m_strikethrough != st) {
            m_strikethrough = st;
            mark_needs_paint();
        }
    }

    [[nodiscard]] const std::string& text() const noexcept { return m_text; }

    void perform_layout() override;

    void paint(PaintContext& ctx) override;

private:
    [[nodiscard]] float effective_font_size() const noexcept {
        if (m_font_size_override > 0.0f) return m_font_size_override;
        switch (m_variant) {
            case LabelVariant::Caption:  return 12.0f;
            case LabelVariant::Subtitle: return 16.0f;
            case LabelVariant::Title:    return 20.0f;
            default:                     return m_pill ? 12.0f : 13.5f;
        }
    }

    void resolve_colors(bool is_dark, Color& fg, Color& bg, Color& bd) const noexcept;

    std::string m_text;
    LabelVariant m_variant{LabelVariant::Body};
    bool m_pill{false};
    bool m_required{false};
    std::string m_svg_path;
    float m_font_size_override{0.0f};
    bool m_disabled{false};
    FontWeight m_font_weight{FontWeight::Regular};
    bool m_italic{false};
    bool m_underline{false};
    bool m_strikethrough{false};
};

struct LabelProps {
    std::string text{""};
    LabelVariant variant{LabelVariant::Body};
    bool pill{false};
    bool required{false};
    std::string svg_path{""};
    float font_size{0.0f};
    bool disabled{false};
    FontWeight font_weight{FontWeight::Regular};
    bool bold{false};
    bool italic{false};
    bool underline{false};
    bool strikethrough{false};
};

// SwiftUI / Flutter 风格流式链式 WinUI 3 Label
class Label : public FluentMixin<Label, RenderLabel> {
public:
    Label() = default;
    explicit Label(std::string text) { m_props.text = std::move(text); }

    KTUI_FLUENT_PROP(Label, m_props.text, text, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(Label, m_props.variant, variant, LabelVariant)
    KTUI_FLUENT_PROP_NOEXCEPT(Label, m_props.pill, pill, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Label, m_props.required, required, bool)
    KTUI_FLUENT_PROP(Label, m_props.svg_path, svg_path, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(Label, m_props.font_size, font_size, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Label, m_props.disabled, disabled, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Label, m_props.font_weight, font_weight, FontWeight)
    KTUI_FLUENT_PROP_NOEXCEPT(Label, m_props.bold, bold, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Label, m_props.italic, italic, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Label, m_props.underline, underline, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Label, m_props.strikethrough, strikethrough, bool)

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    LabelProps m_props;
};

class LabelWidget : public Widget {
public:
    explicit LabelWidget(const LabelProps& desc) : m_desc(desc) {}
    explicit LabelWidget(LabelProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~LabelWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderLabel>();
        apply(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto lb = std::static_pointer_cast<RenderLabel>(node)) {
            apply(lb);
        }
        apply_bindings(node);
    }

private:
    void apply(const std::shared_ptr<RenderLabel>& lb) const {
        lb->set_properties(m_desc.text, m_desc.variant, m_desc.pill,
                           m_desc.required, m_desc.svg_path, m_desc.font_size, m_desc.disabled,
                           m_desc.font_weight, m_desc.bold, m_desc.italic,
                           m_desc.underline, m_desc.strikethrough);
    }

    LabelProps m_desc;
};

KTUI_NOINLINE inline Label::operator WidgetPtr() const& {
    return finalize_widget(make_widget<LabelWidget>(m_props));
}
KTUI_NOINLINE inline Label::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<LabelWidget>(std::move(m_props)));
}
} // namespace ktui
 // namespace ktui
