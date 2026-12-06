#include <ktui/widgets/info_bar/info_bar_style.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/svg_engine.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <cmath>

namespace ktui {

ResolvedInfoBarStyle InfoBarStyleResolver::resolve(const Theme& theme) noexcept {
    ResolvedInfoBarStyle style;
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

Vec2 FluentInfoBarStyle::measure(const InfoBarData& data,
                                 const BoxConstraints& constraints) const noexcept {
    if (!data.is_open) return Vec2{0.0f, 0.0f};
    float w = constraints.constrain_width(
        std::isfinite(constraints.max_width) ? constraints.max_width : 420.0f);
    float h = constraints.constrain_height(48.0f);
    return Vec2{w, h};
}

const char* FluentInfoBarStyle::severity_svg_path(InfoBarSeverity sev) noexcept {
    switch (sev) {
        case InfoBarSeverity::Success:
            return "M12 2c5.523 0 10 4.477 10 10s-4.477 10-10 10S2 17.523 2 12 6.477 2 12 2Zm3.22 6.97-4.47 4.47-1.97-1.97a.75.75 0 0 0-1.06 1.06l2.5 2.5a.75.75 0 0 0 1.06 0l5-5a.75.75 0 1 0-1.06-1.06Z";
        case InfoBarSeverity::Warning:
            return "M10.909 2.782a2.25 2.25 0 0 1 3.918 0l7.145 12.662A2.25 2.25 0 0 1 20.013 19H5.723a2.25 2.25 0 0 1-1.959-3.556l7.145-12.662ZM12.868 8a.75.75 0 0 0-.75.75v3.75a.75.75 0 0 0 1.5 0V8.75a.75.75 0 0 0-.75-.75Zm0 6.5a1 1 0 1 0 0 2 1 1 0 0 0 0-2Z";
        case InfoBarSeverity::Error:
            return "M12 2c5.523 0 10 4.477 10 10s-4.477 10-10 10S2 17.523 2 12 6.477 2 12 2Zm2.47 6.47L12 10.94 9.53 8.47a.75.75 0 0 0-1.06 1.06L10.94 12l-2.47 2.47a.75.75 0 1 0 1.06 1.06L12 13.06l2.47 2.47a.75.75 0 1 0 1.06-1.06L13.06 12l2.47-2.47a.75.75 0 0 0-1.06-1.06Z";
        case InfoBarSeverity::Informational:
        default:
            return "M12 2c5.523 0 10 4.477 10 10s-4.477 10-10 10S2 17.523 2 12 6.477 2 12 2Zm0 8.25a.75.75 0 0 0-.75.75v5.5a.75.75 0 0 0 1.5 0V11a.75.75 0 0 0-.75-.75Zm0-3.25a1 1 0 1 0 0 2 1 1 0 0 0 0-2Z";
    }
}

void FluentInfoBarStyle::resolve_colors(InfoBarSeverity sev, const Theme& theme,
                                        Color& bg, Color& border,
                                        Color& icon_col, Color& text_col, Color& msg_col) noexcept {
    if (theme.is_dark) {
        text_col = Color{1.0f, 1.0f, 1.0f, 0.96f};
        msg_col  = Color{1.0f, 1.0f, 1.0f, 0.78f};
        border   = Color{1.0f, 1.0f, 1.0f, 0.08f};
        switch (sev) {
            case InfoBarSeverity::Success:
                bg       = Color{57.0f / 255.0f, 61.0f / 255.0f, 27.0f / 255.0f, 0.95f};
                icon_col = Color{108.0f / 255.0f, 203.0f / 255.0f, 95.0f / 255.0f, 1.0f};
                break;
            case InfoBarSeverity::Warning:
                bg       = Color{67.0f / 255.0f, 53.0f / 255.0f, 25.0f / 255.0f, 0.95f};
                icon_col = Color{252.0f / 255.0f, 225.0f / 255.0f, 0.0f, 1.0f};
                break;
            case InfoBarSeverity::Error:
                bg       = Color{68.0f / 255.0f, 39.0f / 255.0f, 38.0f / 255.0f, 0.95f};
                icon_col = Color{255.0f / 255.0f, 153.0f / 255.0f, 164.0f / 255.0f, 1.0f};
                break;
            case InfoBarSeverity::Informational:
            default:
                bg       = Color{1.0f, 1.0f, 1.0f, 0.055f};
                icon_col = Color{96.0f / 255.0f, 205.0f / 255.0f, 255.0f / 255.0f, 1.0f};
                break;
        }
    } else {
        text_col = Color{0.0f, 0.0f, 0.0f, 0.90f};
        msg_col  = Color{0.0f, 0.0f, 0.0f, 0.72f};
        border   = Color{0.0f, 0.0f, 0.0f, 0.08f};
        switch (sev) {
            case InfoBarSeverity::Success:
                bg       = Color{223.0f / 255.0f, 246.0f / 255.0f, 221.0f / 255.0f, 1.0f};
                icon_col = Color{15.0f / 255.0f, 123.0f / 255.0f, 15.0f / 255.0f, 1.0f};
                break;
            case InfoBarSeverity::Warning:
                bg       = Color{255.0f / 255.0f, 244.0f / 255.0f, 206.0f / 255.0f, 1.0f};
                icon_col = Color{157.0f / 255.0f, 93.0f / 255.0f, 0.0f, 1.0f};
                break;
            case InfoBarSeverity::Error:
                bg       = Color{253.0f / 255.0f, 231.0f / 255.0f, 233.0f / 255.0f, 1.0f};
                icon_col = Color{196.0f / 255.0f, 43.0f / 255.0f, 28.0f / 255.0f, 1.0f};
                break;
            case InfoBarSeverity::Informational:
            default:
                bg       = Color{244.0f / 255.0f, 244.0f / 255.0f, 244.0f / 255.0f, 0.95f};
                icon_col = Color{0.0f, 95.0f / 255.0f, 184.0f / 255.0f, 1.0f};
                break;
        }
    }
}

void FluentInfoBarStyle::paint(PaintContext& ctx,
                               const Rect& r,
                               const InfoBarData& data,
                               const InfoBarInteractiveState& state,
                               const Theme& theme,
                               InfoBarHitRegions& out_hits) {
    out_hits = InfoBarHitRegions{};
    if (!data.is_open || r.width() <= 1.0f || r.height() <= 1.0f) return;

    Color bg, border, icon_col, text_col, msg_col;
    resolve_colors(data.severity, theme, bg, border, icon_col, text_col, msg_col);

    ctx.draw_rect(r, bg, 4.0f, 0.0f);
    ctx.draw_rect(r, border, 4.0f, 1.0f);

    const float icon_y = std::round((r.height() - 18.0f) * 0.5f);
    Rect icon_r = Rect::from_xywh(14.0f, icon_y, 18.0f, 18.0f);
    SvgEngine::draw_svg_path(ctx, severity_svg_path(data.severity), 24.0f, 24.0f, icon_r, icon_col, 0.0f, true);

    float right_x = r.max_x - 10.0f;
    if (data.is_closable) {
        out_hits.close_rect = Rect::from_xywh(right_x - 28.0f, std::round((r.height() - 28.0f) * 0.5f), 28.0f, 28.0f);
        if (state.close_hovered) {
            Color hov = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.08f} : Color{0.0f, 0.0f, 0.0f, 0.05f};
            ctx.draw_rect(out_hits.close_rect, hov, 4.0f, 0.0f);
        }
        float cx = std::round(out_hits.close_rect.min_x + 14.0f);
        float cy = std::round(out_hits.close_rect.min_y + 14.0f);
        Color xc = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.78f} : Color{0.0f, 0.0f, 0.0f, 0.68f};
        ctx.draw_line(PointF{cx - 4.0f, cy - 4.0f}, PointF{cx + 4.0f, cy + 4.0f}, xc, 1.25f);
        ctx.draw_line(PointF{cx + 4.0f, cy - 4.0f}, PointF{cx - 4.0f, cy + 4.0f}, xc, 1.25f);
        right_x -= 34.0f;
    }

