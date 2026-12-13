#include <ktui/widgets/box/box_style.hpp>
#include <ktui/animation/motion_settings.hpp>
#include <algorithm>
#include <cmath>

namespace ktui {

ResolvedBoxStyle BoxStyleResolver::resolve(const Theme& theme) noexcept {
    ResolvedBoxStyle style;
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

std::unique_ptr<IBoxStyle> FluentBoxStyle::clone() const {
    auto copy = std::make_unique<FluentBoxStyle>();
    copy->set_tactile_press(m_tactile_press.enabled(), m_tactile_press_scale, m_tactile_tilt_shift);
    return copy;
}

void FluentBoxStyle::set_tactile_press(bool enabled, float press_scale, float tilt_shift) {
    m_tactile_press_scale = press_scale;
    m_tactile_tilt_shift = tilt_shift;
    m_tactile_press.set_tuning(press_scale, tilt_shift);
    m_tactile_press.set_enabled(enabled);
}

void FluentBoxStyle::on_pointer_enter(const BoxData& data, StyleHost& host) {
    const bool reveal_on = data.pointer_reveal && MotionSettings::effective_pointer_reveal_enabled();
    if (reveal_on || (data.theme_card && data.has_on_click)) {
        m_hover_spring.rebind(m_hover_spring.value(), m_hover_spring.velocity(), 1.0f);
        m_has_hover_tick = false;
        host.request_paint();
    }
    if (m_tactile_press.enabled()) {
        m_tactile_press.on_enter();
        host.request_paint();
    }
}

void FluentBoxStyle::on_pointer_hover(PointF local_pos, Vec2 box_size, const BoxData& data, StyleHost& host) {
    bool dirty = false;
    if (data.pointer_reveal && MotionSettings::effective_pointer_reveal_enabled()) {
        if (m_hover_spring.target() < 0.5f) {
            m_hover_spring.rebind(m_hover_spring.value(), m_hover_spring.velocity(), 1.0f);
            m_has_hover_tick = false;
            dirty = true;
        }
        if (!m_has_last_reveal_pos ||
            std::abs(local_pos.x - m_last_reveal_pos.x) >= 1.5f ||
            std::abs(local_pos.y - m_last_reveal_pos.y) >= 1.5f) {
            m_has_last_reveal_pos = true;
            m_last_reveal_pos = local_pos;
            dirty = true;
        }
    }
    if (m_tactile_press.enabled()) {
        if (m_tactile_press.on_move(local_pos, box_size)) {
            dirty = true;
        }
    }
    if (dirty) {
        host.request_paint();
    }
}

void FluentBoxStyle::on_pointer_down(PointF local_pos, Vec2 box_size, const BoxData& /*data*/, StyleHost& host) {
    if (m_tactile_press.enabled()) {
        m_tactile_press.on_down(local_pos, box_size);
        host.request_paint();
    }
}

void FluentBoxStyle::on_pointer_up(const BoxData& /*data*/, StyleHost& host) {
    if (m_tactile_press.enabled()) {
        m_tactile_press.on_up();
        host.request_paint();
    }
}

void FluentBoxStyle::on_pointer_exit(const BoxData& data, StyleHost& host) {
    m_has_last_reveal_pos = false;
    if (data.pointer_reveal || (data.theme_card && data.has_on_click)) {
        m_hover_spring.rebind(m_hover_spring.value(), m_hover_spring.velocity(), 0.0f);
        m_has_hover_tick = false;
        host.request_paint();
    }
    if (m_tactile_press.enabled()) {
        m_tactile_press.on_exit();
        host.request_paint();
    }
}

void FluentBoxStyle::on_pointer_cancel(const BoxData& data, StyleHost& host) {
    on_pointer_exit(data, host);
}

void FluentBoxStyle::reset_hover() {
    m_hover_spring.reset(0.0f);
    m_has_hover_tick = false;
    m_has_last_reveal_pos = false;
}

BoxPaintResult FluentBoxStyle::paint_background(
    PaintContext& context,
    const Rect& base_rect,
    float effective_corner_radius,
    const BoxData& data,
    const BoxInteractiveState& state,
    const Theme& theme,
    StyleHost& host) {
    if (m_tactile_press.update()) {
        host.request_paint();
    }
    if (data.pointer_reveal || (data.theme_card && data.has_on_click)) {
        if (!m_hover_spring.is_settled()) {
            const auto now = std::chrono::steady_clock::now();
            float dt = 1.0f / 60.0f;
            if (m_has_hover_tick) {
                dt = std::clamp(std::chrono::duration<float>(now - m_last_hover_tick).count(), 0.001f, 0.05f);
            }
            m_last_hover_tick = now;
            m_has_hover_tick = true;
            m_hover_spring.update(dt);
            if (!m_hover_spring.is_settled()) {
                host.request_paint();
            } else {
                m_has_hover_tick = false;
            }
        }
    }

    const bool tactile_active = m_tactile_press.is_active();
    if (!tactile_active && context.has_clip() &&
        base_rect.width() > 0.0f && base_rect.height() > 0.0f &&
        !context.is_rect_visible(base_rect, 64.0f)) {
        return BoxPaintResult{base_rect, effective_corner_radius, false, true};
    }

    const Rect paint_rect = tactile_active ? m_tactile_press.transform_rect(base_rect) : base_rect;
    const float eff_scale = tactile_active ? m_tactile_press.current_scale() : 1.0f;
    const float eff_radius = effective_corner_radius * eff_scale;
    const float r_tl = data.corner_radii ? ((*data.corner_radii)[0] * eff_scale) : eff_radius;
    const float r_tr = data.corner_radii ? ((*data.corner_radii)[1] * eff_scale) : eff_radius;
    const float r_br = data.corner_radii ? ((*data.corner_radii)[2] * eff_scale) : eff_radius;
    const float r_bl = data.corner_radii ? ((*data.corner_radii)[3] * eff_scale) : eff_radius;
    const float clip_radius = std::max({r_tl, r_tr, r_br, r_bl});
    const float hover_k = std::clamp(m_hover_spring.value(), 0.0f, 1.0f);
    const float press_k = m_tactile_press.enabled() ? std::clamp(m_tactile_press.press_amount(), 0.0f, 1.0f) : 0.0f;

    Color bg = data.background_color;
    Color bd = data.border_color;
    if (data.theme_card) {
        const float rest_a = theme.colors.card_surface.a;
        const float hover_a = theme.colors.card_surface_hover.a;
        const float press_a = theme.colors.card_surface_pressed.a;
        const float bg_a = press_k > 0.0f
            ? (rest_a + (press_a - rest_a) * press_k + (hover_a - rest_a) * hover_k * (1.0f - press_k))
            : (rest_a + (hover_a - rest_a) * hover_k);
        const float bd_rest = theme.colors.card_stroke.a;
        const float bd_hov = theme.colors.card_stroke_hover.a;
        const float bd_a = bd_rest + (bd_hov - bd_rest) * hover_k;
        bg = Color{1.0f, 1.0f, 1.0f, bg_a};
        bd = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, bd_a} : Color{0.0f, 0.0f, 0.0f, bd_a};
    }

    if (data.acrylic_grain) {
        Color grain_bg = (bg.a > 0.001f) ? bg : (theme.is_dark ? Color{0.12f, 0.14f, 0.18f, 0.56f} : Color{0.96f, 0.97f, 0.99f, 0.28f});
        context.draw_acrylic_panel(paint_rect, grain_bg, clip_radius, data.grain_amount, data.grain_scale);
    } else if (bg.a > 0.001f) {
        if (data.corner_radii) {
            context.draw_rounded_rect(paint_rect, bg, r_tl, r_tr, r_br, r_bl, 0.0f, Vec2{0.0f, 0.0f}, 0.0f);
        } else {
            context.draw_rect(paint_rect, bg, eff_radius, 0.0f);
        }
    }

    if (data.inset_shadow) {
        Color scol = (data.inset_color.a > 0.001f)
            ? data.inset_color
            : (theme.is_dark ? Color{0.0f, 0.0f, 0.0f, 0.45f} : Color{0.0f, 0.02f, 0.08f, 0.16f});
        context.draw_inset_shadow(paint_rect, scol, clip_radius, data.inset_blur, data.inset_spread, data.inset_offset);
    }
    if (data.directional_rim) {
        const float bw = (data.border_width > 0.0f) ? data.border_width : 1.0f;
        const float k = std::clamp(data.rim_intensity, 0.0f, 2.0f);
        if (k > 0.001f) {
            Color top_rim = theme.is_dark
                ? Color{1.0f, 1.0f, 1.0f, std::clamp(0.32f * k, 0.0f, 1.0f)}
                : Color{1.0f, 1.0f, 1.0f, std::clamp(0.85f * k, 0.0f, 1.0f)};
            Color bot_rim = theme.is_dark
                ? Color{0.0f, 0.0f, 0.0f, std::clamp(0.34f * k, 0.0f, 1.0f)}
                : Color{0.0f, 0.04f, 0.12f, std::clamp(0.14f * k, 0.0f, 1.0f)};
            const Vec2 light_dir = tactile_active ? m_tactile_press.tilted_light_dir() : data.rim_light_dir;
            context.draw_directional_rim(paint_rect, top_rim, bot_rim, clip_radius, bw, light_dir, data.rim_inner_glow);
        }
    } else if (data.border_width > 0.0f && bd.a > 0.001f) {
        if (!data.draw_bottom_border) {
            context.push_clip(paint_rect, 0.0f);
            Rect ext_rect{paint_rect.min_x, paint_rect.min_y, paint_rect.max_x, paint_rect.max_y + data.border_width + 2.0f};
            context.draw_rounded_rect(ext_rect, bd, r_tl, r_tr, 0.0f, 0.0f, 0.0f, Vec2{0.0f, 0.0f}, data.border_width);
            context.pop_clip();
        } else if (data.corner_radii) {
            context.draw_rounded_rect(paint_rect, bd, r_tl, r_tr, r_br, r_bl, 0.0f, Vec2{0.0f, 0.0f}, data.border_width);
        } else {
            context.draw_rect(paint_rect, bd, eff_radius, data.border_width);
        }
    }

    // Fluent 2 原生指针跟随柔光 Reveal（仅在悬停时柔和点亮表面与边框，零抖动）
    if (data.pointer_reveal && theme.resolve_pointer_reveal(std::nullopt) && hover_k > 0.005f) {
        const float radius = std::clamp(std::max(paint_rect.width(), paint_rect.height()) * 0.55f, 90.0f, 180.0f);
        const Color surf_glow = theme.is_dark
            ? Color{1.0f, 1.0f, 1.0f, 0.045f * hover_k}
            : Color{0.0f, 0.42f, 0.80f, 0.032f * hover_k};
        const Color edge_glow = theme.is_dark
            ? Color{1.0f, 1.0f, 1.0f, 0.22f * hover_k}
            : Color{0.0f, 0.42f, 0.80f, 0.22f * hover_k};
        context.draw_pointer_reveal_rounded(paint_rect, state.hover_pos, radius, surf_glow, edge_glow,
                                            r_tl, r_tr, r_br, r_bl, (data.border_width > 0.0f) ? data.border_width : 1.0f);
    }

    return BoxPaintResult{paint_rect, eff_radius, tactile_active, false};
}

} // namespace ktui
