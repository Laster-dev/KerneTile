#include <ktui/widgets/split_view/split_view_style.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <algorithm>
#include <cmath>

namespace ktui {

ResolvedSplitViewStyle SplitViewStyleResolver::resolve(const Theme& theme) noexcept {
    ResolvedSplitViewStyle style;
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

void FluentSplitViewStyle::paint_splitter_bar(PaintContext& ctx,
                                              Rect splitter_rect,
                                              bool vertical,
                                              bool hovered,
                                              bool dragging,
                                              bool draw_resting_hairline,
                                              const Theme& theme) {
    const auto resolved_style = SplitViewStyleResolver::resolve(theme);
    const bool active = hovered || dragging;

    if (draw_resting_hairline && !active) {
        Color hairline = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.08f} : Color{0.0f, 0.0f, 0.0f, 0.08f};
        if (vertical) {
            ctx.draw_rect(Rect::from_xywh(splitter_rect.min_x, std::round(splitter_rect.center().y),
                                          splitter_rect.width(), 1.0f), hairline, 0.0f, 0.0f);
        } else {
            ctx.draw_rect(Rect::from_xywh(std::round(splitter_rect.center().x), splitter_rect.min_y,
                                          1.0f, splitter_rect.height()), hairline, 0.0f, 0.0f);
        }
    }

    Color track_c = active
        ? Color{resolved_style.accent.r, resolved_style.accent.g, resolved_style.accent.b, dragging ? 0.22f : 0.12f}
        : Color::transparent();
    if (track_c.a > 0.001f) {
        ctx.draw_rect(splitter_rect, track_c, 3.0f, 0.0f);
    }

    Color pill_c = active
        ? resolved_style.accent
        : (theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.20f} : Color{0.0f, 0.0f, 0.0f, 0.20f});

    if (vertical) {
        float pill_w = std::min(36.0f, std::max(12.0f, splitter_rect.width() * 0.2f));
        float pill_h = active ? 3.0f : 2.0f;
        Rect pill = Rect::from_xywh(
            splitter_rect.min_x + (splitter_rect.width() - pill_w) * 0.5f,
            splitter_rect.min_y + (splitter_rect.height() - pill_h) * 0.5f,
            pill_w, pill_h);
        ctx.draw_rect(pill, pill_c, pill_h * 0.5f, 0.0f);
    } else {
        float pill_w = active ? 3.0f : 2.0f;
        float pill_h = std::min(36.0f, std::max(12.0f, splitter_rect.height() * 0.2f));
        Rect pill = Rect::from_xywh(
            splitter_rect.min_x + (splitter_rect.width() - pill_w) * 0.5f,
            splitter_rect.min_y + (splitter_rect.height() - pill_h) * 0.5f,
            pill_w, pill_h);
        ctx.draw_rect(pill, pill_c, pill_w * 0.5f, 0.0f);
    }
}

void FluentSplitViewStyle::paint_splitter(PaintContext& ctx,
                                          Rect splitter_rect,
                                          const SplitViewStyleConfig& config,
                                          const SplitViewInteractiveState& state,
                                          const Theme& theme) {
    paint_splitter_bar(ctx, splitter_rect, config.vertical, state.is_hovered,
                       state.is_dragging, config.draw_resting_hairline, theme);
}

} // namespace ktui
