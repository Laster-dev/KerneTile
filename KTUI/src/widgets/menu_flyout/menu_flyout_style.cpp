#include <ktui/widgets/menu_flyout/menu_flyout_style.hpp>
#include <ktui/widgets/common/fluent_icons.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/svg_engine.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <cmath>

namespace ktui {

namespace {
float g_menu_scale = 1.0f;

// 菜单内所有几何量统一等比缩放
inline float px(float logical_px) noexcept { return logical_px * g_menu_scale; }
} // namespace

void MenuFlyoutMetrics::set_scale(float scale) noexcept {
    g_menu_scale = std::clamp(scale, kMinScale, kMaxScale);
}

float MenuFlyoutMetrics::scale() noexcept { return g_menu_scale; }

float MenuFlyoutMetrics::px(float logical_px) noexcept { return logical_px * g_menu_scale; }

ResolvedMenuFlyoutStyle MenuFlyoutStyleResolver::resolve(const Theme& theme) noexcept {
    ResolvedMenuFlyoutStyle style;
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

Vec2 FluentMenuFlyoutStyle::measure_ideal_size(
    const std::vector<MenuFlyoutItem>& items,
    bool has_leading_col,
    const std::vector<std::shared_ptr<RenderBox>>& custom_boxes,
    const std::vector<std::shared_ptr<RenderBox>>& trailing_boxes) const {
    float max_w = px(164.0f);
    float total_h = px(8.0f);
    const float leading = has_leading_col ? px(24.0f) : 0.0f;

    for (size_t i = 0; i < items.size(); ++i) {
        const auto& it = items[i];
        if (it.is_separator()) {
            total_h += px(kSepH);
            continue;
        }
        if (i < custom_boxes.size() && custom_boxes[i]) {
            const float max_custom_h = std::max(420.0f, it.custom_height());
            custom_boxes[i]->layout(BoxConstraints::loose(Vec2{320.0f, max_custom_h}), true);
            float cw = custom_boxes[i]->size().x + px(14.0f);
            float ch = (it.custom_height() > 0.0f) ? it.custom_height() : (custom_boxes[i]->size().y + px(6.0f));
            max_w = std::max(max_w, cw);
            total_h += std::max(px(26.0f), ch);
            continue;
        }
        float row_h = px(kItemH);
        float lw = TextMeasure::measure_width(it.label(), px(13.0f));
        float trail_w = 0.0f;
        if (i < trailing_boxes.size() && trailing_boxes[i]) {
            trailing_boxes[i]->layout(BoxConstraints::loose(Vec2{200.0f, 60.0f}), true);
            trail_w = trailing_boxes[i]->size().x + 16.0f;
            row_h = std::max(px(kItemH), trailing_boxes[i]->size().y + px(6.0f));
        } else if (!it.sub_items().empty()) {
            trail_w = px(22.0f);
        } else if (!it.shortcut().empty()) {
            trail_w = TextMeasure::measure_width(it.shortcut(), px(11.5f)) + px(22.0f);
        }
        max_w = std::max(max_w, px(16.0f) + leading + lw + trail_w + px(16.0f));
        total_h += row_h;
    }
    return Vec2{std::ceil(std::min(max_w, px(350.0f))), std::ceil(total_h)};
}

MenuFlyoutLayoutResult FluentMenuFlyoutStyle::layout(
    const std::vector<MenuFlyoutItem>& items,
    bool has_leading_col,
    const std::vector<std::shared_ptr<RenderBox>>& custom_boxes,
    const std::vector<std::shared_ptr<RenderBox>>& trailing_boxes) const {
    MenuFlyoutLayoutResult out;
    out.size = measure_ideal_size(items, has_leading_col, custom_boxes, trailing_boxes);
    out.row_rects.resize(items.size());

    float y = px(4.0f);
    for (size_t i = 0; i < items.size(); ++i) {
        const auto& it = items[i];
        if (it.is_separator()) {
            out.row_rects[i] = Rect::from_xywh(px(4.0f), y, std::max(0.0f, out.size.x - px(8.0f)), px(kSepH));
            y += px(kSepH);
            continue;
        }
        if (i < custom_boxes.size() && custom_boxes[i]) {
            float avail_w = std::max(px(40.0f), out.size.x - px(14.0f));
            const float max_custom_h = std::max(420.0f, it.custom_height());
            custom_boxes[i]->layout(BoxConstraints{avail_w, avail_w, 0.0f, max_custom_h}, true);
            float ch = (it.custom_height() > 0.0f) ? it.custom_height() : (custom_boxes[i]->size().y + px(6.0f));
            ch = std::max(px(26.0f), ch);
            float wy = y + std::max(0.0f, (ch - custom_boxes[i]->size().y) * 0.5f);
            custom_boxes[i]->set_offset(Vec2{px(7.0f), std::round(wy)});
            out.row_rects[i] = Rect::from_xywh(px(4.0f), y, std::max(0.0f, out.size.x - px(8.0f)), ch);
            y += ch;
            continue;
        }
        float row_h = px(kItemH);
        if (i < trailing_boxes.size() && trailing_boxes[i]) {
            trailing_boxes[i]->layout(BoxConstraints::loose(Vec2{200.0f, 60.0f}), true);
            row_h = std::max(px(kItemH), trailing_boxes[i]->size().y + px(4.0f));
            float tx = out.size.x - px(10.0f) - trailing_boxes[i]->size().x;
            float ty = y + (row_h - trailing_boxes[i]->size().y) * 0.5f;
            trailing_boxes[i]->set_offset(Vec2{std::round(tx), std::round(ty)});
        }
        out.row_rects[i] = Rect::from_xywh(px(4.0f), y, std::max(0.0f, out.size.x - px(8.0f)), row_h);
        y += row_h;
    }
    return out;
}

void FluentMenuFlyoutStyle::paint(PaintContext& ctx,
                                  Vec2 size,
                                  const std::vector<MenuFlyoutItem>& items,
                                  bool has_leading_col,
                                  const std::vector<Rect>& row_rects,
                                  const std::vector<std::shared_ptr<RenderBox>>& custom_boxes,
                                  const std::vector<std::shared_ptr<RenderBox>>& trailing_boxes,
                                  const MenuFlyoutInteractiveState& state,
                                  const Theme& theme,
                                  StyleHost& host) {
    auto st = m_surface.tick();
    if (st.animating) host.request_paint();

    const auto resolved_style = MenuFlyoutStyleResolver::resolve(theme);
    float anim_h = std::max(16.0f, size.y * (0.76f + 0.24f * st.ease));
    float alpha = st.alpha;

    Color sep_col = theme.is_dark
        ? Color{1.0f, 1.0f, 1.0f, 0.08f * alpha}
        : Color{0.0f, 0.0f, 0.0f, 0.08f * alpha};
    Color hov_bg = theme.is_dark
        ? Color{1.0f, 1.0f, 1.0f, 0.065f * alpha}
        : Color{0.0f, 0.0f, 0.0f, 0.042f * alpha};
    Color prs_bg = theme.is_dark
        ? Color{1.0f, 1.0f, 1.0f, 0.04f * alpha}
        : Color{0.0f, 0.0f, 0.0f, 0.025f * alpha};
    Color text_col = theme.is_dark
        ? Color{1.0f, 1.0f, 1.0f, 0.95f * alpha}
        : Color{0.0f, 0.0f, 0.0f, 0.90f * alpha};
    Color muted_col = theme.is_dark
        ? Color{1.0f, 1.0f, 1.0f, 0.54f * alpha}
        : Color{0.0f, 0.0f, 0.0f, 0.52f * alpha};
    Color dis_col = theme.is_dark
        ? Color{1.0f, 1.0f, 1.0f, 0.36f * alpha}
        : Color{0.0f, 0.0f, 0.0f, 0.36f * alpha};
    Color accent = resolved_style.accent;
    accent.a *= alpha;

    FluentPopupSurface::paint_panel(ctx, theme, Rect::from_xywh(0.0f, 0.0f, size.x, anim_h), alpha);

    ctx.push_clip(Rect::from_xywh(px(4.0f), px(4.0f), std::max(0.0f, size.x - px(8.0f)),
                                  std::max(0.0f, anim_h - px(8.0f))), px(4.0f));
    const float leading = has_leading_col ? px(24.0f) : 0.0f;

    for (int i = 0; i < static_cast<int>(items.size()); ++i) {
        const size_t ui = static_cast<size_t>(i);
        const auto& it = items[ui];
        const Rect row_r = (ui < row_rects.size()) ? row_rects[ui] : Rect{};

        if (it.is_separator()) {
            ctx.draw_rect(Rect::from_xywh(px(4.0f), std::round(row_r.min_y + px(kSepH) * 0.5f),
                                          std::max(0.0f, size.x - px(8.0f)), 1.0f),
                          sep_col, 0.0f, 0.0f);
            continue;
        }

        if (ui < custom_boxes.size() && custom_boxes[ui]) {
            PaintContext::OffsetScope scope(ctx, custom_boxes[ui]->offset());
            custom_boxes[ui]->paint(ctx);
            continue;
        }

        const float y = row_r.min_y;
        const float rh = (row_r.height() > 0.0f) ? row_r.height() : px(kItemH);
        Rect r = Rect::from_xywh(px(4.0f), y + px(1.0f), std::max(0.0f, size.x - px(8.0f)),
                                 std::max(0.0f, rh - px(2.0f)));
        if (!it.disabled()) {
            if (state.pressed_index == i) ctx.draw_rect(r, prs_bg, px(4.0f), 0.0f);
            else if (state.hovered_index == i || state.open_sub_index == i) ctx.draw_rect(r, hov_bg, px(4.0f), 0.0f);
        }

        Color tc = it.disabled() ? dis_col : text_col;
        if (has_leading_col) {
            const float icon_sz = px(15.0f);
            Rect icon_r = Rect::from_xywh(px(12.0f), std::round(y + (rh - icon_sz) * 0.5f), icon_sz, icon_sz);
            if (it.is_radio()) {
                if (it.checked()) {
                    const float dot_sz = px(5.5f);
                    ctx.draw_rect(Rect::from_xywh(px(16.5f), std::round(y + (rh - dot_sz) * 0.5f), dot_sz, dot_sz),
                                  accent, px(2.75f), 0.0f);
                }
            } else if (it.is_checkable() && it.checked()) {
                static constexpr const char* kCheckSvg =
                    "M4.53 12.97a.75.75 0 0 0-1.06 1.06l4.5 4.5a.75.75 0 0 0 1.06 0l11-11a.75.75 0 0 0-1.06-1.06L8.5 16.94l-3.97-3.97Z";
                SvgEngine::draw_svg_path(ctx, kCheckSvg, 24.0f, 24.0f, icon_r, accent);
            } else if (!it.svg_path().empty()) {
                SvgEngine::draw_svg_path(ctx, it.svg_path(), 24.0f, 24.0f, icon_r, tc);
            }
        }

        const float label_font = px(13.0f);
        Vec2 lsz = TextMeasure::measure(it.label(), label_font);
        ctx.draw_text(it.label(),
                      PointF{std::round(px(11.0f) + leading), std::round(y + (rh - lsz.y) * 0.5f)},
                      label_font, tc);

        if (!it.sub_items().empty()) {
            Rect cr = Rect::from_xywh(size.x - px(22.0f), y, px(15.0f), rh);
            fluent_icons::draw_centered(ctx, fluent_icons::kChevronRight, cr, px(10.0f), it.disabled() ? dis_col : muted_col);
        } else if (ui < trailing_boxes.size() && trailing_boxes[ui]) {
            PaintContext::OffsetScope scope(ctx, trailing_boxes[ui]->offset());
            trailing_boxes[ui]->paint(ctx);
        } else if (!it.shortcut().empty()) {
            const float shortcut_font = px(11.5f);
            Vec2 ssz = TextMeasure::measure(it.shortcut(), shortcut_font);
            ctx.draw_text(it.shortcut(),
                          PointF{std::round(size.x - px(13.0f) - ssz.x), std::round(y + (rh - ssz.y) * 0.5f)},
                          shortcut_font, it.disabled() ? dis_col : muted_col);
        }
    }
    ctx.pop_clip();
}

} // namespace ktui
