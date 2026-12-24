#include <ktui/widgets/data_grid/data_grid_style.hpp>
#include <ktui/widgets/common/fluent_icons.hpp>
#include <ktui/widgets/scroll/scrollable_controller.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <cmath>
#include <string_view>

namespace ktui {

namespace {

void draw_rotating_chevron(PaintContext& ctx, float cx, float cy, float expand_anim, Color color) {
    const float ang = expand_anim * 1.5707963f;
    const float ca = std::cos(ang);
    const float sa = std::sin(ang);
    auto rot = [&](float px, float py) -> PointF {
        return PointF{cx + px * ca - py * sa, cy + px * sa + py * ca};
    };
    const PointF p0 = rot(-1.8f, -3.5f);
    const PointF p1 = rot(2.0f, 0.0f);
    const PointF p2 = rot(-1.8f, 3.5f);
    ctx.draw_line(p0, p1, color, 1.35f);
    ctx.draw_line(p1, p2, color, 1.35f);
}

} // namespace

ResolvedDataGridStyle DataGridStyleResolver::resolve(const Theme& theme) noexcept {
    ResolvedDataGridStyle style;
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

Vec2 FluentDataGridStyle::measure(const DataGridStyleConfig& config,
                                  const BoxConstraints& constraints) const noexcept {
    float w = (config.width > 0.0f)
        ? config.width
        : (std::isfinite(constraints.max_width) ? constraints.max_width : 640.0f);
    float h = (config.height > 0.0f)
        ? config.height
        : (std::isfinite(constraints.max_height) ? constraints.max_height : 360.0f);
    return constraints.constrain(Vec2{w, h});
}

void FluentDataGridStyle::on_selection_changed(StyleHost& host) {
    m_last_sel_time = std::chrono::steady_clock::now();
    m_has_sel_time = true;
    host.request_paint();
}

void FluentDataGridStyle::reset_selection_anim() noexcept {
    m_sel_anim_init = false;
    m_has_sel_time = false;
}

std::string FluentDataGridStyle::truncate_with_ellipsis(const std::string& text, float max_w, float font_size) {
    if (text.empty() || max_w <= 4.0f) return {};
    if (TextMeasure::measure_width(text, font_size) <= max_w) return text;
    static constexpr const char* kEllipsis = "...";
    float ell_w = TextMeasure::measure_width(kEllipsis, font_size);
    if (max_w <= ell_w) return ".";
    float target_w = max_w - ell_w;

    // 收集 UTF-8 字符边界偏移量并二分查找最大可容纳前缀
    std::vector<size_t> bounds;
    bounds.reserve(text.size() + 1);
    for (size_t i = 0; i < text.size(); ) {
        bounds.push_back(i);
        unsigned char c = static_cast<unsigned char>(text[i]);
        size_t step = (c < 0x80) ? 1 : ((c & 0xE0) == 0xC0 ? 2 : ((c & 0xF0) == 0xE0 ? 3 : 4));
        i = std::min(text.size(), i + step);
    }
    bounds.push_back(text.size());

    size_t lo = 0, hi = bounds.size() - 1;
    while (lo < hi) {
        size_t mid = (lo + hi + 1) / 2;
        std::string_view sv(text.data(), bounds[mid]);
        if (TextMeasure::measure_width(sv, font_size) <= target_w) lo = mid;
        else hi = mid - 1;
    }
    std::string out(text.data(), bounds[lo]);
    out += kEllipsis;
    return out;
}

void FluentDataGridStyle::paint(PaintContext& ctx,
                                Vec2 size,
                                const DataGridStyleConfig& config,
                                const DataGridPaintState& state,
                                const Theme& theme,
                                StyleHost& host) {
    const float kHeaderH = effective_header_height(config, state.has_summary_header);
    const float row_h = config.row_height;
    const bool has_row_tops = (state.row_tops && state.row_tops->size() == state.order.size() + 1);

    // 推进单选高亮指示条平滑滑动动画
    bool anim_sel = false;
    if (state.primary_vis_row >= 0) {
        const size_t p_idx = static_cast<size_t>(state.primary_vis_row);
        float target_y = has_row_tops ? (*state.row_tops)[p_idx] : static_cast<float>(p_idx) * row_h;
        if (!m_sel_anim_init || state.expand_anim_active || !MotionSettings::animations_enabled()) {
            m_sel_anim_y = target_y;
            m_sel_anim_init = true;
            m_has_sel_time = false;
        } else if (std::abs(m_sel_anim_y - target_y) > 0.2f) {
            auto now = std::chrono::steady_clock::now();
            float dt = m_has_sel_time
                ? std::clamp(std::chrono::duration<float>(now - m_last_sel_time).count(), 0.001f, 0.05f)
                : (1.0f / 60.0f);
            m_last_sel_time = now;
            m_has_sel_time = true;
            m_sel_anim_y += (target_y - m_sel_anim_y) * (1.0f - std::exp(-dt * 24.0f));
            anim_sel = true;
        } else {
            m_sel_anim_y = target_y;
            m_has_sel_time = false;
        }
    }
    if (anim_sel) host.request_paint();

    const auto resolved_style = DataGridStyleResolver::resolve(theme);
    const float w = size.x;
    const float h = size.y;

    const float inset = config.show_border ? 1.0f : 0.0f;
    Rect panel = Rect::from_xywh(0.0f, 0.0f, w, h);
    ctx.draw_rect(panel, theme.colors.card_surface, 0.0f, 0.0f);
    if (config.show_border) {
        ctx.draw_rect(panel, theme.colors.card_stroke, 0.0f, 1.0f);
    }

    Color text_c = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.94f} : Color{0.0f, 0.0f, 0.0f, 0.90f};
    Color default_head_c = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.78f} : Color{0.0f, 0.0f, 0.0f, 0.72f};
    Color head_c = config.header_text_color.value_or(default_head_c);
    Color stripe = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.022f} : Color{0.0f, 0.0f, 0.0f, 0.020f};
    Color default_head_bg = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.045f} : Color{0.0f, 0.0f, 0.0f, 0.035f};
    Color head_bg = config.header_background.value_or(default_head_bg);
    const float hdr_font_size = (config.header_font_size > 0.0f)
        ? config.header_font_size
        : (state.has_summary_header ? 11.5f : 12.5f);
    const FontWeight hdr_font_weight = config.header_font_weight.value_or(FontWeight::Regular);
    const std::string_view hdr_font_family = config.header_font_family;

    // 1. 固定表头
    const auto& vis_cols = state.vis_cols;
    const auto& inter = state.interactive;
    ctx.push_clip(Rect::from_xywh(inset, inset, std::max(0.0f, w - inset * 2.0f), kHeaderH), 0.0f);
    ctx.draw_rect(Rect::from_xywh(inset, inset, std::max(0.0f, w - inset * 2.0f), kHeaderH), head_bg, 0.0f, 0.0f);

    const float scroll_x = std::round(state.scroll_x);
    float cx = inset - scroll_x;
    for (size_t vc = 0; vc < vis_cols.size(); ++vc) {
        size_t c = vis_cols[vc];
        float cw = (c < state.col_widths.size()) ? state.col_widths[c] : 120.0f;
        Rect hr = Rect::from_xywh(cx, inset, cw, kHeaderH - inset);
        bool is_drag_src = (inter.dragging_col == static_cast<int>(c));
        if (is_drag_src) {
            Color drag_dim = resolved_style.accent;
            drag_dim.a = theme.is_dark ? 0.14f : 0.10f;
            ctx.draw_rect(hr, drag_dim, 0.0f, 0.0f);
        } else if (static_cast<int>(c) == inter.hovered_col && inter.hover_divider < 0 &&
                   inter.resizing_col < 0 && inter.dragging_col < 0 && state.columns[c].sortable()) {
            ctx.draw_rect(hr, theme.colors.subtle_fill_secondary, 0.0f, 0.0f);
        }
        bool has_sort_icon = (state.sort_col == static_cast<int>(c) && state.sort_dir != DataGridSortDirection::None);
        Color hc_col = (state.sort_col == static_cast<int>(c)) ? resolved_style.accent : head_c;
        if (is_drag_src) hc_col.a *= 0.45f;
        const bool has_col_icon = !state.columns[c].icon_svg().empty();
        Color col_icon_tint = state.columns[c].icon_tint().value_or(hc_col);
        if (is_drag_src) col_icon_tint.a *= 0.45f;

        if (state.has_summary_header) {
            // Windows 11 任务管理器双行汇总表头：顶部居中排序箭头 + 上行大号 KPI 汇总 + 下行小号列名（含可选图标）
            if (has_sort_icon) {
                Rect sr = Rect::from_xywh(hr.min_x, hr.min_y + 1.0f, hr.width(), 12.0f);
                const char* icon = (state.sort_dir == DataGridSortDirection::Ascending)
                    ? fluent_icons::kChevronUp : fluent_icons::kChevronDown;
                fluent_icons::draw_centered(ctx, icon, sr, 9.0f, resolved_style.accent);
            }
            const bool is_num = state.columns[c].numeric();
            const std::string& sum_txt = state.columns[c].summary();
            ctx.push_clip(Rect::from_xywh(hr.min_x + 6.0f, hr.min_y, std::max(0.0f, hr.width() - 12.0f), hr.height()));
            if (!sum_txt.empty()) {
                const float sum_fs = std::max(13.5f, hdr_font_size + 3.5f);
                Vec2 sts = TextMeasure::measure(sum_txt, sum_fs, FontWeight::SemiBold, false, hdr_font_family, true);
                const float sx = is_num ? std::max(hr.min_x + 8.0f, hr.max_x - 10.0f - sts.x) : (hr.min_x + 12.0f);
                ctx.draw_text(sum_txt, PointF{sx, std::round(hr.min_y + 11.0f)},
                              sum_fs, text_c, FontWeight::SemiBold, false, hdr_font_family, true);
            }
            const float icon_res = has_col_icon ? 17.0f : 0.0f;
            float title_max_w = std::max(0.0f, hr.width() - 18.0f - icon_res);
            std::string htext = (config.cell_overflow == DataGridCellOverflow::Ellipsis)
                ? truncate_with_ellipsis(state.columns[c].title(), title_max_w, hdr_font_size)
                : state.columns[c].title();
            Vec2 ts = TextMeasure::measure(htext, hdr_font_size, hdr_font_weight, false, hdr_font_family);
            const float ty = std::round(hr.max_y - ts.y - 6.0f);
            float tx = is_num ? std::max(hr.min_x + 8.0f + icon_res, hr.max_x - 10.0f - ts.x)
                              : (hr.min_x + 12.0f + icon_res);
            if (has_col_icon) {
                const float ix = is_num ? (tx - 16.0f) : (hr.min_x + 11.0f);
                fluent_icons::draw_icon(ctx, state.columns[c].icon_svg(),
                                        Rect::from_xywh(ix, ty, 13.0f, ts.y), 12.0f, col_icon_tint);
            }
            ctx.draw_text(htext, PointF{tx, ty}, hdr_font_size, hc_col, hdr_font_weight, false, hdr_font_family);
            ctx.pop_clip();
        } else {
            const float icon_res = has_col_icon ? 20.0f : 0.0f;
            float title_max_w = std::max(0.0f, hr.width() - (has_sort_icon ? 34.0f : 20.0f) - icon_res);
            ctx.push_clip(Rect::from_xywh(hr.min_x + 8.0f, hr.min_y, std::max(0.0f, hr.width() - 16.0f), hr.height()));
            if (has_col_icon) {
                fluent_icons::draw_icon(ctx, state.columns[c].icon_svg(),
                                        Rect::from_xywh(hr.min_x + 10.0f, hr.min_y, 16.0f, hr.height()),
                                        14.0f, col_icon_tint);
            }
            std::string htext = (config.cell_overflow == DataGridCellOverflow::Ellipsis)
                ? truncate_with_ellipsis(state.columns[c].title(), title_max_w, hdr_font_size)
                : state.columns[c].title();
            Vec2 ts = TextMeasure::measure(htext, hdr_font_size, hdr_font_weight, false, hdr_font_family);
            ctx.draw_text(htext,
                          PointF{hr.min_x + 12.0f + icon_res, std::round(hr.min_y + (hr.height() - ts.y) * 0.5f)},
                          hdr_font_size, hc_col, hdr_font_weight, false, hdr_font_family);
            ctx.pop_clip();

            if (has_sort_icon) {
                Rect sr = Rect::from_xywh(hr.max_x - 22.0f, hr.min_y, 18.0f, hr.height());
                const char* icon = (state.sort_dir == DataGridSortDirection::Ascending)
                    ? fluent_icons::kChevronUp : fluent_icons::kChevronDown;
                fluent_icons::draw_centered(ctx, icon, sr, 10.0f, resolved_style.accent);
            }
        }

        if (vc + 1 < vis_cols.size()) {
            bool div_hot = (inter.resizing_col == static_cast<int>(c) || inter.hover_divider == static_cast<int>(c));
            Color dc = div_hot ? resolved_style.accent : theme.colors.divider_stroke;
            ctx.draw_rect(Rect::from_xywh(hr.max_x - 1.0f, hr.min_y + (div_hot ? 2.0f : 8.0f),
                                          div_hot ? 2.0f : 1.0f, hr.height() - (div_hot ? 4.0f : 16.0f)),
                          dc, 0.0f, 0.0f);
        }
        cx += cw;
    }

    // 表头拖拽重排时的 2px 强调色插入指示线 + 跟随鼠标的浮动幽灵表头
    if (inter.dragging_col >= 0 && inter.dragging_col < static_cast<int>(state.columns.size())) {
        if (inter.drop_vis_slot >= 0 && inter.drop_vis_slot <= static_cast<int>(vis_cols.size())) {
            float ix = inset - scroll_x;
            for (int s = 0; s < inter.drop_vis_slot && s < static_cast<int>(vis_cols.size()); ++s) {
                size_t col_i = vis_cols[static_cast<size_t>(s)];
                ix += (col_i < state.col_widths.size()) ? state.col_widths[col_i] : 120.0f;
            }
            ctx.draw_rect(Rect::from_xywh(std::clamp(ix - 1.0f, 1.0f, std::max(1.0f, w - 3.0f)), 2.0f, 2.5f, kHeaderH - 4.0f),
                          resolved_style.accent, 1.0f, 0.0f);
        }
        float gw = (static_cast<size_t>(inter.dragging_col) < state.col_widths.size())
            ? state.col_widths[static_cast<size_t>(inter.dragging_col)] : 120.0f;
        float gx = std::clamp(inter.drag_cur_x - gw * 0.5f, 2.0f, std::max(2.0f, w - gw - 2.0f));
        Rect gr = Rect::from_xywh(gx, 3.0f, gw, kHeaderH - 6.0f);
        Color gbg = theme.colors.flyout_surface;
        gbg.a = 0.92f;
        ctx.draw_rect(gr, gbg, 4.0f, 0.0f);
        ctx.draw_rect(gr, resolved_style.accent, 4.0f, 1.0f);
        const std::string& drag_title = state.columns[static_cast<size_t>(inter.dragging_col)].title();
        Vec2 gts = TextMeasure::measure(drag_title, hdr_font_size, hdr_font_weight, false, hdr_font_family);
        ctx.push_clip(Rect::from_xywh(gr.min_x + 6.0f, gr.min_y, std::max(0.0f, gr.width() - 12.0f), gr.height()));
        ctx.draw_text(drag_title,
                      PointF{gr.min_x + 10.0f, std::round(gr.min_y + (gr.height() - gts.y) * 0.5f)},
                      hdr_font_size, text_c, hdr_font_weight, false, hdr_font_family);
        ctx.pop_clip();
    }
    ctx.pop_clip();
    ctx.draw_rect(Rect::from_xywh(inset, kHeaderH, std::max(0.0f, w - inset * 2.0f), 1.0f),
                  theme.colors.divider_stroke, 0.0f, 0.0f);

    // 2. O(1)/O(log N) 视口虚拟化数据行绘制
    Rect body_vp = state.body_rect;
    Rect content_vp = Rect::from_xywh(
        body_vp.min_x,
        body_vp.min_y,
        std::max(0.0f, body_vp.width() - state.reserved_right),
        std::max(0.0f, body_vp.height() - state.reserved_bottom));
    const float scroll_rs = std::max(0.5f, ctx.render_scale());
    float scroll_y = state.scroll ? (static_cast<float>(std::lround(state.scroll->offset() * scroll_rs)) / scroll_rs) : 0.0f;

    // 预先计算吸顶分组头位置：通过裁剪区下移让滚动行不画到吸顶栏下方，
    // 从而无需不透明底色遮挡，100% 保留窗口原生的 Mica / Acrylic 材质渐变。
    int sticky_vi = -1;
    float sticky_y = body_vp.min_y;
    if (scroll_y > 0.5f && state.row_visuals && !state.order.empty()) {
        int next_vi = -1;
        for (size_t vi = 0; vi < state.order.size(); ++vi) {
            const size_t o = state.order[vi];
            if (o >= state.row_visuals->size() || !(*state.row_visuals)[o].is_group_header) continue;
            const float y0 = has_row_tops ? (*state.row_tops)[vi] : static_cast<float>(vi) * row_h;
            if (std::round(y0) < scroll_y) {
                sticky_vi = static_cast<int>(vi);
            } else {
                next_vi = static_cast<int>(vi);
                break;
            }
        }
        if (sticky_vi >= 0) {
            const size_t s_orig = state.order[static_cast<size_t>(sticky_vi)];
            const DataGridRowVisual& srv = (*state.row_visuals)[s_orig];
            if (!srv.has_children || srv.expand_anim <= 0.01f) {
                sticky_vi = -1;
            } else if (next_vi >= 0) {
                const float next_y0 = has_row_tops ? (*state.row_tops)[static_cast<size_t>(next_vi)] : static_cast<float>(next_vi) * row_h;
                const float next_ry = body_vp.min_y + std::round(next_y0) - scroll_y;
                if (next_ry < body_vp.min_y + row_h) {
                    sticky_y = next_ry - row_h;
                }
            }
        }
    }

    const float rows_clip_top = (sticky_vi >= 0)
        ? std::max(content_vp.min_y, sticky_y + row_h)
        : content_vp.min_y;
    const Rect rows_vp = Rect::from_xywh(
        content_vp.min_x,
        rows_clip_top,
        content_vp.width(),
        std::max(0.0f, content_vp.max_y - rows_clip_top));

    if (state.scroll) {
        ScrollableController::push_feathered_clip_2d(
            ctx, rows_vp, 4.0f, state.scroll->physics(), state.scroll_x, state.max_scroll_x,
            config.edge_feather, config.feather_size);
    } else {
        ctx.push_clip(rows_vp, 4.0f);
    }

    size_t first = 0;
    size_t end = 0;
    if (has_row_tops) {
        const auto& tops = *state.row_tops;
        auto it0 = std::upper_bound(tops.begin(), tops.end(), std::max(0.0f, scroll_y));
        first = (it0 > tops.begin()) ? static_cast<size_t>(std::distance(tops.begin(), it0) - 1) : 0;
        if (first > 0) --first;
        auto it1 = std::upper_bound(tops.begin(), tops.end(), std::max(0.0f, scroll_y + body_vp.height()));
        end = std::min(state.order.size(), static_cast<size_t>(std::distance(tops.begin(), it1)) + 1);
    } else {
        first = static_cast<size_t>(std::max(0.0f, std::floor(scroll_y / row_h)));
        size_t vis = static_cast<size_t>(std::ceil(body_vp.height() / row_h)) + 2;
        end = std::min(state.order.size(), first + vis);
    }
    if (state.out_visible_count) {
        *state.out_visible_count = (end > first) ? (end - first) : 0;
    }

    Color multi_sel_bg = resolved_style.accent;
    multi_sel_bg.a = theme.is_dark ? 0.18f : 0.13f;

    auto paint_group_header_row = [&](size_t g_orig, const DataGridRowVisual& grv, const Rect& gr) {
        Color hairline = theme.colors.divider_stroke;
        hairline.a *= 0.65f;
        ctx.draw_rect(Rect::from_xywh(gr.min_x, gr.max_y - 1.0f, gr.width(), 1.0f),
                      hairline, 0.0f, 0.0f);

        Color opaque_text = text_c;
        opaque_text.a = 1.0f;

        const float gh = gr.height();
        float title_x = gr.min_x + 12.0f;
        if (grv.has_children) {
            draw_rotating_chevron(ctx, gr.min_x + 15.0f, gr.min_y + gh * 0.5f, grv.expand_anim, opaque_text);
            title_x = gr.min_x + 28.0f;
        }
        const auto& row_cells = state.rows[g_orig];
        const std::string& gtitle = (!row_cells.empty()) ? row_cells[0] : std::string{};
        if (!gtitle.empty()) {
            Vec2 ts = TextMeasure::measure(gtitle, 16.0f, FontWeight::Bold);
            ctx.draw_text(gtitle,
                          PointF{title_x, gr.min_y + std::round((gh - ts.y) * 0.5f)},
                          16.0f, opaque_text, FontWeight::Bold);
            title_x += ts.x + 8.0f;
        }
        if (!grv.group_badge.empty()) {
            Vec2 bs = TextMeasure::measure(grv.group_badge, 12.0f, FontWeight::SemiBold);
            const float bw = std::max(22.0f, bs.x + 12.0f);
            const float bh = std::min(19.0f, std::max(14.0f, gh - 7.0f));
            const float bx = title_x;
            const float by = gr.min_y + std::round((gh - bh) * 0.5f);
            const Color badge_bg = theme.is_dark
                ? Color{1.0f, 1.0f, 1.0f, 0.12f}
                : Color{0.0f, 0.0f, 0.0f, 0.08f};
            ctx.draw_rect(Rect::from_xywh(bx, by, bw, bh), badge_bg, bh * 0.5f, 0.0f);
            ctx.draw_text(grv.group_badge,
                          PointF{std::round(bx + (bw - bs.x) * 0.5f), by + std::round((bh - bs.y) * 0.5f)},
                          12.0f, opaque_text, FontWeight::SemiBold);
        }

        float g_cell_x = gr.min_x - scroll_x;
        for (size_t vc = 0; vc < vis_cols.size(); ++vc) {
            const size_t c = vis_cols[vc];
            const float cw = (c < state.col_widths.size()) ? state.col_widths[c] : 120.0f;
            if (vc > 0 && c < row_cells.size() && !row_cells[c].empty()) {
                const std::string& agg = row_cells[c];
                const bool is_num = (c < state.columns.size() && state.columns[c].numeric());
                Vec2 as = TextMeasure::measure(agg, 12.5f, FontWeight::SemiBold);
                const float ax = is_num
                    ? std::max(g_cell_x + 6.0f, g_cell_x + cw - 12.0f - as.x)
                    : (g_cell_x + 12.0f);
                ctx.draw_text(agg,
                              PointF{ax, gr.min_y + std::round((gh - as.y) * 0.5f)},
                              12.5f, opaque_text, FontWeight::SemiBold);
            }
            g_cell_x += cw;
        }
    };

    for (size_t vi = first; vi < end; ++vi) {
        size_t orig = state.order[vi];
        const float raw_y0 = has_row_tops ? (*state.row_tops)[vi] : static_cast<float>(vi) * row_h;
        const float raw_y1 = has_row_tops ? (*state.row_tops)[vi + 1] : (raw_y0 + row_h);
        const float ry = body_vp.min_y + std::round(raw_y0) - scroll_y;
        const float cur_rh = has_row_tops ? std::round(raw_y1 - raw_y0) : row_h;
        if (cur_rh < 0.5f) continue;

        const DataGridRowVisual* rv = (state.row_visuals && orig < state.row_visuals->size())
            ? &(*state.row_visuals)[orig]
            : nullptr;
        const bool clip_row = (rv && rv->height_scale < 0.99f);
        const float alpha_s = rv ? std::clamp(rv->height_scale, 0.0f, 1.0f) : 1.0f;
        Rect rr = Rect::from_xywh(body_vp.min_x, ry, body_vp.width(), cur_rh);
        if (clip_row) ctx.push_clip(rr);
        PaintContext::OpacityScope row_opacity(ctx, alpha_s);

        bool is_sel = (orig < state.selected_mask.size() && state.selected_mask[orig]);
        bool is_hov = (!inter.marquee_active && static_cast<int>(vi) == inter.hovered_vis_row);
        if (is_sel) {
            ctx.draw_rect(rr, (state.selected_count > 1) ? multi_sel_bg : theme.colors.subtle_fill_secondary, 0.0f, 0.0f);
            if (state.selected_count > 1) {
                ctx.draw_rect(Rect::from_xywh(rr.min_x + 2.0f, rr.min_y + 6.0f, 3.0f, std::max(2.0f, rr.height() - 12.0f)),
                              resolved_style.accent, 1.5f, 0.0f);
            }
        } else if (is_hov) {
            ctx.draw_rect(rr, theme.colors.subtle_fill_tertiary, 0.0f, 0.0f);
        } else if (vi % 2 == 1) {
            ctx.draw_rect(rr, stripe, 0.0f, 0.0f);
        }

        if (rv && rv->is_group_header) {
            paint_group_header_row(orig, *rv, rr);
            if (clip_row) ctx.pop_clip();
            continue;
        }

        float cell_x = body_vp.min_x - scroll_x;
        const auto& row_data = state.rows[orig];
        for (size_t vc = 0; vc < vis_cols.size(); ++vc) {
            const size_t c = vis_cols[vc];
            const float cw = (c < state.col_widths.size()) ? state.col_widths[c] : 120.0f;
            const DataGridCellMeta* cmeta = (rv && c < rv->cell_meta.size()) ? &rv->cell_meta[c] : nullptr;

            // 单元格热力图底色（对齐 Windows 11 任务管理器：使用系统强调色基准，0% 资源格亦有基础底色）
            if (cmeta && cmeta->heat >= 0.0f) {
                const float h_clamped = std::clamp(cmeta->heat, 0.0f, 1.0f);
                const SystemAccentPalette sys_pal = query_system_accent_palette();
                Color heat_c = sys_pal.valid ? sys_pal.base : resolved_style.accent;
                heat_c.a = theme.is_dark ? (0.16f + h_clamped * 0.54f) : (0.08f + h_clamped * 0.34f);
                ctx.draw_rect(Rect::from_xywh(cell_x, ry, cw, cur_rh - 1.0f), heat_c, 0.0f, 0.0f);
            }

            float text_left = cell_x + 12.0f;
            const bool is_num = (c < state.columns.size() && state.columns[c].numeric());

            // 第 0 列：树形缩进 + 平滑旋转展开/折叠箭头 + 前置图标
            if (vc == 0 && rv) {
                const float indent_px = static_cast<float>(rv->depth) * 18.0f;
                float cur_x = cell_x + 6.0f + indent_px;
                if (rv->has_children) {
                    draw_rotating_chevron(ctx, cur_x + 9.0f, ry + row_h * 0.5f, rv->expand_anim, head_c);
                }
                cur_x += 20.0f;
                if (!rv->icon_svg.empty()) {
                    Rect icon_r = Rect::from_xywh(cur_x, ry, 16.0f, row_h);
                    fluent_icons::draw_icon(ctx, rv->icon_svg, icon_r, 13.0f, text_c);
                    cur_x += 20.0f;
                }
                text_left = cur_x;
            }

            // 单元格右侧/内嵌图标（如效率模式绿叶）
            float right_icon_reserve = 0.0f;
            if (cmeta && !cmeta->icon_svg.empty()) {
                right_icon_reserve = 22.0f;
                Rect ir = Rect::from_xywh(cell_x + cw - 24.0f, ry, 16.0f, row_h);
                Color ic = cmeta->icon_tint.value_or(head_c);
                fluent_icons::draw_icon(ctx, cmeta->icon_svg, ir, 13.0f, ic);
            }

            if (c < row_data.size() && !row_data[c].empty()) {
                const float right_pad = 10.0f + right_icon_reserve;
                const float avail_w = std::max(0.0f, (cell_x + cw - right_pad) - text_left);
                Rect cell_clip = Rect::from_xywh(text_left - 2.0f, ry, std::max(0.0f, avail_w + 4.0f), cur_rh);
                ctx.push_clip(cell_clip);
                std::string ctext = (config.cell_overflow == DataGridCellOverflow::Ellipsis)
                    ? truncate_with_ellipsis(row_data[c], avail_w, 13.0f)
                    : row_data[c];
                Vec2 ts = TextMeasure::measure(ctext, 13.0f, FontWeight::Regular, false, "", config.tabular_nums);
                const float draw_x = is_num
                    ? std::max(text_left, cell_x + cw - right_pad - ts.x)
                    : text_left;
                const Color cell_text_c = (cmeta && cmeta->text_color) ? *cmeta->text_color : text_c;
                ctx.draw_text(ctext,
                              PointF{draw_x, ry + std::round((row_h - ts.y) * 0.5f)},
                              13.0f, cell_text_c, FontWeight::Regular, false, "", config.tabular_nums);
                ctx.pop_clip();
            }
            cell_x += cw;
        }
        ctx.draw_rect(Rect::from_xywh(rr.min_x, rr.max_y - 1.0f, rr.width(), 1.0f),
                      Color{theme.colors.divider_stroke.r, theme.colors.divider_stroke.g, theme.colors.divider_stroke.b,
                            theme.colors.divider_stroke.a * 0.5f},
                      0.0f, 0.0f);
        if (clip_row) ctx.pop_clip();
    }

    // 单选态平滑滑动的 Fluent 2 左侧主题色指示条
    if (m_sel_anim_init && state.primary_vis_row >= 0 && state.selected_count <= 1) {
        float ay = body_vp.min_y + m_sel_anim_y - scroll_y;
        if (ay + row_h >= body_vp.min_y && ay <= body_vp.max_y) {
            ctx.draw_rect(Rect::from_xywh(body_vp.min_x + 2.0f, ay + 6.0f, 3.0f, row_h - 12.0f),
                          resolved_style.accent, 1.5f, 0.0f);
        }
    }

    // 3. 拉框多选橡皮筋矩形 (Rubber-band Marquee Selection)
    if (inter.marquee_active) {
        float x0 = std::min(inter.marquee_start_x, inter.marquee_cur_x);
        float x1 = std::max(inter.marquee_start_x, inter.marquee_cur_x);
        float y0 = body_vp.min_y + std::min(inter.marquee_start_cy, inter.marquee_cur_cy) - scroll_y;
        float y1 = body_vp.min_y + std::max(inter.marquee_start_cy, inter.marquee_cur_cy) - scroll_y;
        y0 = std::max(y0, body_vp.min_y - 2.0f);
        y1 = std::min(y1, body_vp.max_y);
        Rect mr = Rect::from_xywh(x0, y0, std::max(1.0f, x1 - x0), std::max(1.0f, y1 - y0));
        Color mfill = resolved_style.accent;
        mfill.a = theme.is_dark ? 0.22f : 0.16f;
        Color mstroke = resolved_style.accent;
        mstroke.a = 0.85f;
        ctx.draw_rect(mr, mfill, 2.0f, 0.0f);
        ctx.draw_rect(mr, mstroke, 2.0f, 1.0f);
    }

    ctx.pop_clip();

    // 4. 滚动吸顶分组头 (Sticky Group Header：纯透明保留 Mica 材质，滚动行已在上方裁剪区隔离)
    if (sticky_vi >= 0) {
        const size_t s_orig = state.order[static_cast<size_t>(sticky_vi)];
        const DataGridRowVisual& srv = (*state.row_visuals)[s_orig];
        ctx.push_clip(content_vp);
        const Rect sgr = Rect::from_xywh(body_vp.min_x, sticky_y, body_vp.width(), row_h);
        paint_group_header_row(s_orig, srv, sgr);
        ctx.pop_clip();
    }

    if (state.scroll) {
        const Rect vbar_vp = Rect::from_xywh(
            body_vp.min_x,
            body_vp.min_y,
            body_vp.width(),
            std::max(0.0f, body_vp.height() - state.reserved_bottom));
        ctx.push_clip(body_vp, 4.0f);
        float total_h = (state.total_content_height > 0.0f)
            ? state.total_content_height
            : static_cast<float>(state.rows.size()) * row_h;
        state.scroll->paint_scrollbar(ctx, vbar_vp, total_h, theme);
        ctx.pop_clip();
    }

    if (state.hscrollbar && state.max_scroll_x > 0.5f && state.total_content_width > 1.0f) {
        const bool has_v = (state.scroll && state.scroll->max_scroll() > 0.5f);
        const float right_reserve = has_v ? (WinUIScrollBar::kTrackWidth + 2.0f) : 0.0f;
        const Rect hvp = Rect::from_xywh(body_vp.min_x, body_vp.min_y,
                                         std::max(0.0f, body_vp.width() - right_reserve), body_vp.height());
        ctx.push_clip(body_vp, 4.0f);
        state.hscrollbar->paint(ctx, hvp, state.total_content_width, state.scroll_x, theme);
        ctx.pop_clip();
    }
}

} // namespace ktui
