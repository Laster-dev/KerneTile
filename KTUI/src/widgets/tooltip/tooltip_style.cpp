#include <ktui/widgets/tooltip/tooltip_style.hpp>
#include <ktui/presentation/text_measure.hpp>

#include <algorithm>
#include <cmath>

namespace ktui {

ResolvedTooltipStyle TooltipStyleResolver::resolve(const Theme& theme) noexcept {
    ResolvedTooltipStyle style;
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

Vec2 FluentTooltipStyle::measure(const TooltipData& data, const Theme& /*theme*/) const {
    if (data.text.empty()) return Vec2{0.0f, 0.0f};
    constexpr float kMaxContentW = 300.0f;
    const auto lines = TextMeasure::wrap_lines(data.text, kFontSize, kMaxContentW);
    if (lines.size() <= 1u) {
        Vec2 ts = TextMeasure::measure(data.text, kFontSize);
        float w = std::clamp(std::ceil(ts.x + 20.0f), 32.0f, 320.0f);
        float h = std::max(26.0f, std::ceil(ts.y + 10.0f));
        return Vec2{w, h};
    }
    float max_line_w = 0.0f;
    float single_h = 15.0f;
    for (const auto& line : lines) {
        Vec2 ls = TextMeasure::measure(line, kFontSize);
        max_line_w = std::max(max_line_w, ls.x);
        single_h = std::max(single_h, ls.y);
    }
    const float line_h = std::max(16.0f, std::ceil(single_h * 1.15f));
    float w = std::clamp(std::ceil(max_line_w + 20.0f), 32.0f, 320.0f);
    float h = std::max(26.0f, std::ceil(static_cast<float>(lines.size()) * line_h + 10.0f));
    return Vec2{w, h};
}

void FluentTooltipStyle::paint(PaintContext& ctx,
                               Vec2 size,
                               const TooltipData& data,
                               const TooltipInteractiveState& /*state*/,
                               const Theme& theme,
                               StyleHost& host) {
    auto st = m_surface.tick(0.11f);
    if (st.animating) host.request_paint();

    const auto resolved_style = TooltipStyleResolver::resolve(theme);
    const float alpha = st.alpha;
    Rect r = Rect::from_xywh(0.0f, 0.0f, size.x, size.y);

    ctx.draw_elevation_shadow(r, 4.0f, theme.is_dark, 14.0f, alpha);
    Color bg = theme.colors.flyout_surface;
    bg.a *= alpha;
    Color stroke = theme.colors.flyout_stroke;
    stroke.a *= alpha;
    Color fg = resolved_style.text_primary;
    fg.a *= alpha;

    ctx.draw_backdrop_blur(r, bg, 4.0f, 32.0f);
    ctx.draw_rect(r, stroke, 4.0f, 1.0f);

    const float content_w = std::max(12.0f, size.x - 20.0f);
    const auto lines = TextMeasure::wrap_lines(data.text, kFontSize, content_w);
    ctx.push_clip(Rect::from_xywh(8.0f, 2.0f, std::max(0.0f, size.x - 16.0f), std::max(0.0f, size.y - 4.0f)), 0.0f);
    if (lines.size() <= 1u) {
        Vec2 ts = TextMeasure::measure(data.text, kFontSize);
        ctx.draw_text(data.text, PointF{10.0f, std::round((size.y - ts.y) * 0.5f)}, kFontSize, fg);
    } else {
        float single_h = 15.0f;
        for (const auto& line : lines) {
            single_h = std::max(single_h, TextMeasure::measure(line, kFontSize).y);
        }
        const float line_h = std::max(16.0f, std::ceil(single_h * 1.15f));
        const float total_h = static_cast<float>(lines.size()) * line_h;
        float y = std::round((size.y - total_h) * 0.5f);
        for (const auto& line : lines) {
            if (!line.empty()) {
                ctx.draw_text(line, PointF{10.0f, std::round(y)}, kFontSize, fg);
            }
            y += line_h;
        }
    }
    ctx.pop_clip();
}

} // namespace ktui
