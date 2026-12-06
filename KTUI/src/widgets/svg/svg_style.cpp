#include <ktui/widgets/svg/svg_style.hpp>
#include <ktui/presentation/svg_engine.hpp>

#include <algorithm>

namespace ktui {

ResolvedSvgStyle SvgStyleResolver::resolve(const Theme& theme) noexcept {
    ResolvedSvgStyle style;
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

Vec2 FluentSvgStyle::measure(const SvgData& data,
                             const BoxConstraints& constraints,
                             const Theme& /*theme*/) const {
    return constraints.constrain(Vec2{data.width, data.height});
}

void FluentSvgStyle::paint(PaintContext& ctx,
                           Vec2 size,
                           const SvgData& data,
                           const Theme& theme) {
    const Color draw_col = (data.tint.a < 0.0f) ? theme.colors.text_primary : data.tint;
    if (!data.preserve_color && draw_col.a <= 0.001f) return;

    Rect r = Rect::from_xywh(0.0f, 0.0f, size.x, size.y);
    if (!data.xml.empty()) {
        if (data.preserve_color) {
            const float opacity = (data.tint.a >= 0.0f) ? std::clamp(data.tint.a, 0.0f, 1.0f) : 1.0f;
            SvgEngine::draw_svg_xml_color(ctx, data.xml, r, opacity);
        } else {
            SvgEngine::draw_svg_xml(ctx, data.xml, r, draw_col, data.rotation);
        }
    } else if (!data.path.empty()) {
        SvgEngine::draw_svg_path(ctx, data.path, data.viewbox, data.viewbox, r, draw_col, data.stroke_width, data.fill, data.rotation);
    } else if (!data.src.empty()) {
        if (data.preserve_color) {
            const float opacity = (data.tint.a >= 0.0f) ? std::clamp(data.tint.a, 0.0f, 1.0f) : 1.0f;
            SvgEngine::draw_svg_file_color(ctx, data.src, r, opacity);
        } else {
            SvgEngine::draw_svg_file(ctx, data.src, r, draw_col, data.rotation);
        }
    }
}

} // namespace ktui
