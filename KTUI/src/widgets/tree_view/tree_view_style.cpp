#include <ktui/widgets/tree_view/tree_view_style.hpp>
#include <ktui/widgets/common/fluent_icons.hpp>
#include <ktui/presentation/svg_engine.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/widgets/checkbox/checkbox_logic.hpp>
#include <ktui/widgets/scroll/scrollable_controller.hpp>

#include <algorithm>
#include <cmath>

namespace ktui {

ResolvedTreeViewStyle TreeViewStyleResolver::resolve(const Theme& theme) noexcept {
    ResolvedTreeViewStyle style;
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

void FluentTreeViewStyle::on_selection_changed(StyleHost& host) {
    m_last_sel_time = std::chrono::steady_clock::now();
    m_has_sel_time = true;
    host.request_paint();
}

Vec2 FluentTreeViewStyle::measure(const TreeViewStyleConfig& cfg,
                                  float total_rows_h,
                                  bool has_columns,
                                  const BoxConstraints& constraints,
                                  const Theme&) const {
    const float w = (cfg.width > 0.0f)
        ? cfg.width
        : (std::isfinite(constraints.max_width) ? constraints.max_width : 320.0f);
    const float content_h = effective_header_height(cfg, has_columns) + total_rows_h + 8.0f;
    const float h = (cfg.height > 0.0f) ? cfg.height : std::max(44.0f, content_h);
    return constraints.constrain(Vec2{w, h});
}

void FluentTreeViewStyle::paint(PaintContext& ctx,
                                const Rect& bounds,
                                const TreeViewPaintState& ps,
                                const TreeViewStyleConfig& cfg,
                                const Theme& theme,
                                StyleHost& host) {
    if (!ps.rows || !ps.columns || !ps.col_widths || !ps.scroll) return;
    const auto resolved_style = TreeViewStyleResolver::resolve(theme);
    const float w = bounds.width();
    const float h = bounds.height();
    const float row_h = effective_row_height(cfg);
    const float indent = indent_width();
    const bool has_cols = !ps.columns->empty();
    const float hdr_h = effective_header_height(cfg, has_cols);

    // 1. 单选平滑滑动指示条动画
    bool anim_sel = false;
    float sel_target_y = -1.0f;
    float sel_target_h = row_h;
    if (ps.selection_mode == TreeViewSelectionMode::Single && ps.selected_id && !ps.selected_id->empty()) {
        float cy = 0.0f;
        for (const auto& r : *ps.rows) {
            const float rh = row_h * r.height_scale;
            if (rh < 0.5f) continue;
            if (r.node && r.node->id() == *ps.selected_id) {
                sel_target_y = cy;
                sel_target_h = rh;
                break;
            }
            cy += rh;
        }
    }
    if (sel_target_y >= 0.0f) {
        if (!m_sel_anim_init || ps.expand_anim_changed || ps.expand_anim_active || !MotionSettings::animations_enabled()) {
            m_sel_anim_y = sel_target_y;
            m_sel_anim_init = true;
            m_has_sel_time = false;
        } else if (std::abs(m_sel_anim_y - sel_target_y) > 0.2f) {
            const auto now = std::chrono::steady_clock::now();
            const float dt = m_has_sel_time
                ? std::clamp(std::chrono::duration<float>(now - m_last_sel_time).count(), 0.001f, 0.05f)
                : (1.0f / 60.0f);
            m_last_sel_time = now;
            m_has_sel_time = true;
            m_sel_anim_y += (sel_target_y - m_sel_anim_y) * (1.0f - std::exp(-dt * 24.0f));
            anim_sel = true;
        } else {
            m_sel_anim_y = sel_target_y;
            m_has_sel_time = false;
        }
    } else {
        m_sel_anim_init = false;
        m_has_sel_time = false;
    }
    if (anim_sel) {
        host.request_paint();
    }

    // 2. 面板底色与外框
    const Color panel_bg = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.025f} : Color{0.0f, 0.0f, 0.0f, 0.018f};
    const Color border   = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.08f}  : Color{0.0f, 0.0f, 0.0f, 0.08f};
    const Rect panel = Rect::from_xywh(0.0f, 0.0f, w, h);
    ctx.draw_rect(panel, panel_bg, 6.0f, 0.0f);
    ctx.draw_rect(panel, border, 6.0f, 1.0f);

