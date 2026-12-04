#pragma once

#include "image_data.hpp"
#include "image_style.hpp"
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace ktui {

// 彩色位图渲染节点 (RenderImage)
class RenderImage : public RenderBox {
public:
    RenderImage() noexcept = default;
    ~RenderImage() override = default;

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_source(std::shared_ptr<ImageBuffer> src);

    // 按路径加载 PNG / JPEG / BMP / GIF (自动去重缓存，路径不变时不重复解码)
    void set_source_file(const std::string& path, uint32_t max_dim = 2048);

    void set_auto_play(bool play) {
        if (m_auto_play != play) {
            m_auto_play = play;
            m_last_frame_time = std::chrono::steady_clock::now();
            mark_needs_paint();
        }
    }

    [[nodiscard]] bool auto_play() const noexcept { return m_auto_play; }

    [[nodiscard]] const std::shared_ptr<ImageBuffer>& source() const noexcept { return m_source; }

    void set_dimensions(float w, float h) {
        if (std::abs(m_width - w) > 0.001f || std::abs(m_height - h) > 0.001f) {
            m_width = w;
            m_height = h;
            mark_needs_layout();
        }
    }

    void set_stretch(ImageStretch s) {
        if (m_stretch != s) {
            m_stretch = s;
            mark_needs_paint();
        }
    }

    void set_corner_radius(float r) {
        if (std::abs(m_corner_radius - r) > 0.001f) {
            m_corner_radius = std::max(0.0f, r);
            mark_needs_paint();
        }
    }

    void set_tint(Color c) {
        if (m_tint != c) {
            m_tint = c;
            mark_needs_paint();
        }
    }

    void set_opacity(float op) {
        float clamped = std::clamp(op, 0.0f, 1.0f);
        if (std::abs(m_opacity - clamped) > 0.001f) {
            m_opacity = clamped;
            mark_needs_paint();
        }
    }

    void set_border(Color color, float width) {
        if (m_border_color != color || std::abs(m_border_width - width) > 0.001f) {
            m_border_color = color;
            m_border_width = std::max(0.0f, width);
            mark_needs_paint();
        }
    }

    void perform_layout() override;

    void paint(PaintContext& ctx) override;

private:
    std::shared_ptr<ImageBuffer> m_source{};
    std::string m_source_path{};
    uint32_t m_source_max_dim{2048};
    size_t m_frame_index{0};
    std::chrono::steady_clock::time_point m_last_frame_time{};
    bool m_auto_play{true};
    float m_width{0.0f};
    float m_height{0.0f};
    ImageStretch m_stretch{ImageStretch::Uniform};
    float m_corner_radius{0.0f};
    Color m_tint{1.0f, 1.0f, 1.0f, 1.0f};
    float m_opacity{1.0f};
    Color m_border_color{0.0f, 0.0f, 0.0f, 0.0f};
    float m_border_width{0.0f};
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
};

// SwiftUI / Flutter 风格流式链式 Image 组件
class Image : public FluentMixin<Image, RenderImage> {
public:
    Image() = default;
    explicit Image(std::string src) { m_props.src = std::move(src); }
    explicit Image(std::shared_ptr<ImageBuffer> source) { m_props.source = std::move(source); }

    KTUI_FLUENT_PROP(Image, m_props.source, source, std::shared_ptr<ImageBuffer>)
    KTUI_FLUENT_PROP(Image, m_props.src, src, std::string)
    KTUI_FLUENT_PROP(Image, m_props.bmp_path, bmp_path, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(Image, m_props.max_dim, max_dim, uint32_t)
    KTUI_FLUENT_PROP_NOEXCEPT(Image, m_props.auto_play, auto_play, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Image, m_props.width, width, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Image, m_props.height, height, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Image, m_props.stretch, stretch, ImageStretch)
    KTUI_FLUENT_PROP_NOEXCEPT(Image, m_props.corner_radius, corner_radius, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Image, m_props.tint, tint, Color)
    KTUI_FLUENT_PROP_NOEXCEPT(Image, m_props.opacity, opacity, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Image, m_props.border_color, border_color, Color)
    KTUI_FLUENT_PROP_NOEXCEPT(Image, m_props.border_width, border_width, float)

    Image& size(float w, float h) & noexcept { m_props.width = w; m_props.height = h; return *this; }
    Image&& size(float w, float h) && noexcept { m_props.width = w; m_props.height = h; return std::move(*this); }
    Image& border(Color c, float w = 1.0f) & noexcept { m_props.border_color = c; m_props.border_width = w; return *this; }
    Image&& border(Color c, float w = 1.0f) && noexcept { m_props.border_color = c; m_props.border_width = w; return std::move(*this); }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    ImageProps m_props;
};

class ImageWidget : public Widget {
public:
    explicit ImageWidget(const ImageProps& desc) : m_desc(desc) {}
    explicit ImageWidget(ImageProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~ImageWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderImage>();
        apply(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto img = std::static_pointer_cast<RenderImage>(node)) {
            apply(img);
        }
        apply_bindings(node);
    }

private:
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
};

inline Image::operator WidgetPtr() const& {
    return finalize_widget(make_widget<ImageWidget>(m_props));
}

inline Image::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<ImageWidget>(std::move(m_props)));
}
} // namespace ktui
 // namespace ktui
