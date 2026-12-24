#include <ktui/widgets/expander/expander_style.hpp>
#include <ktui/animation/motion_settings.hpp>
#include <ktui/widgets/common/fluent_icons.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/svg_engine.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <algorithm>
#include <cmath>

namespace ktui {

ResolvedExpanderStyle ExpanderStyleResolver::resolve(const Theme& theme) noexcept {
    ResolvedExpanderStyle style;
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

float FluentExpanderStyle::header_height(const ExpanderData& data,
                                         const ExpanderStyleConfig& config) const noexcept {
    return config.compact
        ? (data.subtitle.empty() ? 30.0f : 42.0f)
        : (data.subtitle.empty() ? 48.0f : 58.0f);
}

void FluentExpanderStyle::sync_expanded(bool expanded, bool immediate, StyleHost& host) {
    m_target_expanded = expanded;
    if (immediate || !MotionSettings::animations_enabled()) {
        m_expand_anim = expanded ? 1.0f : 0.0f;
        m_anim_time = {};
    } else {
        m_anim_time = std::chrono::steady_clock::now();
    }
    host.request_layout();
}

void FluentExpanderStyle::update_animation(StyleHost& host) {
    float target = m_target_expanded ? 1.0f : 0.0f;
    if (!MotionSettings::animations_enabled()) {
        if (m_expand_anim != target) {
            m_expand_anim = target;
            m_anim_time = {};
            host.request_layout();
        }
        return;
    }
    if (std::abs(m_expand_anim - target) <= 0.004f) {
        if (m_expand_anim != target) {
            m_expand_anim = target;
            host.request_layout();
        }
        return;
    }
    auto now = std::chrono::steady_clock::now();
    if (m_anim_time.time_since_epoch().count() == 0) m_anim_time = now;
    float dt = std::clamp(std::chrono::duration<float>(now - m_anim_time).count(), 0.0f, 0.05f);
    m_anim_time = now;
    m_expand_anim += (target - m_expand_anim) * std::min(1.0f, dt * 18.0f);
    if (std::abs(m_expand_anim - target) <= 0.005f) m_expand_anim = target;
    host.request_layout();
}

void FluentExpanderStyle::paint_frame_and_header(PaintContext& ctx,
                                                 Vec2 size,
                                                 float header_h,
                                                 float full_content_h,
                                                 const ExpanderData& data,
                                                 const ExpanderInteractiveState& state,
                                                 const ExpanderStyleConfig& config,
                                                 const Theme& theme,
                                                 StyleHost& host) {
    update_animation(host);

    const float w = size.x;
    const float h = size.y;
    const bool show_body = (m_expand_anim > 0.005f && full_content_h > 0.5f);

    Color hdr_bg, body_bg, border, divider, title_col, sub_col, chev_col;
    if (theme.is_dark) {
        hdr_bg = state.is_pressed ? theme.colors.card_surface_pressed
               : (state.is_hovered ? theme.colors.card_surface_hover : theme.colors.card_surface);
        body_bg = theme.colors.layer_surface;
        border = Color{1.0f, 1.0f, 1.0f, 0.075f};
        divider = Color{1.0f, 1.0f, 1.0f, 0.07f};
        title_col = Color{1.0f, 1.0f, 1.0f, data.disabled ? 0.36f : 0.96f};
        sub_col = Color{1.0f, 1.0f, 1.0f, data.disabled ? 0.28f : 0.64f};
        chev_col = Color{1.0f, 1.0f, 1.0f, data.disabled ? 0.30f : 0.80f};
    } else {
        hdr_bg = state.is_pressed ? theme.colors.card_surface_pressed
               : (state.is_hovered ? theme.colors.card_surface_hover : theme.colors.card_surface);
        body_bg = theme.colors.layer_surface;
        border = theme.colors.card_stroke;
        divider = theme.colors.divider_stroke;
        title_col = Color{0.0f, 0.0f, 0.0f, data.disabled ? 0.36f : 0.90f};
        sub_col = Color{0.0f, 0.0f, 0.0f, data.disabled ? 0.28f : 0.58f};
        chev_col = Color{0.0f, 0.0f, 0.0f, data.disabled ? 0.30f : 0.72f};
    }

    const float r_tl = config.corner_radii ? (*config.corner_radii)[0] : 6.0f;
    const float r_tr = config.corner_radii ? (*config.corner_radii)[1] : 6.0f;
    const float r_br = config.corner_radii ? (*config.corner_radii)[2] : 6.0f;
    const float r_bl = config.corner_radii ? (*config.corner_radii)[3] : 6.0f;

    if (show_body) {
        ctx.draw_rounded_rect(Rect::from_xywh(0.0f, 0.0f, w, header_h), hdr_bg, r_tl, r_tr, 0.0f, 0.0f);
        ctx.draw_rounded_rect(Rect::from_xywh(0.0f, header_h, w, std::max(0.0f, h - header_h)),
                              body_bg, 0.0f, 0.0f, r_br, r_bl);
        ctx.draw_rect(Rect::from_xywh(1.0f, header_h, std::max(0.0f, w - 2.0f), 1.0f), divider, 0.0f, 0.0f);
        ctx.draw_rounded_rect(Rect::from_xywh(0.0f, 0.0f, w, h), border, r_tl, r_tr, r_br, r_bl, 0.0f, Vec2{0.0f, 0.0f}, 1.0f);
    } else {
        ctx.draw_rect(Rect::from_xywh(0.0f, header_h, w, std::max(0.0f, h - header_h)), body_bg, 0.0f, 0.0f);
        ctx.draw_rounded_rect(Rect::from_xywh(0.0f, 0.0f, w, header_h), hdr_bg, r_tl, r_tr, r_br, r_bl);
        ctx.draw_rounded_rect(Rect::from_xywh(0.0f, 0.0f, w, header_h), border, r_tl, r_tr, r_br, r_bl, 0.0f, Vec2{0.0f, 0.0f}, 1.0f);
    }

    // Fluent Pointer Reveal
    if (theme.resolve_pointer_reveal(config.enable_pointer_reveal) && state.pointer_in_header && !data.disabled) {
        const Color surf = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.09f} : Color{0.0f, 0.0f, 0.0f, 0.05f};
        const Color edge = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.28f} : Color{0.0f, 0.0f, 0.0f, 0.18f};
        const float hdr_br = show_body ? 0.0f : r_br;
        const float hdr_bl = show_body ? 0.0f : r_bl;
        ctx.draw_pointer_reveal_rounded(Rect::from_xywh(0.0f, 0.0f, w, header_h), state.pointer_local_pos,
                                        80.0f, surf, edge, r_tl, r_tr, hdr_br, hdr_bl, 1.0f);
    }

