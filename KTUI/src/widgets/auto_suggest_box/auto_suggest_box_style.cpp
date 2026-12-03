#include <ktui/widgets/auto_suggest_box/auto_suggest_box_style.hpp>

namespace ktui {

ResolvedAutoSuggestBoxStyle AutoSuggestBoxStyleResolver::resolve(const Theme& theme) noexcept {
    ResolvedAutoSuggestBoxStyle style;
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

} // namespace ktui
