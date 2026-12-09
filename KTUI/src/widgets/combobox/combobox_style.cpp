#include <ktui/widgets/combobox/combobox_style.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/widgets/scroll/scrollbar.hpp>

#include <algorithm>
#include <cmath>

namespace ktui {

ResolvedComboBoxStyle ComboBoxStyleResolver::resolve(const ComboBoxStyleConfig& cfg,
                                                     const ComboBoxInteractiveState& state,
                                                     const Theme& theme) {
    ResolvedComboBoxStyle style;
    style.height = cfg.height > 0.0f ? cfg.height : 32.0f;
    style.item_height = cfg.item_height > 0.0f ? cfg.item_height : 32.0f;
    style.font_size = cfg.font_size > 0.0f ? cfg.font_size : 13.0f;

    if (theme.is_dark) {
        if (state.is_pressed || state.is_open) {
            style.background = Color{1.0f, 1.0f, 1.0f, 0.033f};
        } else if (state.is_hovered) {
            style.background = Color{1.0f, 1.0f, 1.0f, 0.084f};
        } else {
            style.background = Color{1.0f, 1.0f, 1.0f, 0.060f};
        }

        style.border             = Color{1.0f, 1.0f, 1.0f, 0.085f};
        style.bottom_border      = Color{1.0f, 1.0f, 1.0f, 0.14f};
        style.text               = Color{1.0f, 1.0f, 1.0f, 0.96f};
        style.placeholder_text   = Color{1.0f, 1.0f, 1.0f, 0.56f};
        style.chevron            = Color{1.0f, 1.0f, 1.0f, 0.78f};

        style.popup_bg           = Color{44.0f / 255.0f, 44.0f / 255.0f, 44.0f / 255.0f, 0.74f};
        style.popup_border       = Color{1.0f, 1.0f, 1.0f, 0.09f};
        style.popup_shadow       = Color{0.0f, 0.0f, 0.0f, 0.34f};

        style.item_hover_bg      = Color{1.0f, 1.0f, 1.0f, 0.0605f};
        style.item_selected_bg   = Color{1.0f, 1.0f, 1.0f, 0.0605f};
        style.item_pressed_bg    = Color{1.0f, 1.0f, 1.0f, 0.0419f};
        style.item_text          = Color{1.0f, 1.0f, 1.0f, 0.96f};
        style.item_disabled_text = Color{1.0f, 1.0f, 1.0f, 0.36f};
        style.accent_pill        = Color{96.0f / 255.0f, 205.0f / 255.0f, 255.0f / 255.0f, 1.0f};
        style.scrollbar_thumb    = Color{1.0f, 1.0f, 1.0f, 0.38f};
    } else {
        if (state.is_pressed || state.is_open) {
            style.background = Color{249.0f / 255.0f, 249.0f / 255.0f, 249.0f / 255.0f, 0.35f};
        } else if (state.is_hovered) {
            style.background = Color{249.0f / 255.0f, 249.0f / 255.0f, 249.0f / 255.0f, 0.58f};
        } else {
            style.background = Color{1.0f, 1.0f, 1.0f, 0.75f};
        }

        style.border             = Color{0.0f, 0.0f, 0.0f, 0.08f};
        style.bottom_border      = Color{0.0f, 0.0f, 0.0f, 0.16f};
        style.text               = Color{0.0f, 0.0f, 0.0f, 0.895f};
        style.placeholder_text   = Color{0.0f, 0.0f, 0.0f, 0.56f};
        style.chevron            = Color{0.0f, 0.0f, 0.0f, 0.65f};

        style.popup_bg           = Color{252.0f / 255.0f, 252.0f / 255.0f, 252.0f / 255.0f, 0.80f};
        style.popup_border       = Color{0.0f, 0.0f, 0.0f, 0.08f};
        style.popup_shadow       = Color{0.0f, 0.0f, 0.0f, 0.14f};

        style.item_hover_bg      = Color{0.0f, 0.0f, 0.0f, 0.038f};
        style.item_selected_bg   = Color{0.0f, 0.0f, 0.0f, 0.045f};
        style.item_pressed_bg    = Color{0.0f, 0.0f, 0.0f, 0.025f};
        style.item_text          = Color{0.0f, 0.0f, 0.0f, 0.895f};
        style.item_disabled_text = Color{0.0f, 0.0f, 0.0f, 0.36f};
        style.accent_pill        = Color{0.0f, 95.0f / 255.0f, 184.0f / 255.0f, 1.0f};
        style.scrollbar_thumb    = Color{0.0f, 0.0f, 0.0f, 0.32f};
    }

    if (state.is_disabled) {
        if (theme.is_dark) {
            style.background       = Color{1.0f, 1.0f, 1.0f, 0.04f};
            style.border           = Color{1.0f, 1.0f, 1.0f, 0.05f};
            style.bottom_border    = Color::transparent();
            style.text             = Color{1.0f, 1.0f, 1.0f, 0.36f};
            style.placeholder_text = Color{1.0f, 1.0f, 1.0f, 0.30f};
            style.chevron          = Color{1.0f, 1.0f, 1.0f, 0.30f};
        } else {
            style.background       = Color{249.0f / 255.0f, 249.0f / 255.0f, 249.0f / 255.0f, 0.30f};
            style.border           = Color{0.0f, 0.0f, 0.0f, 0.06f};
            style.bottom_border    = Color::transparent();
            style.text             = Color{0.0f, 0.0f, 0.0f, 0.36f};
            style.placeholder_text = Color{0.0f, 0.0f, 0.0f, 0.30f};
            style.chevron          = Color{0.0f, 0.0f, 0.0f, 0.30f};
        }
    }

    return style;
}

void FluentComboBoxStyle::on_event(const ComboBoxStyleEvent& ev,
                                   const ComboBoxData&,
                                   const ComboBoxInteractiveState& state,
                                   const ComboBoxStyleConfig& cfg,
                                   const Theme& theme,
                                   StyleHost& host) {
    switch (ev.kind) {
        case ComboBoxStyleEvent::Kind::PointerHover:
            if (!state.is_disabled && !ev.is_touch && theme.resolve_pointer_reveal(cfg.enable_pointer_reveal)) {
                m_reveal_pos = ev.local_pos;
                m_reveal_active = true;
                host.request_paint();
            }
            break;
        case ComboBoxStyleEvent::Kind::PointerExit:
        case ComboBoxStyleEvent::Kind::PointerCancel:
            m_reveal_active = false;
            m_last_anim_time = std::chrono::steady_clock::now();
            host.request_paint();
            break;
        case ComboBoxStyleEvent::Kind::StateReset:
            if (state.is_disabled || !theme.resolve_pointer_reveal(cfg.enable_pointer_reveal)) {
                m_reveal_active = false;
            }
            m_last_anim_time = std::chrono::steady_clock::now();
            host.request_paint();
            break;
        case ComboBoxStyleEvent::Kind::InteractionChanged:
        case ComboBoxStyleEvent::Kind::OpenChanged:
            m_last_anim_time = std::chrono::steady_clock::now();
            host.request_paint();
            break;
    }
}

void FluentComboBoxStyle::update_animations(const ComboBoxInteractiveState& state, StyleHost& host) {
    const auto now = std::chrono::steady_clock::now();
    const float target_open = state.is_open ? 1.0f : 0.0f;
    const float target_chevron = state.is_pressed ? 1.5f : 0.0f;

    if (!MotionSettings::animations_enabled()) {
        m_open_anim = target_open;
        m_chevron_offset = target_chevron;
        m_last_anim_time = now;
        return;
    }

    if (m_last_anim_time.time_since_epoch().count() == 0) {
        m_last_anim_time = now;
        if (std::abs(m_open_anim - target_open) > 0.005f ||
            std::abs(m_chevron_offset - target_chevron) > 0.02f) {
            host.request_paint();
        }
        return;
    }
    const float dt = std::clamp(std::chrono::duration<float>(now - m_last_anim_time).count(), 0.0f, 0.05f);
    m_last_anim_time = now;

    bool animating = false;
    if (std::abs(m_open_anim - target_open) > 0.005f) {
        m_open_anim += (target_open - m_open_anim) * std::min(1.0f, dt * 20.0f);
        animating = true;
    } else {
        m_open_anim = target_open;
    }

    if (std::abs(m_chevron_offset - target_chevron) > 0.02f) {
        m_chevron_offset += (target_chevron - m_chevron_offset) * std::min(1.0f, dt * 24.0f);
        animating = true;
    } else {
        m_chevron_offset = target_chevron;
    }

    if (animating) {
        host.request_paint();
    }
}

Vec2 FluentComboBoxStyle::measure(const ComboBoxData&,
                                  const ComboBoxInteractiveState&,
                                  const ComboBoxStyleConfig& cfg,
                                  const BoxConstraints& constraints,
                                  const Theme&) {
    const float desired_w = (cfg.width > 0.0f)
        ? cfg.width
        : (std::isfinite(constraints.max_width) ? constraints.max_width : 180.0f);
    const float w = constraints.constrain_width(desired_w);
    const float h = constraints.constrain_height(cfg.height > 0.0f ? cfg.height : 32.0f);
    return Vec2{w, h};
}

void FluentComboBoxStyle::paint_trigger(PaintContext& ctx,
                                        const Rect& bounds,
                                        const ComboBoxData& data,
                                        const ComboBoxInteractiveState& state,
                                        const ComboBoxStyleConfig& cfg,
                                        const Theme& theme,
                                        StyleHost& host) {
    update_animations(state, host);

    const float box_w = bounds.width();
    const float box_h = bounds.height();
    const ResolvedComboBoxStyle style = ComboBoxStyleResolver::resolve(cfg, state, theme);

    if (data.is_editable) {
        // Editable ComboBox: inner RenderTextBox paints the input chrome & text;
        // style paints only the right-side dropdown button highlight + chevron.
        if (!state.is_disabled && (state.is_chevron_hovered || state.is_chevron_pressed || state.is_open)) {
            const Rect btn_rect = Rect::from_xywh(std::max(0.0f, box_w - 30.0f), 3.0f, 27.0f, std::max(0.0f, box_h - 6.0f));
            const Color btn_bg = (state.is_chevron_pressed || state.is_open)
                ? (theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.045f} : Color{0.0f, 0.0f, 0.0f, 0.045f})
                : (theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.075f} : Color{0.0f, 0.0f, 0.0f, 0.038f});
            ctx.draw_rect(btn_rect, btn_bg, 3.0f, 0.0f);
        }
    } else {
        const Rect box_rect = Rect::from_xywh(0.0f, 0.0f, box_w, box_h);

        ctx.draw_rect(box_rect, style.background, style.corner_radius, 0.0f);
        if (style.border.a > 0.001f) {
            ctx.draw_rect(box_rect, style.border, style.corner_radius, style.border_width);
        }
        if (!state.is_disabled && style.bottom_border.a > 0.001f) {
            const float line_x = style.corner_radius;
            const float line_w = std::max(0.0f, box_w - style.corner_radius * 2.0f);
            ctx.draw_rect(Rect::from_xywh(line_x, box_h - 1.0f, line_w, 1.0f), style.bottom_border, 0.0f, 0.0f);
        }

        if (theme.resolve_pointer_reveal(cfg.enable_pointer_reveal) && m_reveal_active && !state.is_disabled) {
            const Color surf = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.10f} : Color{0.0f, 0.0f, 0.0f, 0.055f};
            const Color edge = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.32f} : Color{0.0f, 0.0f, 0.0f, 0.22f};
            ctx.draw_pointer_reveal(box_rect, m_reveal_pos, 68.0f, surf, edge, style.corner_radius, style.border_width);
        }

        const bool has_selection =
            (data.selected_index >= 0 && data.selected_index < static_cast<int>(data.items.size()));
        const std::string& display_text = has_selection
            ? data.items[static_cast<size_t>(data.selected_index)].label()
            : data.placeholder;
        const Color text_col = has_selection ? style.text : style.placeholder_text;

        const float text_clip_w = std::max(0.0f, box_w - style.padding_x - 28.0f);
        if (text_clip_w > 1.0f && !display_text.empty()) {
            ctx.push_clip(Rect::from_xywh(style.padding_x, 0.0f, text_clip_w, box_h), 0.0f);
            const Vec2 text_sz = TextMeasure::measure(display_text, style.font_size);
            const float ty = (box_h - text_sz.y) * 0.5f;
            ctx.draw_text(display_text, PointF{style.padding_x, ty}, style.font_size, text_col);
            ctx.pop_clip();
        }
    }

    const float cx = box_w - 16.0f;
    const float cy = box_h * 0.5f + m_chevron_offset;
    const float half_w = 3.8f;
    const float half_h = 2.0f;
    const float dir = 1.0f - 2.0f * m_open_anim;
    if (m_open_anim <= 0.001f || m_open_anim >= 0.999f) {
        PaintContext::OffsetScope scope(ctx, Vec2{cx, cy});
        Path path;
        path.move_to(-half_w, -half_h * dir);
        path.line_to(0.0f, half_h * dir);
        path.line_to(half_w, -half_h * dir);
        ctx.draw_path_stroke(path, style.chevron, 1.25f);
    } else {
        const PointF left_pt{cx - half_w, cy - half_h * dir};
        const PointF mid_pt{cx, cy + half_h * dir};
        const PointF right_pt{cx + half_w, cy - half_h * dir};
        ctx.draw_line(left_pt, mid_pt, style.chevron, 1.25f);
        ctx.draw_line(mid_pt, right_pt, style.chevron, 1.25f);
    }
}

