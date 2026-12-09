#include <ktui/widgets/scroll_view/scroll_view_style.hpp>

namespace ktui {

ResolvedScrollViewStyle ScrollViewStyleResolver::resolve(const Theme& theme) noexcept {
    ResolvedScrollViewStyle style;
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

void FluentScrollViewStyle::push_content_clip(
    PaintContext& ctx,
    const Rect& viewport,
    const ScrollViewData& data,
    const SmoothScrollPhysics& physics) const {
    ScrollableController::push_feathered_clip_2d(
        ctx, viewport, 0.0f, physics, data.h_scroll_offset, data.h_max_scroll,
        data.edge_feather, data.feather_size);
}

void FluentScrollViewStyle::pop_content_clip(PaintContext& ctx) const {
    ctx.pop_clip();
}

void FluentScrollViewStyle::paint_overlay(
    PaintContext& ctx,
    const Rect& viewport,
    const ScrollViewData& /*data*/,
    ScrollableController& scroll,
    const Theme& theme,
    StyleHost& /*host*/) {
    ctx.push_clip(viewport, 0.0f);
    scroll.paint_scrollbar(ctx, theme);
    ctx.pop_clip();
}

} // namespace ktui
