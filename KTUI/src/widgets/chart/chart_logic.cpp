#include <ktui/widgets/chart/chart_logic.hpp>
#include <atomic>
#include <cstring>

namespace ktui {

namespace {
constexpr float kChartPi = 3.14159265358979323846f;
constexpr float kChartTwoPi = 6.28318530717958647692f;

// 将采样点序列转换为 Catmull-Rom 平滑三次贝塞尔路径
Path build_smooth_spline(const std::vector<PointF>& pts, bool close_to_base = false, float base_y = 0.0f) {
    Path p;
    const size_t n = pts.size();
    if (n < 2) return p;

    if (close_to_base) {
        p.move_to(pts.front().x, base_y);
        p.line_to(pts.front().x, pts.front().y);
    } else {
        p.move_to(pts.front().x, pts.front().y);
    }

    for (size_t i = 0; i + 1 < n; ++i) {
        const PointF p0 = (i > 0) ? pts[i - 1] : pts[i];
        const PointF p1 = pts[i];
        const PointF p2 = pts[i + 1];
        const PointF p3 = (i + 2 < n) ? pts[i + 2] : pts[i + 1];

        const float c1x = p1.x + (p2.x - p0.x) / 6.0f;
        const float c1y = p1.y + (p2.y - p0.y) / 6.0f;
        const float c2x = p2.x - (p3.x - p1.x) / 6.0f;
        const float c2y = p2.y - (p3.y - p1.y) / 6.0f;
        p.cubic_to(c1x, c1y, c2x, c2y, p2.x, p2.y, 0.14f);
    }

    if (close_to_base) {
        p.line_to(pts.back().x, base_y);
        p.close();
    }
    return p;
}

// 将 R8 矢量蒙版合成到局部 RGBA8 绘图区缓冲 (支持步幅 stride_w 与有效区域 clip_w x clip_h 分离)
void blend_chart_mask(std::vector<uint8_t>& rgba, uint32_t stride_w, uint32_t clip_w, uint32_t clip_h,
                      const kernetile::fx::PathRasterMask& mask, Color color) {
    if (mask.width == 0 || mask.height == 0 || mask.r8_alpha.empty() || color.a <= 0.001f) return;
    const uint8_t sr = static_cast<uint8_t>(std::clamp(std::lround(color.r * 255.0f), 0L, 255L));
    const uint8_t sg = static_cast<uint8_t>(std::clamp(std::lround(color.g * 255.0f), 0L, 255L));
    const uint8_t sb = static_cast<uint8_t>(std::clamp(std::lround(color.b * 255.0f), 0L, 255L));
    const float src_a_base = std::clamp(color.a, 0.0f, 1.0f);

    const int32_t x_start = std::max<int32_t>(0, -mask.offset_x);
    const int32_t y_start = std::max<int32_t>(0, -mask.offset_y);
    const int32_t x_end = std::min<int32_t>(static_cast<int32_t>(mask.width), static_cast<int32_t>(clip_w) - mask.offset_x);
    const int32_t y_end = std::min<int32_t>(static_cast<int32_t>(mask.height), static_cast<int32_t>(clip_h) - mask.offset_y);
    if (x_start >= x_end || y_start >= y_end) return;

    for (int32_t my = y_start; my < y_end; ++my) {
        const uint8_t* mrow = mask.r8_alpha.data() + static_cast<size_t>(my) * mask.width;
        uint8_t* drow = rgba.data() + (static_cast<size_t>(my + mask.offset_y) * stride_w) * 4u;
        for (int32_t mx = x_start; mx < x_end; ++mx) {
            const uint8_t ma = mrow[mx];
            if (ma == 0) continue;
            uint8_t* dst = drow + static_cast<size_t>(mx + mask.offset_x) * 4u;
            const float sa = (static_cast<float>(ma) / 255.0f) * src_a_base;
            const float da = static_cast<float>(dst[3]) / 255.0f;
            const float out_a = sa + da * (1.0f - sa);
            if (out_a > 1e-4f) {
                const float inv_oa = 1.0f / out_a;
                const float w_dst = da * (1.0f - sa);
                dst[0] = static_cast<uint8_t>(std::clamp(std::lround((sr * sa + dst[0] * w_dst) * inv_oa), 0L, 255L));
                dst[1] = static_cast<uint8_t>(std::clamp(std::lround((sg * sa + dst[1] * w_dst) * inv_oa), 0L, 255L));
                dst[2] = static_cast<uint8_t>(std::clamp(std::lround((sb * sa + dst[2] * w_dst) * inv_oa), 0L, 255L));
                dst[3] = static_cast<uint8_t>(std::clamp(std::lround(out_a * 255.0f), 0L, 255L));
            }
        }
    }
}

} // namespace

RenderChart::RenderChart() noexcept {
    static std::atomic<uint64_t> s_next_chart_id{1};
    const uint64_t id = s_next_chart_id.fetch_add(1, std::memory_order_relaxed);
    m_plot_cache_key = 0xC4A79107ULL ^ (id * 0x9E3779B97F4A7C15ULL);
    m_pie_cache_key  = 0xD1E5A913ULL ^ (id * 0x9E3779B97F4A7C15ULL);
    on_pointer_enter = [this](PointerEvent& ev) {
        m_hovered = true;
        m_hover_pos = ev.local_position;
        mark_needs_paint();
    };
    on_pointer_hover = [this](PointerEvent& ev) {
        m_hovered = true;
        m_hover_pos = ev.local_position;
        mark_needs_paint();
    };
    on_pointer_exit = [this](PointerEvent&) {
        m_hovered = false;
        m_crosshair_init = false;
        m_bar_band_init = false;
        for (auto& sp : m_slice_pops) {
            sp.rebind(sp.value(), sp.velocity(), 0.0f);
        }
        mark_needs_paint();
    };
}

InputMessageResult RenderChart::handle_input_message(const InputMessage& msg) {
    switch (msg.kind) {
        case InputMessageKind::Pointer:    return route_pointer_input(msg);
        case InputMessageKind::Keyboard:   return route_keyboard_input(msg);
        case InputMessageKind::TextInput:  return route_text_input(msg);
        case InputMessageKind::Focus:      return route_focus_input(msg);
        case InputMessageKind::Semantics:  return route_semantics_input(msg);
        case InputMessageKind::SystemBack: return route_system_back_input(msg);
        case InputMessageKind::DragDrop:   return route_drag_drop_input(msg);
    }
    return InputMessageResult::Ignored;
}

void RenderChart::begin_series_transition() {
    m_from_series = current_interpolated_series();
    m_series_morph.reset(0.0f);
    m_series_morph.rebind(0.0f, 0.0f, 1.0f);
    m_has_anim_tick = false;
}

void RenderChart::begin_slices_transition() {
    m_from_slices = current_interpolated_slices();
    m_slices_morph.reset(0.0f);
    m_slices_morph.rebind(0.0f, 0.0f, 1.0f);
    m_has_anim_tick = false;
}

std::vector<ChartSeries> RenderChart::current_interpolated_series() const {
    const float t = std::clamp(m_series_morph.value(), 0.0f, 1.0f);
    if (m_from_series.empty() || t >= 0.996f) {
        return m_data.series;
    }
    std::vector<ChartSeries> out = m_data.series;
    for (size_t si = 0; si < out.size(); ++si) {
        if (si >= m_from_series.size() || m_from_series[si].values().empty() || out[si].values().empty()) {
            continue;
        }
        const auto& from_v = m_from_series[si].values();
        auto& dst_v = out[si].values();
        const size_t n_from = from_v.size();
        const size_t n_to = dst_v.size();
        for (size_t i = 0; i < n_to; ++i) {
            float fv = 0.0f;
            if (n_from == n_to) {
                fv = from_v[i];
            } else if (n_from == 1) {
                fv = from_v[0];
            } else {
                const float norm = (n_to > 1) ? (static_cast<float>(i) / static_cast<float>(n_to - 1)) : 0.0f;
                const float fi = norm * static_cast<float>(n_from - 1);
                const size_t i0 = std::min(n_from - 1, static_cast<size_t>(std::floor(fi)));
                const size_t i1 = std::min(n_from - 1, i0 + 1);
                const float frac = fi - static_cast<float>(i0);
                fv = from_v[i0] * (1.0f - frac) + from_v[i1] * frac;
            }
            dst_v[i] = fv + (dst_v[i] - fv) * t;
        }
    }
    return out;
}

std::vector<ChartSlice> RenderChart::current_interpolated_slices() const {
    const float t = std::clamp(m_slices_morph.value(), 0.0f, 1.0f);
    if (m_from_slices.empty() || t >= 0.996f) {
        return m_data.slices;
    }
    std::vector<ChartSlice> out = m_data.slices;
    for (size_t i = 0; i < out.size(); ++i) {
        const float fv = (i < m_from_slices.size()) ? m_from_slices[i].value() : 0.0f;
        out[i].value(std::max(0.0f, fv + (out[i].value() - fv) * t));
    }
    return out;
}

void RenderChart::set_type(ChartType type) {
    if (m_data.type != type) {
        m_data.type = type;
        const float target_ratio = (type == ChartType::Donut) ? std::clamp(m_data.donut_ratio, 0.25f, 0.80f) : 0.0f;
        if (!m_donut_ratio_init) {
            m_donut_ratio_spring.reset(target_ratio);
            m_donut_ratio_init = true;
        } else {
            m_donut_ratio_spring.rebind(m_donut_ratio_spring.value(), m_donut_ratio_spring.velocity(), target_ratio);
            m_has_anim_tick = false;
        }
        mark_needs_paint();
    }
}

void RenderChart::set_series(std::vector<ChartSeries> series) {
    if (m_data.series == series) return;
    if (m_has_initialized && !m_data.series.empty()) {
        begin_series_transition();
    }
    m_data.series = std::move(series);
    m_has_initialized = true;
    m_plot_dirty = true;
    mark_needs_paint();
}

void RenderChart::set_series_immediate(std::vector<ChartSeries> series) {
    m_data.series = std::move(series);
    m_from_series.clear();
    m_series_morph.reset(1.0f);
    m_has_initialized = true;
    m_plot_dirty = true;
    mark_needs_paint();
}

void RenderChart::set_slices(std::vector<ChartSlice> slices) {
    if (m_data.slices == slices) return;
    if (m_has_initialized && !m_data.slices.empty()) {
        begin_slices_transition();
    }
    m_data.slices = std::move(slices);
    if (m_slice_pops.size() != m_data.slices.size()) {
        m_slice_pops.assign(m_data.slices.size(), SpringSolver(0.0f, SpringConfig(220.0f, 30.0f)));
    }
    m_has_initialized = true;
    mark_needs_paint();
}

void RenderChart::set_data(const ChartData& data) {
    const bool size_changed = (m_data.width != data.width || m_data.height != data.height);
    if (m_has_initialized) {
        if (!m_data.series.empty() && m_data.series != data.series) {
            begin_series_transition();
        }
        if (!m_data.slices.empty() && m_data.slices != data.slices) {
            begin_slices_transition();
        }
    }
    m_data = data;
    const float target_ratio = (m_data.type == ChartType::Donut) ? std::clamp(m_data.donut_ratio, 0.25f, 0.80f) : 0.0f;
    if (!m_donut_ratio_init) {
        m_donut_ratio_spring.reset(target_ratio);
        m_donut_ratio_init = true;
    } else {
        m_donut_ratio_spring.rebind(m_donut_ratio_spring.value(), m_donut_ratio_spring.velocity(), target_ratio);
    }
    if (m_slice_pops.size() != m_data.slices.size()) {
        m_slice_pops.assign(m_data.slices.size(), SpringSolver(0.0f, SpringConfig(220.0f, 30.0f)));
    }
    m_has_initialized = true;
    m_plot_dirty = true;
    if (size_changed) {
        mark_needs_layout();
    } else {
        mark_needs_paint();
    }
}

void RenderChart::perform_layout() {
    float desired_w = (m_data.width >= 0.0f)
        ? m_data.width
        : (m_constraints.has_bounded_width() ? m_constraints.max_width : 480.0f);
    float desired_h = (m_data.height >= 0.0f)
        ? m_data.height
        : (m_constraints.has_bounded_height() ? m_constraints.max_height : 240.0f);
    set_size(m_constraints.constrain(Vec2{desired_w, desired_h}));
}

std::string RenderChart::format_number(float v) {
    char buf[32];
    if (std::abs(v) >= 1000.0f) {
        std::snprintf(buf, sizeof(buf), "%.1fk", v / 1000.0f);
    } else if (std::abs(v - std::round(v)) < 0.01f) {
        std::snprintf(buf, sizeof(buf), "%.0f", std::round(v));
    } else {
        std::snprintf(buf, sizeof(buf), "%.2f", v);
    }
    return std::string(buf);
}

bool RenderChart::step_springs() {
    const auto now = std::chrono::steady_clock::now();
    float dt = 1.0f / 60.0f;
    if (m_has_anim_tick) {
        dt = std::clamp(std::chrono::duration<float>(now - m_last_anim_tick).count(), 0.001f, 0.05f);
    }
    m_last_anim_tick = now;

    bool active = false;
    if (!m_series_morph.is_settled()) {
        m_series_morph.update(dt);
        active = active || !m_series_morph.is_settled();
    }
    if (!m_slices_morph.is_settled()) {
        m_slices_morph.update(dt);
        active = active || !m_slices_morph.is_settled();
    }
    if (m_donut_ratio_init && !m_donut_ratio_spring.is_settled()) {
        m_donut_ratio_spring.update(dt);
        active = active || !m_donut_ratio_spring.is_settled();
    }
    if (m_crosshair_init && !m_crosshair_x.is_settled()) {
        m_crosshair_x.update(dt);
        active = active || !m_crosshair_x.is_settled();
    }
    if (m_bar_band_init && !m_bar_band_x.is_settled()) {
        m_bar_band_x.update(dt);
        active = active || !m_bar_band_x.is_settled();
    }
    for (auto& sp : m_slice_pops) {
        if (!sp.is_settled()) {
            sp.update(dt);
            active = active || !sp.is_settled();
        }
    }
    m_has_anim_tick = active;
    return active;
}

void RenderChart::push_stream_sample(size_t series_idx, float value, size_t max_points) {
    if (series_idx >= m_data.series.size()) return;
    auto& vals = m_data.series[series_idx].values();
    vals.push_back(value);
    if (max_points >= 2 && vals.size() > max_points) {
        vals.erase(vals.begin(), vals.begin() + static_cast<std::ptrdiff_t>(vals.size() - max_points));
    }
    // 流式滚动直接推进，不重置整条曲线形变弹簧
    m_from_series.clear();
    m_series_morph.reset(1.0f);
    m_plot_dirty = true;
}

void RenderChart::paint(PaintContext& ctx) {
    if (m_data.live && m_data.on_tick) {
        const auto now = std::chrono::steady_clock::now();
        float dt = 1.0f / 60.0f;
        if (m_has_live_tick) {
            dt = std::clamp(std::chrono::duration<float>(now - m_last_live_tick).count(), 0.0005f, 0.25f);
        }
        m_last_live_tick = now;
        m_has_live_tick = true;
        m_data.on_tick(*this, dt);
        mark_needs_paint();
    } else {
        m_has_live_tick = false;
    }

    if (step_springs()) {
        mark_needs_paint();
    }

    const Theme& theme = ThemeContext::current();
    const Rect r = bounds();
    if (r.width() < 20.0f || r.height() < 20.0f) return;

    ctx.draw_box(r, ChartStyle::card_bg(theme.is_dark), ChartStyle::card_border(theme.is_dark), 8.0f, 1.0f);
    ctx.push_clip(r, 8.0f);

    float top_y = 14.0f;
    if (!m_data.title.empty()) {
        ctx.draw_text(m_data.title, PointF{16.0f, top_y}, 13.5f, theme.colors.text_primary, FontWeight::SemiBold);
        top_y += 24.0f;
    }

    if (m_data.type == ChartType::Pie || m_data.type == ChartType::Donut) {
        const Rect area = Rect::from_xywh(14.0f, top_y, std::max(40.0f, r.width() - 28.0f),
                                          std::max(40.0f, r.height() - top_y - 14.0f));
        paint_pie_or_donut(ctx, area, theme);
    } else {
        if (m_data.show_legend && !m_data.series.empty()) {
            const Rect leg = Rect::from_xywh(16.0f, top_y, std::max(40.0f, r.width() - 32.0f), 18.0f);
            paint_legend(ctx, leg, theme);
            top_y += 24.0f;
        }
        const float left_pad = 48.0f;
        const float right_pad = 18.0f;
        const float bottom_pad = m_data.x_labels.empty() ? 16.0f : 28.0f;
        const Rect plot = Rect::from_xywh(
            left_pad, top_y,
            std::max(40.0f, r.width() - left_pad - right_pad),
            std::max(40.0f, r.height() - top_y - bottom_pad));

        if (m_data.type == ChartType::Bar) {
            paint_bar(ctx, plot, theme);
        } else {
            paint_line_or_waveform(ctx, plot, theme);
        }
    }

    ctx.pop_clip();
}

void RenderChart::paint_legend(PaintContext& ctx, const Rect& area, const Theme& theme) {
    float x = area.min_x;
    for (size_t i = 0; i < m_data.series.size(); ++i) {
        const auto& s = m_data.series[i];
        const Color col = ChartStyle::resolve_color(s.color(), i, theme.is_dark);
        const std::string label = s.name().empty() ? ("Series " + std::to_string(i + 1)) : s.name();
        const float tw = TextMeasure::measure_width(label, 11.5f);
        if (x + 14.0f + tw > area.max_x && i > 0) break;
        ctx.draw_rect(Rect::from_xywh(x, area.min_y + 4.0f, 8.0f, 8.0f), col, 4.0f, 0.0f);
        ctx.draw_text(label, PointF{x + 12.0f, area.min_y + 1.0f}, 11.5f, theme.colors.text_secondary);
        x += 12.0f + tw + 16.0f;
    }
}

void RenderChart::paint_tooltip_box(PaintContext& ctx, PointF anchor, const Rect& bounds_rect,
                                    const std::vector<std::string>& lines, const Theme& theme) {
    if (lines.empty()) return;
    float max_w = 0.0f;
    for (const auto& l : lines) {
        max_w = std::max(max_w, TextMeasure::measure_width(l, 11.0f));
    }
    const float pad_x = 10.0f;
    const float pad_y = 7.0f;
    const float line_h = 16.0f;
    const float box_w = max_w + pad_x * 2.0f;
    const float box_h = static_cast<float>(lines.size()) * line_h + pad_y * 2.0f;

    float bx = anchor.x + 12.0f;
    float by = anchor.y - box_h * 0.5f;
    if (bx + box_w > bounds_rect.max_x - 6.0f) {
        bx = anchor.x - box_w - 12.0f;
    }
    bx = std::clamp(bx, bounds_rect.min_x + 6.0f, std::max(bounds_rect.min_x + 6.0f, bounds_rect.max_x - box_w - 6.0f));
    by = std::clamp(by, bounds_rect.min_y + 6.0f, std::max(bounds_rect.min_y + 6.0f, bounds_rect.max_y - box_h - 6.0f));

    const Rect tr = Rect::from_xywh(bx, by, box_w, box_h);
    const Color bg = theme.is_dark ? Color{0.12f, 0.14f, 0.19f, 0.94f} : Color{1.0f, 1.0f, 1.0f, 0.96f};
    const Color bd = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.16f} : Color{0.0f, 0.0f, 0.0f, 0.12f};
    ctx.draw_box(tr, bg, bd, 6.0f, 1.0f);
    for (size_t i = 0; i < lines.size(); ++i) {
        ctx.draw_text(lines[i], PointF{bx + pad_x, by + pad_y + static_cast<float>(i) * line_h},
                      11.0f, i == 0 ? theme.colors.text_primary : theme.colors.text_secondary,
                      i == 0 ? FontWeight::SemiBold : FontWeight::Regular);
    }
}

