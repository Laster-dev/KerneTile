#include <ktui/widgets/command_bar/command_bar_style.hpp>
#include <ktui/widgets/common/fluent_icons.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/svg_engine.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <cmath>

namespace ktui {

ResolvedCommandBarStyle CommandBarStyleResolver::resolve(const Theme& theme) noexcept {
    ResolvedCommandBarStyle style;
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

CommandBarLayoutResult FluentCommandBarStyle::layout(
    const std::string& content_text,
    const std::vector<CommandBarItem>& primary,
    const std::vector<CommandBarItem>& secondary,
    const CommandBarStyleConfig& config,
    const BoxConstraints& constraints) const {
    CommandBarLayoutResult out;
    const float bar_h = (config.label_position == CommandBarDefaultLabelPosition::Bottom) ? 56.0f : 40.0f;
    const float desired_w = (config.width > 0.0f)
        ? config.width
        : (std::isfinite(constraints.max_width) ? constraints.max_width : 480.0f);
    out.size = constraints.constrain(Vec2{desired_w, bar_h});

    const float w = out.size.x;
    const float h = out.size.y;
    const float pad_y = 4.0f;
    const float btn_h = std::max(24.0f, h - pad_y * 2.0f);
    const float gap = 2.0f;
    const float more_w = 34.0f;

    auto measure_primary_item = [&](const CommandBarItem& item) -> float {
        if (item.is_separator()) return 11.0f;
        if (config.label_position == CommandBarDefaultLabelPosition::Collapsed) return 36.0f;
        if (config.label_position == CommandBarDefaultLabelPosition::Bottom) {
            float lw = item.label().empty() ? 0.0f : std::ceil(TextMeasure::measure(item.label(), 11.5f).x);
            return std::max(54.0f, lw + 18.0f);
        }
        float iw = 20.0f;
        if (!item.svg_path().empty()) iw += 15.0f;
        if (!item.svg_path().empty() && !item.label().empty()) iw += 7.0f;
        if (!item.label().empty()) iw += std::ceil(TextMeasure::measure(item.label(), 13.0f).x);
        return std::max(36.0f, iw);
    };

    float left_min = content_text.empty()
        ? 6.0f
        : std::min(w * 0.45f, std::ceil(TextMeasure::measure(content_text, 13.0f).x) + 28.0f);

    std::vector<float> widths(primary.size(), 0.0f);
    float total_primary_w = 0.0f;
    for (size_t i = 0; i < primary.size(); ++i) {
        widths[i] = measure_primary_item(primary[i]);
        total_primary_w += widths[i] + (i > 0 ? gap : 0.0f);
    }

    bool has_secondary = !secondary.empty();
    float avail_no_more = std::max(0.0f, w - left_min - 6.0f);
    bool need_more = has_secondary || (total_primary_w > avail_no_more);
    float avail = std::max(0.0f, avail_no_more - (need_more ? (more_w + gap) : 0.0f));

    size_t fit_count = 0;
    float used_w = 0.0f;
    for (size_t i = 0; i < primary.size(); ++i) {
        float add = widths[i] + (fit_count > 0 ? gap : 0.0f);
        if (used_w + add <= avail) {
            used_w += add;
            ++fit_count;
        } else {
            break;
        }
    }
    while (fit_count > 0 && primary[fit_count - 1].is_separator()) {
        used_w -= widths[fit_count - 1] + (fit_count > 1 ? gap : 0.0f);
        --fit_count;
    }
    out.visible_primary_count = fit_count;

    float right_block_w = used_w + (need_more ? ((fit_count > 0 ? gap : 0.0f) + more_w) : 0.0f);
    float cur_x = std::max(left_min, w - 6.0f - right_block_w);
    out.content_max_x = cur_x;

    int slot_idx = 0;
    for (size_t i = 0; i < fit_count; ++i) {
        out.slots.push_back(CommandBarSlot{slot_idx++, i, false, Rect::from_xywh(cur_x, pad_y, widths[i], btn_h)});
        cur_x += widths[i] + gap;
    }
    if (need_more) {
        out.slots.push_back(CommandBarSlot{slot_idx++, 0, true, Rect::from_xywh(cur_x, pad_y, more_w, btn_h)});
    }
    return out;
}

void FluentCommandBarStyle::paint(PaintContext& ctx,
                                  Vec2 size,
                                  const std::string& content_text,
                                  const std::vector<CommandBarItem>& primary,
                                  const CommandBarLayoutResult& layout_res,
                                  const CommandBarInteractiveState& state,
                                  const CommandBarStyleConfig& config,
                                  const Theme& theme) {
    const float w = size.x;
    const float h = size.y;

    Color bar_bg = theme.is_dark
        ? Color{1.0f, 1.0f, 1.0f, 0.032f}
        : Color{1.0f, 1.0f, 1.0f, 0.55f};
    ctx.draw_rect(Rect::from_xywh(0.0f, 0.0f, w, h), bar_bg, 6.0f, 0.0f);

    Color text_col = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.94f} : Color{0.0f, 0.0f, 0.0f, 0.90f};
    Color muted_col = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.62f} : Color{0.0f, 0.0f, 0.0f, 0.58f};
    Color dis_col = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.34f} : Color{0.0f, 0.0f, 0.0f, 0.34f};
    Color sep_col = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.10f} : Color{0.0f, 0.0f, 0.0f, 0.10f};
    Color hov_bg = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.065f} : Color{0.0f, 0.0f, 0.0f, 0.042f};
    Color prs_bg = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.04f} : Color{0.0f, 0.0f, 0.0f, 0.028f};
    Color accent = theme.is_dark
        ? Color{96.0f / 255.0f, 205.0f / 255.0f, 255.0f / 255.0f, 1.0f}
        : Color{0.0f, 95.0f / 255.0f, 184.0f / 255.0f, 1.0f};
    Color accent_fg = theme.is_dark ? Color{0.05f, 0.08f, 0.12f, 1.0f} : Color{1.0f, 1.0f, 1.0f, 1.0f};

    if (!content_text.empty() && layout_res.content_max_x > 16.0f) {
        ctx.push_clip(Rect::from_xywh(12.0f, 0.0f, std::max(0.0f, layout_res.content_max_x - 16.0f), h), 0.0f);
        Vec2 cs = TextMeasure::measure(content_text, 13.0f);
        ctx.draw_text(content_text, PointF{12.0f, std::round((h - cs.y) * 0.5f)}, 13.0f, muted_col);
        ctx.pop_clip();
    }

    for (const auto& slot : layout_res.slots) {
        if (slot.is_more) {
            bool hov = (state.hovered_slot == slot.slot_idx);
            bool prs = (state.pressed_slot == slot.slot_idx || state.overflow_open);
            if (prs) ctx.draw_rect(slot.rect, prs_bg, 4.0f, 0.0f);
            else if (hov) ctx.draw_rect(slot.rect, hov_bg, 4.0f, 0.0f);
            if (hov && theme.resolve_pointer_reveal(config.enable_pointer_reveal) && state.pointer_active) {
                const Color surf = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.10f} : Color{0.0f, 0.0f, 0.0f, 0.05f};
                const Color edge = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.30f} : Color{0.0f, 0.0f, 0.0f, 0.20f};
                ctx.draw_pointer_reveal(slot.rect, state.pointer_local_pos, 48.0f, surf, edge, 4.0f, 1.0f);
            }
            fluent_icons::draw_centered(ctx, fluent_icons::kMoreHorizontal, slot.rect, 16.0f, text_col);
            continue;
        }

        if (slot.primary_idx >= primary.size()) continue;
        const auto& item = primary[slot.primary_idx];
        if (item.is_separator()) {
            float sx = std::round(slot.rect.min_x + slot.rect.width() * 0.5f);
            ctx.draw_rect(Rect::from_xywh(sx, 8.0f, 1.0f, std::max(8.0f, h - 16.0f)), sep_col, 0.0f, 0.0f);
            continue;
        }

        bool hov = (!item.disabled() && state.hovered_slot == slot.slot_idx);
        bool prs = (!item.disabled() && state.pressed_slot == slot.slot_idx);
        bool checked = (item.is_toggle() && item.checked());

        if (checked) {
            Color cbg = accent;
            if (prs) cbg.a *= 0.80f;
            else if (hov) cbg.a *= 0.90f;
            ctx.draw_rect(slot.rect, cbg, 4.0f, 0.0f);
        } else if (prs) {
            ctx.draw_rect(slot.rect, prs_bg, 4.0f, 0.0f);
        } else if (hov) {
            ctx.draw_rect(slot.rect, hov_bg, 4.0f, 0.0f);
        }
        if (hov && theme.resolve_pointer_reveal(config.enable_pointer_reveal) && state.pointer_active) {
            const Color surf = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.10f} : Color{0.0f, 0.0f, 0.0f, 0.05f};
            const Color edge = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.30f} : Color{0.0f, 0.0f, 0.0f, 0.20f};
            ctx.draw_pointer_reveal(slot.rect, state.pointer_local_pos, 54.0f, surf, edge, 4.0f, 1.0f);
        }

        Color fg = item.disabled() ? dis_col : (checked ? accent_fg : text_col);

        if (config.label_position == CommandBarDefaultLabelPosition::Bottom) {
            if (!item.svg_path().empty()) {
                float isz = 16.0f;
                Rect ir = Rect::from_xywh(
                    std::round(slot.rect.min_x + (slot.rect.width() - isz) * 0.5f),
                    std::round(slot.rect.min_y + 8.0f), isz, isz);
                SvgEngine::draw_svg_path(ctx, item.svg_path(), 24.0f, 24.0f, ir, fg);
            }
            if (!item.label().empty()) {
                Vec2 ls = TextMeasure::measure(item.label(), 11.5f);
                ctx.draw_text(item.label(),
                              PointF{std::round(slot.rect.min_x + (slot.rect.width() - ls.x) * 0.5f),
                                     std::round(slot.rect.max_y - ls.y - 6.0f)},
                              11.5f, fg);
            }
        } else if (config.label_position == CommandBarDefaultLabelPosition::Collapsed) {
            if (!item.svg_path().empty()) {
                float isz = 16.0f;
                Rect ir = Rect::from_xywh(
                    std::round(slot.rect.min_x + (slot.rect.width() - isz) * 0.5f),
                    std::round(slot.rect.min_y + (slot.rect.height() - isz) * 0.5f), isz, isz);
                SvgEngine::draw_svg_path(ctx, item.svg_path(), 24.0f, 24.0f, ir, fg);
            } else if (!item.label().empty()) {
                Vec2 ls = TextMeasure::measure(item.label(), 12.5f);
                ctx.draw_text(item.label(),
                              PointF{std::round(slot.rect.min_x + (slot.rect.width() - ls.x) * 0.5f),
                                     std::round(slot.rect.min_y + (slot.rect.height() - ls.y) * 0.5f)},
                              12.5f, fg);
            }
        } else {
            float x = slot.rect.min_x + 10.0f;
            if (!item.svg_path().empty()) {
                float isz = 15.0f;
                Rect ir = Rect::from_xywh(std::round(x),
                                          std::round(slot.rect.min_y + (slot.rect.height() - isz) * 0.5f),
                                          isz, isz);
                SvgEngine::draw_svg_path(ctx, item.svg_path(), 24.0f, 24.0f, ir, fg);
                x += isz + 7.0f;
            }
            if (!item.label().empty()) {
                Vec2 ls = TextMeasure::measure(item.label(), 13.0f);
                ctx.draw_text(item.label(),
                              PointF{std::round(x), std::round(slot.rect.min_y + (slot.rect.height() - ls.y) * 0.5f)},
                              13.0f, fg);
            }
        }
    }
}

} // namespace ktui
