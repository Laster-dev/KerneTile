#include <ktui/widgets/settings_card/settings_card_style.hpp>
#include <ktui/widgets/common/fluent_icons.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/svg_engine.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <cmath>
#include <limits>
#include <string_view>

namespace ktui {

namespace {

std::vector<std::string> wrap_settings_text(const std::string& text,
                                            float font_size,
                                            FontWeight weight,
                                            float max_width) {
    std::vector<std::string> lines;
    if (text.empty()) return lines;
    if (max_width <= 24.0f) {
        lines.push_back(text);
        return lines;
    }
    if (TextMeasure::measure_width(text, font_size, weight) <= max_width) {
        lines.push_back(text);
        return lines;
    }

    auto next_utf8 = [&](size_t pos) -> size_t {
        if (pos >= text.size()) return text.size();
        size_t i = pos + 1;
        while (i < text.size() && (static_cast<unsigned char>(text[i]) & 0xC0u) == 0x80u) {
            ++i;
        }
        return i;
    };

    size_t line_start = 0;
    size_t pos = 0;
    while (pos < text.size()) {
        size_t next = next_utf8(pos);
        if (text[pos] == '\n' || text[pos] == '\r') {
            lines.emplace_back(text.substr(line_start, pos - line_start));
            line_start = next;
            pos = next;
            continue;
        }
        float w = TextMeasure::measure_width(
            std::string_view(text).substr(line_start, next - line_start),
            font_size, weight);
        if (w > max_width && pos > line_start) {
            lines.emplace_back(text.substr(line_start, pos - line_start));
            line_start = pos;
        } else {
            pos = next;
        }
    }
    if (line_start < text.size()) {
        lines.emplace_back(text.substr(line_start));
    }
    if (lines.empty()) lines.push_back(text);
    return lines;
}

} // namespace

ResolvedSettingsCardStyle SettingsCardStyleResolver::resolve(const Theme& theme) noexcept {
    ResolvedSettingsCardStyle style;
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

SettingsCardLayoutMetrics FluentSettingsCardStyle::layout(const SettingsCardData& data,
                                                          const SettingsCardStyleConfig&,
                                                          const BoxConstraints& constraints,
                                                          RenderBox* content_box) const {
    SettingsCardLayoutMetrics m;
    float w = std::isfinite(constraints.max_width) ? constraints.max_width : 520.0f;
    w = constraints.constrain_width(w);

    const float right_arrow_w = data.is_click_enabled ? 24.0f : 0.0f;
    float tx = data.is_nested ? (kPadX + kIconSize + kIconGap) : kPadX;
    if (!data.header_icon_svg.empty() && !data.is_nested) {
        tx += kIconSize + kIconGap;
    }

    float content_w = 0.0f;
    float content_h = 0.0f;
    if (content_box) {
        float max_cw = std::max(40.0f, w - tx - kPadX);
        content_box->layout(BoxConstraints::loose(Vec2{max_cw, 200.0f}), true);
        content_w = content_box->size().x;
        content_h = content_box->size().y;
    }

    const float inline_text_w = (content_box ? (w - kPadX - right_arrow_w - content_w - 12.0f)
                                             : (w - kPadX - right_arrow_w)) - tx;
    m.stacked = (content_box != nullptr) &&
                ((w < 480.0f && content_w > 84.0f) || inline_text_w < 140.0f);

    const float text_avail_w = std::max(
        60.0f,
        m.stacked ? (w - kPadX - right_arrow_w - tx) : inline_text_w);

    m.header_lines = wrap_settings_text(data.header, 14.0f, FontWeight::Medium, text_avail_w);
    m.desc_lines = wrap_settings_text(data.description, 12.0f, FontWeight::Regular, text_avail_w);

    m.header_line_h = TextMeasure::measure("A", 14.0f, FontWeight::Medium).y;
    m.desc_line_h = TextMeasure::measure("A", 12.0f, FontWeight::Regular).y;

    float text_h = m.header_line_h * static_cast<float>(std::max<size_t>(1, m.header_lines.size()));
    if (!m.desc_lines.empty()) {
        text_h += 3.0f + m.desc_line_h * static_cast<float>(m.desc_lines.size());
    }
    m.text_block_h = text_h;

    float total_h = 0.0f;
    if (m.stacked) {
        float row1_h = std::max(kIconSize, text_h);
        m.row1_h = row1_h;
        total_h = kPadY + row1_h + 10.0f + content_h + kPadY;
    } else {
        float min_card_h = data.is_nested ? (data.description.empty() ? 48.0f : 56.0f)
                                          : (data.description.empty() ? 56.0f : 66.0f);
        total_h = std::max({min_card_h, text_h + kPadY * 2.0f, content_h + kPadY * 2.0f});
        m.row1_h = total_h;
    }

    m.total_size = constraints.constrain(Vec2{w, std::round(total_h)});

    if (content_box) {
        if (m.stacked) {
            float cx = tx;
            if (cx + content_w > m.total_size.x - kPadX) {
                cx = std::max(kPadX, m.total_size.x - kPadX - content_w);
            }
            float cy = kPadY + m.row1_h + 10.0f;
            content_box->set_offset(Vec2{std::round(cx), std::round(cy)});
        } else {
            float cx = m.total_size.x - kPadX - right_arrow_w - content_w;
            float cy = (m.total_size.y - content_h) * 0.5f;
            content_box->set_offset(Vec2{std::round(cx), std::round(cy)});
        }
    }

    return m;
}

void FluentSettingsCardStyle::paint(PaintContext& ctx,
                                    const Rect& bounds,
                                    const SettingsCardData& data,
                                    const SettingsCardInteractiveState& state,
                                    const SettingsCardStyleConfig& config,
                                    const SettingsCardLayoutMetrics& metrics,
                                    RenderBox* content_box,
                                    const Theme& t) {
    const float w = bounds.width();
    const float h = bounds.height();

    Color bg, bd, title_col, desc_col, icon_col;
    if (t.is_dark) {
        if (data.is_nested) {
            bg = (data.is_click_enabled && !data.disabled)
                ? (state.is_pressed ? t.colors.subtle_fill_tertiary : (state.is_hovered ? t.colors.subtle_fill_secondary : Color::transparent()))
                : Color::transparent();
            bd = Color::transparent();
        } else {
            bg = (data.is_click_enabled && !data.disabled)
                ? (state.is_pressed ? t.colors.card_surface_pressed
                   : (state.is_hovered ? t.colors.card_surface_hover : t.colors.card_surface))
                : t.colors.card_surface;
            bd = Color{1, 1, 1, 0.075f};
        }
        title_col = Color{1, 1, 1, data.disabled ? 0.36f : 0.96f};
        desc_col  = Color{1, 1, 1, data.disabled ? 0.28f : 0.62f};
        icon_col  = Color{1, 1, 1, data.disabled ? 0.32f : 0.88f};
    } else {
        if (data.is_nested) {
            bg = (data.is_click_enabled && !data.disabled)
                ? (state.is_pressed ? t.colors.subtle_fill_tertiary : (state.is_hovered ? t.colors.subtle_fill_secondary : Color::transparent()))
                : Color::transparent();
            bd = Color::transparent();
        } else {
            bg = (data.is_click_enabled && !data.disabled)
                ? (state.is_pressed ? t.colors.card_surface_pressed
                   : (state.is_hovered ? t.colors.card_surface_hover : t.colors.card_surface))
                : t.colors.card_surface;
            bd = t.colors.card_stroke;
        }
        title_col = Color{0, 0, 0, data.disabled ? 0.36f : 0.90f};
        desc_col  = Color{0, 0, 0, data.disabled ? 0.28f : 0.56f};
        icon_col  = Color{0, 0, 0, data.disabled ? 0.32f : 0.78f};
    }

    if (bg.a > 0.001f) {
        ctx.draw_rect(bounds, bg, data.is_nested ? 0.0f : 4.0f, 0.0f);
    }
    if (bd.a > 0.001f) {
        ctx.draw_rect(bounds, bd, 4.0f, 1.0f);
    }
    if (config.directional_rim && !data.is_nested) {
        const Color top_hi = t.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.24f} : Color{1.0f, 1.0f, 1.0f, 0.72f};
        const Color bot_sh = t.is_dark ? Color{0.0f, 0.0f, 0.0f, 0.32f} : Color{0.0f, 0.0f, 0.0f, 0.14f};
        ctx.draw_directional_rim(bounds, top_hi, bot_sh, 4.0f, 1.0f, Vec2{-0.18f, -0.98f}, 0.25f);
    }

    if (t.resolve_pointer_reveal(config.enable_pointer_reveal) && state.pointer_active && !data.disabled) {
        const Color surface = t.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.08f}
                                        : Color{0.0f, 0.0f, 0.0f, 0.05f};
        const Color edge = t.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.28f}
                                     : Color{0.0f, 0.0f, 0.0f, 0.20f};
        ctx.draw_pointer_reveal(bounds, state.pointer_local_pos, 80.0f, surface, edge,
                                data.is_nested ? 0.0f : 4.0f, data.is_nested ? 0.0f : 1.0f);
    }

    // 左侧图标与标题/描述文本
    float tx = data.is_nested ? (kPadX + kIconSize + kIconGap) : kPadX;
    const float row1_center_y = metrics.stacked ? (kPadY + metrics.row1_h * 0.5f) : (h * 0.5f);
    if (!data.header_icon_svg.empty()) {
        float ix = data.is_nested ? (kPadX + 2.0f) : kPadX;
        Rect ir = Rect::from_xywh(ix, std::round(row1_center_y - kIconSize * 0.5f), kIconSize, kIconSize);
        SvgEngine::draw_svg_path(ctx, data.header_icon_svg, 24.0f, 24.0f, ir, icon_col);
        if (!data.is_nested) tx += kIconSize + kIconGap;
    }

    float ty = metrics.stacked
        ? std::round(kPadY + (metrics.row1_h - metrics.text_block_h) * 0.5f)
        : std::round((h - metrics.text_block_h) * 0.5f);

    float right_limit = (!metrics.stacked && content_box)
        ? (content_box->offset().x - 12.0f)
        : (w - kPadX - (data.is_click_enabled ? 24.0f : 0.0f));
    float text_clip_w = std::max(20.0f, right_limit - tx);
    ctx.push_clip(Rect::from_xywh(tx, 0.0f, text_clip_w, h), 0.0f);
    float cur_y = ty;
    if (metrics.header_lines.empty()) {
        ctx.draw_text(data.header, PointF{tx, cur_y}, 14.0f, title_col, FontWeight::Medium);
        cur_y += metrics.header_line_h;
    } else {
        for (const auto& line : metrics.header_lines) {
            ctx.draw_text(line, PointF{tx, cur_y}, 14.0f, title_col, FontWeight::Medium);
            cur_y += metrics.header_line_h;
        }
    }
    if (!metrics.desc_lines.empty()) {
        cur_y += 3.0f;
        for (const auto& line : metrics.desc_lines) {
            ctx.draw_text(line, PointF{tx, cur_y}, 12.0f, desc_col);
            cur_y += metrics.desc_line_h;
        }
    }
    ctx.pop_clip();

    // 右侧真实子控件
    if (content_box) {
        PaintContext::OffsetScope scope(ctx, content_box->offset());
        content_box->paint(ctx);
    }

    // 可点击卡片右侧跳转箭头
    if (data.is_click_enabled) {
        Rect ar = Rect::from_xywh(w - kPadX - 16.0f, 0.0f, 16.0f, h);
        if (!data.action_icon_svg.empty()) {
            Rect ir = Rect::from_xywh(w - kPadX - 16.0f, std::round((h - 14.0f) * 0.5f), 14.0f, 14.0f);
            SvgEngine::draw_svg_path(ctx, data.action_icon_svg, 24.0f, 24.0f, ir, desc_col);
        } else {
            fluent_icons::draw_centered(ctx, fluent_icons::kChevronRight, ar, 11.0f, desc_col);
        }
    }
}

