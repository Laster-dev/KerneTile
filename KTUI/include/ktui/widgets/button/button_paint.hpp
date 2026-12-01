#pragma once

namespace ktui {

inline void RenderButton::paint(PaintContext& context) {
    // 1. 如果水波纹或触感按压弹簧正处于运行中，通过 FrameClock 推进动效步进
    if (m_ripple_active) {
        const float dt = std::clamp(FrameClock::global().dt(), 1.0f / 240.0f, 0.1f);
        const bool r_active = m_ripple_radius_tween.tick(dt);
        const bool o_active = m_ripple_opacity_tween.tick(dt);
        m_ripple_radius = m_ripple_radius_tween.current_value();
        m_ripple_opacity = m_ripple_opacity_tween.current_value();
        m_ripple_active = r_active || o_active;
        if (m_ripple_active) {
            mark_needs_paint();
        }
    }
    if (m_tactile_press.update()) {
        mark_needs_paint();
    }
    const bool tactile_active = m_tactile_press.is_active();
    const Rect base_rect = bounds();
    const Rect paint_rect = tactile_active ? m_tactile_press.transform_rect(base_rect) : base_rect;
    const float tactile_scale = tactile_active ? m_tactile_press.current_scale() : 1.0f;

    auto style = resolve_current_style();
    const float r_tl = (m_custom_radii ? (*m_custom_radii)[0] : style.corner_radius) * tactile_scale;
    const float r_tr = (m_custom_radii ? (*m_custom_radii)[1] : style.corner_radius) * tactile_scale;
    const float r_br = (m_custom_radii ? (*m_custom_radii)[2] : style.corner_radius) * tactile_scale;
    const float r_bl = (m_custom_radii ? (*m_custom_radii)[3] : style.corner_radius) * tactile_scale;
    const float clip_r = std::max({r_tl, r_tr, r_br, r_bl});

    // 2. 构建按钮表面材质（支持 RenderBox::set_material 外部注入覆写）并委托 MaterialPainter 绘制
    SurfaceMaterial default_mat;
    default_mat.kind = SurfaceKind::Solid;
    default_mat.fill = style.background;
    default_mat.border = style.border;
    default_mat.border_width = style.border_width;
    default_mat.corner_radii = {r_tl, r_tr, r_br, r_bl};
    default_mat.elevation_edge = (style.border_width > 0.0f) ? style.elevation_edge : Color{0.0f, 0.0f, 0.0f, 0.0f};
    default_mat.elevation_on_top = style.elevation_on_top;
    default_mat.is_dark = ThemeContext::current().is_dark;

    const SurfaceMaterial mat = resolve_surface_material(default_mat);
    MaterialPainter::paint_surface(context, paint_rect, mat);

    // 3. 点击涟漪微动效 (裁剪于圆角边界内)
    if (m_ripple_active && m_ripple_opacity > 0.001f) {
        context.push_clip(paint_rect, clip_r);
        Color ripple_col = style.ripple;
        ripple_col.a = m_ripple_opacity;
        Rect ripple_rect = Rect::from_xywh(
            m_ripple_center.x - m_ripple_radius,
            m_ripple_center.y - m_ripple_radius,
            m_ripple_radius * 2.0f,
            m_ripple_radius * 2.0f
        );
        context.draw_rect(ripple_rect, ripple_col, m_ripple_radius, 0.0f);
        context.pop_clip();
    }

    // 4. 触感按压倾斜高光描边
    if (tactile_active && m_tactile_press.enabled() && !m_state.is_disabled) {
        const float bw = (style.border_width > 0.0f) ? style.border_width : 1.0f;
        const float press_w = std::clamp(0.35f + 0.65f * m_tactile_press.press_amount(), 0.25f, 1.0f);
        context.draw_directional_rim(
            paint_rect,
            Color{1.0f, 1.0f, 1.0f, 0.28f * press_w},
            Color{0.0f, 0.0f, 0.0f, 0.18f * press_w},
            clip_r, bw, m_tactile_press.tilted_light_dir(), 0.22f * press_w);
    }

    // 4.5 Fluent Pointer Reveal (控件级覆写最高优先级，未设置时继承全局 Theme::enable_pointer_reveal)
    if (ThemeContext::current().resolve_pointer_reveal(m_data.enable_pointer_reveal) &&
        m_reveal_active && !m_state.is_disabled && !m_state.is_loading) {
        const bool is_dark = ThemeContext::current().is_dark;
        const bool use_light_sheen = is_dark ||
            m_data.variant == ButtonVariant::Accent ||
            m_data.variant == ButtonVariant::Danger;
        const Color surface = use_light_sheen
            ? Color{1.0f, 1.0f, 1.0f, 0.11f}
            : Color{0.0f, 0.0f, 0.0f, 0.06f};
        const Color edge = use_light_sheen
            ? Color{1.0f, 1.0f, 1.0f, 0.34f}
            : Color{0.0f, 0.0f, 0.0f, 0.24f};
        const float reveal_bw = (style.border_width > 0.0f) ? style.border_width : 1.0f;
        context.draw_pointer_reveal(paint_rect, m_reveal_pos, 64.0f, surface, edge, clip_r, reveal_bw);
    }

    // 5. 居中绘制 SVG/文本图标与文字 (在内容区 padding 内居中，支持外部预留右侧箭头区)
    if (!m_data.text.empty() || !m_data.icon.empty() || !m_svg_path.empty()) {
        context.push_clip(paint_rect, clip_r);
        const float rs = std::max(1.0f, context.render_scale());
        const float dx = tactile_active ? ((paint_rect.min_x + paint_rect.max_x) * 0.5f - (base_rect.min_x + base_rect.max_x) * 0.5f) : 0.0f;
        const float dy = tactile_active ? ((paint_rect.min_y + paint_rect.max_y) * 0.5f - (base_rect.min_y + base_rect.max_y) * 0.5f) : 0.0f;
        const Vec2 content_shift{std::round(dx * rs) / rs, std::round(dy * rs) / rs};
        std::optional<PaintContext::OffsetScope> content_offset;
        if (tactile_active && (std::abs(content_shift.x) > 0.001f || std::abs(content_shift.y) > 0.001f)) {
            content_offset.emplace(context, content_shift);
        }

        float icon_size = !m_svg_path.empty() ? 15.0f : (m_data.icon.empty() ? 0.0f : (style.font_size + 2.0f));
        float text_w = m_data.text.empty() ? 0.0f : TextMeasure::measure_width(m_data.text, style.font_size);
        float gap = ((!m_svg_path.empty() || !m_data.icon.empty()) && !m_data.text.empty()) ? style.icon_gap : 0.0f;
        float total_w = icon_size + gap + text_w;

        float avail_left = style.padding.left;
        float avail_w = std::max(0.0f, m_size.x - style.padding.horizontal());
        float start_x = (avail_w >= total_w)
            ? (avail_left + (avail_w - total_w) * 0.5f)
            : std::max(2.0f, (m_size.x - total_w) * 0.5f);

        if (!m_svg_path.empty()) {
            Rect ir = Rect::from_xywh(std::round(start_x), std::round((m_size.y - icon_size) * 0.5f), icon_size, icon_size);
            SvgEngine::draw_svg_path(context, m_svg_path, 24.0f, 24.0f, ir, style.text);
            start_x += icon_size + gap;
        } else if (!m_data.icon.empty()) {
            float icon_y = std::max(0.0f, (m_size.y - icon_size) * 0.5f);
            context.draw_text(m_data.icon, PointF{start_x, icon_y}, style.font_size, style.text);
            start_x += icon_size + gap;
        }

        if (!m_data.text.empty()) {
            Vec2 measured = TextMeasure::measure(m_data.text, style.font_size);
            float text_y = std::round((m_size.y - measured.y) * 0.5f);
            context.draw_text(m_data.text, PointF{std::round(start_x), text_y}, style.font_size, style.text);
        }

        context.pop_clip();
    }
}

} // namespace ktui
