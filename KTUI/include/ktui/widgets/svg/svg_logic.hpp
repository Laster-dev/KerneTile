#pragma once

#include "svg_data.hpp"
#include "svg_style.hpp"
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/svg_engine.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <cmath>

namespace ktui {


// NanoSVG 矢量渲染盒 (RenderSvg)
class RenderSvg : public RenderBox {
public:
    RenderSvg() noexcept = default;
    ~RenderSvg() override = default;

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_source(std::string src_file, std::string xml_data, std::string path_data,
                    float viewbox_size, float stroke_width, bool fill,
                    bool preserve_color = false) {
        m_src = std::move(src_file);
        m_xml = std::move(xml_data);
        m_path = std::move(path_data);
        m_viewbox = viewbox_size > 0.0f ? viewbox_size : 24.0f;
        m_stroke_width = stroke_width;
        m_fill = fill;
        m_preserve_color = preserve_color;
        mark_needs_paint();
    }

    void set_dimensions(float w, float h) {
        if (std::abs(m_width - w) > 0.001f || std::abs(m_height - h) > 0.001f) {
            m_width = w > 0.0f ? w : 20.0f;
            m_height = h > 0.0f ? h : 20.0f;
            mark_needs_layout();
        }
    }

    void set_size_uniform(float s) { set_dimensions(s, s); }

    void set_fill(bool fill) {
        if (m_fill != fill) {
            m_fill = fill;
            mark_needs_paint();
        }
    }

    void set_stroke_width(float sw) {
        if (std::abs(m_stroke_width - sw) > 0.001f) {
            m_stroke_width = sw;
            mark_needs_paint();
        }
    }

    void set_preserve_color(bool preserve) {
        if (m_preserve_color != preserve) {
            m_preserve_color = preserve;
            mark_needs_paint();
        }
    }

    void set_tint(Color c) {
        if (m_tint != c) {
            m_tint = c;
            mark_needs_paint();
        }
    }

    void set_rotation(float rad) {
        if (std::abs(m_rotation - rad) > 0.0005f) {
            m_rotation = rad;
            mark_needs_paint();
        }
    }

    void perform_layout() override {
        m_size = m_constraints.constrain(Vec2{m_width, m_height});
    }

    void paint(PaintContext& ctx) override;

private:
    std::string m_src;
    std::string m_xml;
    std::string m_path;
    float m_viewbox{24.0f};
    float m_stroke_width{0.0f};
    bool m_fill{true};
    bool m_preserve_color{false};
    float m_width{20.0f};
    float m_height{20.0f};
    Color m_tint{0.0f, 0.0f, 0.0f, -1.0f}; // 默认自动跟随当前主题文字色
    float m_rotation{0.0f};
};

struct SvgProps {
    std::string src{""};
    std::string xml{""};
    std::string path{""};
    float viewbox_size{24.0f};
    float stroke_width{0.0f};
    bool fill{true};
    bool preserve_color{false};
    float width{20.0f};
    float height{20.0f};
    Color tint{Color{0.0f, 0.0f, 0.0f, -1.0f}};
    float rotation{0.0f};
};

// SwiftUI / Flutter 风格流式链式 SVG 组件 (支持 .src() / .xml() / .path())
class Svg : public FluentMixin<Svg, RenderSvg> {
public:
    Svg() = default;
    explicit Svg(std::string path_or_src) {
        if (!path_or_src.empty() && path_or_src.front() == '<') {
            m_props.xml = std::move(path_or_src);
        } else {
            m_props.path = std::move(path_or_src);
        }
    }

    KTUI_FLUENT_PROP(Svg, m_props.src, src, std::string)
    KTUI_FLUENT_PROP(Svg, m_props.xml, xml, std::string)
    KTUI_FLUENT_PROP(Svg, m_props.path, path, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(Svg, m_props.viewbox_size, viewbox_size, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Svg, m_props.stroke_width, stroke_width, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Svg, m_props.fill, fill, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Svg, m_props.preserve_color, preserve_color, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Svg, m_props.width, width, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Svg, m_props.height, height, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Svg, m_props.tint, tint, Color)
    KTUI_FLUENT_PROP_NOEXCEPT(Svg, m_props.rotation, rotation, float)

    Svg& size(float s) & noexcept { m_props.width = s; m_props.height = s; return *this; }
    Svg&& size(float s) && noexcept { m_props.width = s; m_props.height = s; return std::move(*this); }
    Svg& size(float w, float h) & noexcept { m_props.width = w; m_props.height = h; return *this; }
    Svg&& size(float w, float h) && noexcept { m_props.width = w; m_props.height = h; return std::move(*this); }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    SvgProps m_props;
};

class SvgWidget : public Widget {
public:
    explicit SvgWidget(const SvgProps& desc) : m_desc(desc) {}
    explicit SvgWidget(SvgProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~SvgWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderSvg>();
        apply(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto s = std::static_pointer_cast<RenderSvg>(node)) {
            apply(s);
        }
        apply_bindings(node);
    }

private:
    void apply(const std::shared_ptr<RenderSvg>& node) {
        node->set_source(m_desc.src, m_desc.xml, m_desc.path, m_desc.viewbox_size, m_desc.stroke_width,
                         m_desc.fill, m_desc.preserve_color);
        node->set_dimensions(m_desc.width, m_desc.height);
        node->set_tint(m_desc.tint);
        node->set_rotation(m_desc.rotation);
    }

    SvgProps m_desc;
};

inline Svg::operator WidgetPtr() const& {
    return finalize_widget(make_widget<SvgWidget>(m_props));
}
inline Svg::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<SvgWidget>(std::move(m_props)));
}
} // namespace ktui
 // namespace ktui