void FluentSettingsExpanderStyle::sync_expanded(bool expanded, bool immediate, StyleHost& host) {
    m_target_expanded = expanded;
    if (immediate) {
        m_expand_anim = expanded ? 1.0f : 0.0f;
    } else {
        m_anim_time = std::chrono::steady_clock::now();
    }
    host.request_layout();
}

void FluentSettingsExpanderStyle::update_animation(StyleHost& host) {
    float target = m_target_expanded ? 1.0f : 0.0f;
    if (!MotionSettings::animations_enabled()) {
        if (m_expand_anim != target) {
            m_expand_anim = target;
            host.request_layout();
        }
        return;
    }
    if (std::abs(m_expand_anim - target) < 0.004f) {
        if (m_expand_anim != target) {
            m_expand_anim = target;
            host.request_layout();
        }
        return;
    }
    auto now = std::chrono::steady_clock::now();
    float dt = std::clamp(std::chrono::duration<float>(now - m_anim_time).count(), 0.0f, 0.05f);
    m_anim_time = now;
    m_expand_anim += (target - m_expand_anim) * std::min(1.0f, dt * 16.0f);
    host.request_layout();
}

SettingsExpanderLayoutMetrics FluentSettingsExpanderStyle::layout(
    const SettingsExpanderData& data,
    const SettingsExpanderStyleConfig&,
    const BoxConstraints& constraints,
    RenderBox* header_content_box,
    const std::vector<std::shared_ptr<RenderBox>>& item_boxes) const {
    SettingsExpanderLayoutMetrics m;
    float w = std::isfinite(constraints.max_width) ? constraints.max_width : 520.0f;
    w = constraints.constrain_width(w);

    float tx = kPadX;
    if (!data.header_icon_svg.empty()) {
        tx += kIconSize + kIconGap;
    }

    float hc_w = 0.0f, hc_h = 0.0f;
    if (header_content_box) {
        float max_hcw = std::max(40.0f, w - tx - kPadX);
        header_content_box->layout(BoxConstraints::loose(Vec2{max_hcw, 120.0f}), true);
        hc_w = header_content_box->size().x;
        hc_h = header_content_box->size().y;
    }

    const float inline_text_w = (header_content_box ? (w - kPadX - 32.0f - hc_w - 12.0f)
                                                    : (w - kPadX - 32.0f)) - tx;
    m.header_stacked = (header_content_box != nullptr) &&
                       ((w < 480.0f && hc_w > 84.0f) || inline_text_w < 140.0f);

    const float text_avail_w = std::max(
        60.0f,
        m.header_stacked ? (w - kPadX - 32.0f - tx) : inline_text_w);

    m.header_lines = wrap_settings_text(data.header, 14.0f, FontWeight::Medium, text_avail_w);
    m.desc_lines = wrap_settings_text(data.description, 12.0f, FontWeight::Regular, text_avail_w);
    m.header_line_h = TextMeasure::measure("A", 14.0f, FontWeight::Medium).y;
    m.desc_line_h = TextMeasure::measure("A", 12.0f, FontWeight::Regular).y;

    float text_h = m.header_line_h * static_cast<float>(std::max<size_t>(1, m.header_lines.size()));
    if (!m.desc_lines.empty()) {
        text_h += 3.0f + m.desc_line_h * static_cast<float>(m.desc_lines.size());
    }
    m.text_block_h = text_h;

    if (m.header_stacked) {
        m.header_row1_h = std::max(kIconSize, text_h);
        m.header_h = std::round(kPadY + m.header_row1_h + 10.0f + hc_h + kPadY);
        if (header_content_box) {
            float hx = tx;
            if (hx + hc_w > w - kPadX) {
                hx = std::max(kPadX, w - kPadX - hc_w);
            }
            float hy = kPadY + m.header_row1_h + 10.0f;
            header_content_box->set_offset(Vec2{std::round(hx), std::round(hy)});
        }
    } else {
        m.header_h = std::round(std::max({data.description.empty() ? 56.0f : 66.0f, text_h + kPadY * 2.0f, hc_h + kPadY * 2.0f}));
        m.header_row1_h = m.header_h;
        if (header_content_box) {
            float hx = w - kPadX - 32.0f - hc_w;
            float hy = (m.header_h - hc_h) * 0.5f;
            header_content_box->set_offset(Vec2{std::round(hx), std::round(hy)});
        }
    }

    float y = m.header_h;
    for (const auto& it : item_boxes) {
        if (!it) continue;
        y += 1.0f;
        BoxConstraints ic{w, w, 0.0f, std::numeric_limits<float>::infinity()};
        it->layout(ic, true);
        it->set_offset(Vec2{0.0f, y});
        y += it->size().y;
    }
    m.full_body_h = std::max(0.0f, y - m.header_h);
    float total_h = m.header_h + std::round(m.full_body_h * m_expand_anim);
    m.total_size = constraints.constrain(Vec2{w, total_h});
    return m;
}