    // 标题栏图标、主标题、副标题
    float cur_x = config.compact ? 10.0f : 16.0f;
    if (!data.svg_path.empty()) {
        float isz = config.compact ? 14.0f : 18.0f;
        Rect ir = Rect::from_xywh(cur_x, std::round((header_h - isz) * 0.5f), isz, isz);
        SvgEngine::draw_svg_path(ctx, data.svg_path, 24.0f, 24.0f, ir, title_col);
        cur_x += isz + (config.compact ? 8.0f : 12.0f);
    }
    const float chev_pad = config.compact ? 30.0f : 48.0f;
    const float hdr_fs = config.compact ? 12.0f : 13.5f;
    float text_w = std::max(20.0f, w - cur_x - chev_pad);
    ctx.push_clip(Rect::from_xywh(cur_x, 0.0f, text_w, header_h), 0.0f);
    if (data.subtitle.empty()) {
        Vec2 ts = TextMeasure::measure(data.header, hdr_fs);
        ctx.draw_text(data.header, PointF{cur_x, std::round((header_h - ts.y) * 0.5f)}, hdr_fs, title_col);
    } else {
        ctx.draw_text(data.header, PointF{cur_x, config.compact ? 6.0f : 11.0f}, hdr_fs, title_col);
        ctx.draw_text(data.subtitle, PointF{cur_x, config.compact ? 22.0f : 31.0f}, config.compact ? 10.5f : 12.0f, sub_col);
    }
    ctx.pop_clip();

    // 右侧旋转箭头按钮 (0 -> π rad)
    const float btn_sz = config.compact ? 20.0f : 28.0f;
    const float btn_off = config.compact ? 26.0f : 38.0f;
    Rect chev_btn = Rect::from_xywh(w - btn_off, std::round((header_h - btn_sz) * 0.5f), btn_sz, btn_sz);
    if (state.is_hovered && !data.disabled) {
        Color cbg = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.06f} : Color{0.0f, 0.0f, 0.0f, 0.04f};
        ctx.draw_rect(chev_btn, cbg, 4.0f, 0.0f);
    }
    float csz = config.compact ? 10.5f : 13.0f;
    Rect cr = Rect::from_xywh(std::round(chev_btn.min_x + (chev_btn.width() - csz) * 0.5f),
                              std::round(chev_btn.min_y + (chev_btn.height() - csz) * 0.5f), csz, csz);
    SvgEngine::draw_svg_xml(ctx, fluent_icons::kChevronDown, cr, chev_col, m_expand_anim * 3.1415926f);
}

} // namespace ktui
