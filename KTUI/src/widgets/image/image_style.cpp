#include <ktui/widgets/image/image_style.hpp>

#include <algorithm>

namespace ktui {

ResolvedImageStyle ImageStyleResolver::resolve(const Theme& theme) noexcept {
    ResolvedImageStyle style;
    style.background = theme.colors.background;
    style.surface = theme.colors.surface;
    style.border = theme.colors.border;
    style.text_primary = theme.colors.text_primary;
    style.text_secondary = theme.colors.text_secondary;
    style.accent = theme.colors.primary;
    style.hover_overlay = theme.colors.hover_overlay;
    style.active_overlay = theme.colors.active_overlay;
    style.focus_ring = theme.colors.focus_ring;
    style.corner_radius = theme.radii.md;
    style.font_size = theme.typography.base;
    style.padding = EdgeInsets(theme.spacing.xs, theme.spacing.md);
    return style;
}

Vec2 FluentImageStyle::measure(const ImageData& data,
                               const BoxConstraints& constraints,
                               const Theme& /*theme*/) const {
    float w = data.width;
    float h = data.height;
    if (w <= 0.0f && data.source && data.source->valid()) {
        w = static_cast<float>(data.source->width);
    }
    if (h <= 0.0f && data.source && data.source->valid()) {
        h = static_cast<float>(data.source->height);
    }
    if (w <= 0.0f) w = 64.0f;
    if (h <= 0.0f) h = 64.0f;
    return constraints.constrain(Vec2{w, h});
}

void FluentImageStyle::paint(PaintContext& ctx,
                             Vec2 size,
                             const ImageData& data,
                             const Theme& theme) {
    Rect box = Rect::from_xywh(0.0f, 0.0f, size.x, size.y);
    if (box.width() <= 0.5f || box.height() <= 0.5f) return;

    if (!data.source || !data.source->valid()) {
        ctx.draw_rect(box, theme.colors.surface_variant, data.corner_radius, 0.0f);
        if (data.border_width > 0.0f && data.border_color.a > 0.001f) {
            ctx.draw_rect(box, data.border_color, data.corner_radius, data.border_width);
        }
        return;
    }

    const float img_w = static_cast<float>(data.source->width);
    const float img_h = static_cast<float>(data.source->height);
    const float box_w = box.width();
    const float box_h = box.height();

    Rect dst = box;
    Rect uv{0.0f, 0.0f, 1.0f, 1.0f};

    switch (data.stretch) {
        case ImageStretch::Fill:
            break;
        case ImageStretch::Uniform: {
            float scale = std::min(box_w / img_w, box_h / img_h);
            float dw = img_w * scale;
            float dh = img_h * scale;
            dst = Rect::from_xywh(box.min_x + (box_w - dw) * 0.5f,
                                  box.min_y + (box_h - dh) * 0.5f, dw, dh);
            break;
        }
        case ImageStretch::UniformToFill: {
            float img_aspect = img_w / img_h;
            float box_aspect = box_w / box_h;
            if (img_aspect > box_aspect) {
                float vis_u = box_aspect / img_aspect;
                float pad_u = (1.0f - vis_u) * 0.5f;
                uv = Rect{pad_u, 0.0f, 1.0f - pad_u, 1.0f};
            } else if (img_aspect < box_aspect) {
                float vis_v = img_aspect / box_aspect;
                float pad_v = (1.0f - vis_v) * 0.5f;
                uv = Rect{0.0f, pad_v, 1.0f, 1.0f - pad_v};
            }
            break;
        }
        case ImageStretch::None: {
            float dw = std::min(img_w, box_w);
            float dh = std::min(img_h, box_h);
            dst = Rect::from_xywh(box.min_x + (box_w - dw) * 0.5f,
                                  box.min_y + (box_h - dh) * 0.5f, dw, dh);
            if (img_w > box_w) {
                float vis_u = box_w / img_w;
                float pad_u = (1.0f - vis_u) * 0.5f;
                uv.min_x = pad_u;
                uv.max_x = 1.0f - pad_u;
            }
            if (img_h > box_h) {
                float vis_v = box_h / img_h;
                float pad_v = (1.0f - vis_v) * 0.5f;
                uv.min_y = pad_v;
                uv.max_y = 1.0f - pad_v;
            }
            break;
        }
    }

    Color effective_tint = data.tint;
    effective_tint.a *= data.opacity;
    if (effective_tint.a > 0.001f) {
        const uint64_t draw_key = data.source->cache_key;
        const uint8_t* draw_pixels = data.source->pixels.data();
        uint32_t frame_rev = 0;
        if (!data.source->frames.empty()) {
            size_t fi = (data.frame_index < data.source->frames.size()) ? data.frame_index : 0u;
            const auto& f = data.source->frames[fi];
            draw_pixels = f.pixels.data();
            frame_rev = static_cast<uint32_t>(fi);
        }
        if (draw_pixels) {
            ctx.draw_image(draw_key, dst, data.source->width, data.source->height,
                           draw_pixels, data.corner_radius, effective_tint, uv, frame_rev);
        }
    }

    if (data.border_width > 0.0f && data.border_color.a > 0.001f) {
        ctx.draw_rect(dst, data.border_color, data.corner_radius, data.border_width);
    }
}

} // namespace ktui
