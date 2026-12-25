#include <ktui/widgets/pivot/pivot_style.hpp>
#include <ktui/presentation/svg_engine.hpp>
#include <ktui/presentation/text_measure.hpp>

#include <algorithm>
#include <cmath>

namespace ktui {

ResolvedPivotStyle PivotStyleResolver::resolve(const Theme& theme) noexcept {
    ResolvedPivotStyle style;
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

float FluentPivotStyle::item_content_width(const PivotItem& it, float font_size) {
    float w = TextMeasure::measure_width(it.header(), font_size);
    if (!it.svg_path().empty()) w += std::round(font_size) + 6.0f;
    return w;
}

PivotStripLayout FluentPivotStyle::layout_strip(
    const PivotData& data,
    const BoxConstraints& constraints,
    const Theme& /*theme*/) const {
    PivotStripLayout out;
    // WinUI 3 PivotHeaderItem 规范：默认行高 >= 40dp，左右各 12dp 内边距；若显式指定 header_height 则按紧凑高度排布
    const bool compact_header = (data.header_height > 0.0f && data.header_height < 34.0f);
    const float row_h = (data.header_height > 0.0f)
        ? std::max(22.0f, data.header_height)
        : std::max(40.0f, std::ceil(data.font_size + 22.0f));
    const float item_hpad = compact_header ? 16.0f : 24.0f;

    float natural_w = 0.0f;
    for (size_t i = 0; i < data.items.size(); ++i) {
        natural_w += std::ceil(item_content_width(data.items[i], data.font_size)) + item_hpad;
        if (i + 1 < data.items.size()) natural_w += data.item_spacing;
    }

    float w = (data.width > 0.0f)
        ? data.width
        : (data.has_content && std::isfinite(constraints.max_width)
               ? constraints.max_width
               : (data.equal_width && std::isfinite(constraints.max_width)
                      ? constraints.max_width
                      : std::max(64.0f, natural_w)));
    w = constraints.constrain_width(w);
    out.width = w;

    if (data.items.empty()) {
        out.strip_total_h = row_h;
        return out;
    }

    size_t n = data.items.size();
    if (data.equal_width) {
        float gap_sum = data.item_spacing * static_cast<float>(n > 1 ? n - 1 : 0);
        float iw = (w - gap_sum) / static_cast<float>(n);
        if (iw >= 60.0f || n <= 1) {
            iw = std::max(36.0f, iw);
            float x = 0.0f;
            for (size_t i = 0; i < n; ++i) {
                Rect r = Rect::from_xywh(x, 0.0f, iw, row_h);
                out.item_rects.push_back(r);
                float cw = std::max(14.0f, std::min(iw - 8.0f, item_content_width(data.items[i], data.font_size)));
                out.ind_spans.push_back({r.min_x + (r.width() - cw) * 0.5f, r.max_y, cw});
                x += iw + data.item_spacing;
            }
            out.content_width = w;
            out.strip_total_h = row_h;
            return out;
        }
        int cols = std::max(1, static_cast<int>((w + data.item_spacing) / (76.0f + data.item_spacing)));
        float col_w = std::max(44.0f, (w - data.item_spacing * static_cast<float>(cols - 1)) / static_cast<float>(cols));
        float y = 0.0f;
        for (size_t i = 0; i < n; ++i) {
            int c = static_cast<int>(i % static_cast<size_t>(cols));
            int row = static_cast<int>(i / static_cast<size_t>(cols));
            float rx = static_cast<float>(c) * (col_w + data.item_spacing);
            float ry = static_cast<float>(row) * (row_h + 2.0f);
            Rect r = Rect::from_xywh(rx, ry, col_w, row_h);
            out.item_rects.push_back(r);
            float cw = std::max(14.0f, std::min(col_w - 8.0f, item_content_width(data.items[i], data.font_size)));
            out.ind_spans.push_back({r.min_x + (r.width() - cw) * 0.5f, r.max_y, cw});
            y = ry + row_h;
        }
        out.content_width = w;
        out.strip_total_h = y;
        return out;
    }

    if (data.overflow_mode == PivotOverflowMode::Scroll) {
        float x = 0.0f;
        const float min_item_w = compact_header ? 32.0f : 40.0f;
        for (size_t i = 0; i < n; ++i) {
            float cw = item_content_width(data.items[i], data.font_size);
            float iw = std::max(min_item_w, std::ceil(cw) + item_hpad);
            Rect r = Rect::from_xywh(x, 0.0f, iw, row_h);
            out.item_rects.push_back(r);
            float span_w = std::max(16.0f, std::min(iw - 8.0f, cw));
            out.ind_spans.push_back({r.min_x + (r.width() - span_w) * 0.5f, r.max_y, span_w});
            x += iw + data.item_spacing;
        }
        out.content_width = std::max(0.0f, x - data.item_spacing);
        out.strip_total_h = row_h;
        return out;
    }

    float x = 0.0f;
    float y = 0.0f;
    for (size_t i = 0; i < n; ++i) {
        float cw = item_content_width(data.items[i], data.font_size);
        float iw = std::min(std::ceil(cw) + item_hpad, std::max(48.0f, w));
        if (x > 0.0f && x + iw > w + 0.5f) {
            x = 0.0f;
            y += row_h + 2.0f;
        }
        Rect r = Rect::from_xywh(x, y, iw, row_h);
        out.item_rects.push_back(r);
        float span_w = std::max(16.0f, std::min(iw - 8.0f, cw));
        out.ind_spans.push_back({r.min_x + (r.width() - span_w) * 0.5f, r.max_y, span_w});
        x += iw + data.item_spacing;
    }
    out.content_width = w;
    out.strip_total_h = y + row_h;
    return out;
}

void FluentPivotStyle::on_selection_changed(int old_idx, int new_idx, bool has_content, StyleHost& host) {
    if (old_idx >= 0 && new_idx >= 0 && old_idx != new_idx) {
        if (!MotionSettings::animations_enabled()) {
            m_content_slide_x = 0.0f;
            m_has_last_frame = false;
            host.request_paint();
            return;
        }
        if (has_content) {
            m_content_slide_x = (new_idx > old_idx ? 1.0f : -1.0f) * 14.0f;
        }
        m_last_frame = std::chrono::steady_clock::now();
        m_has_last_frame = true;
        host.request_paint();
    }
}

void FluentPivotStyle::paint_strip(PaintContext& ctx,
                                   Vec2 size,
                                   const PivotData& data,
                                   const PivotInteractiveState& state,
                                   const PivotStripLayout& strip_layout,
                                   const Theme& theme,
                                   StyleHost& host) {
    if (data.items.empty()) return;
    const auto resolved_style = PivotStyleResolver::resolve(theme);
    const float w = size.x;

    // 1. 平滑滑动下划线指示条
    auto now = std::chrono::steady_clock::now();
    float dt = m_has_last_frame
        ? std::clamp(std::chrono::duration<float>(now - m_last_frame).count(), 0.001f, 0.05f)
        : (1.0f / 60.0f);
    m_last_frame = now;
    m_has_last_frame = true;

    bool animating = false;
    if (state.selected_index >= 0 && state.selected_index < static_cast<int>(strip_layout.ind_spans.size())) {
        const auto& target = strip_layout.ind_spans[static_cast<size_t>(state.selected_index)];
        if (!m_ind_init || !MotionSettings::animations_enabled()) {
            m_ind_x = target.x;
            m_ind_y = target.y;
            m_ind_w = target.w;
            m_ind_init = true;
        } else if (std::abs(m_ind_x - target.x) > 0.15f || std::abs(m_ind_y - target.y) > 0.15f ||
                   std::abs(m_ind_w - target.w) > 0.15f) {
            float k = 1.0f - std::exp(-dt * 24.0f);
            m_ind_x += (target.x - m_ind_x) * k;
            m_ind_y += (target.y - m_ind_y) * k;
            m_ind_w += (target.w - m_ind_w) * k;
            animating = true;
        } else {
            m_ind_x = target.x;
            m_ind_y = target.y;
            m_ind_w = target.w;
        }
    }
    if (!MotionSettings::animations_enabled()) {
        m_content_slide_x = 0.0f;
    } else if (std::abs(m_content_slide_x) > 0.2f) {
        m_content_slide_x *= std::exp(-dt * 20.0f);
        animating = true;
    } else {
        m_content_slide_x = 0.0f;
    }
    if (animating) host.request_paint();
    else m_has_last_frame = false;

    // 2. 可选底部分割细线 (WinUI 3 极细 1px 淡线)
    if (data.show_divider) {
        Color div_c = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.06f} : Color{0.0f, 0.0f, 0.0f, 0.06f};
        ctx.draw_rect(Rect::from_xywh(0.0f, strip_layout.strip_total_h - 1.0f, w, 1.0f), div_c, 0.0f, 0.0f);
    }

    // 3. WinUI 3 PivotHeaderItem：纯透明无底块，仅通过清晰的文字对比度与字重表达状态
    Color active_c   = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.98f} : Color{0.0f, 0.0f, 0.0f, 0.95f};
    Color hover_c    = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.86f} : Color{0.0f, 0.0f, 0.0f, 0.84f};
    Color pressed_c  = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.50f} : Color{0.0f, 0.0f, 0.0f, 0.48f};
    Color idle_c     = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.56f} : Color{0.0f, 0.0f, 0.0f, 0.54f};
    Color disabled_c = theme.colors.text_disabled;

    const bool is_scrollable = (data.overflow_mode == PivotOverflowMode::Scroll) &&
                               (strip_layout.content_width > w + 0.5f);
    const float max_scroll = is_scrollable ? std::max(0.0f, strip_layout.content_width - w) : 0.0f;
    const float scroll_x = is_scrollable ? std::clamp(state.scroll_x, 0.0f, max_scroll) : 0.0f;

    if (is_scrollable) {
        ctx.push_clip(Rect::from_xywh(0.0f, 0.0f, w, strip_layout.strip_total_h), 0.0f);
    }
    {
        PaintContext::OffsetScope scroll_scope(ctx, Vec2{-scroll_x, 0.0f});
        for (size_t i = 0; i < data.items.size() && i < strip_layout.item_rects.size(); ++i) {
            int idx = static_cast<int>(i);
            const auto& it = data.items[i];
            const Rect& ir = strip_layout.item_rects[i];
            if (is_scrollable && (ir.max_x < scroll_x - 4.0f || ir.min_x > scroll_x + w + 4.0f)) {
                continue;
            }
            bool is_sel = (idx == state.selected_index);
            bool is_hov = (!it.disabled() && idx == state.hovered_index);
            bool is_prs = (!it.disabled() && idx == state.pressed_index);

            Color fg = it.disabled()
                ? disabled_c
                : (is_prs ? pressed_c : (is_sel ? active_c : (is_hov ? hover_c : idle_c)));
            FontWeight fw = is_sel ? FontWeight::SemiBold : FontWeight::Regular;

            const float icon_sz = std::round(std::clamp(data.font_size - 2.0f, 13.0f, 18.0f));
            const float icon_adv = it.svg_path().empty() ? 0.0f : (icon_sz + 6.0f);
            Vec2 ts = TextMeasure::measure(it.header(), data.font_size);
            float content_w = ts.x + icon_adv;
            float sx = std::round(ir.min_x + (ir.width() - content_w) * 0.5f);
            float cy = std::round(ir.min_y + (ir.height() - 3.0f - ts.y) * 0.5f);

            if (!it.svg_path().empty()) {
                Rect icr = Rect::from_xywh(sx, std::round(ir.min_y + (ir.height() - 3.0f - icon_sz) * 0.5f), icon_sz, icon_sz);
                SvgEngine::draw_svg_path(ctx, it.svg_path(), 24.0f, 24.0f, icr, fg);
                sx += icon_adv;
            }
            ctx.draw_text(it.header(), PointF{sx, cy}, data.font_size, fg, fw);
        }

        // 4. WinUI 3 PivotHeaderItemSelectedPipe：3px 圆角主题色滑动指示条
        if (m_ind_init && m_ind_w > 0.5f) {
            const Rect lead = Rect::from_xywh(m_ind_x, m_ind_y - 3.0f, m_ind_w, 3.0f);
            ctx.draw_rect(lead, resolved_style.accent, 1.5f, 0.0f);
        }
    }
    if (is_scrollable) {
        ctx.pop_clip();
        // 左右溢出滚动按钮提示
        const float btn_w = 24.0f;
        const float btn_h = std::max(24.0f, strip_layout.strip_total_h - 6.0f);
        const float btn_y = (strip_layout.strip_total_h - btn_h) * 0.5f;
        Color pill_bg = theme.is_dark ? Color{0.14f, 0.15f, 0.18f, 0.90f} : Color{0.96f, 0.96f, 0.97f, 0.92f};
        Color chev_c  = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.85f} : Color{0.0f, 0.0f, 0.0f, 0.78f};
        if (scroll_x > 1.0f) {
            Rect lb = Rect::from_xywh(0.0f, btn_y, btn_w, btn_h);
            ctx.draw_rect(lb, pill_bg, 4.0f, 0.0f);
            Rect ic = Rect::from_xywh(lb.min_x + 5.0f, lb.min_y + (btn_h - 14.0f) * 0.5f, 14.0f, 14.0f);
            SvgEngine::draw_svg_path(ctx, "M15.41 7.41L14 6l-6 6 6 6 1.41-1.41L10.83 12z", 24.0f, 24.0f, ic, chev_c);
        }
        if (scroll_x < max_scroll - 1.0f) {
            Rect rb = Rect::from_xywh(w - btn_w, btn_y, btn_w, btn_h);
            ctx.draw_rect(rb, pill_bg, 4.0f, 0.0f);
            Rect ic = Rect::from_xywh(rb.min_x + 5.0f, rb.min_y + (btn_h - 14.0f) * 0.5f, 14.0f, 14.0f);
            SvgEngine::draw_svg_path(ctx, "M10 6L8.59 7.41 13.17 12l-4.58 4.59L10 18l6-6z", 24.0f, 24.0f, ic, chev_c);
        }
    }
}

} // namespace ktui
