#include <ktui/widgets/info_badge/info_badge_style.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/svg_engine.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <cmath>

namespace ktui {

ResolvedInfoBadgeStyle InfoBadgeStyleResolver::resolve(const Theme& theme) noexcept {
    ResolvedInfoBadgeStyle style;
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

Color FluentInfoBadgeStyle::resolve_bg(InfoBadgeSeverity severity, const Theme& theme) noexcept {
    switch (severity) {
        case InfoBadgeSeverity::Attention:     return theme.colors.primary;
        case InfoBadgeSeverity::Informational: return theme.colors.info;
        case InfoBadgeSeverity::Success:       return theme.colors.success;
        case InfoBadgeSeverity::Caution:       return theme.colors.warning;
        case InfoBadgeSeverity::Critical:      return theme.colors.error;
    }
    return theme.colors.primary;
}

Vec2 FluentInfoBadgeStyle::measure(const InfoBadgeData& data,
                                   const BoxConstraints& constraints) const {
    if (data.value < 0 && data.svg_path.empty()) {
        return constraints.constrain(Vec2{10.0f, 10.0f});
    }
    if (!data.svg_path.empty() && data.value < 0) {
        return constraints.constrain(Vec2{18.0f, 18.0f});
    }
    std::string txt = data.formatted_text();
    float tw = TextMeasure::measure_width(txt, 11.0f);
    float w = std::max(18.0f, std::ceil(tw + 10.0f));
    return constraints.constrain(Vec2{w, 18.0f});
}

void FluentInfoBadgeStyle::paint(PaintContext& ctx,
                                 Vec2 size,
                                 const InfoBadgeData& data,
                                 const Theme& theme) {
    Color bg = resolve_bg(data.severity, theme);
    Color fg = (data.severity == InfoBadgeSeverity::Caution)
        ? Color{0.08f, 0.08f, 0.08f, 1.0f}
        : Color{1.0f, 1.0f, 1.0f, 1.0f};

    const float w = size.x;
    const float h = size.y;
    float radius = std::min(w, h) * 0.5f;
    ctx.draw_rect(Rect::from_xywh(0.0f, 0.0f, w, h), bg, radius, 0.0f);

    if (data.value >= 0) {
        std::string txt = data.formatted_text();
        Vec2 ts = TextMeasure::measure(txt, 11.0f);
        ctx.draw_text(txt,
                      PointF{std::round((w - ts.x) * 0.5f), std::round((h - ts.y) * 0.5f)},
                      11.0f, fg);
    } else if (!data.svg_path.empty()) {
        float isz = 10.0f;
        Rect ir = Rect::from_xywh(std::round((w - isz) * 0.5f), std::round((h - isz) * 0.5f), isz, isz);
        SvgEngine::draw_svg_path(ctx, data.svg_path, 24.0f, 24.0f, ir, fg);
    }
}

} // namespace ktui