    const Color text_col = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.94f} : Color{0.0f, 0.0f, 0.0f, 0.90f};
    const Color sub_col  = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.70f} : Color{0.0f, 0.0f, 0.0f, 0.65f};
    const Color chev_col = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.64f} : Color{0.0f, 0.0f, 0.0f, 0.60f};
    const Color hov_bg   = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.055f} : Color{0.0f, 0.0f, 0.0f, 0.04f};
    const Color sel_bg   = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.085f} : Color{0.0f, 0.0f, 0.0f, 0.058f};

    // 3. 多列表头
    if (has_cols) {
        const Color default_head_bg = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.042f} : Color{0.0f, 0.0f, 0.0f, 0.032f};
        const Color head_bg = cfg.header_background.value_or(default_head_bg);
        const Color head_tc = cfg.header_text_color.value_or(sub_col);
        const float hdr_fs = (cfg.header_font_size > 0.0f) ? cfg.header_font_size : 12.0f;
        const FontWeight hdr_fw = cfg.header_font_weight.value_or(FontWeight::SemiBold);
        const std::string_view hdr_ff = cfg.header_font_family;

        ctx.push_clip(Rect::from_xywh(1.0f, 1.0f, std::max(0.0f, w - 2.0f), hdr_h), 5.0f);
        ctx.draw_rect(Rect::from_xywh(1.0f, 1.0f, std::max(0.0f, w - 2.0f), hdr_h), head_bg, 0.0f, 0.0f);
        float cx = 4.0f;
        for (size_t c = 0; c < ps.columns->size(); ++c) {
            const float cw = (c < ps.col_widths->size()) ? (*ps.col_widths)[c] : 140.0f;
            const auto& col = (*ps.columns)[c];
            const bool has_col_icon = !col.icon_svg().empty();
            const float icon_res = has_col_icon ? 18.0f : 0.0f;
            ctx.push_clip(Rect::from_xywh(cx + 6.0f, 1.0f, std::max(0.0f, cw - 12.0f), hdr_h));
            if (has_col_icon) {
                fluent_icons::draw_icon(ctx, col.icon_svg(),
                                        Rect::from_xywh(cx + 9.0f, 1.0f, 14.0f, hdr_h),
                                        13.0f, col.icon_tint().value_or(head_tc));
            }
            const Vec2 ts = TextMeasure::measure(col.title(), hdr_fs, hdr_fw, false, hdr_ff);
            ctx.draw_text(col.title(),
                          PointF{std::round(cx + 10.0f + icon_res), std::round(1.0f + (hdr_h - ts.y) * 0.5f)},
                          hdr_fs, head_tc, hdr_fw, false, hdr_ff);
            ctx.pop_clip();
            if (c + 1 < ps.columns->size()) {
                const bool div_hot = (ps.interactive.resizing_col == static_cast<int>(c) ||
                                      ps.interactive.hover_divider == static_cast<int>(c));
                const Color dc = div_hot ? resolved_style.accent : theme.colors.divider_stroke;
                ctx.draw_rect(Rect::from_xywh(cx + cw - 1.0f, div_hot ? 2.0f : 7.0f,
                                              div_hot ? 2.0f : 1.0f, hdr_h - (div_hot ? 4.0f : 14.0f)),
                              dc, 0.0f, 0.0f);
            }
            cx += cw;
        }
        ctx.pop_clip();
        ctx.draw_rect(Rect::from_xywh(1.0f, hdr_h, std::max(0.0f, w - 2.0f), 1.0f),
                      theme.colors.divider_stroke, 0.0f, 0.0f);
    }

    // 4. 树体行列表
    const Rect body_vp = ps.body_rect;
    const float scroll_y = std::round(ps.scroll->offset());
    ScrollableController::push_feathered_clip(ctx, body_vp, 0.0f, ps.scroll->physics(), cfg.edge_feather, cfg.feather_size);

    if (m_sel_anim_init && sel_target_y >= 0.0f) {
        const float sy = body_vp.min_y + 4.0f + std::round(m_sel_anim_y) - scroll_y;
        const Rect sr = Rect::from_xywh(4.0f, sy, std::max(0.0f, w - 8.0f), sel_target_h);
        if (sr.max_y >= body_vp.min_y && sr.min_y <= body_vp.max_y) {
            ctx.draw_rect(sr, sel_bg, 4.0f, 0.0f);
            ctx.draw_rect(Rect::from_xywh(sr.min_x + 2.0f, sr.min_y + 8.0f, 3.0f, std::max(4.0f, sel_target_h - 16.0f)),
                          resolved_style.accent, 1.5f, 0.0f);
        }
    }

    bool any_cb_animating = false;
    float y = body_vp.min_y + 4.0f - scroll_y;
    for (size_t i = 0; i < ps.rows->size(); ++i) {
        const TreeViewFlatRow& row = (*ps.rows)[i];
        const float rh = row_h * row.height_scale;
        if (rh < 0.5f) continue;

        const float y0 = std::round(y);
        const float y1 = std::round(y + rh);
        const float snapped_rh = y1 - y0;
        if (snapped_rh < 1.0f) {
            y += rh;
            continue;
        }

        const Rect rr = Rect::from_xywh(4.0f, y0, std::max(0.0f, w - 8.0f), snapped_rh);
        if (rr.max_y >= body_vp.min_y && rr.min_y <= body_vp.max_y) {
            const bool clip_row = (row.height_scale < 0.99f);
            if (clip_row) ctx.push_clip(rr);

            const float alpha_s = std::clamp(row.height_scale, 0.0f, 1.0f);
            const bool is_sel = (ps.selection_mode == TreeViewSelectionMode::Single &&
                                 ps.selected_id && !ps.selected_id->empty() && row.node->id() == *ps.selected_id);
            const bool is_hov = (static_cast<int>(i) == ps.interactive.hovered_row);

            if (!is_sel && is_hov) {
                Color hb = hov_bg; hb.a *= alpha_s;
                ctx.draw_rect(rr, hb, 4.0f, 0.0f);
            } else if (!is_sel && has_cols && (i & 1u) != 0) {
                const Color zb = theme.is_dark ? Color{1, 1, 1, 0.016f * alpha_s} : Color{0, 0, 0, 0.016f * alpha_s};
                ctx.draw_rect(rr, zb, 0.0f, 0.0f);
            }

            const float col0_max_x = (has_cols && !ps.col_widths->empty()) ? (4.0f + (*ps.col_widths)[0] - 6.0f) : (rr.max_x - 6.0f);
            const float row_cy = y0 + row_h * 0.5f;
            float x = rr.min_x + 10.0f + static_cast<float>(row.depth) * indent;

            if (!row.node->children().empty()) {
                const float ang = row.expand_anim * 1.5707963f;
                const float ca = std::cos(ang);
                const float sa = std::sin(ang);
                const float cx = x + 7.0f;
                const float cy = row_cy;
                auto rot = [&](float px, float py) -> PointF {
                    return PointF{cx + px * ca - py * sa, cy + px * sa + py * ca};
                };
                Color cc = chev_col; cc.a *= alpha_s;
                const PointF p0 = rot(-1.8f, -3.5f);
                const PointF p1 = rot(2.0f, 0.0f);
                const PointF p2 = rot(-1.8f, 3.5f);
                ctx.draw_line(p0, p1, cc, 1.35f);
                ctx.draw_line(p1, p2, cc, 1.35f);
            }
            x += 22.0f;

            if (ps.selection_mode == TreeViewSelectionMode::Multiple && ps.find_checkbox) {
                if (auto* cb = ps.find_checkbox(row.node->id())) {
                    cb->clear_needs_paint();
                    PaintContext::OpacityScope op_scope(ctx, alpha_s);
                    PaintContext::OffsetScope scope(ctx, Vec2{std::round(x), std::round(row_cy - 9.0f)});
                    cb->paint(ctx);
                    if (cb->needs_paint()) any_cb_animating = true;
                }
                x += 26.0f;
            }

            Color tc = text_col; tc.a *= alpha_s;
            if (!row.node->svg_path().empty()) {
                const Rect ir = Rect::from_xywh(std::round(x), std::round(row_cy - 7.5f), 15.0f, 15.0f);
                Color ic = is_sel ? resolved_style.accent : text_col;
                ic.a *= alpha_s;
                SvgEngine::draw_svg_path(ctx, row.node->svg_path(), 24.0f, 24.0f, ir, ic);
                x += 22.0f;
            }

            const float label_w = std::max(8.0f, col0_max_x - x);
            ctx.push_clip(Rect::from_xywh(x, rr.min_y, label_w, snapped_rh));
            const Vec2 ts = TextMeasure::measure(row.node->label(), 13.5f);
            ctx.draw_text(row.node->label(), PointF{std::round(x), std::round(row_cy - ts.y * 0.5f)}, 13.5f, tc);
            ctx.pop_clip();

            if (has_cols) {
                float col_x = 4.0f + (!ps.col_widths->empty() ? (*ps.col_widths)[0] : 180.0f);
                Color sc = sub_col; sc.a *= alpha_s;
                for (size_t c = 1; c < ps.columns->size(); ++c) {
                    const float cw = (c < ps.col_widths->size()) ? (*ps.col_widths)[c] : 120.0f;
                    if (c - 1 < row.node->sub_columns().size() && !row.node->sub_columns()[c - 1].empty()) {
                        const std::string& cell = row.node->sub_columns()[c - 1];
                        ctx.push_clip(Rect::from_xywh(col_x + 6.0f, rr.min_y, std::max(0.0f, cw - 12.0f), snapped_rh));
                        const Vec2 cs = TextMeasure::measure(cell, 12.5f);
                        ctx.draw_text(cell, PointF{std::round(col_x + 10.0f), std::round(row_cy - cs.y * 0.5f)}, 12.5f, sc);
                        ctx.pop_clip();
                    }
                    col_x += cw;
                }
            }

            if (clip_row) ctx.pop_clip();
        }
        y += rh;
    }

    ctx.pop_clip();

    ctx.push_clip(body_vp);
    ps.scroll->paint_scrollbar(ctx, body_vp, ps.total_rows_height + 8.0f, theme);
    ctx.pop_clip();
    if (any_cb_animating) host.request_paint();
}

} // namespace ktui
