#pragma once

#include "image_data.hpp"
#include "image_style.hpp"
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <type_traits>

namespace ktui {

// 彩色位图渲染节点 (RenderImage - Pure Logic Layer)
class RenderImage : public RenderBox, public StyleHost {
public:
    RenderImage() noexcept
        : m_style(StyleRegistry::create<IImageStyle, FluentImageStyle>()) {}

    ~RenderImage() override = default;

    // StyleHost 接口实现
    void request_paint() override { mark_needs_paint(); }
    void request_layout() override { mark_needs_layout(); }

    void set_style(std::unique_ptr<IImageStyle> style) {
        m_style = style ? std::move(style) : StyleRegistry::create<IImageStyle, FluentImageStyle>();
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] IImageStyle* style() const noexcept { return m_style.get(); }
    [[nodiscard]] const ImageData& data() const noexcept { return m_data; }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_source(std::shared_ptr<ImageBuffer> src);
    void set_source_file(const std::string& path, uint32_t max_dim = 2048);

    void set_auto_play(bool play) {
        if (m_data.auto_play != play) {
            m_data.auto_play = play;
            m_last_frame_time = std::chrono::steady_clock::now();
            mark_needs_paint();
        }
    }

    [[nodiscard]] bool auto_play() const noexcept { return m_data.auto_play; }
    [[nodiscard]] const std::shared_ptr<ImageBuffer>& source() const noexcept { return m_data.source; }

    void set_dimensions(float w, float h) {
        if (std::abs(m_data.width - w) > 0.001f || std::abs(m_data.height - h) > 0.001f) {
            m_data.width = w;
            m_data.height = h;
            mark_needs_layout();
        }
    }

    void set_stretch(ImageStretch s) {
        if (m_data.stretch != s) {
            m_data.stretch = s;
            mark_needs_paint();
        }
    }

    void set_corner_radius(float r) {
        if (std::abs(m_data.corner_radius - r) > 0.001f) {
            m_data.corner_radius = std::max(0.0f, r);
            mark_needs_paint();
        }
    }

    void set_tint(Color c) {
        if (m_data.tint != c) {
            m_data.tint = c;
            mark_needs_paint();
        }
    }

    void set_opacity(float op) {
        float clamped = std::clamp(op, 0.0f, 1.0f);
        if (std::abs(m_data.opacity - clamped) > 0.001f) {
            m_data.opacity = clamped;
            mark_needs_paint();
        }
    }

    void set_border(Color color, float width) {
        if (m_data.border_color != color || std::abs(m_data.border_width - width) > 0.001f) {
            m_data.border_color = color;
            m_data.border_width = std::max(0.0f, width);
            mark_needs_paint();
        }
    }

    void perform_layout() override;
    void paint(PaintContext& ctx) override;

private:
    ImageData m_data;
    std::string m_source_path{};
    uint32_t m_source_max_dim{2048};
    std::chrono::steady_clock::time_point m_last_frame_time{};
    std::unique_ptr<IImageStyle> m_style;
};

struct ImageProps {
    std::shared_ptr<ImageBuffer> source{};
    std::string src{""};
    std::string bmp_path{""};
    uint32_t max_dim{2048};
    bool auto_play{true};
    float width{0.0f};
    float height{0.0f};
    ImageStretch stretch{ImageStretch::Uniform};
    float corner_radius{0.0f};
    Color tint{1.0f, 1.0f, 1.0f, 1.0f};
    float opacity{1.0f};
    Color border_color{0.0f, 0.0f, 0.0f, 0.0f};
    float border_width{0.0f};
    std::function<std::unique_ptr<IImageStyle>()> style_factory;
    uintptr_t style_tag{0};
};

// SwiftUI / Flutter 风格流式链式 Image 组件
class Image : public FluentMixin<Image, RenderImage> {
public:
    Image() = default;
    explicit Image(std::string src) { m_props.src = std::move(src); }
    explicit Image(std::shared_ptr<ImageBuffer> source) { m_props.source = std::move(source); }