void FluentSettingsExpanderStyle::paint(PaintContext& ctx,
                                        const Rect& bounds,
                                        const SettingsExpanderData& data,
                                        const SettingsExpanderInteractiveState& state,
                                        const SettingsExpanderStyleConfig& config,
                                        const SettingsExpanderLayoutMetrics& metrics,
                                        RenderBox* header_content_box,
                                        const std::vector<std::shared_ptr<RenderBox>>& item_boxes,
                                        const Theme& t,
                                        StyleHost& host) {
    update_animation(host);

    const float w = bounds.width();
    const float h = bounds.height();
    const bool show_body = (m_expand_anim > 0.005f && metrics.full_body_h > 0.5f);

    Color hdr_bg, body_bg, bd, div_col, title_col, desc_col, icon_col;
    if (t.is_dark) {
        hdr_bg = state.is_pressed ? t.colors.card_surface_pressed
               : (state.is_hovered ? t.colors.card_surface_hover : t.colors.card_surface);
        body_bg = t.colors.layer_surface;
        bd = Color{1, 1, 1, 0.075f};
        div_col = Color{1, 1, 1, 0.065f};
        title_col = Color{1, 1, 1, data.disabled ? 0.36f : 0.96f};
        desc_col  = Color{1, 1, 1, data.disabled ? 0.28f : 0.62f};
        icon_col  = Color{1, 1, 1, data.disabled ? 0.32f : 0.88f};
    } else {
        hdr_bg = state.is_pressed ? t.colors.card_surface_pressed
               : (state.is_hovered ? t.colors.card_surface_hover : t.colors.card_surface);
        body_bg = t.colors.layer_surface;
        bd = t.colors.card_stroke;
        div_col = t.colors.divider_stroke;
        title_col = Color{0, 0, 0, data.disabled ? 0.36f : 0.90f};
        desc_col  = Color{0, 0, 0, data.disabled ? 0.28f : 0.56f};
        icon_col  = Color{0, 0, 0, data.disabled ? 0.32f : 0.78f};
    }

    // 1. 头部底板 + 展开体底板
    ctx.push_clip(bounds, 4.0f);
    ctx.draw_rect(Rect::from_xywh(0.0f, 0.0f, w, metrics.header_h), hdr_bg, 0.0f, 0.0f);
    // 无论 show_body 与否都用不透明底板填满 [header_h, h)，覆盖动画末帧尚未重排收敛的残余高度，杜绝旧像素残留
    ctx.draw_rect(Rect::from_xywh(0.0f, metrics.header_h, w, std::max(0.0f, h - metrics.header_h)), body_bg, 0.0f, 0.0f);

    if (t.resolve_pointer_reveal(config.enable_pointer_reveal) && state.pointer_in_header && !data.disabled) {
        const Color surface = t.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.08f}
                                        : Color{0.0f, 0.0f, 0.0f, 0.05f};
        const Color edge = t.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.28f}
                                     : Color{0.0f, 0.0f, 0.0f, 0.20f};
        const float hdr_bot_r = show_body ? 0.0f : 4.0f;
        ctx.draw_pointer_reveal_rounded(Rect::from_xywh(0.0f, 0.0f, w, metrics.header_h), state.pointer_local_pos,
                                        80.0f, surface, edge, 4.0f, 4.0f, hdr_bot_r, hdr_bot_r, 1.0f);
    }

    // 2. 头部图标与标题/副标题
    float tx = kPadX;
    const float row1_center_y = metrics.header_stacked ? (kPadY + metrics.header_row1_h * 0.5f) : (metrics.header_h * 0.5f);
    if (!data.header_icon_svg.empty()) {
        Rect ir = Rect::from_xywh(kPadX, std::round(row1_center_y - kIconSize * 0.5f), kIconSize, kIconSize);
        SvgEngine::draw_svg_path(ctx, data.header_icon_svg, 24.0f, 24.0f, ir, icon_col);
        tx += kIconSize + kIconGap;
    }
    float ty = metrics.header_stacked
        ? std::round(kPadY + (metrics.header_row1_h - metrics.text_block_h) * 0.5f)
        : std::round((metrics.header_h - metrics.text_block_h) * 0.5f);
    float right_lim = (!metrics.header_stacked && header_content_box)
        ? (header_content_box->offset().x - 12.0f)
        : (w - kPadX - 32.0f);
    ctx.push_clip(Rect::from_xywh(tx, 0.0f, std::max(20.0f, right_lim - tx), metrics.header_h), 0.0f);
    float cur_y = ty;
    if (metrics.header_lines.empty()) {
        ctx.draw_text(data.header, PointF{tx, cur_y}, 14.0f, title_col, FontWeight::Medium);
        cur_y += metrics.header_line_h;
    } else {
        for (const auto& line : metrics.header_lines) {
            ctx.draw_text(line, PointF{tx, cur_y}, 14.0f, title_col, FontWeight::Medium);
            cur_y += metrics.header_line_h;
        }
    }
    if (!metrics.desc_lines.empty()) {
        cur_y += 3.0f;
        for (const auto& line : metrics.desc_lines) {
            ctx.draw_text(line, PointF{tx, cur_y}, 12.0f, desc_col);
            cur_y += metrics.desc_line_h;
        }
    }
    ctx.pop_clip();

    // 3. 头部右侧可选真实控件
    if (header_content_box) {
        PaintContext::OffsetScope scope(ctx, header_content_box->offset());
        header_content_box->paint(ctx);
    }

    // 4. 右侧展开/收起箭头
    Rect chev_r = Rect::from_xywh(w - kPadX - 20.0f,
                                  metrics.header_stacked ? kPadY : 0.0f,
                                  20.0f,
                                  metrics.header_stacked ? metrics.header_row1_h : metrics.header_h);
    fluent_icons::draw_centered(ctx, data.is_expanded ? fluent_icons::kChevronUp : fluent_icons::kChevronDown,
                                chev_r, 11.0f, desc_col);

    // 5. 展开体内的所有子设置项
    if (show_body) {
        ctx.push_clip(Rect::from_xywh(0.0f, metrics.header_h, w, std::max(0.0f, h - metrics.header_h)), 0.0f);
        for (const auto& it : item_boxes) {
            if (!it) continue;
            ctx.draw_rect(Rect::from_xywh(0.0f, it->offset().y - 1.0f, w, 1.0f), div_col, 0.0f, 0.0f);
            PaintContext::OffsetScope scope(ctx, it->offset());
            it->paint(ctx);
        }
        ctx.pop_clip();
    }
    ctx.pop_clip();

    // 6. 统一外框 1px 描边
    ctx.draw_rect(bounds, bd, 4.0f, 1.0f);
}

} // namespace ktui
