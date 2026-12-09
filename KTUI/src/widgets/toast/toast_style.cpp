#include <ktui/widgets/toast/toast_style.hpp>
#include <ktui/presentation/text_measure.hpp>

#include <algorithm>
#include <cmath>

namespace ktui {

namespace {

struct ToastTextLayout {
    float width{340.0f};
    float height{52.0f};
    float text_x{42.0f};
    float text_w{260.0f};
    float title_line_h{19.0f};
    float msg_line_h{18.0f};
    std::vector<std::string> title_lines;
    std::vector<std::string> msg_lines;
};

ToastTextLayout compute_toast_layout(const ToastDesc& data) {
    constexpr float kLeftPad = 42.0f;
    constexpr float kRightPad = 38.0f;
    constexpr float kTopPad = 13.0f;
    constexpr float kBottomPad = 14.0f;
    constexpr float kTitleFont = 13.5f;
    constexpr float kMsgFont = 12.5f;
    constexpr float kTitleLineH = 19.0f;
    constexpr float kMsgLineH = 18.0f;
    constexpr float kTitleMsgGap = 4.0f;
    constexpr float kActionTopGap = 8.0f;
    constexpr float kActionH = 24.0f;

    ToastTextLayout out;
    out.text_x = kLeftPad;
    out.title_line_h = kTitleLineH;
    out.msg_line_h = kMsgLineH;

    // 测量单行自然宽度，允许在合理区间内自适应加宽，超长文本再自动折行
    float natural_text_w = 0.0f;
    if (!data.title.empty()) {
        natural_text_w = std::max(natural_text_w, TextMeasure::measure_width(data.title, kTitleFont));
    }
    if (!data.message.empty()) {
        natural_text_w = std::max(natural_text_w, TextMeasure::measure_width(data.message, kMsgFont));
    }
    if (!data.action_text.empty()) {
        natural_text_w = std::max(natural_text_w, TextMeasure::measure_width(data.action_text, 12.0f) + 18.0f);
    }

    const float base_w = (data.width > 0.0f) ? data.width : 340.0f;
    const float min_w = std::clamp(std::min(base_w, 280.0f), 220.0f, 340.0f);
    const float max_w = std::clamp(std::max(base_w, 440.0f), min_w, 560.0f);
    const float needed_w = std::ceil(natural_text_w + kLeftPad + kRightPad + 4.0f);
    out.width = std::clamp(needed_w, min_w, max_w);
    out.text_w = std::max(80.0f, out.width - kLeftPad - kRightPad);

    if (!data.title.empty()) {
        out.title_lines = TextMeasure::wrap_lines(data.title, kTitleFont, out.text_w);
    }
    if (!data.message.empty()) {
        out.msg_lines = TextMeasure::wrap_lines(data.message, kMsgFont, out.text_w);
    }

    float cur_h = kTopPad;
    if (!out.title_lines.empty()) {
        cur_h += static_cast<float>(out.title_lines.size()) * kTitleLineH;
    }
    if (!out.title_lines.empty() && !out.msg_lines.empty()) {
        cur_h += kTitleMsgGap;
    }
    if (!out.msg_lines.empty()) {
        cur_h += static_cast<float>(out.msg_lines.size()) * kMsgLineH;
    }
    if (!data.action_text.empty()) {
        cur_h += kActionTopGap + kActionH;
    }
    cur_h += kBottomPad;
    out.height = std::max(52.0f, std::ceil(cur_h));
    return out;
}

} // namespace

ResolvedToastStyle ToastStyleResolver::resolve(const Theme& theme) noexcept {
    ResolvedToastStyle style;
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

Vec2 FluentToastStyle::measure(const ToastDesc& data, const Theme& /*theme*/) const {
    const ToastTextLayout layout = compute_toast_layout(data);
    return Vec2{layout.width, layout.height};
}

ToastHitRegions FluentToastStyle::compute_hit_regions(
    Vec2 size,
    const ToastDesc& data,
    const Theme& /*theme*/) const {
    ToastHitRegions hits;
    Rect panel = Rect::from_xywh(0.0f, 0.0f, size.x, size.y);
    float text_x = panel.min_x + 42.0f;

    if (!data.action_text.empty()) {
        Vec2 asz = TextMeasure::measure(data.action_text, 12.0f);
        float bw = std::ceil(asz.x + 18.0f);
        float bh = 24.0f;
        hits.action_rect = Rect::from_xywh(std::round(text_x), std::round(panel.max_y - bh - 10.0f), bw, bh);
    }
    hits.close_rect = Rect::from_xywh(panel.max_x - 32.0f, panel.min_y + 10.0f, 24.0f, 24.0f);
    return hits;
}

Color FluentToastStyle::severity_color(ToastSeverity severity, bool is_dark) noexcept {
    if (is_dark) {
        switch (severity) {
            case ToastSeverity::Success: return Color{108.0f / 255.0f, 203.0f / 255.0f, 95.0f / 255.0f, 1.0f};
            case ToastSeverity::Warning: return Color{252.0f / 255.0f, 225.0f / 255.0f, 0.0f, 1.0f};
            case ToastSeverity::Error:   return Color{255.0f / 255.0f, 153.0f / 255.0f, 164.0f / 255.0f, 1.0f};
            default:                     return Color{96.0f / 255.0f, 205.0f / 255.0f, 255.0f / 255.0f, 1.0f};
        }
    }
    switch (severity) {
        case ToastSeverity::Success: return Color{15.0f / 255.0f, 123.0f / 255.0f, 15.0f / 255.0f, 1.0f};
        case ToastSeverity::Warning: return Color{157.0f / 255.0f, 93.0f / 255.0f, 0.0f, 1.0f};
        case ToastSeverity::Error:   return Color{196.0f / 255.0f, 43.0f / 255.0f, 28.0f / 255.0f, 1.0f};
        default:                     return Color{0.0f, 95.0f / 255.0f, 184.0f / 255.0f, 1.0f};
    }
}

void FluentToastStyle::paint_severity_glyph(PaintContext& ctx, ToastSeverity severity, Rect r, Color col) {
    float cx = r.min_x + r.width() * 0.5f;
    float cy = r.min_y + r.height() * 0.5f;
    switch (severity) {
        case ToastSeverity::Success:
            ctx.draw_line(PointF{cx - 3.5f, cy + 0.2f}, PointF{cx - 0.8f, cy + 3.0f}, col, 1.6f);
            ctx.draw_line(PointF{cx - 0.8f, cy + 3.0f}, PointF{cx + 4.0f, cy - 2.8f}, col, 1.6f);
            break;
        case ToastSeverity::Warning:
            ctx.draw_line(PointF{cx, cy - 3.8f}, PointF{cx, cy + 1.0f}, col, 1.6f);
            ctx.draw_rect(Rect::from_xywh(cx - 0.9f, cy + 2.6f, 1.8f, 1.8f), col, 0.9f, 0.0f);
            break;
        case ToastSeverity::Error:
            ctx.draw_line(PointF{cx - 3.0f, cy - 3.0f}, PointF{cx + 3.0f, cy + 3.0f}, col, 1.6f);
            ctx.draw_line(PointF{cx + 3.0f, cy - 3.0f}, PointF{cx - 3.0f, cy + 3.0f}, col, 1.6f);
            break;
        default:
            ctx.draw_rect(Rect::from_xywh(cx - 0.9f, cy - 4.0f, 1.8f, 1.8f), col, 0.9f, 0.0f);
            ctx.draw_line(PointF{cx, cy - 1.0f}, PointF{cx, cy + 4.0f}, col, 1.6f);
            break;
    }
}

void FluentToastStyle::paint(PaintContext& ctx,
                             Vec2 size,
                             const ToastDesc& data,
                             const ToastInteractiveState& state,
                             const Theme& theme,
                             StyleHost& /*host*/,
                             ToastHitRegions& out_hits) {
    const float w = size.x;
    const float h = size.y;
    const float alpha = state.alpha;
    Rect panel = Rect::from_xywh(state.slide_x, state.slide_y, w, h);

    // 超高模糊半透磨砂亚克力底板 (对齐 Fluent 2 Acrylic Flyout)
    Color bg = theme.is_dark
        ? Color{36.0f / 255.0f, 38.0f / 255.0f, 44.0f / 255.0f, 0.78f * alpha}
        : Color{248.0f / 255.0f, 249.0f / 255.0f, 252.0f / 255.0f, 0.82f * alpha};
    Color border = theme.is_dark
        ? Color{1.0f, 1.0f, 1.0f, 0.14f * alpha}
        : Color{0.0f, 0.0f, 0.0f, 0.12f * alpha};
    Color title_col = theme.is_dark
        ? Color{1.0f, 1.0f, 1.0f, 0.96f * alpha}
        : Color{0.0f, 0.0f, 0.0f, 0.92f * alpha};
    Color msg_col = theme.is_dark
        ? Color{1.0f, 1.0f, 1.0f, 0.78f * alpha}
        : Color{0.0f, 0.0f, 0.0f, 0.70f * alpha};
    Color accent = severity_color(data.severity, theme.is_dark);
    accent.a *= alpha;

    // 1. WinUI 3 Flyout 32dp 双层真实高斯软阴影
    ctx.draw_elevation_shadow(panel, 8.0f, theme.is_dark, 32.0f, alpha);

    // 2. WinUI 3 标准重度模糊亚克力卡片底板 + 极细 1px 描边
    if (ctx.os_popup_surface()) {
        Color solid_bg = theme.is_dark
            ? Color{38.0f / 255.0f, 40.0f / 255.0f, 46.0f / 255.0f, 0.96f * alpha}
            : Color{249.0f / 255.0f, 250.0f / 255.0f, 252.0f / 255.0f, 0.97f * alpha};
        ctx.draw_rect(panel, solid_bg, 8.0f, 0.0f);
    } else {
        ctx.draw_backdrop_blur(panel, bg, 8.0f, 44.0f);
    }
    ctx.draw_rect(panel, border, 8.0f, 1.0f);

    // 3. 左侧语义徽标圆点 + 图标
    Rect badge_r = Rect::from_xywh(std::round(panel.min_x + 14.0f), std::round(panel.min_y + 15.0f), 18.0f, 18.0f);
    ctx.draw_rect(badge_r, accent, 9.0f, 0.0f);
    Color glyph_fg = theme.is_dark ? Color{0.06f, 0.08f, 0.12f, alpha} : Color{1.0f, 1.0f, 1.0f, alpha};
    paint_severity_glyph(ctx, data.severity, badge_r, glyph_fg);

    // 4. 标题与正文（自适应多行自动折行）
    const ToastTextLayout layout = compute_toast_layout(data);
    float text_x = panel.min_x + layout.text_x;
    float text_w = std::max(40.0f, w - layout.text_x - 38.0f);
    ctx.push_clip(Rect::from_xywh(text_x, panel.min_y + 8.0f, text_w, std::max(0.0f, h - 16.0f)), 0.0f);
    float cur_y = panel.min_y + 13.0f;
    for (const auto& line : layout.title_lines) {
        if (!line.empty()) {
            ctx.draw_text(line, PointF{std::round(text_x), std::round(cur_y)}, 13.5f, title_col);
        }
        cur_y += layout.title_line_h;
    }
    if (!layout.title_lines.empty() && !layout.msg_lines.empty()) {
        cur_y += 4.0f;
    }
    for (const auto& line : layout.msg_lines) {
        if (!line.empty()) {
            ctx.draw_text(line, PointF{std::round(text_x), std::round(cur_y)}, 12.5f, msg_col);
        }
        cur_y += layout.msg_line_h;
    }
    ctx.pop_clip();

    // 5. 可选操作按钮
    out_hits.action_rect = Rect::from_xywh(0, 0, 0, 0);
    if (!data.action_text.empty()) {
        Vec2 asz = TextMeasure::measure(data.action_text, 12.0f);
        float bw = std::ceil(asz.x + 18.0f);
        float bh = 24.0f;
        out_hits.action_rect = Rect::from_xywh(std::round(text_x), std::round(panel.max_y - bh - 10.0f), bw, bh);
        Color abg = state.is_action_hovered
            ? (theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.12f * alpha} : Color{0.0f, 0.0f, 0.0f, 0.08f * alpha})
            : (theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.07f * alpha} : Color{0.0f, 0.0f, 0.0f, 0.045f * alpha});
        ctx.draw_rect(out_hits.action_rect, abg, 4.0f, 0.0f);
        ctx.draw_rect(out_hits.action_rect, border, 4.0f, 1.0f);
        ctx.draw_text(data.action_text,
                      PointF{std::round(out_hits.action_rect.min_x + (bw - asz.x) * 0.5f),
                             std::round(out_hits.action_rect.min_y + (bh - asz.y) * 0.5f)},
                      12.0f, title_col);
    }

