#include <ktui/widgets/virtual_list/virtual_list_style.hpp>

#include <cmath>

namespace ktui {

ResolvedVirtualListStyle VirtualListStyleResolver::resolve(const Theme& theme) noexcept {
    ResolvedVirtualListStyle style;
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

Vec2 FluentVirtualListStyle::measure(const VirtualListStyleConfig& cfg,
                                     const BoxConstraints& constraints,
                                     const Theme&) const {
    const float w = (cfg.width > 0.0f)
        ? cfg.width
        : (std::isfinite(constraints.max_width) ? constraints.max_width : 360.0f);
    const float h = (cfg.height > 0.0f)
        ? cfg.height
        : (std::isfinite(constraints.max_height) ? constraints.max_height : 320.0f);
    return constraints.constrain(Vec2{w, h});
}

void FluentVirtualListStyle::paint_container(PaintContext& ctx,
                                             const Rect& bounds,
                                             const VirtualListStyleConfig&,
                                             const Theme& theme) {
    const Rect vp = Rect::from_xywh(0.0f, 0.0f, bounds.width(), bounds.height());
    ctx.draw_rect(vp, theme.colors.card_surface, 6.0f, 0.0f);
    ctx.draw_rect(vp, theme.colors.card_stroke, 6.0f, 1.0f);
}

} // namespace ktui
