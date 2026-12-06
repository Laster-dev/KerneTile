#include <ktui/widgets/auto_suggest_box/auto_suggest_box_style.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/widgets/common/fluent_icons.hpp>

#include <algorithm>
#include <cmath>

namespace ktui {

ResolvedAutoSuggestBoxStyle AutoSuggestBoxStyleResolver::resolve(const Theme& theme) noexcept {
    ResolvedAutoSuggestBoxStyle style;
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

AutoSuggestBoxLayoutMetrics FluentAutoSuggestBoxStyle::layout(
    const AutoSuggestBoxData& data,
    const BoxConstraints& constraints,
    const Theme& /*theme*/) const {
    AutoSuggestBoxLayoutMetrics m;
    m.header_height = data.header.empty() ? 0.0f : 22.0f;
    float w = (data.width > 0.0f) ? data.width : (std::isfinite(constraints.max_width) ? constraints.max_width : 280.0f);
    m.size = constraints.constrain(Vec2{w, m.header_height + 32.0f});
    m.input_height = std::max(32.0f, m.size.y - m.header_height);
    m.box_rect = Rect::from_xywh(0.0f, m.header_height, m.size.x, m.input_height);
    m.search_btn_rect = Rect::from_xywh(m.box_rect.max_x - 30.0f, m.box_rect.min_y + 3.0f, 26.0f, std::max(0.0f, m.box_rect.height() - 6.0f));
    m.clear_btn_rect = Rect::from_xywh(m.search_btn_rect.min_x - 26.0f, m.search_btn_rect.min_y, 24.0f, m.search_btn_rect.height());
    return m;
}

void FluentAutoSuggestBoxStyle::paint_header(PaintContext& ctx,
                                             Vec2 /*size*/,
                                             const AutoSuggestBoxData& data,
                                             const AutoSuggestBoxInteractiveState& state,
                                             const Theme& theme) {
    if (data.header.empty()) return;
    Color text_col = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, state.is_disabled ? 0.36f : 0.96f}
                                   : Color{0.0f, 0.0f, 0.0f, state.is_disabled ? 0.36f : 0.92f};
    ctx.draw_text(data.header, PointF{0.0f, 2.0f}, 13.0f, text_col);
}

void FluentAutoSuggestBoxStyle::paint_action_buttons(PaintContext& ctx,
                                                     const AutoSuggestBoxLayoutMetrics& metrics,
                                                     const AutoSuggestBoxData& /*data*/,
                                                     const AutoSuggestBoxInteractiveState& state,
                                                     const Theme& theme) {
    Color btn_hov = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.08f} : Color{0.0f, 0.0f, 0.0f, 0.055f};
    Color icon_col = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, state.is_disabled ? 0.30f : 0.78f}
                                   : Color{0.0f, 0.0f, 0.0f, state.is_disabled ? 0.30f : 0.72f};

    if (state.show_clear) {
        if (state.hover_clear) ctx.draw_rect(metrics.clear_btn_rect, btn_hov, 4.0f, 0.0f);
        fluent_icons::draw_centered(ctx, fluent_icons::kClose, metrics.clear_btn_rect, 12.0f, icon_col);
    }
    if (state.hover_search && !state.is_disabled) ctx.draw_rect(metrics.search_btn_rect, btn_hov, 4.0f, 0.0f);
    fluent_icons::draw_centered(ctx, fluent_icons::kSearch, metrics.search_btn_rect, 14.0f, icon_col);
}

Vec2 FluentAutoSuggestBoxStyle::measure_popup(
    const std::vector<std::string>& suggestions,
    float width,
    const Theme& /*theme*/) const {
    const size_t count = std::max<size_t>(1, suggestions.size());
    float content_h = static_cast<float>(count) * kItemH + 8.0f;
    return Vec2{std::max(160.0f, width), std::min(content_h, kMaxPopupH)};
}

void FluentAutoSuggestBoxStyle::paint_popup(PaintContext& ctx,
                                            Vec2 size,
                                            const std::vector<std::string>& suggestions,
                                            const AutoSuggestPopupState& state,
                                            const Theme& theme,
                                            StyleHost& host) {
    auto st = m_popup_surface.tick();
    if (st.animating) host.request_paint();

    const auto resolved_style = AutoSuggestBoxStyleResolver::resolve(theme);
    float anim_h = std::max(24.0f, size.y * (0.78f + 0.22f * st.ease));
    float alpha = st.alpha;

    FluentPopupSurface::paint_panel(ctx, theme, Rect::from_xywh(0.0f, 0.0f, size.x, anim_h), alpha);

    Color hov_bg = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.068f * alpha} : Color{0.0f, 0.0f, 0.0f, 0.045f * alpha};
    Color hi_bg  = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.095f * alpha} : Color{0.0f, 0.0f, 0.0f, 0.065f * alpha};
    Color text_c = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.95f * alpha}  : Color{0.0f, 0.0f, 0.0f, 0.90f * alpha};
    Color mute_c = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.48f * alpha}  : Color{0.0f, 0.0f, 0.0f, 0.48f * alpha};

    if (suggestions.empty()) {
        const char* empty_lbl = FrameworkStrings::current().no_matching_results;
        Vec2 ts = TextMeasure::measure(empty_lbl, 13.0f);
        ctx.draw_text(empty_lbl, PointF{14.0f, std::round((anim_h - ts.y) * 0.5f)}, 13.0f, mute_c);
        return;
    }

    ctx.push_clip(Rect::from_xywh(1.0f, 4.0f, size.x - 2.0f, std::max(0.0f, anim_h - 8.0f)));
    float y = 4.0f - state.scroll_offset;
    for (size_t i = 0; i < suggestions.size(); ++i) {
        Rect row = Rect::from_xywh(4.0f, y, size.x - 8.0f, kItemH);
        if (row.max_y >= 0.0f && row.min_y <= anim_h) {
            if (static_cast<int>(i) == state.highlighted_index) {
                ctx.draw_rect(row, hi_bg, 4.0f, 0.0f);
                Color pill = resolved_style.accent;
                pill.a *= alpha;
                ctx.draw_rect(Rect::from_xywh(row.min_x + 2.0f, row.min_y + 8.0f, 3.0f, kItemH - 16.0f), pill, 1.5f, 0.0f);
            } else if (static_cast<int>(i) == state.hovered_index) {
                ctx.draw_rect(row, hov_bg, 4.0f, 0.0f);
            }
            Vec2 ts = TextMeasure::measure(suggestions[i], 13.0f);
            ctx.draw_text(suggestions[i],
                          PointF{row.min_x + 12.0f, std::round(row.min_y + (kItemH - ts.y) * 0.5f)},
                          13.0f, text_c);
        }
        y += kItemH;
    }
    ctx.pop_clip();
}

} // namespace ktui