void FluentComboBoxStyle::paint_popup(PaintContext& ctx,
                                      const Rect& bounds,
                                      const ComboBoxPopupPaintState& ps,
                                      const ComboBoxStyleConfig& cfg,
                                      const Theme& theme) {
    if (!ps.items) return;
    ComboBoxStyleConfig eff_cfg = cfg;
    eff_cfg.item_height = ps.item_height;
    eff_cfg.font_size = ps.font_size;
    ComboBoxInteractiveState idle_state{};
    const ResolvedComboBoxStyle style = ComboBoxStyleResolver::resolve(eff_cfg, idle_state, theme);

    const float box_w = bounds.width();
    const float box_h = bounds.height();
    const float ease = 1.0f - std::pow(1.0f - ps.open_progress, 3.0f);
    const float anim_h = std::max(12.0f, box_h * (0.72f + 0.28f * ease));
    const float anim_y = ps.open_upward ? (box_h - anim_h) : 0.0f;
    const float alpha_mul = std::clamp(ease * 1.15f, 0.0f, 1.0f);

    const Rect panel_rect = Rect::from_xywh(0.0f, anim_y, box_w, anim_h);

    ctx.draw_elevation_shadow(panel_rect, style.popup_corner_radius, theme.is_dark, 32.0f, alpha_mul);

    Color bg = style.popup_bg;
    bg.a *= alpha_mul;
    ctx.draw_backdrop_blur(panel_rect, bg, style.popup_corner_radius, 44.0f);

    Color border = style.popup_border;
    border.a *= alpha_mul;
    ctx.draw_rect(panel_rect, border, style.popup_corner_radius, style.border_width);

    const float pad = style.popup_padding;
    const Rect clip_rect = Rect::from_xywh(
        pad, anim_y + pad,
        std::max(0.0f, box_w - pad * 2.0f),
        std::max(0.0f, anim_h - pad * 2.0f));
    ctx.push_clip(clip_rect, style.item_corner_radius);

    const float content_w = std::max(0.0f, box_w - pad * 2.0f);
    const float total_content_h = static_cast<float>(ps.items->size()) * ps.item_height;
    const float view_h = std::max(1.0f, box_h - pad * 2.0f);
    const bool scrollable = total_content_h > view_h + 0.5f;
    const float item_w = scrollable ? std::max(0.0f, content_w - 10.0f) : content_w;

    for (int i = 0; i < static_cast<int>(ps.items->size()); ++i) {
        const float iy = anim_y + pad + static_cast<float>(i) * ps.item_height - ps.scroll_offset;
        if (iy + ps.item_height < anim_y || iy > anim_y + anim_h) {
            continue;
        }

        const auto& item = (*ps.items)[static_cast<size_t>(i)];
        const bool item_selected = (i == ps.selected_index);
        const bool item_hovered = (i == ps.hovered_index && !item.disabled() && !ps.scrollbar_active);
        const bool item_pressed = (i == ps.pressed_index && !item.disabled());

        const Rect item_rect = Rect::from_xywh(pad, iy + 1.0f, item_w, std::max(0.0f, ps.item_height - 2.0f));

        if (item_pressed) {
            Color c = style.item_pressed_bg;
            c.a *= alpha_mul;
            ctx.draw_rect(item_rect, c, style.item_corner_radius, 0.0f);
        } else if (item_hovered) {
            Color c = style.item_hover_bg;
            c.a *= alpha_mul;
            ctx.draw_rect(item_rect, c, style.item_corner_radius, 0.0f);
        } else if (item_selected) {
            Color c = style.item_selected_bg;
            c.a *= alpha_mul;
            ctx.draw_rect(item_rect, c, style.item_corner_radius, 0.0f);
        }

        if (item_selected) {
            const float pill_h = std::min(16.0f, std::max(8.0f, ps.item_height * 0.5f));
            const float pill_y = iy + (ps.item_height - pill_h) * 0.5f;
            Color pill_col = style.accent_pill;
            pill_col.a *= alpha_mul;
            ctx.draw_rect(Rect::from_xywh(pad + 1.0f, pill_y, 3.0f, pill_h), pill_col, 1.5f, 0.0f);
        }

        Color text_col = item.disabled() ? style.item_disabled_text : style.item_text;
        text_col.a *= alpha_mul;
        const Vec2 text_sz = TextMeasure::measure(item.label(), style.font_size);
        const float tx = pad + 11.0f;
        const float ty = iy + (ps.item_height - text_sz.y) * 0.5f;
        ctx.draw_text(item.label(), PointF{tx, ty}, style.font_size, text_col);
    }

    ctx.pop_clip();

    if (scrollable && ps.scrollbar) {
        const Rect sb_vp = Rect::from_xywh(0.0f, anim_y + pad, box_w, std::max(1.0f, anim_h - pad * 2.0f));
        ps.scrollbar->paint(ctx, sb_vp, total_content_h, ps.scroll_offset, theme, alpha_mul);
    }
}

} // namespace ktui