void RenderChart::paint_line_or_waveform(PaintContext& ctx, const Rect& plot, const Theme& theme) {
    const auto active_series = current_interpolated_series();
    size_t max_count = 0;
    float min_v = 1e30f;
    float max_v = -1e30f;
    bool has_finite = false;
    for (const auto& s : active_series) {
        max_count = std::max(max_count, s.values().size());
        for (float v : s.values()) {
            if (!std::isfinite(v)) continue;
            has_finite = true;
            min_v = std::min(min_v, v);
            max_v = std::max(max_v, v);
        }
    }
    if (max_count < 2) return;
    if (!has_finite) { min_v = 0.0f; max_v = 1.0f; }

    float y_lo = m_data.y_min;
    float y_hi = m_data.y_max;
    if (!std::isfinite(y_lo) || !std::isfinite(y_hi) || y_hi <= y_lo) {
        if (m_data.type == ChartType::Waveform && min_v < 0.0f && max_v > 0.0f) {
            float m = std::max(std::abs(min_v), std::abs(max_v)) * 1.12f;
            y_lo = -m;
            y_hi = m;
        } else {
            float span = std::max(1e-3f, max_v - min_v);
            y_lo = (min_v >= 0.0f) ? 0.0f : (min_v - span * 0.1f);
            y_hi = max_v + span * 0.12f;
        }
    }
    const float y_span = std::max(1e-4f, y_hi - y_lo);

    auto map_y = [&](float v) {
        if (!std::isfinite(v)) v = y_lo;
        const float norm = (v - y_lo) / y_span;
        return plot.max_y - norm * plot.height();
    };

    // 网格线与 Y 轴刻度
    if (m_data.show_grid) {
        constexpr int kTicks = 4;
        const Color gcol = ChartStyle::grid_color(theme.is_dark);
        for (int i = 0; i <= kTicks; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(kTicks);
            const float y = plot.max_y - t * plot.height();
            ctx.draw_line(PointF{plot.min_x, y}, PointF{plot.max_x, y}, gcol, 1.0f);
            const std::string lbl = format_number(y_lo + t * y_span);
            const float lw = TextMeasure::measure_width(lbl, 10.5f);
            ctx.draw_text(lbl, PointF{plot.min_x - lw - 8.0f, y - 6.0f}, 10.5f, theme.colors.text_muted,
                          FontWeight::Regular, false, "", true);
        }
        if (y_lo < 0.0f && y_hi > 0.0f) {
            const float zy = map_y(0.0f);
            ctx.draw_line(PointF{plot.min_x, zy}, PointF{plot.max_x, zy}, ChartStyle::axis_color(theme.is_dark), 1.0f);
        }
    }

    // X 轴标签
    if (!m_data.x_labels.empty()) {
        const size_t n = m_data.x_labels.size();
        const size_t step = std::max<size_t>(1, n / 6);
        for (size_t i = 0; i < n; i += step) {
            const float x = (n > 1)
                ? (plot.min_x + (static_cast<float>(i) / static_cast<float>(n - 1)) * plot.width())
                : (plot.min_x + plot.width() * 0.5f);
            const float lw = TextMeasure::measure_width(m_data.x_labels[i], 10.5f);
            const float lx = std::clamp(x - lw * 0.5f, plot.min_x, std::max(plot.min_x, plot.max_x - lw));
            ctx.draw_text(m_data.x_labels[i], PointF{lx, plot.max_y + 7.0f}, 10.5f, theme.colors.text_muted);
        }
    }

    // 使用 Catmull-Rom 三次贝塞尔样条合成到独立 RGBA8 离屏缓冲并通过 draw_image 原地覆写，
    // 按 256x128 量化容量只增不减 + UV 子区域采样，窗口缩放时零图集槽位淘汰与零 reset 频闪
    const float rs = std::clamp(ctx.render_scale(), 1.0f, 2.5f);
    const uint32_t pw = static_cast<uint32_t>(std::clamp(std::lround(plot.width() * rs), 1L, 3840L));
    const uint32_t ph = static_cast<uint32_t>(std::clamp(std::lround(plot.height() * rs), 1L, 2160L));
    const uint32_t need_cap_w = std::min<uint32_t>(3840u, std::max<uint32_t>(256u, (pw + 255u) & ~255u));
    const uint32_t need_cap_h = std::min<uint32_t>(2160u, std::max<uint32_t>(128u, (ph + 127u) & ~127u));
    const bool morphing = !m_series_morph.is_settled();
    if (need_cap_w > m_plot_buf_cap_w || need_cap_h > m_plot_buf_cap_h) {
        m_plot_buf_cap_w = std::max(m_plot_buf_cap_w, need_cap_w);
        m_plot_buf_cap_h = std::max(m_plot_buf_cap_h, need_cap_h);
        m_plot_rgba.assign(static_cast<size_t>(m_plot_buf_cap_w) * m_plot_buf_cap_h * 4u, 0);
        m_plot_dirty = true;
    }
    if (pw != m_plot_buf_w || ph != m_plot_buf_h ||
        std::abs(rs - m_plot_buf_scale) > 0.01f || m_plot_buf_dark != theme.is_dark) {
        m_plot_buf_w = pw;
        m_plot_buf_h = ph;
        m_plot_buf_scale = rs;
        m_plot_buf_dark = theme.is_dark;
        m_plot_dirty = true;
    }

    if (m_plot_dirty || morphing) {
        const uint32_t clear_w = std::min(m_plot_buf_cap_w, pw + 1u);
        const uint32_t clear_h = std::min(m_plot_buf_cap_h, ph + 1u);
        for (uint32_t y = 0; y < clear_h; ++y) {
            std::memset(m_plot_rgba.data() + static_cast<size_t>(y) * m_plot_buf_cap_w * 4u,
                        0, static_cast<size_t>(clear_w) * 4u);
        }
        const float local_base_y = ((y_lo < 0.0f && y_hi > 0.0f) ? map_y(0.0f) : plot.max_y) - plot.min_y;
        for (size_t si = 0; si < active_series.size(); ++si) {
            const auto& s = active_series[si];
            if (s.values().size() < 2) continue;
            const Color col = ChartStyle::resolve_color(s.color(), si, theme.is_dark);
            const size_t n = s.values().size();

            std::vector<PointF> local_pts;
            local_pts.reserve(n);
            const bool streaming_scroll = (m_stream_scroll_active && n >= 3);
            const float dx = streaming_scroll
                ? (plot.width() / static_cast<float>(n - 2))
                : (plot.width() / static_cast<float>(n - 1));
            for (size_t i = 0; i < n; ++i) {
                const float x = streaming_scroll
                    ? ((static_cast<float>(i) - m_stream_scroll_phase) * dx)
                    : (static_cast<float>(i) * dx);
                local_pts.push_back(PointF{x, map_y(s.values()[i]) - plot.min_y});
            }

            if (s.fill_area()) {
                const Path area = build_smooth_spline(local_pts, true, local_base_y);
                Color fill_col = col;
                fill_col.a = theme.is_dark ? 0.16f : 0.14f;
                const auto mask = area.rasterize_fill(rs);
                blend_chart_mask(m_plot_rgba, m_plot_buf_cap_w, pw, ph, mask, fill_col);
            }

            const Path curve = build_smooth_spline(local_pts, false, local_base_y);
            const auto mask = curve.rasterize_stroke(s.stroke_width(), rs);
            blend_chart_mask(m_plot_rgba, m_plot_buf_cap_w, pw, ph, mask, col);
        }
        m_plot_dirty = false;
        m_plot_rev++;
    }

    const Rect uv_sub{
        0.0f,
        0.0f,
        static_cast<float>(pw) / static_cast<float>(std::max(1u, m_plot_buf_cap_w)),
        static_cast<float>(ph) / static_cast<float>(std::max(1u, m_plot_buf_cap_h))
    };
    ctx.draw_image(m_plot_cache_key, plot, m_plot_buf_cap_w, m_plot_buf_cap_h, m_plot_rgba.data(), 0.0f,
                   Color::white(), uv_sub, m_plot_rev);

    if (m_data.show_points) {
        for (size_t si = 0; si < active_series.size(); ++si) {
            const auto& s = active_series[si];
            if (s.values().size() < 2 || s.values().size() > 32) continue;
            const Color col = ChartStyle::resolve_color(s.color(), si, theme.is_dark);
            const size_t n = s.values().size();
            const bool streaming_scroll = (m_stream_scroll_active && n >= 3);
            const float dx = streaming_scroll
                ? (plot.width() / static_cast<float>(n - 2))
                : (plot.width() / static_cast<float>(n - 1));
            for (size_t i = 0; i < n; ++i) {
                const float x = plot.min_x + (streaming_scroll
                    ? ((static_cast<float>(i) - m_stream_scroll_phase) * dx)
                    : (static_cast<float>(i) * dx));
                if (x < plot.min_x - 2.0f || x > plot.max_x + 2.0f) continue;
                const float y = map_y(s.values()[i]);
                ctx.draw_rect(Rect::from_xywh(x - 3.0f, y - 3.0f, 6.0f, 6.0f), col, 3.0f, 0.0f);
            }
        }
    }

    // 平滑弹簧跟随准星与数据读数
    if (m_data.show_tooltip && m_hovered && plot.contains(m_hover_pos)) {
        const float target_x = std::clamp(m_hover_pos.x, plot.min_x, plot.max_x);
        if (!m_crosshair_init) {
            m_crosshair_x.reset(target_x);
            m_crosshair_init = true;
        } else {
            m_crosshair_x.rebind(m_crosshair_x.value(), m_crosshair_x.velocity(), target_x);
            if (!m_crosshair_x.is_settled()) mark_needs_paint();
        }
        const float cx = std::clamp(m_crosshair_x.value(), plot.min_x, plot.max_x);
        const float norm_x = (cx - plot.min_x) / std::max(1.0f, plot.width());
        const bool streaming_max = (m_stream_scroll_active && max_count >= 3);
        const float fidx_max = streaming_max
            ? (norm_x * static_cast<float>(max_count - 2) + m_stream_scroll_phase)
            : (norm_x * static_cast<float>(max_count - 1));
        const size_t idx = std::min(max_count - 1, static_cast<size_t>(std::max<long>(0L, std::lround(fidx_max))));

        ctx.draw_line(PointF{cx, plot.min_y}, PointF{cx, plot.max_y}, ChartStyle::axis_color(theme.is_dark), 1.0f);

        std::vector<std::string> tip;
        if (idx < m_data.x_labels.size()) {
            tip.push_back(m_data.x_labels[idx]);
        } else {
            tip.push_back("Sample #" + std::to_string(idx));
        }
        for (size_t si = 0; si < active_series.size(); ++si) {
            const auto& s = active_series[si];
            if (s.values().size() < 2) continue;
            // 沿平滑采样位置线性插值圆点 Y，使圆点紧贴曲线丝滑滑动
            const size_t sn = s.values().size();
            const bool streaming_s = (m_stream_scroll_active && sn >= 3);
            const float fidx = std::clamp(
                streaming_s ? (norm_x * static_cast<float>(sn - 2) + m_stream_scroll_phase)
                            : (norm_x * static_cast<float>(sn - 1)),
                0.0f, static_cast<float>(sn - 1));
            const size_t i0 = std::min(sn - 1, static_cast<size_t>(std::floor(fidx)));
            const size_t i1 = std::min(sn - 1, i0 + 1);
            const float frac = fidx - static_cast<float>(i0);
            float v0 = std::isfinite(s.values()[i0]) ? s.values()[i0] : 0.0f;
            float v1 = std::isfinite(s.values()[i1]) ? s.values()[i1] : v0;
            const float interp_v = v0 * (1.0f - frac) + v1 * frac;
            const Color col = ChartStyle::resolve_color(s.color(), si, theme.is_dark);
            const float cy = map_y(interp_v);
            ctx.draw_rect(Rect::from_xywh(cx - 4.5f, cy - 4.5f, 9.0f, 9.0f), col, 4.5f, 0.0f);
            const std::string name = s.name().empty() ? ("Series " + std::to_string(si + 1)) : s.name();
            tip.push_back(name + ": " + format_number(interp_v));
        }
        paint_tooltip_box(ctx, PointF{cx, m_hover_pos.y}, bounds(), tip, theme);
    }
}

