#include <ktui/widgets/number_box/number_box_style.hpp>
#include <ktui/widgets/common/fluent_icons.hpp>

#include <algorithm>
#include <cmath>

namespace ktui {

ResolvedNumberBoxStyle NumberBoxStyleResolver::resolve(const Theme& theme) noexcept {
    ResolvedNumberBoxStyle style;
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

NumberBoxLayoutMetrics FluentNumberBoxStyle::layout(
    const NumberBoxData& data,
    const BoxConstraints& constraints,
    const Theme& /*theme*/) const {
    NumberBoxLayoutMetrics m;
    float w = (data.width > 0.0f) ? data.width : 180.0f;
    m.header_height = data.header.empty() ? 0.0f : 22.0f;
    m.size = constraints.constrain(Vec2{w, m.header_height + 32.0f});
    m.input_height = std::max(28.0f, m.size.y - m.header_height);
    m.box_rect = Rect::from_xywh(0.0f, m.header_height, m.size.x, m.input_height);
    float half_h = std::floor((m.box_rect.height() - 4.0f) * 0.5f);
    m.up_button_rect = Rect::from_xywh(m.box_rect.max_x - 28.0f, m.box_rect.min_y + 2.0f, 25.0f, half_h);
    m.down_button_rect = Rect::from_xywh(m.box_rect.max_x - 28.0f, m.box_rect.min_y + 2.0f + half_h, 25.0f, half_h);
    return m;
}

void FluentNumberBoxStyle::paint_header(PaintContext& ctx,
                                        Vec2 /*size*/,
                                        const NumberBoxData& data,
                                        const NumberBoxInteractiveState& state,
                                        const Theme& theme) {
    if (data.header.empty()) return;
    Color text_col = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, state.is_disabled ? 0.36f : 0.96f}
                                   : Color{0.0f, 0.0f, 0.0f, state.is_disabled ? 0.36f : 0.90f};
    ctx.draw_text(data.header, PointF{0.0f, 2.0f}, 13.0f, text_col);
}

void FluentNumberBoxStyle::paint_spin_buttons(PaintContext& ctx,
                                              const NumberBoxLayoutMetrics& metrics,
                                              const NumberBoxData& /*data*/,
                                              const NumberBoxInteractiveState& state,
                                              const Theme& theme) {
    if (!state.spin_visible) return;
    Rect box = metrics.box_rect;
    Rect up_r = metrics.up_button_rect;
    Rect dn_r = metrics.down_button_rect;
    Color div = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.08f} : Color{0.0f, 0.0f, 0.0f, 0.08f};
    ctx.draw_rect(Rect::from_xywh(up_r.min_x - 1.0f, box.min_y + 4.0f, 1.0f, box.height() - 8.0f), div, 0.0f, 0.0f);

    auto paint_spin = [&](Rect r, NumberBoxSpinPart part, bool at_limit, const char* svg) {
        bool hov = (state.hover_spin == part && !at_limit);
        bool prs = (state.press_spin == part && !at_limit);
        float r_top = (part == NumberBoxSpinPart::Up) ? 4.0f : 0.0f;
        float r_bot = (part == NumberBoxSpinPart::Down) ? 4.0f : 0.0f;
        if (prs) {
            Color bg = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.09f} : Color{0.0f, 0.0f, 0.0f, 0.06f};
            ctx.draw_rounded_rect(r, bg, r_top, r_top, r_bot, r_bot);
        } else if (hov) {
            Color bg = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.06f} : Color{0.0f, 0.0f, 0.0f, 0.04f};
            ctx.draw_rounded_rect(r, bg, r_top, r_top, r_bot, r_bot);
        }
        Color ic = theme.is_dark
            ? Color{1.0f, 1.0f, 1.0f, at_limit ? 0.25f : 0.80f}
            : Color{0.0f, 0.0f, 0.0f, at_limit ? 0.25f : 0.72f};
        fluent_icons::draw_centered(ctx, svg, r, 11.0f, ic);
    };

    paint_spin(up_r, NumberBoxSpinPart::Up, state.at_max, fluent_icons::kChevronUp);
    paint_spin(dn_r, NumberBoxSpinPart::Down, state.at_min, fluent_icons::kChevronDown);
}

} // namespace ktui
