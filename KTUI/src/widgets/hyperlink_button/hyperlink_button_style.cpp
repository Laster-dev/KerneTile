#include <ktui/widgets/hyperlink_button/hyperlink_button_style.hpp>
#include <ktui/material/material_painter.hpp>
#include <ktui/presentation/svg_engine.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/tree/render_box.hpp>

#include <algorithm>
#include <cmath>

namespace ktui {

namespace {

enum class HyperlinkGraphicKind {
    None,
    SvgFile,
    SvgXml,
    SvgPath,
    TextIcon
};

struct HyperlinkGraphicMetrics {
    HyperlinkGraphicKind kind{HyperlinkGraphicKind::None};
    float width{0.0f};
    float height{0.0f};
};

HyperlinkGraphicMetrics compute_graphic_metrics(const HyperlinkButtonData& data,
                                                float custom_image_size,
                                                float font_size) {
    HyperlinkGraphicMetrics m;
    if (!data.svg_file.empty()) {
        m.kind = HyperlinkGraphicKind::SvgFile;
        const float sz = (custom_image_size > 0.0f) ? custom_image_size : 14.0f;
        m.width = sz;
        m.height = sz;
    } else if (!data.svg_xml.empty()) {
        m.kind = HyperlinkGraphicKind::SvgXml;
        const float sz = (custom_image_size > 0.0f) ? custom_image_size : 14.0f;
        m.width = sz;
        m.height = sz;
    } else if (!data.svg_path.empty()) {
        m.kind = HyperlinkGraphicKind::SvgPath;
        const float sz = (custom_image_size > 0.0f) ? custom_image_size : 14.0f;
        m.width = sz;
        m.height = sz;
    } else if (!data.icon.empty()) {
        m.kind = HyperlinkGraphicKind::TextIcon;
        const float sz = (custom_image_size > 0.0f) ? custom_image_size : (font_size + 1.0f);
        m.width = sz;
        m.height = sz;
    }
    return m;
}

} // namespace

// ==============================================================================
// HyperlinkButtonStyleResolver — WinUI 3 / Fluent 2 官方令牌解析
// 对齐 HyperlinkButton_themeresources.xaml & Common_themeresources.xaml
// ==============================================================================
ResolvedHyperlinkButtonStyle HyperlinkButtonStyleResolver::resolve(
    const HyperlinkButtonStyleConfig& cfg,
    const HyperlinkButtonInteractiveState& state,
    const Theme& theme) {
    ResolvedHyperlinkButtonStyle style;

    switch (cfg.size) {
        case ButtonSize::Compact:
            style.height = 26.0f;
            style.font_size = 12.5f;
            style.padding = EdgeInsets(3.0f, 8.0f);
            break;
        case ButtonSize::Normal:
        default:
            style.height = 32.0f;
            style.font_size = 13.5f;
            style.padding = EdgeInsets(5.0f, 11.0f);
            break;
        case ButtonSize::Large:
            style.height = 36.0f;
            style.font_size = 14.5f;
            style.padding = EdgeInsets(6.0f, 14.0f);
            break;
    }

    style.corner_radius = 4.0f;
    style.border_width = cfg.border_width_explicit ? std::max(0.0f, cfg.border_width) : 0.0f;
    style.icon_gap = 6.0f;

    // WinUI 3 HyperlinkButtonBackground* (SubtleFillColorTransparent / Secondary / Tertiary)
    // & HyperlinkButtonForeground* (AccentTextFillColorPrimary / Secondary / Tertiary / Disabled)
    Color idle_bg = Color::transparent();
    Color hover_bg, pressed_bg;
    Color disabled_bg = Color::transparent();

    Color idle_text, hover_text, pressed_text, visited_text, disabled_text;

    if (theme.is_dark) {
        hover_bg     = Color{1.0f, 1.0f, 1.0f, 0.0605f}; // SubtleFillColorSecondary
        pressed_bg   = Color{1.0f, 1.0f, 1.0f, 0.0419f}; // SubtleFillColorTertiary

        idle_text    = Color{153.0f / 255.0f, 235.0f / 255.0f, 255.0f / 255.0f, 1.0f}; // AccentTextFillColorPrimary (#99EBFF)
        hover_text   = Color{153.0f / 255.0f, 235.0f / 255.0f, 255.0f / 255.0f, 1.0f}; // AccentTextFillColorSecondary (#99EBFF)
        pressed_text = Color{96.0f / 255.0f, 205.0f / 255.0f, 255.0f / 255.0f, 1.0f};  // AccentTextFillColorTertiary (#60CDFF)
        visited_text = Color{197.0f / 255.0f, 159.0f / 255.0f, 1.0f, 1.0f};             // #C59FFF
        disabled_text = Color{1.0f, 1.0f, 1.0f, 0.3628f};                              // TextFillColorDisabled
    } else {
        hover_bg     = Color{0.0f, 0.0f, 0.0f, 0.0373f}; // SubtleFillColorSecondary
        pressed_bg   = Color{0.0f, 0.0f, 0.0f, 0.0241f}; // SubtleFillColorTertiary

        idle_text    = Color{0.0f, 62.0f / 255.0f, 146.0f / 255.0f, 1.0f};  // AccentTextFillColorPrimary (#003E92)
        hover_text   = Color{0.0f, 26.0f / 255.0f, 104.0f / 255.0f, 1.0f};  // AccentTextFillColorSecondary (#001A68)
        pressed_text = Color{0.0f, 95.0f / 255.0f, 184.0f / 255.0f, 1.0f};  // AccentTextFillColorTertiary (#005FB8)
        visited_text = Color{107.0f / 255.0f, 47.0f / 255.0f, 160.0f / 255.0f, 1.0f}; // #6B2FA0
        disabled_text = Color{0.0f, 0.0f, 0.0f, 0.3614f};                   // TextFillColorDisabled
    }

    style.focus_ring = theme.colors.focus_ring;

    if (cfg.custom_bg) idle_bg = *cfg.custom_bg;
    if (cfg.custom_hover) hover_bg = *cfg.custom_hover;
    if (cfg.custom_active) pressed_bg = *cfg.custom_active;
    if (cfg.custom_text) idle_text = *cfg.custom_text;
    if (cfg.custom_hover_text) hover_text = *cfg.custom_hover_text;
    else if (cfg.custom_text) hover_text = *cfg.custom_text;
    if (cfg.custom_pressed_text) pressed_text = *cfg.custom_pressed_text;
    else if (cfg.custom_text) pressed_text = *cfg.custom_text;
    if (cfg.custom_visited_text) visited_text = *cfg.custom_visited_text;

    if (cfg.custom_height) style.height = *cfg.custom_height;
    if (cfg.custom_radius) style.corner_radius = *cfg.custom_radius;
    if (cfg.custom_padding) style.padding = *cfg.custom_padding;
    if (cfg.custom_font_size) style.font_size = *cfg.custom_font_size;
    if (cfg.icon_gap >= 0.0f) style.icon_gap = cfg.icon_gap;

    style.border = cfg.custom_border.value_or(Color::transparent());

    if (state.is_disabled) {
        style.background = disabled_bg;
        style.text = disabled_text;
        style.draw_underline = (cfg.underline == HyperlinkUnderline::Always);
    } else if (state.is_pressed) {
        style.background = pressed_bg;
        style.text = pressed_text;
        style.draw_underline = (cfg.underline != HyperlinkUnderline::Never);
    } else if (state.is_hovered) {
        style.background = hover_bg;
        style.text = state.is_visited ? visited_text : hover_text;
        style.draw_underline = (cfg.underline != HyperlinkUnderline::Never);
    } else {
        style.background = idle_bg;
        style.text = state.is_visited ? visited_text : idle_text;
        style.draw_underline = (cfg.underline == HyperlinkUnderline::Always);
    }

    return style;
}

void FluentHyperlinkButtonStyle::sync_tactile_config(const HyperlinkButtonStyleConfig& cfg) {
    m_tactile_press.set_tuning(cfg.tactile_press_scale, cfg.tactile_tilt_shift);
    m_tactile_press.set_enabled(cfg.tactile_press);
}

void FluentHyperlinkButtonStyle::on_event(const HyperlinkButtonStyleEvent& ev,
                                          const HyperlinkButtonData& data,
                                          const HyperlinkButtonInteractiveState& state,
                                          const HyperlinkButtonStyleConfig& cfg,
                                          const Theme& theme,
                                          StyleHost& host) {
    (void)data;
    sync_tactile_config(cfg);

    switch (ev.kind) {
        case HyperlinkButtonStyleEvent::Kind::PointerEnter:
            if (!state.is_disabled) {
                m_tactile_press.on_enter();
                host.request_paint();
            }
            break;

        case HyperlinkButtonStyleEvent::Kind::PointerHover:
            if (!ev.is_touch && !state.is_disabled) {
                bool need_paint = false;
                if (m_tactile_press.enabled()) {
                    m_tactile_press.on_move(ev.local_pos, ev.bounds_size);
                    need_paint = true;
                }
                if (theme.resolve_pointer_reveal(cfg.enable_pointer_reveal) &&
                    (!m_reveal_active ||
                     std::abs(m_reveal_pos.x - ev.local_pos.x) >= 1.5f ||
                     std::abs(m_reveal_pos.y - ev.local_pos.y) >= 1.5f)) {
                    m_reveal_active = true;
                    m_reveal_pos = ev.local_pos;
                    need_paint = true;
                }
                if (need_paint) {
                    host.request_paint();
                }
            }
            break;

        case HyperlinkButtonStyleEvent::Kind::PointerExit:
        case HyperlinkButtonStyleEvent::Kind::PointerCancel: {
            const bool had_fx = m_reveal_active || m_tactile_press.is_active();
            m_reveal_active = false;
            m_tactile_press.on_exit();
            if (had_fx) {
                host.request_paint();
            }
            break;
        }

        case HyperlinkButtonStyleEvent::Kind::PressDown:
            if (!state.is_disabled) {
                m_tactile_press.on_down(ev.local_pos, ev.bounds_size);
                host.request_paint();
            }
            break;

        case HyperlinkButtonStyleEvent::Kind::PressUp:
            m_tactile_press.on_up();
            host.request_paint();
            break;

        case HyperlinkButtonStyleEvent::Kind::Activate:
        case HyperlinkButtonStyleEvent::Kind::FocusChanged:
            host.request_paint();
            break;

        case HyperlinkButtonStyleEvent::Kind::StateReset:
            if (state.is_disabled) {
                m_reveal_active = false;
                m_tactile_press.on_exit();
            } else if (!theme.resolve_pointer_reveal(cfg.enable_pointer_reveal)) {
                m_reveal_active = false;
            }
            host.request_paint();
            break;
    }
}

Vec2 FluentHyperlinkButtonStyle::measure(const HyperlinkButtonData& data,
                                         const HyperlinkButtonInteractiveState& state,
                                         const HyperlinkButtonStyleConfig& cfg,
                                         const BoxConstraints& constraints,
                                         const Theme& theme,
                                         RenderBox* child_box) {
    m_wrapped_lines.clear();
    m_cached_line_height = 0.0f;

    const auto style = resolve_tokens(cfg, state, theme);
    BoxConstraints effective = constraints;
    if (cfg.max_width >= 0.0f) {
        effective.max_width = std::max(effective.min_width, std::min(effective.max_width, cfg.max_width));
    }

    const float bw2 = style.border_width * 2.0f;
    const EdgeInsets pad = style.padding;

    if (child_box) {
        const EdgeInsets total_inset(pad.top + style.border_width, pad.right + style.border_width,
                                     pad.bottom + style.border_width, pad.left + style.border_width);
        BoxConstraints child_constraints = effective.deflate(total_inset).loosen();
        if (cfg.custom_height) {
            const float inner_h = std::max(0.0f, *cfg.custom_height - pad.vertical() - bw2);
            child_constraints.max_height = std::min(child_constraints.max_height, inner_h);
        }
        child_box->layout(child_constraints, true);
        const Vec2 child_sz = child_box->size();

        const float desired_w = child_sz.x + pad.horizontal() + bw2;
        const float desired_h = cfg.custom_height
            ? style.height
            : std::max(style.height, child_sz.y + pad.vertical() + bw2);
        const Vec2 final_size = effective.constrain(Vec2{desired_w, desired_h});

        const float inner_w = std::max(0.0f, final_size.x - pad.horizontal() - bw2);
        const float inner_h = std::max(0.0f, final_size.y - pad.vertical() - bw2);
        const float ox = pad.left + style.border_width + std::max(0.0f, (inner_w - child_sz.x) * 0.5f);
        const float oy = pad.top + style.border_width + std::max(0.0f, (inner_h - child_sz.y) * 0.5f);
        child_box->set_offset(Vec2{std::round(ox), std::round(oy)});
        return final_size;
    }

    const bool has_text = !data.text.empty();
    const auto graphic = compute_graphic_metrics(data, cfg.image_size, style.font_size);
    const bool has_graphic = (graphic.kind != HyperlinkGraphicKind::None);
    const float eff_gap = (has_graphic && has_text) ? style.icon_gap : 0.0f;
    const bool vertical = (cfg.icon_placement == ButtonIconPlacement::Top ||
                           cfg.icon_placement == ButtonIconPlacement::Bottom);

    float text_w = 0.0f;
    float text_h = 0.0f;
    if (has_text) {
        const Vec2 single = TextMeasure::measure(data.text, style.font_size);
        const bool has_newline = (data.text.find('\n') != std::string::npos ||
                                  data.text.find('\r') != std::string::npos);
        const float max_avail_text_w = (effective.max_width < BoxConstraints::kInfinity)
            ? std::max(1.0f, effective.max_width - pad.horizontal() - bw2 -
                             ((!vertical && has_graphic) ? (graphic.width + eff_gap) : 0.0f))
            : BoxConstraints::kInfinity;
        const bool needs_wrap = has_newline ||
            (cfg.text_wrap && max_avail_text_w < BoxConstraints::kInfinity && single.x > max_avail_text_w);

        if (needs_wrap) {
            const float wrap_w = (max_avail_text_w < BoxConstraints::kInfinity) ? max_avail_text_w : 1e9f;
            m_wrapped_lines = TextMeasure::wrap_lines(data.text, style.font_size, wrap_w);
            m_cached_line_height = TextMeasure::measure({}, style.font_size).y;
            for (const auto& line : m_wrapped_lines) {
                if (!line.empty()) {
                    text_w = std::max(text_w, TextMeasure::measure_width(line, style.font_size));
                }
            }
            text_h = m_cached_line_height * static_cast<float>(std::max<size_t>(1, m_wrapped_lines.size()));
        } else {
            text_w = single.x;
            text_h = single.y;
            m_cached_line_height = single.y;
        }
    }

    const float content_w = vertical
        ? std::max(graphic.width, text_w)
        : (graphic.width + eff_gap + text_w);
    const float content_h = vertical
        ? (graphic.height + eff_gap + text_h)
        : std::max(graphic.height, text_h);

    const float desired_w = content_w + pad.horizontal() + bw2;
    const float desired_h = cfg.custom_height
        ? style.height
        : std::max(style.height, content_h + pad.vertical() + bw2);

    return effective.constrain(Vec2{desired_w, desired_h});
}

void FluentHyperlinkButtonStyle::paint(PaintContext& context,
                                       const Rect& bounds,
                                       const HyperlinkButtonData& data,
                                       const HyperlinkButtonInteractiveState& state,
                                       const HyperlinkButtonStyleConfig& cfg,
                                       const Theme& theme,
                                       const SurfaceMaterial* material_override,
                                       RenderBox* child_box,
                                       StyleHost& host) {
    sync_tactile_config(cfg);

    if (m_tactile_press.update()) {
        host.request_paint();
    }

    const bool tactile_active = m_tactile_press.is_active();
    const Rect paint_rect = tactile_active ? m_tactile_press.transform_rect(bounds) : bounds;
    const float tactile_scale = tactile_active ? m_tactile_press.current_scale() : 1.0f;

    const auto style = resolve_tokens(cfg, state, theme);
    const float rad = style.corner_radius * tactile_scale;

    // 1. 绘制 HyperlinkButton 背景（仅 Subtle 悬停/按压背板，或自定义背景）
    if (material_override || style.background.a > 0.001f || (style.border_width > 0.0f && style.border.a > 0.001f)) {
        SurfaceMaterial default_mat;
        default_mat.kind = SurfaceKind::Solid;
        default_mat.fill = style.background;
        default_mat.border = style.border;
        default_mat.border_width = style.border_width;
        default_mat.corner_radii = {rad, rad, rad, rad};
        default_mat.is_dark = theme.is_dark;

        const SurfaceMaterial mat = material_override ? *material_override : default_mat;
        MaterialPainter::paint_surface(context, paint_rect, mat);
    }

    // 2. Fluent Pointer Reveal（悬停微光仅在 Subtle 背板内呈现）
    if (theme.resolve_pointer_reveal(cfg.enable_pointer_reveal) &&
        m_reveal_active && !state.is_disabled && (state.is_hovered || state.is_pressed)) {
        const Color surface = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.07f} : Color{0.0f, 0.0f, 0.0f, 0.04f};
        const Color edge = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.22f} : Color{0.0f, 0.0f, 0.0f, 0.16f};
        context.draw_pointer_reveal_rounded(paint_rect, m_reveal_pos, 56.0f, surface, edge,
                                            rad, rad, rad, rad, 1.0f);
    }

    // 3. 绘制内容：child 或 icon + text (+ 下划线)
    const auto graphic = compute_graphic_metrics(data, cfg.image_size, style.font_size);
    const bool has_graphic = (graphic.kind != HyperlinkGraphicKind::None);
    const bool has_text = !data.text.empty();

    if (child_box || has_graphic || has_text) {
        context.push_clip(paint_rect, rad);
        const float rs = std::max(1.0f, context.render_scale());
        const float dx = tactile_active ? ((paint_rect.min_x + paint_rect.max_x) * 0.5f - (bounds.min_x + bounds.max_x) * 0.5f) : 0.0f;
        const float dy = tactile_active ? ((paint_rect.min_y + paint_rect.max_y) * 0.5f - (bounds.min_y + bounds.max_y) * 0.5f) : 0.0f;
        const Vec2 content_shift{std::round(dx * rs) / rs, std::round(dy * rs) / rs};
        std::optional<PaintContext::OffsetScope> content_offset;
        if (tactile_active && (std::abs(content_shift.x) > 0.001f || std::abs(content_shift.y) > 0.001f)) {
            content_offset.emplace(context, content_shift);
        }

        if (child_box) {
            PaintContext::OffsetScope child_scope(context, child_box->offset());
            child_box->paint(context);
        } else {
            const float box_w = bounds.width();
            const float box_h = bounds.height();
            const EdgeInsets pad = style.padding;
            const float eff_gap = (has_graphic && has_text) ? style.icon_gap : 0.0f;
            const bool vertical = (cfg.icon_placement == ButtonIconPlacement::Top ||
                                   cfg.icon_placement == ButtonIconPlacement::Bottom);
            const float color_opacity = state.is_disabled ? 0.36f : 1.0f;

            const bool multi_line = !m_wrapped_lines.empty();
            float text_w = 0.0f;
            float text_h = 0.0f;
            float line_h = m_cached_line_height;
            if (has_text) {
                if (multi_line) {
                    if (line_h <= 0.0f) {
                        line_h = TextMeasure::measure({}, style.font_size).y;
                    }
                    for (const auto& line : m_wrapped_lines) {
                        if (!line.empty()) {
                            text_w = std::max(text_w, TextMeasure::measure_width(line, style.font_size));
                        }
                    }
                    text_h = line_h * static_cast<float>(m_wrapped_lines.size());
                } else {
                    const Vec2 measured = TextMeasure::measure(data.text, style.font_size);
                    text_w = measured.x;
                    text_h = measured.y;
                    line_h = measured.y;
                }
            }

            const float total_w = vertical
                ? std::max(graphic.width, text_w)
                : (graphic.width + eff_gap + text_w);
            const float total_h = vertical
                ? (graphic.height + eff_gap + text_h)
                : std::max(graphic.height, text_h);

            const float avail_left = pad.left + style.border_width;
            const float avail_top = pad.top + style.border_width;
            const float avail_w = std::max(0.0f, box_w - pad.horizontal() - style.border_width * 2.0f);
            const float avail_h = std::max(0.0f, box_h - pad.vertical() - style.border_width * 2.0f);

            const float block_x = (avail_w >= total_w)
                ? (avail_left + (avail_w - total_w) * 0.5f)
                : std::max(2.0f, (box_w - total_w) * 0.5f);
            const float block_y = (avail_h >= total_h)
                ? (avail_top + (avail_h - total_h) * 0.5f)
                : std::max(2.0f, (box_h - total_h) * 0.5f);

            float gx = block_x;
            float gy = block_y;
            float tx = block_x;
            float ty = block_y;

            if (vertical) {
                gx = block_x + (total_w - graphic.width) * 0.5f;
                tx = block_x + (total_w - text_w) * 0.5f;
                if (cfg.icon_placement == ButtonIconPlacement::Top) {
                    gy = block_y;
                    ty = block_y + (has_graphic ? (graphic.height + eff_gap) : 0.0f);
                } else {
                    ty = block_y;
                    gy = block_y + (has_text ? (text_h + eff_gap) : 0.0f);
                }
            } else {
                gy = block_y + (total_h - graphic.height) * 0.5f;
                ty = block_y + (total_h - text_h) * 0.5f;
                if (cfg.icon_placement == ButtonIconPlacement::Leading) {
                    gx = block_x;
                    tx = block_x + (has_graphic ? (graphic.width + eff_gap) : 0.0f);
                } else {
                    tx = block_x;
                    gx = block_x + (has_text ? (text_w + eff_gap) : 0.0f);
                }
            }

            if (has_graphic) {
                const Rect ir = Rect::from_xywh(std::round(gx), std::round(gy), graphic.width, graphic.height);
                switch (graphic.kind) {
                    case HyperlinkGraphicKind::SvgFile:
                        if (cfg.svg_preserve_color) {
                            SvgEngine::draw_svg_file_color(context, data.svg_file, ir, color_opacity);
                        } else {
                            SvgEngine::draw_svg_file(context, data.svg_file, ir, style.text);
                        }
                        break;
                    case HyperlinkGraphicKind::SvgXml:
                        if (cfg.svg_preserve_color) {
                            SvgEngine::draw_svg_xml_color(context, data.svg_xml, ir, color_opacity);
                        } else {
                            SvgEngine::draw_svg_xml(context, data.svg_xml, ir, style.text);
                        }
                        break;
                    case HyperlinkGraphicKind::SvgPath:
                        SvgEngine::draw_svg_path(context, data.svg_path, 24.0f, 24.0f, ir, style.text);
                        break;
                    case HyperlinkGraphicKind::TextIcon: {
                        const float icon_fs = (cfg.image_size > 0.0f) ? cfg.image_size : style.font_size;
                        const Vec2 icon_m = TextMeasure::measure(data.icon, icon_fs);
                        const float ix = std::round(gx + (graphic.width - icon_m.x) * 0.5f);
                        const float iy = std::round(gy + (graphic.height - icon_m.y) * 0.5f);
                        context.draw_text(data.icon, PointF{ix, iy}, icon_fs, style.text);
                        break;
                    }
                    case HyperlinkGraphicKind::None:
                        break;
                }
            }

            if (has_text) {
                if (multi_line) {
                    const bool center_lines = !has_graphic || vertical;
                    for (size_t i = 0; i < m_wrapped_lines.size(); ++i) {
                        const std::string& line = m_wrapped_lines[i];
                        if (line.empty()) continue;
                        const float lw = TextMeasure::measure_width(line, style.font_size);
                        const float lx = std::round(center_lines ? (tx + (text_w - lw) * 0.5f) : tx);
                        const float ly = std::round(ty + static_cast<float>(i) * line_h);
                        context.draw_text(line, PointF{lx, ly}, style.font_size, style.text);
                        if (style.draw_underline && lw > 1.0f) {
                            const float uy = std::round((ly + line_h - 1.5f) * rs) / rs;
                            context.draw_line(PointF{lx, uy}, PointF{lx + lw, uy}, style.text, 1.0f);
                        }
                    }
                } else {
                    const float rx = std::round(tx);
                    const float ry = std::round(ty);
                    context.draw_text(data.text, PointF{rx, ry}, style.font_size, style.text);
                    if (style.draw_underline && text_w > 1.0f) {
                        const float uy = std::round((ry + line_h - 1.5f) * rs) / rs;
                        context.draw_line(PointF{rx, uy}, PointF{rx + text_w, uy}, style.text, 1.0f);
                    }
                }
            }
        }

        context.pop_clip();
    }
}

float FluentHyperlinkButtonStyle::surface_corner_radius(const HyperlinkButtonStyleConfig& cfg,
                                                        const HyperlinkButtonInteractiveState& state,
                                                        const Theme& theme) const noexcept {
    return resolve_tokens(cfg, state, theme).corner_radius;
}

ResolvedHyperlinkButtonStyle FluentHyperlinkButtonStyle::resolve_tokens(
    const HyperlinkButtonStyleConfig& cfg,
    const HyperlinkButtonInteractiveState& state,
    const Theme& theme) const {
    return HyperlinkButtonStyleResolver::resolve(cfg, state, theme);
}

} // namespace ktui