void RenderChart::paint_bar(PaintContext& ctx, const Rect& plot, const Theme& theme) {
    const auto active_series = current_interpolated_series();
    size_t cat_count = m_data.x_labels.size();
    float max_v = 0.0f;
    for (const auto& s : active_series) {
        cat_count = std::max(cat_count, s.values().size());
        for (float v : s.values()) max_v = std::max(max_v, v);
    }
    if (cat_count == 0 || active_series.empty()) return;

    const float y_hi = (m_data.y_max > m_data.y_min) ? m_data.y_max : std::max(1.0f, max_v * 1.15f);
    const float y_lo = (m_data.y_max > m_data.y_min) ? m_data.y_min : 0.0f;
    const float y_span = std::max(1e-4f, y_hi - y_lo);

    if (m_data.show_grid) {
        constexpr int kTicks = 4;
        const Color gcol = ChartStyle::grid_color(theme.is_dark);
        for (int i = 0; i <= kTicks; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(kTicks);
            const float y = plot.max_y - t * plot.height();
            ctx.draw_line(PointF{plot.min_x, y}, PointF{plot.max_x, y}, gcol, 1.0f);
            const std::string lbl = format_number(y_lo + t * y_span);
            const float lw = TextMeasure::measure_width(lbl, 10.5f);
            ctx.draw_text(lbl, PointF{plot.min_x - lw - 8.0f, y - 6.0f}, 10.5f, theme.colors.text_muted,
                          FontWeight::Regular, false, "", true);
        }
    }

    const float group_w = plot.width() / static_cast<float>(cat_count);
    const float group_pad = std::clamp(group_w * 0.18f, 6.0f, 22.0f);
    const size_t sc = active_series.size();
    const float inner_gap = (sc > 1) ? 4.0f : 0.0f;
    const float bar_w = std::max(4.0f, (group_w - group_pad * 2.0f - inner_gap * static_cast<float>(sc - 1)) / static_cast<float>(sc));

    int hovered_cat = -1;
    if (m_hovered && plot.contains(m_hover_pos)) {
        hovered_cat = std::clamp(static_cast<int>((m_hover_pos.x - plot.min_x) / group_w), 0, static_cast<int>(cat_count) - 1);
        const float target_bx = plot.min_x + static_cast<float>(hovered_cat) * group_w;
        if (!m_bar_band_init) {
            m_bar_band_x.reset(target_bx);
            m_bar_band_init = true;
        } else {
            m_bar_band_x.rebind(m_bar_band_x.value(), m_bar_band_x.velocity(), target_bx);
            if (!m_bar_band_x.is_settled()) mark_needs_paint();
        }
        const Color band = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.045f} : Color{0.0f, 0.0f, 0.0f, 0.04f};
        ctx.draw_rect(Rect::from_xywh(m_bar_band_x.value(), plot.min_y, group_w, plot.height()), band, 6.0f, 0.0f);
    }

    for (size_t ci = 0; ci < cat_count; ++ci) {
        const float gx = plot.min_x + static_cast<float>(ci) * group_w + group_pad;
        for (size_t si = 0; si < sc; ++si) {
            const auto& s = active_series[si];
            if (ci >= s.values().size()) continue;
            const float norm = std::clamp((s.values()[ci] - y_lo) / y_span, 0.0f, 1.0f);
            const float bh = norm * plot.height();
            const float bx = gx + static_cast<float>(si) * (bar_w + inner_gap);
            const float by = plot.max_y - bh;
            Color col = ChartStyle::resolve_color(s.color(), si, theme.is_dark);
            if (hovered_cat >= 0 && static_cast<int>(ci) != hovered_cat) {
                col.a *= 0.72f;
            }
            const float r_top = std::min(4.0f, bar_w * 0.4f);
            ctx.draw_rounded_rect(Rect::from_xywh(bx, by, bar_w, bh), col, r_top, r_top, 0.0f, 0.0f);
        }
        if (ci < m_data.x_labels.size()) {
            const float lw = TextMeasure::measure_width(m_data.x_labels[ci], 10.5f);
            const float lx = plot.min_x + (static_cast<float>(ci) + 0.5f) * group_w - lw * 0.5f;
            ctx.draw_text(m_data.x_labels[ci], PointF{lx, plot.max_y + 7.0f}, 10.5f, theme.colors.text_muted);
        }
    }

    if (m_data.show_tooltip && hovered_cat >= 0) {
        std::vector<std::string> tip;
        if (static_cast<size_t>(hovered_cat) < m_data.x_labels.size()) {
            tip.push_back(m_data.x_labels[static_cast<size_t>(hovered_cat)]);
        } else {
            tip.push_back("Item " + std::to_string(hovered_cat + 1));
        }
        for (size_t si = 0; si < sc; ++si) {
            const auto& s = active_series[si];
            if (static_cast<size_t>(hovered_cat) < s.values().size()) {
                const std::string name = s.name().empty() ? ("Series " + std::to_string(si + 1)) : s.name();
                tip.push_back(name + ": " + format_number(s.values()[static_cast<size_t>(hovered_cat)]));
            }
        }
        paint_tooltip_box(ctx, m_hover_pos, bounds(), tip, theme);
    }
}

