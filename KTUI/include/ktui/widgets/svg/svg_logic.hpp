#pragma once

#include "svg_data.hpp"
#include "svg_style.hpp"
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <type_traits>

namespace ktui {

// NanoSVG 矢量渲染盒 (RenderSvg - Pure Logic Layer)
class RenderSvg : public RenderBox, public StyleHost {
public:
    RenderSvg() noexcept
        : m_style(StyleRegistry::create<ISvgStyle, FluentSvgStyle>()) {}

    ~RenderSvg() override = default;

    // StyleHost 接口实现
    void request_paint() override { mark_needs_paint(); }
    void request_layout() override { mark_needs_layout(); }

    void set_style(std::unique_ptr<ISvgStyle> style) {
        m_style = style ? std::move(style) : StyleRegistry::create<ISvgStyle, FluentSvgStyle>();
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] ISvgStyle* style() const noexcept { return m_style.get(); }
    [[nodiscard]] const SvgData& data() const noexcept { return m_data; }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_source(std::string src_file, std::string xml_data, std::string path_data,
                    float viewbox_size, float stroke_width, bool fill,
                    bool preserve_color = false) {
        m_data.src = std::move(src_file);
        m_data.xml = std::move(xml_data);
        m_data.path = std::move(path_data);
        m_data.viewbox = viewbox_size > 0.0f ? viewbox_size : 24.0f;
        m_data.stroke_width = stroke_width;
        m_data.fill = fill;
        m_data.preserve_color = preserve_color;
        mark_needs_paint();
    }

    void set_dimensions(float w, float h) {
        if (std::abs(m_data.width - w) > 0.001f || std::abs(m_data.height - h) > 0.001f) {
            m_data.width = w > 0.0f ? w : 20.0f;
            m_data.height = h > 0.0f ? h : 20.0f;
            mark_needs_layout();
        }
    }

    void set_size_uniform(float s) { set_dimensions(s, s); }

    void set_fill(bool fill) {
        if (m_data.fill != fill) {
            m_data.fill = fill;
            mark_needs_paint();
        }
    }

    void set_stroke_width(float sw) {
        if (std::abs(m_data.stroke_width - sw) > 0.001f) {
            m_data.stroke_width = sw;
            mark_needs_paint();
        }
    }

    void set_preserve_color(bool preserve) {
        if (m_data.preserve_color != preserve) {
            m_data.preserve_color = preserve;
            mark_needs_paint();
        }
    }

    void set_tint(Color c) {
        if (m_data.tint != c) {
            m_data.tint = c;
            mark_needs_paint();
        }
    }

    void set_rotation(float rad) {
        if (std::abs(m_data.rotation - rad) > 0.0005f) {
            m_data.rotation = rad;
            mark_needs_paint();
        }
    }

    void perform_layout() override {
        const Theme& theme = ThemeContext::current();
        if (m_style) {
            m_size = m_style->measure(m_data, m_constraints, theme);
        } else {
            m_size = m_constraints.constrain(Vec2{m_data.width, m_data.height});
        }
    }

    void paint(PaintContext& ctx) override;

private:
    SvgData m_data;
    std::unique_ptr<ISvgStyle> m_style;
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
    std::function<std::unique_ptr<ISvgStyle>()> style_factory;
    uintptr_t style_tag{0};
};

// SwiftUI / Flutter 风格流式链式 SVG 组件 (支持 .src() / .xml() / .path())
class Svg : public FluentMixin<Svg, RenderSvg> {
public:
    Svg() = default;
    explicit Svg(std::string path_or_src) {
        if (!path_or_src.empty() && path_or_src.front() == '<') {
            m_props.xml = std::move(path_or_src);
        } else {
            auto ends_with_svg = [](const std::string& s) {
                if (s.size() < 4) return false;
                auto tail = s.substr(s.size() - 4);
                return (tail[0] == '.' &&
                        (tail[1] == 's' || tail[1] == 'S') &&
                        (tail[2] == 'v' || tail[2] == 'V') &&
                        (tail[3] == 'g' || tail[3] == 'G'));
            };
            if (ends_with_svg(path_or_src) ||
                path_or_src.find('/') != std::string::npos ||
                path_or_src.find('\\') != std::string::npos) {
                m_props.src = std::move(path_or_src);
            } else {
                m_props.path = std::move(path_or_src);
            }
        }
    }

