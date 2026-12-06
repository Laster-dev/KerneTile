#include <ktui/widgets/breadcrumb_bar/breadcrumb_bar_style.hpp>
#include <ktui/widgets/common/fluent_icons.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/svg_engine.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <cmath>

namespace ktui {

ResolvedBreadcrumbBarStyle BreadcrumbBarStyleResolver::resolve(const Theme& theme) noexcept {
    ResolvedBreadcrumbBarStyle style;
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

BreadcrumbBarLayoutResult FluentBreadcrumbBarStyle::layout(
    const std::vector<BreadcrumbItem>& items,
    const BreadcrumbBarStyleConfig& config,
    const BoxConstraints& constraints) const {
    BreadcrumbBarLayoutResult out;
    const float max_w = std::isfinite(constraints.max_width) ? constraints.max_width : 600.0f;
    const float h = std::max(32.0f, config.font_size + 16.0f);

    if (items.empty()) {
        out.size = constraints.constrain(Vec2{0.0f, h});
        return out;
    }

    auto measure_item_w = [&](const BreadcrumbItem& item) -> float {
        float w = 12.0f + std::ceil(TextMeasure::measure(item.label(), config.font_size).x);
        if (!item.svg_path().empty()) w += std::clamp(config.font_size, 13.0f, 16.0f) + 6.0f;
        return w;
    };

    const bool last_has_sibs = !items.back().siblings().empty();
    std::vector<float> widths(items.size(), 0.0f);
    float total = 0.0f;
    for (size_t i = 0; i < items.size(); ++i) {
        widths[i] = measure_item_w(items[i]);
        total += widths[i] + (i > 0 ? kChevGap : 0.0f);
    }
    if (last_has_sibs) total += kChevGap;

    size_t start_idx = 0;
    const float ellipsis_w = 28.0f;
    if (total > max_w && items.size() > 1) {
        float rem = widths.back() + (last_has_sibs ? kChevGap : 0.0f);
        size_t first_keep = items.size() - 1;
        for (size_t i = items.size() - 1; i > 0; --i) {
            float cand = rem + kChevGap + widths[i - 1];
            if (cand + kChevGap + ellipsis_w <= max_w) {
                rem = cand;
                first_keep = i - 1;
            } else {
                break;
            }
        }
        if (first_keep > 0) {
            start_idx = first_keep;
            out.collapsed_count = first_keep;
        }
    }

    float cur_x = 0.0f;
    if (out.collapsed_count > 0) {
        Rect er = Rect::from_xywh(cur_x, 2.0f, ellipsis_w, h - 4.0f);
        Rect cr = Rect::from_xywh(cur_x + ellipsis_w, 2.0f, kChevGap, h - 4.0f);
        out.slots.push_back(BreadcrumbSlot{true, 0, er, cr});
        cur_x += ellipsis_w + kChevGap;
    }
    for (size_t i = start_idx; i < items.size(); ++i) {
        Rect ir = Rect::from_xywh(cur_x, 2.0f, widths[i], h - 4.0f);
        cur_x += widths[i];
        Rect cr{};
        if (i + 1 < items.size() || !items[i].siblings().empty()) {
            cr = Rect::from_xywh(cur_x, 2.0f, kChevGap, h - 4.0f);
            cur_x += kChevGap;
        }
        out.slots.push_back(BreadcrumbSlot{false, i, ir, cr});
    }

    float used_w = 0.0f;
    if (!out.slots.empty()) {
        const auto& back = out.slots.back();
        used_w = back.chev_rect.is_empty() ? back.rect.max_x : back.chev_rect.max_x;
    }
    float final_w = std::isfinite(constraints.max_width)
        ? std::min(max_w, std::max(used_w, constraints.min_width))
        : used_w;
    out.size = constraints.constrain(Vec2{final_w, h});
    return out;
}

void FluentBreadcrumbBarStyle::paint(PaintContext& ctx,
                                     Vec2 size,
                                     const std::vector<BreadcrumbItem>& items,
                                     const std::vector<BreadcrumbSlot>& slots,
                                     const BreadcrumbBarInteractiveState& state,
                                     const BreadcrumbBarStyleConfig& config,
                                     const Theme& theme) {
    const auto resolved_style = BreadcrumbBarStyleResolver::resolve(theme);
    const float h = size.y;

    Color active_col = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.96f} : Color{0.0f, 0.0f, 0.0f, 0.92f};
    Color link_col   = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.68f} : Color{0.0f, 0.0f, 0.0f, 0.62f};
    Color chev_col   = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.48f} : Color{0.0f, 0.0f, 0.0f, 0.44f};
    Color hov_bg     = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.065f} : Color{0.0f, 0.0f, 0.0f, 0.045f};
    Color prs_bg     = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.04f}  : Color{0.0f, 0.0f, 0.0f, 0.028f};

    for (size_t i = 0; i < slots.size(); ++i) {
        const auto& slot = slots[i];
        bool is_last = (!slot.is_ellipsis && slot.item_idx + 1 == items.size());
        bool hov_lbl = (state.hovered_slot == static_cast<int>(i) && !state.hovered_chev);
        bool prs_lbl = (state.pressed_slot == static_cast<int>(i) && !state.pressed_chev);

        if (!is_last) {
            if (prs_lbl) ctx.draw_rect(slot.rect, prs_bg, 4.0f, 0.0f);
            else if (hov_lbl) ctx.draw_rect(slot.rect, hov_bg, 4.0f, 0.0f);
        }

        Color tc = (is_last || hov_lbl) ? active_col : link_col;

        if (slot.is_ellipsis) {
            Vec2 es = TextMeasure::measure("...", config.font_size);
            ctx.draw_text("...",
                          PointF{std::round(slot.rect.min_x + (slot.rect.width() - es.x) * 0.5f),
                                 std::round((h - es.y) * 0.5f)},
                          config.font_size, tc);
        } else {
            const auto& item = items[slot.item_idx];
            float tx = slot.rect.min_x + 6.0f;
            if (!item.svg_path().empty()) {
                float isz = std::clamp(config.font_size, 13.0f, 16.0f);
                Rect ir = Rect::from_xywh(std::round(tx), std::round((h - isz) * 0.5f), isz, isz);
                SvgEngine::draw_svg_path(ctx, item.svg_path(), 24.0f, 24.0f, ir, tc);
                tx += isz + 6.0f;
            }
            Vec2 ts = TextMeasure::measure(item.label(), config.font_size);
            ctx.draw_text(item.label(), PointF{std::round(tx), std::round((h - ts.y) * 0.5f)}, config.font_size, tc);
        }

        if (!slot.chev_rect.is_empty()) {
            bool has_sibs = (!slot.is_ellipsis && slot.item_idx < items.size() && !items[slot.item_idx].siblings().empty());
            bool hov_c = (has_sibs && state.hovered_slot == static_cast<int>(i) && state.hovered_chev);
            bool prs_c = (has_sibs && state.pressed_slot == static_cast<int>(i) && state.pressed_chev);
            if (prs_c) ctx.draw_rect(slot.chev_rect, prs_bg, 4.0f, 0.0f);
            else if (hov_c) ctx.draw_rect(slot.chev_rect, hov_bg, 4.0f, 0.0f);

            const char* icon = (is_last && has_sibs) ? fluent_icons::kChevronDown : fluent_icons::kChevronRight;
            Color cc = hov_c ? resolved_style.accent : chev_col;
            fluent_icons::draw_centered(ctx, icon, slot.chev_rect, 11.0f, cc);
        }
    }
}

} // namespace ktui
