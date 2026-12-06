#include <ktui/widgets/person_picture/person_picture_style.hpp>
#include <ktui/presentation/text_measure.hpp>

#include <algorithm>
#include <cmath>

namespace ktui {

ResolvedPersonPictureStyle PersonPictureStyleResolver::resolve(const Theme& theme) noexcept {
    ResolvedPersonPictureStyle style;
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

Color FluentPersonPictureStyle::pick_palette_color(const std::string& seed) noexcept {
    static constexpr Color kPalette[6] = {
        Color{0.00f, 0.47f, 0.84f, 1.0f}, // Fluent Blue
        Color{0.06f, 0.56f, 0.45f, 1.0f}, // Teal
        Color{0.46f, 0.32f, 0.78f, 1.0f}, // Iris Purple
        Color{0.80f, 0.28f, 0.42f, 1.0f}, // Berry Rose
        Color{0.84f, 0.45f, 0.14f, 1.0f}, // Copper Orange
        Color{0.24f, 0.52f, 0.32f, 1.0f}  // Forest Green
    };
    size_t h = 2166136261u;
    for (unsigned char c : seed) { h ^= c; h *= 16777619u; }
    return kPalette[h % 6];
}

Color FluentPersonPictureStyle::presence_color(PersonPresence presence, const Theme& theme) noexcept {
    switch (presence) {
        case PersonPresence::Available: return theme.colors.success;
        case PersonPresence::Busy:      return theme.colors.error;
        case PersonPresence::Away:      return theme.colors.warning;
        case PersonPresence::Offline:   return Color{0.55f, 0.55f, 0.58f, 1.0f};
        default:                        return Color::transparent();
    }
}

Vec2 FluentPersonPictureStyle::measure(const PersonPictureData& data,
                                       const BoxConstraints& constraints,
                                       const Theme& /*theme*/) const {
    return constraints.constrain(Vec2{data.diameter, data.diameter});
}

void FluentPersonPictureStyle::paint(PaintContext& ctx,
                                     Vec2 size,
                                     const PersonPictureData& data,
                                     const Theme& theme) {
    const float d = std::min(size.x, size.y);
    const float r = d * 0.5f;
    const Rect avatar_rect = Rect::from_xywh(0.0f, 0.0f, d, d);

    if (data.image && data.image->valid()) {
        const float iw = static_cast<float>(data.image->width);
        const float ih = static_cast<float>(data.image->height);
        Rect uv{0.0f, 0.0f, 1.0f, 1.0f};
        if (iw > ih && iw > 0.0f) {
            const float ratio = ih / iw;
            uv.min_x = (1.0f - ratio) * 0.5f;
            uv.max_x = 1.0f - uv.min_x;
        } else if (ih > iw && ih > 0.0f) {
            const float ratio = iw / ih;
            uv.min_y = (1.0f - ratio) * 0.5f;
            uv.max_y = 1.0f - uv.min_y;
        }
        ctx.draw_image(data.image->cache_key, avatar_rect,
                       data.image->width, data.image->height, data.image->pixels.data(),
                       r, Color::white(), uv);
        Color rim = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.12f} : Color{0.0f, 0.0f, 0.0f, 0.08f};
        ctx.draw_rect(avatar_rect, rim, r, 1.0f);
    } else {
        Color bg = (data.custom_bg.a > 0.001f) ? data.custom_bg : pick_palette_color(data.display_name);
        ctx.draw_rect(avatar_rect, bg, r, 0.0f);

        float font_sz = std::clamp(d * 0.38f, 11.0f, 34.0f);
        Vec2 ts = TextMeasure::measure(data.initials, font_sz);
        ctx.draw_text(data.initials,
                      PointF{std::round((d - ts.x) * 0.5f), std::round((d - ts.y) * 0.5f)},
                      font_sz, Color{1.0f, 1.0f, 1.0f, 0.96f});
    }

    if (data.presence != PersonPresence::None) {
        float dot = std::clamp(d * 0.28f, 9.0f, 18.0f);
        float dx = d - dot;
        float dy = d - dot;
        Color ring = theme.is_dark
            ? Color{32.0f / 255.0f, 32.0f / 255.0f, 32.0f / 255.0f, 1.0f}
            : Color{248.0f / 255.0f, 248.0f / 255.0f, 248.0f / 255.0f, 1.0f};
        ctx.draw_rect(Rect::from_xywh(dx - 1.5f, dy - 1.5f, dot + 3.0f, dot + 3.0f),
                      ring, (dot + 3.0f) * 0.5f, 0.0f);
        ctx.draw_rect(Rect::from_xywh(dx, dy, dot, dot), presence_color(data.presence, theme), dot * 0.5f, 0.0f);
    }
}

} // namespace ktui