    KTUI_FLUENT_PROP(Svg, m_props.src, src, std::string) ///< 图片文件本地路径
    KTUI_FLUENT_PROP(Svg, m_props.xml, xml, std::string) ///< SVG XML 字符串
    KTUI_FLUENT_PROP(Svg, m_props.path, path, std::string) ///< SVG 矢量路径 data 字符串（d 属性）或文件路径
    KTUI_FLUENT_PROP_NOEXCEPT(Svg, m_props.viewbox_size, viewbox_size, float) ///< SVG 坐标系 viewBox 基准尺寸
    KTUI_FLUENT_PROP_NOEXCEPT(Svg, m_props.stroke_width, stroke_width, float) ///< SVG 路径或环形弧线描边宽度
    KTUI_FLUENT_PROP_NOEXCEPT(Svg, m_props.fill, fill, bool) ///< SVG 路径是否采用填充模式（否则为描边模式）
    KTUI_FLUENT_PROP_NOEXCEPT(Svg, m_props.preserve_color, preserve_color, bool) ///< 是否保留 SVG 原始多色（不被 tint 覆盖）
    KTUI_FLUENT_PROP_NOEXCEPT(Svg, m_props.width, width, float) ///< 显式宽度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Svg, m_props.height, height, float) ///< 显式高度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Svg, m_props.tint, tint, Color) ///< 图像或矢量图标整体着色颜色
    KTUI_FLUENT_PROP_NOEXCEPT(Svg, m_props.rotation, rotation, float) ///< 矢量图形顺时针旋转角度（弧度）

    Svg& size(float s) & noexcept { m_props.width = s; m_props.height = s; return *this; } ///< 同时设置控件宽高或预设尺寸规格
    Svg&& size(float s) && noexcept { m_props.width = s; m_props.height = s; return std::move(*this); }
    Svg& size(float w, float h) & noexcept { m_props.width = w; m_props.height = h; return *this; } ///< 同时设置控件宽高或预设尺寸规格
    Svg&& size(float w, float h) && noexcept { m_props.width = w; m_props.height = h; return std::move(*this); }

    // 方式 1: 按样式类型直接替换 (例如 Svg("...").style<CustomSvgStyle>())
    template<typename StyleT>
        requires std::derived_from<StyleT, ISvgStyle>
    Svg& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<ISvgStyle> {
            return std::make_unique<StyleT>();
        };
        m_props.style_tag = style_type_tag<StyleT>();
        return *this;
    }

    template<typename StyleT>
        requires std::derived_from<StyleT, ISvgStyle>
    Svg&& style() && {
        return std::move(style<StyleT>());
    }

    // 方式 2: 传入带参数的自定义样式原型对象
    template<typename StyleT>
        requires std::derived_from<std::decay_t<StyleT>, ISvgStyle>
    Svg& style(StyleT&& proto) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        auto shared_proto = std::make_shared<std::decay_t<StyleT>>(std::forward<StyleT>(proto));
        m_props.style_factory = [shared_proto]() -> std::unique_ptr<ISvgStyle> {
            return shared_proto->clone();
        };
        m_props.style_tag = next_instance_style_tag();
        return *this;
    }

    template<typename StyleT>
        requires std::derived_from<std::decay_t<StyleT>, ISvgStyle>
    Svg&& style(StyleT&& proto) && {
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

    SvgProps m_props;
};

class SvgWidget : public Widget {
public:
    explicit SvgWidget(const SvgProps& desc) : m_desc(desc) {}
    explicit SvgWidget(SvgProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~SvgWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderSvg>();
        apply_style_to_node(node);
        apply(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto s = std::static_pointer_cast<RenderSvg>(node)) {
            apply_style_to_node(s);
            apply(s);
        }
        apply_bindings(node);
    }

private:
    void apply_style_to_node(const std::shared_ptr<RenderSvg>& node) {
        if (m_desc.style_factory && m_desc.style_tag != m_applied_style_tag) {
            node->set_style(m_desc.style_factory());
            m_applied_style_tag = m_desc.style_tag;
        }
    }

    void apply(const std::shared_ptr<RenderSvg>& node) {
        node->set_source(m_desc.src, m_desc.xml, m_desc.path, m_desc.viewbox_size, m_desc.stroke_width,
                         m_desc.fill, m_desc.preserve_color);
        node->set_dimensions(m_desc.width, m_desc.height);
        node->set_tint(m_desc.tint);
        node->set_rotation(m_desc.rotation);
    }

    SvgProps m_desc;
    uintptr_t m_applied_style_tag{0};
};

inline Svg::operator WidgetPtr() const& {
    return finalize_widget(make_widget<SvgWidget>(m_props));
}
inline Svg::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<SvgWidget>(std::move(m_props)));
}

} // namespace ktui
