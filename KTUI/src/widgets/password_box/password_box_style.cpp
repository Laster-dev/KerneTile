#include <ktui/widgets/password_box/password_box_style.hpp>
#include <ktui/widgets/common/fluent_icons.hpp>

#include <algorithm>

namespace ktui {

ResolvedPasswordBoxStyle PasswordBoxStyleResolver::resolve(const Theme& theme) noexcept {
    ResolvedPasswordBoxStyle style;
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

PasswordBoxLayoutMetrics FluentPasswordBoxStyle::layout(
    const PasswordBoxData& data,
    const BoxConstraints& constraints,
    const Theme& /*theme*/) const {
    PasswordBoxLayoutMetrics m;
    float w = (data.width > 0.0f) ? data.width : 240.0f;
    m.header_height = data.header.empty() ? 0.0f : 22.0f;
    m.size = constraints.constrain(Vec2{w, m.header_height + 32.0f});
    m.input_height = std::max(28.0f, m.size.y - m.header_height);
    m.eye_button_rect = Rect::from_xywh(m.size.x - 30.0f, m.header_height + 3.0f, 26.0f, std::max(0.0f, m.input_height - 6.0f));
    return m;
}

void FluentPasswordBoxStyle::paint_header(PaintContext& ctx,
                                          Vec2 /*size*/,
                                          const PasswordBoxData& data,
                                          const PasswordBoxInteractiveState& state,
                                          const Theme& theme) {
    if (data.header.empty()) return;
    Color text_col = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, state.is_disabled ? 0.36f : 0.96f}
                                   : Color{0.0f, 0.0f, 0.0f, state.is_disabled ? 0.36f : 0.90f};
    ctx.draw_text(data.header, PointF{0.0f, 2.0f}, 13.0f, text_col);
}

void FluentPasswordBoxStyle::paint_reveal_button(PaintContext& ctx,
                                                 const Rect& er,
                                                 const PasswordBoxData& /*data*/,
                                                 const PasswordBoxInteractiveState& state,
                                                 const Theme& theme) {
    if (!state.has_reveal_button) return;
    const auto resolved_style = PasswordBoxStyleResolver::resolve(theme);
    if (state.is_peeking) {
        Color bg_p = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.09f} : Color{0.0f, 0.0f, 0.0f, 0.06f};
        ctx.draw_rect(er, bg_p, 4.0f, 0.0f);
    } else if (state.is_eye_hovered) {
        Color bg_h = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.06f} : Color{0.0f, 0.0f, 0.0f, 0.04f};
        ctx.draw_rect(er, bg_h, 4.0f, 0.0f);
    }
    Color ic = state.is_peeking
        ? resolved_style.accent
        : (theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.78f} : Color{0.0f, 0.0f, 0.0f, 0.68f});
    fluent_icons::draw_centered(ctx, fluent_icons::kEye, er, 15.0f, ic);
}

} // namespace ktui