void RenderChart::paint_pie_or_donut(PaintContext& ctx, const Rect& area, const Theme& theme) {
    const auto active_slices = current_interpolated_slices();
    float total = 0.0f;
    for (const auto& sl : active_slices) {
        if (sl.value() > 0.0f) total += sl.value();
    }
    if (total <= 1e-5f) return;

    if (m_slice_pops.size() != active_slices.size()) {
        m_slice_pops.assign(active_slices.size(), SpringSolver(0.0f, SpringConfig(220.0f, 30.0f)));
    }

    const bool has_legend = m_data.show_legend && area.width() > 260.0f;
    const float legend_w = has_legend ? std::min(190.0f, area.width() * 0.42f) : 0.0f;
    const float pie_w = std::max(60.0f, area.width() - legend_w - (has_legend ? 12.0f : 0.0f));
    const float radius = std::max(24.0f, std::min(pie_w, area.height()) * 0.44f);
    const float cur_donut_ratio = m_donut_ratio_init
        ? std::clamp(m_donut_ratio_spring.value(), 0.0f, 0.85f)
        : ((m_data.type == ChartType::Donut) ? std::clamp(m_data.donut_ratio, 0.25f, 0.80f) : 0.0f);
    const float inner_r = radius * cur_donut_ratio;
    const PointF center{area.min_x + pie_w * 0.5f, area.min_y + area.height() * 0.5f};

    // 悬停扇区命中测试
    int hovered_idx = -1;
    if (m_hovered) {
        const float dx = m_hover_pos.x - center.x;
        const float dy = m_hover_pos.y - center.y;
        const float dist = std::hypot(dx, dy);
        if (dist >= inner_r && dist <= radius + 10.0f) {
            float ang = std::atan2(dy, dx) + kChartPi * 0.5f;
            if (ang < 0.0f) ang += kChartTwoPi;
            float acc = 0.0f;
            for (size_t i = 0; i < active_slices.size(); ++i) {
                if (active_slices[i].value() <= 0.0f) continue;
                const float sweep = (active_slices[i].value() / total) * kChartTwoPi;
                if (ang >= acc && ang < acc + sweep) {
                    hovered_idx = static_cast<int>(i);
                    break;
                }
                acc += sweep;
            }
        }
    }

    for (size_t i = 0; i < m_slice_pops.size(); ++i) {
        const float target = (static_cast<int>(i) == hovered_idx) ? 6.5f : 0.0f;
        if (std::abs(m_slice_pops[i].target() - target) > 0.001f) {
            m_slice_pops[i].rebind(m_slice_pops[i].value(), m_slice_pops[i].velocity(), target);
        }
        if (!m_slice_pops[i].is_settled()) mark_needs_paint();
    }

    // 使用解析欧氏扇环有向距离场合成到独立 RGBA8 离屏缓冲并通过 draw_image 原地覆写，
    // 彻底避免切换 Pie/Donut、调整内径比或切换预设时每帧海量 draw_path_fill 撑爆 R8 图集触发 reset 频闪
    std::vector<PieSliceCacheEntry> cur_entries;
    cur_entries.reserve(active_slices.size());
    float start_ang = -kChartPi * 0.5f;
    float max_pop_val = 0.0f;
    for (size_t i = 0; i < active_slices.size(); ++i) {
        const auto& sl = active_slices[i];
        if (sl.value() <= 0.0f) continue;
        const float sweep = (sl.value() / total) * kChartTwoPi;
        const bool is_hov = (static_cast<int>(i) == hovered_idx);
        const float pop = std::max(0.0f, m_slice_pops[i].value());
        max_pop_val = std::max(max_pop_val, pop);
        Color col = ChartStyle::resolve_color(sl.color(), i, theme.is_dark);
        if (hovered_idx >= 0 && !is_hov) {
            col.a *= 0.68f;
        }
        if (sweep > 1e-4f) {
            cur_entries.push_back(PieSliceCacheEntry{start_ang, sweep, pop, col});
        }
        start_ang += sweep;
    }

    const float rs = std::clamp(ctx.render_scale(), 0.5f, 3.0f);
    const float max_extent = radius + 12.0f;
    const uint32_t box_px = static_cast<uint32_t>(std::clamp(std::lround(max_extent * 2.0f * rs), 16L, 2048L));
    const uint32_t need_cap = std::max<uint32_t>(128u, (box_px + 63u) & ~63u);

    auto near_eq = [](float a, float b) noexcept { return std::abs(a - b) <= 1e-4f; };
    bool pie_dirty = !m_pie_valid ||
                     m_pie_cap_px < need_cap ||
                     m_pie_box_px != box_px ||
                     !near_eq(m_pie_buf_scale, rs) ||
                     !near_eq(m_pie_buf_radius, radius) ||
                     !near_eq(m_pie_buf_inner_r, inner_r) ||
                     m_pie_buf_dark != theme.is_dark ||
                     m_pie_cached_slices.size() != cur_entries.size();
    if (!pie_dirty) {
        for (size_t i = 0; i < cur_entries.size(); ++i) {
            const auto& a = m_pie_cached_slices[i];
            const auto& b = cur_entries[i];
            if (!near_eq(a.start_ang, b.start_ang) || !near_eq(a.sweep, b.sweep) ||
                !near_eq(a.pop, b.pop) ||
                !near_eq(a.color.r, b.color.r) || !near_eq(a.color.g, b.color.g) ||
                !near_eq(a.color.b, b.color.b) || !near_eq(a.color.a, b.color.a)) {
                pie_dirty = true;
                break;
            }
        }
    }

    if (pie_dirty) {
        if (need_cap > m_pie_cap_px) {
            m_pie_cap_px = need_cap;
            m_pie_rgba.assign(static_cast<size_t>(m_pie_cap_px) * m_pie_cap_px * 4u, 0);
        } else {
            for (uint32_t py = 0; py < box_px; ++py) {
                std::memset(m_pie_rgba.data() + static_cast<size_t>(py) * m_pie_cap_px * 4u,
                            0, static_cast<size_t>(box_px) * 4u);
            }
        }

        struct PreparedSlice {
            float cos_m, sin_m;
            float ux, uy;
            float ox_px, oy_px;
            bool full_circle;
            bool is_popped;
            float r, g, b, a;
        };
        std::vector<PreparedSlice> prep;
        prep.reserve(cur_entries.size());
        bool has_popped = false;
        for (const auto& e : cur_entries) {
            const float mid_ang = e.start_ang + e.sweep * 0.5f;
            const float half_span = e.sweep * 0.5f;
            const float pop_px = e.pop * rs;
            const bool popped = (pop_px > 0.05f);
            has_popped = has_popped || popped;
            prep.push_back(PreparedSlice{
                std::cos(mid_ang), std::sin(mid_ang),
                std::cos(half_span), std::sin(half_span),
                popped ? (std::cos(mid_ang) * pop_px) : 0.0f,
                popped ? (std::sin(mid_ang) * pop_px) : 0.0f,
                e.sweep >= (kChartTwoPi - 1e-4f),
                popped,
                e.color.r, e.color.g, e.color.b, std::clamp(e.color.a, 0.0f, 1.0f)
            });
        }

        const float buf_c = static_cast<float>(box_px) * 0.5f;
        const float outer_px = radius * rs;
        const float inner_px = (inner_r > 0.5f) ? (inner_r * rs) : 0.0f;
        const float max_r_bound = outer_px + max_pop_val * rs + 2.0f;
        const float max_r_sq = max_r_bound * max_r_bound;
        const float min_r_bound = (!has_popped && inner_px > 2.0f) ? (inner_px - 2.0f) : 0.0f;
        const float min_r_sq = min_r_bound * min_r_bound;

        auto eval_slice_cov = [outer_px, inner_px](const PreparedSlice& s, float vx, float vy) noexcept -> float {
            const float sx = vx - s.ox_px;
            const float sy = vy - s.oy_px;
            const float len2 = sx * sx + sy * sy;
            const float r_lim = outer_px + 1.5f;
            if (len2 > r_lim * r_lim) return 0.0f;
            const float len = std::sqrt(len2);
            const float d_rad = (inner_px > 0.0f) ? std::max(len - outer_px, inner_px - len) : (len - outer_px);
            float sdf = d_rad;
            if (!s.full_circle) {
                const float lx = sx * s.cos_m + sy * s.sin_m;
                const float ly = std::abs(-sx * s.sin_m + sy * s.cos_m);
                const float proj = std::clamp(lx * s.ux + ly * s.uy, inner_px, outer_px);
                const float d_seg = std::hypot(lx - proj * s.ux, ly - proj * s.uy);
                sdf = (ly * s.ux - lx * s.uy <= 0.0f) ? std::max(d_rad, -d_seg) : d_seg;
            }
            return std::clamp(0.5f - sdf, 0.0f, 1.0f);
        };

        for (uint32_t py = 0; py < box_px; ++py) {
            const float vy = (static_cast<float>(py) + 0.5f) - buf_c;
            const float vy2 = vy * vy;
            uint8_t* row = m_pie_rgba.data() + static_cast<size_t>(py) * m_pie_cap_px * 4u;
            for (uint32_t px = 0; px < box_px; ++px) {
                const float vx = (static_cast<float>(px) + 0.5f) - buf_c;
                const float len2 = vx * vx + vy2;
                if (len2 < min_r_sq || len2 > max_r_sq) continue;

                // 非弹出扇区采用覆盖率归一化混合（消除相邻扇区径向接缝透底），弹出扇区再从上方 OVER 叠加
                float base_r = 0.0f, base_g = 0.0f, base_b = 0.0f, base_a = 0.0f;
                float base_cov_sum = 0.0f;
                for (const auto& s : prep) {
                    if (s.is_popped) continue;
                    const float cov = eval_slice_cov(s, vx, vy);
                    if (cov <= 1e-4f) continue;
                    const float sa = s.a * cov;
                    base_r += s.r * sa;
                    base_g += s.g * sa;
                    base_b += s.b * sa;
                    base_a += sa;
                    base_cov_sum += cov;
                }
                if (base_cov_sum > 1.0f) {
                    const float inv_c = 1.0f / base_cov_sum;
                    base_r *= inv_c;
                    base_g *= inv_c;
                    base_b *= inv_c;
                    base_a *= inv_c;
                }

                float out_r = base_r, out_g = base_g, out_b = base_b, out_a = base_a;
                if (has_popped) {
                    for (const auto& s : prep) {
                        if (!s.is_popped) continue;
                        const float cov = eval_slice_cov(s, vx, vy);
                        if (cov <= 1e-4f) continue;
                        const float sa = s.a * cov;
                        const float oma = 1.0f - sa;
                        out_r = s.r * sa + out_r * oma;
                        out_g = s.g * sa + out_g * oma;
                        out_b = s.b * sa + out_b * oma;
                        out_a = sa + out_a * oma;
                    }
                }

                if (out_a <= 1e-4f) continue;
                const float inv_oa = 1.0f / out_a;
                uint8_t* dst = row + static_cast<size_t>(px) * 4u;
                dst[0] = static_cast<uint8_t>(std::clamp(std::lround((out_r * inv_oa) * 255.0f), 0L, 255L));
                dst[1] = static_cast<uint8_t>(std::clamp(std::lround((out_g * inv_oa) * 255.0f), 0L, 255L));
                dst[2] = static_cast<uint8_t>(std::clamp(std::lround((out_b * inv_oa) * 255.0f), 0L, 255L));
                dst[3] = static_cast<uint8_t>(std::clamp(std::lround(out_a * 255.0f), 0L, 255L));
            }
        }

        if (++m_pie_rev == 0) m_pie_rev = 1;
        m_pie_box_px = box_px;
        m_pie_buf_scale = rs;
        m_pie_buf_radius = radius;
        m_pie_buf_inner_r = inner_r;
        m_pie_buf_dark = theme.is_dark;
        m_pie_cached_slices = std::move(cur_entries);
        m_pie_valid = true;
    }

    const float inv_rs = 1.0f / rs;
    const float box_log = static_cast<float>(box_px) * inv_rs;
    const float half_log = box_log * 0.5f;
    const Rect pie_dst = Rect::from_xywh(center.x - half_log, center.y - half_log, box_log, box_log);
    const float uv_end = static_cast<float>(box_px) / static_cast<float>(std::max(1u, m_pie_cap_px));
    ctx.draw_image(m_pie_cache_key, pie_dst, m_pie_cap_px, m_pie_cap_px, m_pie_rgba.data(),
                   0.0f, Color::white(), Rect{0.0f, 0.0f, uv_end, uv_end}, m_pie_rev);

    // 环形图中心读数
    if (inner_r > 24.0f) {
        std::string main_txt;
        std::string sub_txt;
        if (hovered_idx >= 0 && static_cast<size_t>(hovered_idx) < active_slices.size()) {
            const auto& sl = active_slices[static_cast<size_t>(hovered_idx)];
            char pbuf[24];
            std::snprintf(pbuf, sizeof(pbuf), "%.1f%%", (sl.value() / total) * 100.0f);
            main_txt = pbuf;
            sub_txt = sl.label();
        } else {
            main_txt = format_number(total);
            sub_txt = "总计";
        }
        const float mw = TextMeasure::measure_width(main_txt, 16.0f, FontWeight::SemiBold);
        const float sw = TextMeasure::measure_width(sub_txt, 11.0f);
        ctx.draw_text(main_txt, PointF{center.x - mw * 0.5f, center.y - 12.0f}, 16.0f,
                      theme.colors.text_primary, FontWeight::SemiBold);
        ctx.draw_text(sub_txt, PointF{center.x - sw * 0.5f, center.y + 8.0f}, 11.0f, theme.colors.text_muted);
    }

    // 右侧图例
    if (has_legend) {
        const float lx = area.min_x + pie_w + 12.0f;
        const float row_h = 22.0f;
        const float list_h = static_cast<float>(active_slices.size()) * row_h;
        float ly = area.min_y + std::max(0.0f, (area.height() - list_h) * 0.5f);
        for (size_t i = 0; i < active_slices.size(); ++i) {
            const auto& sl = active_slices[i];
            if (sl.value() <= 0.0f) continue;
            const Color col = ChartStyle::resolve_color(sl.color(), i, theme.is_dark);
            const bool is_hov = (static_cast<int>(i) == hovered_idx);
            if (is_hov) {
                const Color hl = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.06f} : Color{0.0f, 0.0f, 0.0f, 0.045f};
                ctx.draw_rect(Rect::from_xywh(lx - 6.0f, ly - 2.0f, legend_w + 4.0f, row_h), hl, 4.0f, 0.0f);
            }
            ctx.draw_rect(Rect::from_xywh(lx, ly + 4.0f, 10.0f, 10.0f), col, 3.0f, 0.0f);
            ctx.draw_text(sl.label(), PointF{lx + 16.0f, ly + 2.0f}, 11.5f,
                          is_hov ? theme.colors.text_primary : theme.colors.text_secondary,
                          is_hov ? FontWeight::SemiBold : FontWeight::Regular);
            char pbuf[24];
            std::snprintf(pbuf, sizeof(pbuf), "%.1f%%", (sl.value() / total) * 100.0f);
            const float pw = TextMeasure::measure_width(pbuf, 11.0f);
            ctx.draw_text(pbuf, PointF{area.max_x - pw - 4.0f, ly + 2.0f}, 11.0f, theme.colors.text_muted,
                          FontWeight::Regular, false, "", true);
            ly += row_h;
        }
    }

    if (m_data.show_tooltip && hovered_idx >= 0 && static_cast<size_t>(hovered_idx) < active_slices.size()) {
        const auto& sl = active_slices[static_cast<size_t>(hovered_idx)];
        char pbuf[48];
        std::snprintf(pbuf, sizeof(pbuf), "%s (%.1f%%)", format_number(sl.value()).c_str(), (sl.value() / total) * 100.0f);
        paint_tooltip_box(ctx, m_hover_pos, bounds(), {sl.label(), pbuf}, theme);
    }
}

} // namespace ktui