    KTUI_FLUENT_PROP(Image, m_props.source, source, std::shared_ptr<ImageBuffer>) ///< 图片路径或数据源
    KTUI_FLUENT_PROP(Image, m_props.src, src, std::string) ///< 图片文件本地路径
    KTUI_FLUENT_PROP(Image, m_props.bmp_path, bmp_path, std::string) ///< BMP 位图文件路径
    KTUI_FLUENT_PROP_NOEXCEPT(Image, m_props.max_dim, max_dim, uint32_t) ///< 加载大图时的最大边长限制（超出自动降采样）
    KTUI_FLUENT_PROP_NOEXCEPT(Image, m_props.auto_play, auto_play, bool) ///< GIF 动图加载后是否自动播放
    KTUI_FLUENT_PROP_NOEXCEPT(Image, m_props.width, width, float) ///< 显式宽度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Image, m_props.height, height, float) ///< 显式高度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Image, m_props.stretch, stretch, ImageStretch) ///< 图片在容器内的缩放与裁剪模式
    KTUI_FLUENT_PROP_NOEXCEPT(Image, m_props.corner_radius, corner_radius, float) ///< 统一圆角半径（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Image, m_props.tint, tint, Color) ///< 图像或矢量图标整体着色颜色
    KTUI_FLUENT_PROP_NOEXCEPT(Image, m_props.opacity, opacity, float) ///< 控件整体不透明度（0.0 ~ 1.0）
    KTUI_FLUENT_PROP_NOEXCEPT(Image, m_props.border_color, border_color, Color) ///< 边框颜色
    KTUI_FLUENT_PROP_NOEXCEPT(Image, m_props.border_width, border_width, float) ///< 边框描边宽度（逻辑像素）

    Image& size(float w, float h) & noexcept { m_props.width = w; m_props.height = h; return *this; } ///< 同时设置控件宽高或预设尺寸规格
    Image&& size(float w, float h) && noexcept { m_props.width = w; m_props.height = h; return std::move(*this); }
    Image& border(Color c, float w = 1.0f) & noexcept { m_props.border_color = c; m_props.border_width = w; return *this; } ///< 同时设置边框颜色与描边宽度
    Image&& border(Color c, float w = 1.0f) && noexcept { m_props.border_color = c; m_props.border_width = w; return std::move(*this); }

    // 方式 1: 按样式类型直接替换 (例如 Image("a.png").style<CustomImageStyle>())
    template<typename StyleT>
        requires std::derived_from<StyleT, IImageStyle>
    Image& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<IImageStyle> {
            return std::make_unique<StyleT>();
        };
        m_props.style_tag = style_type_tag<StyleT>();
        return *this;
    }

    template<typename StyleT>
        requires std::derived_from<StyleT, IImageStyle>
    Image&& style() && {
        return std::move(style<StyleT>());
    }

    // 方式 2: 传入带参数的自定义样式原型对象
    template<typename StyleT>
        requires std::derived_from<std::decay_t<StyleT>, IImageStyle>
    Image& style(StyleT&& proto) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        auto shared_proto = std::make_shared<std::decay_t<StyleT>>(std::forward<StyleT>(proto));
        m_props.style_factory = [shared_proto]() -> std::unique_ptr<IImageStyle> {
            return shared_proto->clone();
        };
        m_props.style_tag = next_instance_style_tag();
        return *this;
    }

    template<typename StyleT>
        requires std::derived_from<std::decay_t<StyleT>, IImageStyle>
    Image&& style(StyleT&& proto) && {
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

    ImageProps m_props;
};

class ImageWidget : public Widget {
public:
    explicit ImageWidget(const ImageProps& desc) : m_desc(desc) {}
    explicit ImageWidget(ImageProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~ImageWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderImage>();
        apply_style_to_node(node);
        apply(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto img = std::static_pointer_cast<RenderImage>(node)) {
            apply_style_to_node(img);
            apply(img);
        }
        apply_bindings(node);
    }

private:
    void apply_style_to_node(const std::shared_ptr<RenderImage>& node) {
        if (m_desc.style_factory && m_desc.style_tag != m_applied_style_tag) {
            node->set_style(m_desc.style_factory());
            m_applied_style_tag = m_desc.style_tag;
        }
    }

    void apply(const std::shared_ptr<RenderImage>& img) {
        if (m_desc.source) {
            img->set_source(m_desc.source);
        } else if (!m_desc.src.empty()) {
            img->set_source_file(m_desc.src, m_desc.max_dim);
        } else if (!m_desc.bmp_path.empty()) {
            img->set_source_file(m_desc.bmp_path, m_desc.max_dim);
        } else {
            img->set_source(nullptr);
        }
        img->set_auto_play(m_desc.auto_play);
        img->set_dimensions(m_desc.width, m_desc.height);
        img->set_stretch(m_desc.stretch);
        img->set_corner_radius(m_desc.corner_radius);
        img->set_tint(m_desc.tint);
        img->set_opacity(m_desc.opacity);
        img->set_border(m_desc.border_color, m_desc.border_width);
    }

    ImageProps m_desc;
    uintptr_t m_applied_style_tag{0};
};

inline Image::operator WidgetPtr() const& {
    return finalize_widget(make_widget<ImageWidget>(m_props));
}

inline Image::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<ImageWidget>(std::move(m_props)));
}

} // namespace ktui