    if (!data.action_text.empty()) {
        Vec2 asz = TextMeasure::measure(data.action_text, 12.5f);
        float aw = std::ceil(asz.x + 22.0f);
        float ah = 28.0f;
        out_hits.action_rect = Rect::from_xywh(right_x - aw, std::round((r.height() - ah) * 0.5f), aw, ah);
        Color abg = theme.is_dark
            ? (state.action_hovered ? Color{1.0f, 1.0f, 1.0f, 0.11f} : Color{1.0f, 1.0f, 1.0f, 0.06f})
            : (state.action_hovered ? Color{0.0f, 0.0f, 0.0f, 0.06f} : Color{1.0f, 1.0f, 1.0f, 0.85f});
        Color abd = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.12f} : Color{0.0f, 0.0f, 0.0f, 0.12f};
        ctx.draw_rect(out_hits.action_rect, abg, 4.0f, 0.0f);
        ctx.draw_rect(out_hits.action_rect, abd, 4.0f, 1.0f);
        ctx.draw_text(data.action_text,
                      PointF{std::round(out_hits.action_rect.min_x + (aw - asz.x) * 0.5f),
                             std::round(out_hits.action_rect.min_y + (ah - asz.y) * 0.5f)},
                      12.5f, text_col);
        right_x -= (aw + 8.0f);
    }

    float text_x = 42.0f;
    float text_w = std::max(0.0f, right_x - text_x);
    if (text_w > 4.0f) {
        ctx.push_clip(Rect::from_xywh(text_x, 0.0f, text_w, r.height()), 0.0f);
        float cur_x = text_x;
        if (!data.title.empty()) {
            Vec2 tsz = TextMeasure::measure(data.title, 13.5f);
            ctx.draw_text(data.title, PointF{std::round(cur_x), std::round((r.height() - tsz.y) * 0.5f)}, 13.5f, text_col);
            cur_x += tsz.x + 10.0f;
        }
        if (!data.message.empty()) {
            Vec2 msz = TextMeasure::measure(data.message, 13.0f);
            ctx.draw_text(data.message, PointF{std::round(cur_x), std::round((r.height() - msz.y) * 0.5f)}, 13.0f, msg_col);
        }
        ctx.pop_clip();
    }
}

} // namespace ktui