    // 6. 右上角关闭按钮 (×)
    out_hits.close_rect = Rect::from_xywh(panel.max_x - 32.0f, panel.min_y + 10.0f, 24.0f, 24.0f);
    if (state.is_close_hovered) {
        Color cbg = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.08f * alpha} : Color{0.0f, 0.0f, 0.0f, 0.05f * alpha};
        ctx.draw_rect(out_hits.close_rect, cbg, 4.0f, 0.0f);
    }
    Color xc = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.72f * alpha} : Color{0.0f, 0.0f, 0.0f, 0.64f * alpha};
    float xcx = out_hits.close_rect.min_x + 12.0f;
    float xcy = out_hits.close_rect.min_y + 12.0f;
    ctx.draw_line(PointF{xcx - 4.0f, xcy - 4.0f}, PointF{xcx + 4.0f, xcy + 4.0f}, xc, 1.4f);
    ctx.draw_line(PointF{xcx + 4.0f, xcy - 4.0f}, PointF{xcx - 4.0f, xcy + 4.0f}, xc, 1.4f);

    // 7. 底部倒计时细进度条
    if (data.duration_sec > 0.0f && !state.is_closing) {
        float remain = std::clamp(state.remaining_fraction, 0.0f, 1.0f);
        float bar_w = std::max(0.0f, (w - 16.0f) * remain);
        Color bar_col = accent;
        bar_col.a *= 0.85f;
        ctx.draw_rect(Rect::from_xywh(panel.min_x + 8.0f, panel.max_y - 3.0f, bar_w, 2.0f), bar_col, 1.0f, 0.0f);
    }
}

} // namespace ktui
