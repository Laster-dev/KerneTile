#include <ktui/widgets/dropdown_button/dropdown_button_style.hpp>

#include <algorithm>
#include <cmath>

namespace ktui {

ResolvedDropdownButtonStyle DropdownButtonStyleResolver::resolve(const Theme& theme) noexcept {
    ResolvedDropdownButtonStyle style;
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

void FluentDropDownButtonStyle::paint_chevron(PaintContext& ctx,
                                              const Rect& bounds,
                                              Color fg,
                                              bool icon_only,
                                              bool pressed_or_open,
                                              const Theme&) {
    const float cx = std::round(bounds.width() - (icon_only ? 13.5f : 14.5f));
    const float cy = std::round(bounds.height() * 0.5f) + (pressed_or_open ? 1.0f : 0.0f);
    ctx.draw_line(PointF{cx - 3.6f, cy - 1.8f}, PointF{cx, cy + 1.8f}, fg, 1.25f);
    ctx.draw_line(PointF{cx, cy + 1.8f}, PointF{cx + 3.6f, cy - 1.8f}, fg, 1.25f);
}

void FluentSplitButtonStyle::paint_chrome(PaintContext& ctx,
                                          const Rect& bounds,
                                          float split_x,
                                          const ResolvedButtonStyle& main_style,
                                          Color drop_fg,
                                          bool accent,
                                          bool disabled,
                                          bool any_pressed,
                                          bool drop_pressed_or_open,
                                          const Theme& theme) {
    const float w = bounds.width();
    const float h = bounds.height();
    const Rect full_r = Rect::from_xywh(0.0f, 0.0f, w, h);

    if (main_style.border.a > 0.001f) {
        ctx.draw_rect(full_r, main_style.border, 4.0f, 1.0f);
    }
    if (!disabled && main_style.elevation_edge.a > 0.001f && !any_pressed) {
        const float ey = main_style.elevation_on_top ? 0.0f : (h - 1.0f);
        ctx.draw_rect(Rect::from_xywh(3.0f, ey, std::max(0.0f, w - 6.0f), 1.0f),
                      main_style.elevation_edge, 0.0f, 0.0f);
    }

    const Color div = accent
        ? (theme.is_dark ? Color{0.0f, 0.0f, 0.0f, disabled ? 0.12f : 0.24f}
                         : Color{1.0f, 1.0f, 1.0f, disabled ? 0.16f : 0.30f})
        : (theme.is_dark ? Color{1.0f, 1.0f, 1.0f, disabled ? 0.05f : 0.11f}
                         : Color{0.0f, 0.0f, 0.0f, disabled ? 0.05f : 0.10f});
    ctx.draw_rect(Rect::from_xywh(split_x, 1.0f, 1.0f, std::max(0.0f, h - 2.0f)), div, 0.0f, 0.0f);

    const float cx = std::round(split_x + (w - split_x) * 0.5f);
    const float cy = std::round(h * 0.5f) + (drop_pressed_or_open ? 1.0f : 0.0f);
    ctx.draw_line(PointF{cx - 3.6f, cy - 1.8f}, PointF{cx, cy + 1.8f}, drop_fg, 1.25f);
    ctx.draw_line(PointF{cx, cy + 1.8f}, PointF{cx + 3.6f, cy - 1.8f}, drop_fg, 1.25f);
}

} // namespace ktui
