#include <ktui/widgets/chart/chart_style.hpp>
#include <ktui/presentation/text_measure.hpp>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace ktui {

namespace {
constexpr float kChartPi = 3.14159265358979323846f;
constexpr float kChartTwoPi = 6.28318530717958647692f;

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

void blend_chart_mask(std::vector<uint8_t>& rgba, uint32_t stride_w, uint32_t clip_w, uint32_t clip_h,
                      const kernetile::fx::PathRasterMask& mask, Color color) {
    if (mask.width == 0 || mask.height == 0 || mask.r8_alpha.empty() || color.a <= 0.001f) return;
    const uint32_t sr = static_cast<uint32_t>(std::clamp(std::lround(color.r * 255.0f), 0L, 255L));
    const uint32_t sg = static_cast<uint32_t>(std::clamp(std::lround(color.g * 255.0f), 0L, 255L));
    const uint32_t sb = static_cast<uint32_t>(std::clamp(std::lround(color.b * 255.0f), 0L, 255L));
    const uint32_t sa_base = static_cast<uint32_t>(std::clamp(std::lround(color.a * 256.0f), 0L, 256L));
    if (sa_base == 0u) return;

    const int32_t x_start = std::max<int32_t>(0, -mask.offset_x);
    const int32_t y_start = std::max<int32_t>(0, -mask.offset_y);
    const int32_t x_end = std::min<int32_t>(static_cast<int32_t>(mask.width), static_cast<int32_t>(clip_w) - mask.offset_x);
    const int32_t y_end = std::min<int32_t>(static_cast<int32_t>(mask.height), static_cast<int32_t>(clip_h) - mask.offset_y);
    if (x_start >= x_end || y_start >= y_end) return;

    for (int32_t my = y_start; my < y_end; ++my) {
        const uint8_t* mrow = mask.r8_alpha.data() + static_cast<size_t>(my) * mask.width;
        uint8_t* drow = rgba.data() + (static_cast<size_t>(my + mask.offset_y) * stride_w) * 4u;
        for (int32_t mx = x_start; mx < x_end; ++mx) {
            const uint32_t ma = mrow[mx];
            if (ma == 0u) continue;
            const uint32_t sa = (ma * sa_base + 128u) >> 8; // 0..255
            if (sa == 0u) continue;
            uint8_t* dst = drow + static_cast<size_t>(mx + mask.offset_x) * 4u;
            const uint32_t da = dst[3];
            if (da == 0u || sa == 255u) {
                // 空白背景首次写入或完全不透明覆盖：零除法直接赋值
                dst[0] = static_cast<uint8_t>(sr);
                dst[1] = static_cast<uint8_t>(sg);
                dst[2] = static_cast<uint8_t>(sb);
                dst[3] = static_cast<uint8_t>(sa);
                continue;
            }
            const uint32_t inv_sa = 255u - sa;
            const uint32_t w_dst = (da * inv_sa + 127u) / 255u;
            const uint32_t out_a = sa + w_dst;
            if (out_a > 0u) {
                const uint32_t half_oa = out_a >> 1;
                dst[0] = static_cast<uint8_t>((sr * sa + dst[0] * w_dst + half_oa) / out_a);
                dst[1] = static_cast<uint8_t>((sg * sa + dst[1] * w_dst + half_oa) / out_a);
                dst[2] = static_cast<uint8_t>((sb * sa + dst[2] * w_dst + half_oa) / out_a);
                dst[3] = static_cast<uint8_t>(std::min<uint32_t>(255u, out_a));
            }
        }
    }
}

// 1D 按列垂直扫描填充单值曲线面积 (免通用多边形扫描线光栅，速度提升 ~20x)
void fill_spline_area_1d(std::vector<uint8_t>& rgba, uint32_t stride_w, uint32_t pw, uint32_t ph,
                         const std::vector<PointF>& local_pts, float local_base_y, float rs, Color color) {
    const size_t n = local_pts.size();
    if (n < 2 || pw == 0 || ph == 0 || color.a <= 0.001f) return;
    const uint32_t sr = static_cast<uint32_t>(std::clamp(std::lround(color.r * 255.0f), 0L, 255L));
    const uint32_t sg = static_cast<uint32_t>(std::clamp(std::lround(color.g * 255.0f), 0L, 255L));
    const uint32_t sb = static_cast<uint32_t>(std::clamp(std::lround(color.b * 255.0f), 0L, 255L));
    const uint32_t sa_full = static_cast<uint32_t>(std::clamp(std::lround(color.a * 255.0f), 0L, 255L));
    if (sa_full == 0u) return;

    const float inv_rs = 1.0f / std::max(0.01f, rs);
    const float base_px = std::clamp(local_base_y * rs, 0.0f, static_cast<float>(ph));
    const float x_first = local_pts.front().x;
    const float x_last = local_pts.back().x;
    const float span_x = x_last - x_first;
    if (span_x <= 1e-4f) return;

    const uint32_t x0 = static_cast<uint32_t>(std::clamp<int32_t>(static_cast<int32_t>(std::floor(x_first * rs)), 0, static_cast<int32_t>(pw)));
    const uint32_t x1 = static_cast<uint32_t>(std::clamp<int32_t>(static_cast<int32_t>(std::ceil(x_last * rs)), 0, static_cast<int32_t>(pw)));
    if (x0 >= x1) return;

    const float step_x = span_x / static_cast<float>(n - 1);
    const float inv_step = (step_x > 1e-4f) ? (1.0f / step_x) : 0.0f;

    auto blend_px = [&](uint8_t* dst, uint32_t sa) noexcept {
        if (sa == 0u) return;
        const uint32_t da = dst[3];
        if (da == 0u) {
            dst[0] = static_cast<uint8_t>(sr);
            dst[1] = static_cast<uint8_t>(sg);
            dst[2] = static_cast<uint8_t>(sb);
            dst[3] = static_cast<uint8_t>(sa);
            return;
        }
        const uint32_t w_dst = (da * (255u - sa) + 127u) / 255u;
        const uint32_t out_a = sa + w_dst;
        if (out_a > 0u) {
            const uint32_t half_oa = out_a >> 1;
            dst[0] = static_cast<uint8_t>((sr * sa + dst[0] * w_dst + half_oa) / out_a);
            dst[1] = static_cast<uint8_t>((sg * sa + dst[1] * w_dst + half_oa) / out_a);
            dst[2] = static_cast<uint8_t>((sb * sa + dst[2] * w_dst + half_oa) / out_a);
            dst[3] = static_cast<uint8_t>(std::min<uint32_t>(255u, out_a));
        }
    };

    for (uint32_t px = x0; px < x1; ++px) {
        const float lx = (static_cast<float>(px) + 0.5f) * inv_rs;
        const float fidx = std::clamp((lx - x_first) * inv_step, 0.0f, static_cast<float>(n - 1));
        const size_t i1 = std::min(n - 1, static_cast<size_t>(std::floor(fidx)));
        const size_t i2 = std::min(n - 1, i1 + 1);
        const size_t i0 = (i1 > 0) ? (i1 - 1) : i1;
        const size_t i3 = std::min(n - 1, i2 + 1);
        const float t = fidx - static_cast<float>(i1);
        const float t2 = t * t;
        const float t3 = t2 * t;
        const float y0 = local_pts[i0].y, y1 = local_pts[i1].y, y2 = local_pts[i2].y, y3 = local_pts[i3].y;
        float ly = 0.5f * ((2.0f * y1) + (-y0 + y2) * t + (2.0f * y0 - 5.0f * y1 + 4.0f * y2 - y3) * t2 + (-y0 + 3.0f * y1 - 3.0f * y2 + y3) * t3);
        ly = std::clamp(ly, std::min(y1, y2), std::max(y1, y2));
        const float y_px = std::clamp(ly * rs, 0.0f, static_cast<float>(ph));

        const float top_f = std::min(y_px, base_px);
        const float bot_f = std::max(y_px, base_px);
        if (bot_f - top_f <= 0.25f) continue;

        const uint32_t py_start = static_cast<uint32_t>(std::clamp<int32_t>(static_cast<int32_t>(std::floor(top_f)), 0, static_cast<int32_t>(ph)));
        const uint32_t py_end = static_cast<uint32_t>(std::clamp<int32_t>(static_cast<int32_t>(std::ceil(bot_f)), 0, static_cast<int32_t>(ph)));
        for (uint32_t py = py_start; py < py_end; ++py) {
            const float cov = std::clamp(std::min(static_cast<float>(py + 1u), bot_f) - std::max(static_cast<float>(py), top_f), 0.0f, 1.0f);
            const uint32_t sa = (cov >= 0.999f) ? sa_full : static_cast<uint32_t>(sa_full * cov + 0.5f);
            blend_px(rgba.data() + (static_cast<size_t>(py) * stride_w + px) * 4u, sa);
        }
    }
}

// 新一代微秒级 1D 像素列归约 + 解析垂直距离 AA 图表光栅内核
// 抛弃通用 VectorPath / 几百个 UI 图元，复杂度锁定在屏幕渲染列数 (增量滚动时仅重绘最右侧 Δx 列)
void blend_straight_rgba_px(uint8_t* dst, uint32_t sr, uint32_t sg, uint32_t sb, uint32_t sa) noexcept {
    if (sa == 0u) return;
    const uint32_t da = dst[3];
    if (da == 0u || sa == 255u) {
        dst[0] = static_cast<uint8_t>(sr);
        dst[1] = static_cast<uint8_t>(sg);
        dst[2] = static_cast<uint8_t>(sb);
        dst[3] = static_cast<uint8_t>(sa);
        return;
    }
    const uint32_t inv_sa = 255u - sa;
    const uint32_t w_dst = (da * inv_sa + 127u) / 255u;
    const uint32_t out_a = sa + w_dst;
    if (out_a > 0u) {
        const uint32_t half_oa = out_a >> 1;
        dst[0] = static_cast<uint8_t>((sr * sa + dst[0] * w_dst + half_oa) / out_a);
        dst[1] = static_cast<uint8_t>((sg * sa + dst[1] * w_dst + half_oa) / out_a);
        dst[2] = static_cast<uint8_t>((sb * sa + dst[2] * w_dst + half_oa) / out_a);
        dst[3] = static_cast<uint8_t>(std::min<uint32_t>(255u, out_a));
    }
}

inline void blend_opaque_bgra_px(uint8_t* dst, uint32_t sr, uint32_t sg, uint32_t sb, uint32_t sa) noexcept {
    if (sa == 0u) return;
    if (sa == 255u) {
        dst[0] = static_cast<uint8_t>(sb);
        dst[1] = static_cast<uint8_t>(sg);
        dst[2] = static_cast<uint8_t>(sr);
        dst[3] = 255u;
        return;
    }
    const uint32_t inv_sa = 255u - sa;
    dst[0] = static_cast<uint8_t>(((sb * sa + static_cast<uint32_t>(dst[0]) * inv_sa + 128u) * 257u) >> 16);
    dst[1] = static_cast<uint8_t>(((sg * sa + static_cast<uint32_t>(dst[1]) * inv_sa + 128u) * 257u) >> 16);
    dst[2] = static_cast<uint8_t>(((sr * sa + static_cast<uint32_t>(dst[2]) * inv_sa + 128u) * 257u) >> 16);
    dst[3] = 255u;
}

// Fritsch-Carlson (PCHIP) 保形单调三次 Hermite 样条切线预计算：
// 极值点切线平滑归零、C1 连续、单调区间绝不过冲、彻底消除硬 clamp 产生的拐角折痕
void compute_monotone_slopes(const std::vector<float>& vals, std::vector<float>& slopes) {
    const size_t n = vals.size();
    slopes.resize(n);
    if (n < 2) {
        if (n == 1) slopes[0] = 0.0f;
        return;
    }
    auto safe_v = [&](size_t idx) noexcept -> float {
        const float v = vals[idx];
        return std::isfinite(v) ? v : 0.0f;
    };
    if (n == 2) {
        const float d = safe_v(1) - safe_v(0);
        slopes[0] = d;
        slopes[1] = d;
        return;
    }
    float d_prev = safe_v(1) - safe_v(0);
    slopes[0] = d_prev;
    for (size_t i = 1; i + 1 < n; ++i) {
        const float d_next = safe_v(i + 1) - safe_v(i);
        if (d_prev * d_next <= 0.0f) {
            slopes[i] = 0.0f;
        } else {
            // 调和平均保证单调性与 C1 柔顺过渡
            slopes[i] = (2.0f * d_prev * d_next) / (d_prev + d_next);
        }
        d_prev = d_next;
    }
    slopes[n - 1] = d_prev;
}

inline float eval_hermite(float v1, float v2, float m1, float m2, float t) noexcept {
    const float t2 = t * t;
    const float t3 = t2 * t;
    const float h00 = 2.0f * t3 - 3.0f * t2 + 1.0f;
    const float h10 = t3 - 2.0f * t2 + t;
    const float h01 = -2.0f * t3 + 3.0f * t2;
    const float h11 = t3 - t2;
    return h00 * v1 + h10 * m1 + h01 * v2 + h11 * m2;
}

// 统一高精度混合光栅内核：
// - 1D 垂直列面积填充 (带 1px 顶部抗锯齿)
// - 2D Max-Coverage Capsule SDF 描边 (任意斜率/线宽绝对等宽、零断裂、自带完美 Round-Join、零接头双倍叠亮)
// 同时支持直写 RGBA8 离屏缓冲 (dst_is_bgra=false) 与直写 BGRA8 原生帧缓冲 (dst_is_bgra=true)
void rasterize_series_hybrid(
    uint8_t* dst_buf,
    uint32_t dst_stride_px,
    int32_t dst_off_x,
    int32_t dst_off_y,
    bool dst_is_bgra,
    uint32_t pw,
    uint32_t ph,
    uint32_t clip_x0,
    uint32_t clip_y0,
    uint32_t clip_x1,
    uint32_t clip_y1,
    const ChartSeries& s,
    ChartType chart_type,
    bool compact,
    bool is_dark,
    bool streaming_scroll,
    float stream_phase,
    float view_x_min,
    float view_x_max,
    float y_lo,
    float y_span,
    float base_px,
    float rs,
    Color col,
    std::vector<uint8_t>& stroke_cov,
    std::vector<float>& mono_slopes,
    std::vector<PointF>& poly_pts)
{
    const auto& vals = s.values();
    const size_t n = vals.size();
    if (!dst_buf || n < 2 || pw == 0 || ph == 0) return;
    clip_x1 = std::min(clip_x1, pw);
    clip_y1 = std::min(clip_y1, ph);
    if (clip_x0 >= clip_x1 || clip_y0 >= clip_y1) return;

    const ChartSeriesKind resolved_kind = [&]() noexcept -> ChartSeriesKind {
        if (s.kind() != ChartSeriesKind::Auto) return s.kind();
        if (chart_type == ChartType::Scatter) return ChartSeriesKind::Scatter;
        if (chart_type == ChartType::Step) return ChartSeriesKind::Step;
        return (s.fill_area() || compact) ? ChartSeriesKind::Area : ChartSeriesKind::Line;
    }();

    const uint32_t sr = static_cast<uint32_t>(std::clamp(std::lround(col.r * 255.0f), 0L, 255L));
    const uint32_t sg = static_cast<uint32_t>(std::clamp(std::lround(col.g * 255.0f), 0L, 255L));
    const uint32_t sb = static_cast<uint32_t>(std::clamp(std::lround(col.b * 255.0f), 0L, 255L));
    const uint32_t sa_stroke = static_cast<uint32_t>(std::clamp(std::lround(col.a * 255.0f), 0L, 255L));
    const float fill_alpha = is_dark ? 0.17f : 0.14f;
    const uint32_t sa_fill = static_cast<uint32_t>(std::clamp(std::lround(col.a * fill_alpha * 255.0f), 0L, 255L));
    const float inv_y_span = 1.0f / std::max(1e-4f, y_span);
    const float ph_f = static_cast<float>(ph);
    const float pw_f = static_cast<float>(pw);
    const float stroke_px = std::max(1.0f, (compact ? 1.15f : std::max(0.85f, s.stroke_width())) * rs);

    auto blend_at = [&](uint32_t lx, uint32_t ly, uint32_t a) noexcept {
        uint8_t* p = dst_buf + (static_cast<size_t>(static_cast<int32_t>(ly) + dst_off_y) * dst_stride_px +
                                static_cast<size_t>(static_cast<int32_t>(lx) + dst_off_x)) * 4u;
        if (dst_is_bgra) {
            blend_opaque_bgra_px(p, sr, sg, sb, a);
        } else {
            blend_straight_rgba_px(p, sr, sg, sb, a);
        }
    };

    auto map_val_y = [&](float v) noexcept -> float {
        if (!std::isfinite(v)) v = y_lo;
        const float norm = (v - y_lo) * inv_y_span;
        return std::clamp(ph_f - norm * ph_f, 0.0f, ph_f);
    };

    // 水平参考警戒线图层
    if (resolved_kind == ChartSeriesKind::ReferenceLine) {
        const float y_ref = map_val_y(vals[0]);
        const float half_w = 0.5f * stroke_px;
        const uint32_t y0 = static_cast<uint32_t>(std::clamp<int32_t>(static_cast<int32_t>(std::floor(y_ref - half_w - 1.0f)), static_cast<int32_t>(clip_y0), static_cast<int32_t>(clip_y1)));
        const uint32_t y1 = static_cast<uint32_t>(std::clamp<int32_t>(static_cast<int32_t>(std::ceil(y_ref + half_w + 1.0f)), static_cast<int32_t>(clip_y0), static_cast<int32_t>(clip_y1)));
        const float dash_on = std::max(2.0f, s.dash_length() * rs);
        const float dash_off = std::max(2.0f, s.dash_gap() * rs);
        const float dash_period = dash_on + dash_off;
        for (uint32_t px = clip_x0; px < clip_x1; ++px) {
            if (s.dashed() && std::fmod(static_cast<float>(px), dash_period) >= dash_on) continue;
            for (uint32_t py = y0; py < y1; ++py) {
                const float d = std::abs((static_cast<float>(py) + 0.5f) - y_ref);
                const float cov = std::clamp(half_w + 0.5f - d, 0.0f, 1.0f);
                if (cov <= 0.004f) continue;
                const uint32_t a = (sa_stroke * static_cast<uint32_t>(cov * 256.0f + 0.5f)) >> 8;
                blend_at(px, py, a);
            }
        }
        return;
    }

    const float v_span = std::max(0.001f, view_x_max - view_x_min);
    // 流式滚动在右边界外多保留 1 个预读采样点 (n-3)，确保滑入屏幕的最右区间 Fritsch-Carlson 切线已完全锁定，绝不因新点压入而抖动
    const float max_fidx = static_cast<float>(
        streaming_scroll ? ((n >= 4) ? (n - 3) : ((n >= 3) ? (n - 2) : (n - 1))) : (n - 1));
    const float inv_pw = 1.0f / pw_f;

    // 散点图层：解析圆盘 Stamp 绘制
    if (resolved_kind == ChartSeriesKind::Scatter) {
        const float r_px = std::max(2.2f, stroke_px * 1.85f);
        const int32_t r_ceil = static_cast<int32_t>(std::ceil(r_px + 1.0f));
        const size_t i_start = static_cast<size_t>(std::clamp(std::floor(view_x_min * max_fidx), 0.0f, static_cast<float>(n - 1)));
        const size_t i_end = std::min(n, static_cast<size_t>(std::ceil(view_x_max * max_fidx)) + 1u);
        for (size_t i = i_start; i < i_end; ++i) {
            const float u_data = (streaming_scroll && n >= 3)
                ? ((static_cast<float>(i) - stream_phase) / std::max(1.0f, max_fidx))
                : (static_cast<float>(i) / std::max(1.0f, max_fidx));
            const float u = (u_data - view_x_min) / v_span;
            const float cx = u * pw_f;
            if (cx + r_px < static_cast<float>(clip_x0) || cx - r_px > static_cast<float>(clip_x1)) continue;
            const float cy = map_val_y(vals[i]);
            const uint32_t x0 = static_cast<uint32_t>(std::clamp<int32_t>(static_cast<int32_t>(std::floor(cx)) - r_ceil, static_cast<int32_t>(clip_x0), static_cast<int32_t>(clip_x1)));
            const uint32_t x1 = static_cast<uint32_t>(std::clamp<int32_t>(static_cast<int32_t>(std::ceil(cx)) + r_ceil, static_cast<int32_t>(clip_x0), static_cast<int32_t>(clip_x1)));
            const uint32_t y0 = static_cast<uint32_t>(std::clamp<int32_t>(static_cast<int32_t>(std::floor(cy)) - r_ceil, static_cast<int32_t>(clip_y0), static_cast<int32_t>(clip_y1)));
            const uint32_t y1 = static_cast<uint32_t>(std::clamp<int32_t>(static_cast<int32_t>(std::ceil(cy)) + r_ceil, static_cast<int32_t>(clip_y0), static_cast<int32_t>(clip_y1)));
            for (uint32_t py = y0; py < y1; ++py) {
                const float dy = (static_cast<float>(py) + 0.5f) - cy;
                const float dy2 = dy * dy;
                for (uint32_t px = x0; px < x1; ++px) {
                    const float dx = (static_cast<float>(px) + 0.5f) - cx;
                    const float dist = std::sqrt(dx * dx + dy2);
                    const float cov = std::clamp(r_px + 0.5f - dist, 0.0f, 1.0f);
                    if (cov <= 0.004f) continue;
                    const uint32_t a = (sa_stroke * static_cast<uint32_t>(cov * 256.0f + 0.5f)) >> 8;
                    blend_at(px, py, a);
                }
            }
        }
        return;
    }

    // 柱状叠加图层 (用于组合图：如柱状+折线)
    if (resolved_kind == ChartSeriesKind::Bar) {
        const float slot_w = (pw_f / std::max(1.0f, max_fidx * v_span));
        const float bar_w = std::max(2.0f, std::min(24.0f * rs, slot_w * 0.58f));
        const size_t i_start = static_cast<size_t>(std::clamp(std::floor(view_x_min * max_fidx), 0.0f, static_cast<float>(n - 1)));
        const size_t i_end = std::min(n, static_cast<size_t>(std::ceil(view_x_max * max_fidx)) + 1u);
        for (size_t i = i_start; i < i_end; ++i) {
            const float u_data = static_cast<float>(i) / std::max(1.0f, max_fidx);
            const float cx = ((u_data - view_x_min) / v_span) * pw_f;
            const uint32_t x0 = static_cast<uint32_t>(std::clamp<int32_t>(static_cast<int32_t>(std::floor(cx - bar_w * 0.5f)), static_cast<int32_t>(clip_x0), static_cast<int32_t>(clip_x1)));
            const uint32_t x1 = static_cast<uint32_t>(std::clamp<int32_t>(static_cast<int32_t>(std::ceil(cx + bar_w * 0.5f)), static_cast<int32_t>(clip_x0), static_cast<int32_t>(clip_x1)));
            if (x0 >= x1) continue;
            const float yv = map_val_y(vals[i]);
            const uint32_t y0 = static_cast<uint32_t>(std::clamp<int32_t>(static_cast<int32_t>(std::floor(std::min(yv, base_px))), static_cast<int32_t>(clip_y0), static_cast<int32_t>(clip_y1)));
            const uint32_t y1 = static_cast<uint32_t>(std::clamp<int32_t>(static_cast<int32_t>(std::ceil(std::max(yv, base_px))), static_cast<int32_t>(clip_y0), static_cast<int32_t>(clip_y1)));
            const uint32_t bar_a = sa_fill > 0u ? std::min<uint32_t>(255u, sa_fill * 3u) : sa_stroke;
            for (uint32_t py = y0; py < y1; ++py) {
                for (uint32_t px = x0; px < x1; ++px) {
                    blend_at(px, py, bar_a);
                }
            }
        }
        return;
    }

    const bool do_fill = (resolved_kind == ChartSeriesKind::Area || s.fill_area() || compact) && sa_fill > 0u;
    const bool is_step = (resolved_kind == ChartSeriesKind::Step);
    const bool use_smooth = !is_step && !compact && (chart_type == ChartType::Waveform);
    const float samples_per_px = (v_span * max_fidx) * inv_pw;

    // 1. 海量大数据自动像素列 Min/Max 归约管线 (10万~100万点恒定 ~0.15 ms)
    if (samples_per_px > 2.0f) {
        const float half_w = 0.5f * stroke_px;
        for (uint32_t px = clip_x0; px < clip_x1; ++px) {
            const float u0 = view_x_min + (static_cast<float>(px) * inv_pw) * v_span;
            const float u1 = view_x_min + (static_cast<float>(px + 1u) * inv_pw) * v_span;
            const float f0 = u0 * max_fidx + (streaming_scroll ? stream_phase : 0.0f);
            const float f1 = u1 * max_fidx + (streaming_scroll ? stream_phase : 0.0f);
            const size_t i0 = static_cast<size_t>(std::clamp(std::floor(f0), 0.0f, static_cast<float>(n - 1)));
            const size_t i1 = static_cast<size_t>(std::clamp(std::ceil(f1), 0.0f, static_cast<float>(n - 1)));
            float vmin = vals[i0], vmax = vals[i0];
            for (size_t i = i0 + 1u; i <= i1; ++i) {
                const float v = vals[i];
                if (v < vmin) vmin = v;
                if (v > vmax) vmax = v;
            }
            const float y_top = map_val_y(vmax);
            const float y_bot = map_val_y(vmin);
            if (do_fill) {
                const uint32_t fy0 = static_cast<uint32_t>(std::clamp<int32_t>(static_cast<int32_t>(std::ceil(std::min(y_bot, base_px))), static_cast<int32_t>(clip_y0), static_cast<int32_t>(clip_y1)));
                const uint32_t fy1 = static_cast<uint32_t>(std::clamp<int32_t>(static_cast<int32_t>(std::floor(std::max(y_bot, base_px))), static_cast<int32_t>(clip_y0), static_cast<int32_t>(clip_y1)));
                for (uint32_t py = fy0; py < fy1; ++py) {
                    blend_at(px, py, sa_fill);
                }
            }
            const uint32_t sy0 = static_cast<uint32_t>(std::clamp<int32_t>(static_cast<int32_t>(std::floor(y_top - half_w - 1.0f)), static_cast<int32_t>(clip_y0), static_cast<int32_t>(clip_y1)));
            const uint32_t sy1 = static_cast<uint32_t>(std::clamp<int32_t>(static_cast<int32_t>(std::ceil(y_bot + half_w + 1.0f)), static_cast<int32_t>(clip_y0), static_cast<int32_t>(clip_y1)));
            for (uint32_t py = sy0; py < sy1; ++py) {
                const float yc = static_cast<float>(py) + 0.5f;
                const float d = (yc < y_top) ? (y_top - yc) : ((yc > y_bot) ? (yc - y_bot) : 0.0f);
                const float cov = std::clamp(half_w + 0.5f - d, 0.0f, 1.0f);
                if (cov <= 0.004f) continue;
                const uint32_t a = (sa_stroke * static_cast<uint32_t>(cov * 256.0f + 0.5f)) >> 8;
                blend_at(px, py, a);
            }
        }
        return;
    }

    if (use_smooth) {
        compute_monotone_slopes(vals, mono_slopes);
    }

    auto eval_y_at_fidx = [&](float fidx) noexcept -> float {
        const float cf = std::clamp(fidx, 0.0f, static_cast<float>(n - 1));
        const size_t i1 = std::min(n - 1, static_cast<size_t>(cf));
        if (is_step) {
            return map_val_y(vals[i1]);
        }
        const size_t i2 = std::min(n - 1, i1 + 1u);
        const float t = cf - static_cast<float>(i1);
        const float v1 = std::isfinite(vals[i1]) ? vals[i1] : y_lo;
        const float v2 = std::isfinite(vals[i2]) ? vals[i2] : v1;
        if (!use_smooth) {
            return map_val_y(v1 + (v2 - v1) * t);
        }
        return map_val_y(eval_hermite(v1, v2, mono_slopes[i1], mono_slopes[i2], t));
    };

    // 2A. 1D 垂直面积填充 (每列独立区间 + 1px 顶部亚像素抗锯齿)
    if (do_fill) {
        const float phase_off = streaming_scroll ? stream_phase : 0.0f;
        for (uint32_t px = clip_x0; px < clip_x1; ++px) {
            const float u_data = view_x_min + ((static_cast<float>(px) + 0.5f) * inv_pw) * v_span;
            const float cur_y = eval_y_at_fidx(u_data * max_fidx + phase_off);
            const float top_f = std::min(cur_y, base_px);
            const float bot_f = std::max(cur_y, base_px);
            const uint32_t y_start = static_cast<uint32_t>(std::clamp<int32_t>(static_cast<int32_t>(std::floor(top_f)), static_cast<int32_t>(clip_y0), static_cast<int32_t>(clip_y1)));
            const uint32_t y_end = static_cast<uint32_t>(std::clamp<int32_t>(static_cast<int32_t>(std::ceil(bot_f)), static_cast<int32_t>(clip_y0), static_cast<int32_t>(clip_y1)));
            for (uint32_t py = y_start; py < y_end; ++py) {
                const float py0 = static_cast<float>(py);
                const float py1 = py0 + 1.0f;
                const float ov = std::min(bot_f, py1) - std::max(top_f, py0);
                if (ov <= 0.004f) continue;
                const uint32_t a = (ov >= 0.996f) ? sa_fill : ((sa_fill * static_cast<uint32_t>(ov * 256.0f + 0.5f)) >> 8);
                blend_at(px, py, a);
            }
        }
    }

    // 2B. 构建精确 2D 折线顶点链 (单调保形三次样条自适应细分 / 折线 / 阶梯)
    poly_pts.clear();
    const float phase_off = streaming_scroll ? stream_phase : 0.0f;
    const float inv_v_span = 1.0f / v_span;
    const float inv_max_fidx = 1.0f / std::max(1.0f, max_fidx);
    auto fidx_to_x = [&](float fidx) noexcept -> float {
        const float u_data = (fidx - phase_off) * inv_max_fidx;
        return ((u_data - view_x_min) * inv_v_span) * pw_f;
    };

    const float f_vis_min = view_x_min * max_fidx + phase_off;
    const float f_vis_max = view_x_max * max_fidx + phase_off;
    const size_t idx_begin = (f_vis_min > 1.0f) ? static_cast<size_t>(std::floor(f_vis_min)) : 0u;
    const size_t idx_end = std::min(n - 1u, static_cast<size_t>(std::ceil(f_vis_max)) + 1u);

    if (idx_begin < idx_end) {
        if (is_step) {
            poly_pts.reserve((idx_end - idx_begin + 1u) * 2u);
            float prev_y_s = map_val_y(vals[idx_begin]);
            poly_pts.push_back(PointF{fidx_to_x(static_cast<float>(idx_begin)), prev_y_s});
            for (size_t i = idx_begin + 1u; i <= idx_end; ++i) {
                const float x = fidx_to_x(static_cast<float>(i));
                const float y = map_val_y(vals[i]);
                poly_pts.push_back(PointF{x, prev_y_s});
                poly_pts.push_back(PointF{x, y});
                prev_y_s = y;
            }
        } else if (!use_smooth) {
            poly_pts.reserve(idx_end - idx_begin + 1u);
            for (size_t i = idx_begin; i <= idx_end; ++i) {
                poly_pts.push_back(PointF{fidx_to_x(static_cast<float>(i)), map_val_y(vals[i])});
            }
        } else {
            const float px_per_sample = pw_f / std::max(1.0f, v_span * max_fidx);
            const int sub_steps = std::clamp(static_cast<int>(std::ceil(px_per_sample / 2.5f)), 1, 16);
            poly_pts.reserve((idx_end - idx_begin) * static_cast<size_t>(sub_steps) + 1u);
            poly_pts.push_back(PointF{fidx_to_x(static_cast<float>(idx_begin)), map_val_y(vals[idx_begin])});
            const float inv_sub = 1.0f / static_cast<float>(sub_steps);
            for (size_t i = idx_begin; i < idx_end; ++i) {
                const float v1 = std::isfinite(vals[i]) ? vals[i] : y_lo;
                const float v2 = std::isfinite(vals[i + 1u]) ? vals[i + 1u] : v1;
                const float m1 = mono_slopes[i];
                const float m2 = mono_slopes[i + 1u];
                const float fi = static_cast<float>(i);
                for (int k = 1; k <= sub_steps; ++k) {
                    const float t = static_cast<float>(k) * inv_sub;
                    const float x = fidx_to_x(fi + t);
                    const float y = map_val_y(eval_hermite(v1, v2, m1, m2, t));
                    poly_pts.push_back(PointF{x, y});
                }
            }
        }
    }

    if (poly_pts.size() < 2u) return;

    // 2C. 精确 2D Max-Coverage Capsule SDF 描边 (零断裂、全角度恒定线宽、完美 Round-Join)
    const size_t cov_size = static_cast<size_t>(pw) * ph;
    if (stroke_cov.size() < cov_size) {
        stroke_cov.assign(cov_size, 0u);
    }

    const float half_w = 0.5f * stroke_px;
    constexpr float kAaHalf = 0.55f; // 1.1px 柔顺对称滤波带，确保水平/斜线等宽且无锯齿
    constexpr float kInvAa = 1.0f / (2.0f * kAaHalf);
    const float outer_r = half_w + kAaHalf;
    const float outer_r_sq = outer_r * outer_r;
    const float reach = outer_r + 0.5f;

    uint32_t dirty_y0 = clip_y1;
    uint32_t dirty_y1 = clip_y0;

    auto stamp_capsule = [&](float x0, float y0, float x1, float y1) noexcept {
        const float seg_min_x = std::min(x0, x1) - reach;
        const float seg_max_x = std::max(x0, x1) + reach;
        const float seg_min_y = std::min(y0, y1) - reach;
        const float seg_max_y = std::max(y0, y1) + reach;
        if (seg_max_x <= static_cast<float>(clip_x0) || seg_min_x >= static_cast<float>(clip_x1) ||
            seg_max_y <= static_cast<float>(clip_y0) || seg_min_y >= static_cast<float>(clip_y1)) {
            return;
        }
        const uint32_t bx0 = static_cast<uint32_t>(std::clamp<int32_t>(static_cast<int32_t>(std::floor(seg_min_x)), static_cast<int32_t>(clip_x0), static_cast<int32_t>(clip_x1)));
        const uint32_t bx1 = static_cast<uint32_t>(std::clamp<int32_t>(static_cast<int32_t>(std::ceil(seg_max_x)), static_cast<int32_t>(clip_x0), static_cast<int32_t>(clip_x1)));
        const uint32_t by0 = static_cast<uint32_t>(std::clamp<int32_t>(static_cast<int32_t>(std::floor(seg_min_y)), static_cast<int32_t>(clip_y0), static_cast<int32_t>(clip_y1)));
        const uint32_t by1 = static_cast<uint32_t>(std::clamp<int32_t>(static_cast<int32_t>(std::ceil(seg_max_y)), static_cast<int32_t>(clip_y0), static_cast<int32_t>(clip_y1)));
        if (bx0 >= bx1 || by0 >= by1) return;

        dirty_y0 = std::min(dirty_y0, by0);
        dirty_y1 = std::max(dirty_y1, by1);

        const float vx = x1 - x0;
        const float vy = y1 - y0;
        const float len_sq = vx * vx + vy * vy;
        const float inv_len_sq = (len_sq > 1e-6f) ? (1.0f / len_sq) : 0.0f;

        for (uint32_t py = by0; py < by1; ++py) {
            const float pcy = static_cast<float>(py) + 0.5f - y0;
            uint8_t* cov_row = stroke_cov.data() + static_cast<size_t>(py) * pw;
            for (uint32_t px = bx0; px < bx1; ++px) {
                const float pcx = static_cast<float>(px) + 0.5f - x0;
                const float t = std::clamp((pcx * vx + pcy * vy) * inv_len_sq, 0.0f, 1.0f);
                const float dx = pcx - t * vx;
                const float dy = pcy - t * vy;
                const float d_sq = dx * dx + dy * dy;
                if (d_sq >= outer_r_sq) continue;
                const float d = std::sqrt(d_sq);
                const float cov = std::clamp((outer_r - d) * kInvAa, 0.0f, 1.0f);
                const uint8_t c8 = static_cast<uint8_t>(cov * 255.0f + 0.5f);
                if (c8 > cov_row[px]) {
                    cov_row[px] = c8;
                }
            }
        }
    };

    const bool is_dashed = s.dashed();
    const float dash_on = std::max(2.0f, s.dash_length() * rs);
    const float dash_off = std::max(2.0f, s.dash_gap() * rs);
    const float dash_period = dash_on + dash_off;
    float dash_phase = 0.0f;

    for (size_t i = 0; i + 1u < poly_pts.size(); ++i) {
        const PointF p0 = poly_pts[i];
        const PointF p1 = poly_pts[i + 1u];
        if (!is_dashed) {
            stamp_capsule(p0.x, p0.y, p1.x, p1.y);
        } else {
            const float dx = p1.x - p0.x;
            const float dy = p1.y - p0.y;
            const float seg_len = std::hypot(dx, dy);
            if (seg_len <= 1e-4f) continue;
            float walked = 0.0f;
            const float inv_len = 1.0f / seg_len;
            while (walked < seg_len - 1e-4f) {
                const bool drawing = (dash_phase < dash_on);
                const float remain_phase = drawing ? (dash_on - dash_phase) : (dash_period - dash_phase);
                const float remain_seg = seg_len - walked;
                const float step = std::min(remain_seg, std::max(remain_phase, 1e-2f));
                if (drawing && step > 1e-3f) {
                    const float t0 = walked * inv_len;
                    const float t1 = std::min(1.0f, (walked + step) * inv_len);
                    stamp_capsule(p0.x + dx * t0, p0.y + dy * t0, p0.x + dx * t1, p0.y + dy * t1);
                }
                walked += step;
                dash_phase += step;
                if (dash_phase >= dash_period - 1e-3f) {
                    dash_phase -= dash_period;
                    if (dash_phase < 0.0f || dash_phase >= dash_period) dash_phase = 0.0f;
                }
            }
        }
    }

    // 一次性将 Coverage Buffer 合成到目标画布，并随手清零供下一条 Series 复用
    if (dirty_y0 < dirty_y1) {
        for (uint32_t py = dirty_y0; py < dirty_y1; ++py) {
            uint8_t* cov_row = stroke_cov.data() + static_cast<size_t>(py) * pw;
            for (uint32_t px = clip_x0; px < clip_x1; ++px) {
                const uint8_t c8 = cov_row[px];
                if (c8 == 0u) continue;
                cov_row[px] = 0u;
                const uint32_t a = (sa_stroke == 255u) ? static_cast<uint32_t>(c8) : ((sa_stroke * static_cast<uint32_t>(c8) + 127u) / 255u);
                blend_at(px, py, a);
            }
        }
    }
}

} // namespace

FluentChartStyle::FluentChartStyle() noexcept {
    static std::atomic<uint64_t> s_next_chart_id{1};
    const uint64_t id = s_next_chart_id.fetch_add(1, std::memory_order_relaxed);
    m_plot_cache_key = 0xC4A79107ULL ^ (id * 0x9E3779B97F4A7C15ULL);
    m_pie_cache_key  = 0xD1E5A913ULL ^ (id * 0x9E3779B97F4A7C15ULL);
}

Vec2 FluentChartStyle::measure(const ChartData& data,
                               const BoxConstraints& constraints,
                               const Theme& /*theme*/) const {
    float desired_w = (data.width >= 0.0f)
        ? data.width
        : (constraints.has_bounded_width() ? constraints.max_width : 480.0f);
    float desired_h = (data.height >= 0.0f)
        ? data.height
        : (constraints.has_bounded_height() ? constraints.max_height : 240.0f);
    return constraints.constrain(Vec2{desired_w, desired_h});
}

void FluentChartStyle::on_hover_exit(StyleHost& host) {
    m_crosshair_init = false;
    m_bar_band_init = false;
    for (auto& sp : m_slice_pops) {
        sp.rebind(sp.value(), sp.velocity(), 0.0f);
    }
    host.request_paint();
}

void FluentChartStyle::on_data_will_change(const ChartData& old_data, const ChartData& new_data, bool animate) {
    if (animate) {
        if (!old_data.series.empty() && old_data.series != new_data.series) {
            on_series_will_change(old_data, true);
        }
        if (!old_data.slices.empty() && old_data.slices != new_data.slices) {
            on_slices_will_change(old_data, new_data.slices.size(), true);
        }
    } else if (m_slice_pops.size() != new_data.slices.size()) {
        m_slice_pops.assign(new_data.slices.size(), SpringSolver(0.0f, SpringConfig(220.0f, 30.0f)));
    }
    on_type_or_ratio_changed(new_data.type, new_data.donut_ratio);
    m_plot_dirty = true;
}

void FluentChartStyle::on_series_will_change(const ChartData& old_data, bool animate) {
    if (animate) {
        m_from_series = current_interpolated_series(old_data);
        m_series_morph.reset(0.0f);
        m_series_morph.rebind(0.0f, 0.0f, 1.0f);
        m_has_anim_tick = false;
    } else {
        m_from_series.clear();
        m_series_morph.reset(1.0f);
    }
    m_plot_dirty = true;
}

void FluentChartStyle::on_slices_will_change(const ChartData& old_data, size_t new_count, bool animate) {
    if (animate) {
        m_from_slices = current_interpolated_slices(old_data);
        m_slices_morph.reset(0.0f);
        m_slices_morph.rebind(0.0f, 0.0f, 1.0f);
        m_has_anim_tick = false;
    } else {
        m_from_slices.clear();
        m_slices_morph.reset(1.0f);
    }
    if (m_slice_pops.size() != new_count) {
        m_slice_pops.assign(new_count, SpringSolver(0.0f, SpringConfig(220.0f, 30.0f)));
    }
}

void FluentChartStyle::on_type_or_ratio_changed(ChartType type, float donut_ratio) {
    const float target_ratio = (type == ChartType::Donut) ? std::clamp(donut_ratio, 0.25f, 0.80f) : 0.0f;
    if (!m_donut_ratio_init) {
        m_donut_ratio_spring.reset(target_ratio);
        m_donut_ratio_init = true;
    } else {
        m_donut_ratio_spring.rebind(m_donut_ratio_spring.value(), m_donut_ratio_spring.velocity(), target_ratio);
        m_has_anim_tick = false;
    }
}

std::string FluentChartStyle::format_number(float v) {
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

bool FluentChartStyle::step_springs() {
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

std::vector<ChartSeries> FluentChartStyle::current_interpolated_series(const ChartData& data) const {
    const float t = std::clamp(m_series_morph.value(), 0.0f, 1.0f);
    if (m_from_series.empty() || t >= 0.996f) {
        return data.series;
    }
    std::vector<ChartSeries> out = data.series;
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

std::vector<ChartSlice> FluentChartStyle::current_interpolated_slices(const ChartData& data) const {
    const float t = std::clamp(m_slices_morph.value(), 0.0f, 1.0f);
    if (m_from_slices.empty() || t >= 0.996f) {
        return data.slices;
    }
    std::vector<ChartSlice> out = data.slices;
    for (size_t i = 0; i < out.size(); ++i) {
        const float fv = (i < m_from_slices.size()) ? m_from_slices[i].value() : 0.0f;
        out[i].value(std::max(0.0f, fv + (out[i].value() - fv) * t));
    }
    return out;
}

void FluentChartStyle::paint(PaintContext& ctx,
                             Vec2 size,
                             const ChartData& data,
                             const ChartInteractiveState& state,
                             const Theme& theme,
                             StyleHost& host) {
    if (step_springs()) {
        host.request_paint();
    }

    const Rect r = Rect::from_xywh(0.0f, 0.0f, size.x, size.y);
    if (r.width() < 8.0f || r.height() < 8.0f) return;

    const float rad = (data.corner_radius >= 0.0f) ? data.corner_radius : (data.compact ? 0.0f : 8.0f);
    Color card_bd = ChartStyle::card_border(theme.is_dark);
    if (data.compact && !data.series.empty()) {
        Color sc = ChartStyle::resolve_color(data.series.front().color(), 0, theme.is_dark);
        sc.a = theme.is_dark ? 0.65f : 0.75f;
        card_bd = sc;
    }
    ctx.draw_box(r, ChartStyle::card_bg(theme.is_dark), card_bd, rad, 1.0f);
    ctx.push_clip(r, rad);

    if (data.compact) {
        const Rect plot = Rect::from_xywh(1.0f, 1.0f, std::max(4.0f, r.width() - 2.0f),
                                          std::max(4.0f, r.height() - 2.0f));
        if (data.type == ChartType::Bar) {
            paint_bar(ctx, r, plot, data, state, theme, host);
        } else {
            paint_line_or_waveform(ctx, r, plot, data, state, theme, host);
        }
        ctx.pop_clip();
        return;
    }

    const bool small_tile = (!data.show_grid && data.title_font_size > 0.0f && data.title_font_size <= 11.5f);
    const float title_y = small_tile ? 7.0f : 14.0f;
    float top_y = title_y;
    const float title_x = small_tile ? 10.0f : 16.0f;
    float title_end_x = title_x;
    if (!data.title.empty()) {
        const float title_sz = (data.title_font_size > 0.0f) ? data.title_font_size : 13.5f;
        const FontWeight title_w = small_tile ? FontWeight::Medium : FontWeight::SemiBold;
        ctx.draw_text(data.title, PointF{title_x, title_y}, title_sz, theme.colors.text_primary, title_w);
        title_end_x = title_x + TextMeasure::measure_width(data.title, title_sz);
        top_y += small_tile ? (title_sz + 6.0f) : 24.0f;
    }

    if (data.type == ChartType::Pie || data.type == ChartType::Donut) {
        const Rect area = Rect::from_xywh(14.0f, top_y, std::max(40.0f, r.width() - 28.0f),
                                          std::max(40.0f, r.height() - top_y - 14.0f));
        paint_pie_or_donut(ctx, r, area, data, state, theme, host);
    } else {
        const float left_pad = data.show_grid ? 48.0f : (small_tile ? 8.0f : 14.0f);
        const float right_pad = small_tile ? 8.0f : 18.0f;
        if (data.show_legend && !data.series.empty()) {
            float legend_w = 0.0f;
            for (size_t i = 0; i < data.series.size(); ++i) {
                const std::string label = data.series[i].name().empty() ? ("Series " + std::to_string(i + 1)) : data.series[i].name();
                if (i > 0) legend_w += 16.0f;
                legend_w += 12.0f + TextMeasure::measure_width(label, 11.5f);
            }
            const float right_edge = r.width() - right_pad;
            const bool fits_on_title_row = data.title.empty() || ((right_edge - legend_w) >= (title_end_x + 16.0f));
            const float leg_x = std::max(title_x, right_edge - legend_w);
            const float leg_y = fits_on_title_row ? (title_y + (small_tile ? -1.0f : 1.0f)) : top_y;
            const Rect leg = Rect::from_xywh(leg_x, leg_y, std::max(40.0f, right_edge - leg_x + 2.0f), 18.0f);
            paint_legend(ctx, leg, data, theme);
            if (!fits_on_title_row || data.title.empty()) {
                top_y += 22.0f;
            }
        }
        const float bottom_pad = data.x_labels.empty() ? (small_tile ? 8.0f : 16.0f) : 28.0f;
        const Rect plot = Rect::from_xywh(
            left_pad, top_y,
            std::max(40.0f, r.width() - left_pad - right_pad),
            std::max(40.0f, r.height() - top_y - bottom_pad));

        if (data.type == ChartType::Bar) {
            paint_bar(ctx, r, plot, data, state, theme, host);
        } else {
            paint_line_or_waveform(ctx, r, plot, data, state, theme, host);
        }
    }

    ctx.pop_clip();
}

void FluentChartStyle::paint_legend(PaintContext& ctx, const Rect& area, const ChartData& data, const Theme& theme) {
    float x = area.min_x;
    for (size_t i = 0; i < data.series.size(); ++i) {
        const auto& s = data.series[i];
        const Color col = ChartStyle::resolve_color(s.color(), i, theme.is_dark);
        const std::string label = s.name().empty() ? ("Series " + std::to_string(i + 1)) : s.name();
        const float tw = TextMeasure::measure_width(label, 11.5f);
        if (x + 14.0f + tw > area.max_x && i > 0) break;
        ctx.draw_rect(Rect::from_xywh(x, area.min_y + 4.0f, 8.0f, 8.0f), col, 4.0f, 0.0f);
        if (s.dashed()) {
            ctx.draw_rect(Rect::from_xywh(x + 1.0f, area.min_y + 7.2f, 2.5f, 1.6f), Color{0.0f, 0.0f, 0.0f, 0.55f}, 0.5f, 0.0f);
        }
        ctx.draw_text(label, PointF{x + 12.0f, area.min_y + 1.0f}, 11.5f, theme.colors.text_secondary);
        x += 12.0f + tw + 16.0f;
    }
}

void FluentChartStyle::paint_tooltip_box(PaintContext& ctx, PointF anchor, const Rect& bounds_rect,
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

void FluentChartStyle::paint_line_or_waveform(PaintContext& ctx, const Rect& bounds_rect, const Rect& plot,
                                              const ChartData& data, const ChartInteractiveState& state,
                                              const Theme& theme, StyleHost& host) {
    const bool morphing = !m_series_morph.is_settled();
    std::vector<ChartSeries> morph_storage;
    const std::vector<ChartSeries>* active_ptr = &data.series;
    if (morphing) {
        morph_storage = current_interpolated_series(data);
        active_ptr = &morph_storage;
    }
    const auto& active_series = *active_ptr;

    size_t max_count = 0;
    float min_v = 1e30f;
    float max_v = -1e30f;
    bool has_finite = false;
    const bool manual_y = (std::isfinite(data.y_min) && std::isfinite(data.y_max) && data.y_max > data.y_min);
    for (const auto& s : active_series) {
        max_count = std::max(max_count, s.values().size());
        if (!manual_y) {
            for (float v : s.values()) {
                if (!std::isfinite(v)) continue;
                has_finite = true;
                min_v = std::min(min_v, v);
                max_v = std::max(max_v, v);
            }
        }
    }
    if (max_count < 2) return;
    if (!has_finite) { min_v = 0.0f; max_v = 1.0f; }

    float y_lo = data.y_min;
    float y_hi = data.y_max;
    if (!manual_y) {
        if (data.type == ChartType::Waveform && min_v < 0.0f && max_v > 0.0f) {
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

    // L0: 静态背景、网格与坐标轴 (实时流式波形使用不透明协调实底，确保常规帧与直通帧 100% 像素级一致)
    const bool use_opaque_plot_bg = (data.type == ChartType::Waveform && (data.live || state.stream_scroll_active) && !data.compact);
    if (use_opaque_plot_bg) {
        const Color plot_bg = theme.is_dark
            ? Color{0.105f, 0.115f, 0.145f, 1.0f}
            : Color{0.975f, 0.980f, 0.990f, 1.0f};
        ctx.draw_rect(plot, plot_bg, 0.0f, 0.0f);
    }
    if (data.show_grid && !data.compact) {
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

    const float view_x_min = std::clamp(state.view_x_min, 0.0f, 0.998f);
    const float view_x_max = std::clamp(state.view_x_max, view_x_min + 0.002f, 1.0f);

    if (!data.x_labels.empty() && !data.compact) {
        const size_t n = data.x_labels.size();
        const size_t i0 = static_cast<size_t>(std::floor(view_x_min * static_cast<float>(n - 1)));
        const size_t i1 = std::min(n - 1, static_cast<size_t>(std::ceil(view_x_max * static_cast<float>(n - 1))));
        const size_t span_n = std::max<size_t>(1, i1 - i0 + 1);
        const size_t step = std::max<size_t>(1, span_n / 6);
        const float v_span = view_x_max - view_x_min;
        for (size_t i = i0; i <= i1; i += step) {
            const float u_data = (n > 1) ? (static_cast<float>(i) / static_cast<float>(n - 1)) : 0.5f;
            const float u = (u_data - view_x_min) / v_span;
            const float x = plot.min_x + u * plot.width();
            const float lw = TextMeasure::measure_width(data.x_labels[i], 10.5f);
            const float lx = std::clamp(x - lw * 0.5f, plot.min_x, std::max(plot.min_x, plot.max_x - lw));
            ctx.draw_text(data.x_labels[i], PointF{lx, plot.max_y + 7.0f}, 10.5f, theme.colors.text_muted);
        }
    }

    // L1: 统一微秒级 1D 像素列 + 实时增量滚动数据画布 (仅向 KerneTile 提交 1 个 1:1 图像图元!)
    {
        const float rs = std::clamp(ctx.render_scale(), 1.0f, 2.5f);
        const uint32_t pw = static_cast<uint32_t>(std::clamp(std::lround(plot.width() * rs), 1L, 3840L));
        const uint32_t ph = static_cast<uint32_t>(std::clamp(std::lround(plot.height() * rs), 1L, 2160L));
        const uint32_t need_cap_w = std::min<uint32_t>(3840u, std::max<uint32_t>(128u, (pw + 127u) & ~127u));
        const uint32_t need_cap_h = std::min<uint32_t>(2160u, std::max<uint32_t>(64u, (ph + 63u) & ~63u));

        bool full_rebuild = false;
        if (need_cap_w > m_plot_buf_cap_w || need_cap_h > m_plot_buf_cap_h) {
            m_plot_buf_cap_w = std::max(m_plot_buf_cap_w, need_cap_w);
            m_plot_buf_cap_h = std::max(m_plot_buf_cap_h, need_cap_h);
            m_plot_rgba.assign(static_cast<size_t>(m_plot_buf_cap_w) * m_plot_buf_cap_h * 4u, 0);
            full_rebuild = true;
        }
        if (pw != m_plot_buf_w || ph != m_plot_buf_h ||
            std::abs(rs - m_plot_buf_scale) > 0.01f || m_plot_buf_dark != theme.is_dark) {
            m_plot_buf_w = pw;
            m_plot_buf_h = ph;
            m_plot_buf_scale = rs;
            m_plot_buf_dark = theme.is_dark;
            full_rebuild = true;
        }

        const bool streaming_scroll = (state.stream_scroll_active && max_count >= 3 && view_x_min <= 0.001f && view_x_max >= 0.999f);
        const float local_base_px = std::clamp(((y_lo < 0.0f && y_hi > 0.0f) ? map_y(0.0f) : plot.max_y) - plot.min_y, 0.0f, plot.height()) * rs;

        if (full_rebuild || m_plot_dirty || morphing || streaming_scroll) {
            const uint32_t clear_w = std::min(m_plot_buf_cap_w, pw + 1u);
            const uint32_t clear_h = std::min(m_plot_buf_cap_h, ph + 1u);
            for (uint32_t y = 0; y < clear_h; ++y) {
                std::memset(m_plot_rgba.data() + static_cast<size_t>(y) * m_plot_buf_cap_w * 4u,
                            0, static_cast<size_t>(clear_w) * 4u);
            }
            for (size_t si = 0; si < active_series.size(); ++si) {
                const auto& s = active_series[si];
                const Color col = ChartStyle::resolve_color(s.color(), si, theme.is_dark);
                rasterize_series_hybrid(
                    m_plot_rgba.data(), m_plot_buf_cap_w, 0, 0, false,
                    pw, ph, 0u, 0u, pw, ph,
                    s, data.type, data.compact, theme.is_dark,
                    streaming_scroll, state.stream_scroll_phase, view_x_min, view_x_max,
                    y_lo, y_span, local_base_px, rs, col,
                    m_stroke_cov, m_mono_slopes, m_poly_pts);
            }
            m_plot_dirty = false;
            m_plot_rev++;
            m_stream_snap_valid = streaming_scroll;
            m_stream_prev_y_lo = y_lo;
            m_stream_prev_y_hi = y_hi;
            m_stream_prev_series_cnt = active_series.size();
            m_stream_prev_vmin = view_x_min;
            m_stream_prev_vmax = view_x_max;
        }

        const Rect uv_sub{
            0.0f,
            0.0f,
            static_cast<float>(pw) / static_cast<float>(std::max(1u, m_plot_buf_cap_w)),
            static_cast<float>(ph) / static_cast<float>(std::max(1u, m_plot_buf_cap_h))
        };
        ctx.draw_direct_image(m_plot_cache_key, plot, m_plot_buf_cap_w, m_plot_buf_cap_h, m_plot_rgba.data(), 0.0f,
                              Color::white(), uv_sub, m_plot_rev);
        m_last_plot_local = plot;
        m_last_plot_direct_eligible = (use_opaque_plot_bg && streaming_scroll && !morphing && !state.is_hovered && !data.show_points);
    }

    if (data.show_points) {
        for (size_t si = 0; si < active_series.size(); ++si) {
            const auto& s = active_series[si];
            if (s.values().size() < 2 || s.values().size() > 32) continue;
            const Color col = ChartStyle::resolve_color(s.color(), si, theme.is_dark);
            const size_t n = s.values().size();
            const bool streaming_scroll = (state.stream_scroll_active && n >= 3);
            const float denom = static_cast<float>(streaming_scroll ? ((n >= 4) ? (n - 3) : (n - 2)) : (n - 1));
            const float dx = plot.width() / std::max(1.0f, denom);
            for (size_t i = 0; i < n; ++i) {
                const float x = plot.min_x + (streaming_scroll
                    ? ((static_cast<float>(i) - state.stream_scroll_phase) * dx)
                    : (static_cast<float>(i) * dx));
                if (x < plot.min_x - 2.0f || x > plot.max_x + 2.0f) continue;
                const float y = map_y(s.values()[i]);
                ctx.draw_rect(Rect::from_xywh(x - 3.0f, y - 3.0f, 6.0f, 6.0f), col, 3.0f, 0.0f);
            }
        }
    }

    if (data.show_tooltip && state.is_hovered && plot.contains(state.hover_pos)) {
        const float target_x = std::clamp(state.hover_pos.x, plot.min_x, plot.max_x);
        if (!m_crosshair_init) {
            m_crosshair_x.reset(target_x);
            m_crosshair_init = true;
        } else {
            m_crosshair_x.rebind(m_crosshair_x.value(), m_crosshair_x.velocity(), target_x);
            if (!m_crosshair_x.is_settled()) host.request_paint();
        }
        const float cx = std::clamp(m_crosshair_x.value(), plot.min_x, plot.max_x);
        const float norm_x = (cx - plot.min_x) / std::max(1.0f, plot.width());
        const bool streaming_max = (state.stream_scroll_active && max_count >= 3);
        const float max_span_idx = static_cast<float>(streaming_max ? ((max_count >= 4) ? (max_count - 3) : (max_count - 2)) : (max_count - 1));
        const float fidx_max = streaming_max
            ? (norm_x * max_span_idx + state.stream_scroll_phase)
            : (norm_x * max_span_idx);
        const size_t idx = std::min(max_count - 1, static_cast<size_t>(std::max<long>(0L, std::lround(fidx_max))));

        ctx.draw_line(PointF{cx, plot.min_y}, PointF{cx, plot.max_y}, ChartStyle::axis_color(theme.is_dark), 1.0f);

        std::vector<std::string> tip;
        if (idx < data.x_labels.size()) {
            tip.push_back(data.x_labels[idx]);
        } else {
            tip.push_back("Sample #" + std::to_string(idx));
        }
        for (size_t si = 0; si < active_series.size(); ++si) {
            const auto& s = active_series[si];
            if (s.values().size() < 2) continue;
            const size_t sn = s.values().size();
            const bool streaming_s = (state.stream_scroll_active && sn >= 3);
            const float s_span_idx = static_cast<float>(streaming_s ? ((sn >= 4) ? (sn - 3) : (sn - 2)) : (sn - 1));
            const float fidx = std::clamp(
                streaming_s ? (norm_x * s_span_idx + state.stream_scroll_phase)
                            : (norm_x * s_span_idx),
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
        paint_tooltip_box(ctx, PointF{cx, state.hover_pos.y}, bounds_rect, tip, theme);
    }
}

void FluentChartStyle::paint_bar(PaintContext& ctx, const Rect& bounds_rect, const Rect& plot,
                                 const ChartData& data, const ChartInteractiveState& state,
                                 const Theme& theme, StyleHost& host) {
    const auto active_series = current_interpolated_series(data);
    size_t cat_count = data.x_labels.size();
    float max_v = 0.0f;
    for (const auto& s : active_series) {
        cat_count = std::max(cat_count, s.values().size());
        for (float v : s.values()) max_v = std::max(max_v, v);
    }
    if (cat_count == 0 || active_series.empty()) return;

    const float y_hi = (data.y_max > data.y_min) ? data.y_max : std::max(1.0f, max_v * 1.15f);
    const float y_lo = (data.y_max > data.y_min) ? data.y_min : 0.0f;
    const float y_span = std::max(1e-4f, y_hi - y_lo);

    if (data.show_grid) {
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
    if (state.is_hovered && plot.contains(state.hover_pos)) {
        hovered_cat = std::clamp(static_cast<int>((state.hover_pos.x - plot.min_x) / group_w), 0, static_cast<int>(cat_count) - 1);
        const float target_bx = plot.min_x + static_cast<float>(hovered_cat) * group_w;
        if (!m_bar_band_init) {
            m_bar_band_x.reset(target_bx);
            m_bar_band_init = true;
        } else {
            m_bar_band_x.rebind(m_bar_band_x.value(), m_bar_band_x.velocity(), target_bx);
            if (!m_bar_band_x.is_settled()) host.request_paint();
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
        if (ci < data.x_labels.size()) {
            const float lw = TextMeasure::measure_width(data.x_labels[ci], 10.5f);
            const float lx = plot.min_x + (static_cast<float>(ci) + 0.5f) * group_w - lw * 0.5f;
            ctx.draw_text(data.x_labels[ci], PointF{lx, plot.max_y + 7.0f}, 10.5f, theme.colors.text_muted);
        }
    }

    if (data.show_tooltip && hovered_cat >= 0) {
        std::vector<std::string> tip;
        if (static_cast<size_t>(hovered_cat) < data.x_labels.size()) {
            tip.push_back(data.x_labels[static_cast<size_t>(hovered_cat)]);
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
        paint_tooltip_box(ctx, state.hover_pos, bounds_rect, tip, theme);
    }
}

void FluentChartStyle::paint_pie_or_donut(PaintContext& ctx, const Rect& bounds_rect, const Rect& area,
                                          const ChartData& data, const ChartInteractiveState& state,
                                          const Theme& theme, StyleHost& host) {
    const auto active_slices = current_interpolated_slices(data);
    float total = 0.0f;
    for (const auto& sl : active_slices) {
        if (sl.value() > 0.0f) total += sl.value();
    }
    if (total <= 1e-5f) return;

    if (m_slice_pops.size() != active_slices.size()) {
        m_slice_pops.assign(active_slices.size(), SpringSolver(0.0f, SpringConfig(220.0f, 30.0f)));
    }

    const bool has_legend = data.show_legend && area.width() > 260.0f;
    const float legend_w = has_legend ? std::min(190.0f, area.width() * 0.42f) : 0.0f;
    const float pie_w = std::max(60.0f, area.width() - legend_w - (has_legend ? 12.0f : 0.0f));
    const float radius = std::max(24.0f, std::min(pie_w, area.height()) * 0.44f);
    const float cur_donut_ratio = m_donut_ratio_init
        ? std::clamp(m_donut_ratio_spring.value(), 0.0f, 0.85f)
        : ((data.type == ChartType::Donut) ? std::clamp(data.donut_ratio, 0.25f, 0.80f) : 0.0f);
    const float inner_r = radius * cur_donut_ratio;
    const PointF center{area.min_x + pie_w * 0.5f, area.min_y + area.height() * 0.5f};

    int hovered_idx = -1;
    if (state.is_hovered) {
        const float dx = state.hover_pos.x - center.x;
        const float dy = state.hover_pos.y - center.y;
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
        if (!m_slice_pops[i].is_settled()) host.request_paint();
    }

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
    ctx.draw_direct_image(m_pie_cache_key, pie_dst, m_pie_cap_px, m_pie_cap_px, m_pie_rgba.data(),
                          0.0f, Color::white(), Rect{0.0f, 0.0f, uv_end, uv_end}, m_pie_rev);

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

    if (data.show_tooltip && hovered_idx >= 0 && static_cast<size_t>(hovered_idx) < active_slices.size()) {
        const auto& sl = active_slices[static_cast<size_t>(hovered_idx)];
        char pbuf[48];
        std::snprintf(pbuf, sizeof(pbuf), "%s (%.1f%%)", format_number(sl.value()).c_str(), (sl.value() / total) * 100.0f);
        paint_tooltip_box(ctx, state.hover_pos, bounds_rect, {sl.label(), pbuf}, theme);
    }
}

bool FluentChartStyle::direct_repaint_plot_bgra8(
    uint8_t* dst_bgra, uint32_t fb_w, uint32_t fb_h,
    float render_scale,
    const Rect& screen_plot_px,
    const Rect& clip_px,
    const ChartData& data,
    const ChartInteractiveState& state,
    const Theme& theme,
    uint32_t& out_dirty_x, uint32_t& out_dirty_y,
    uint32_t& out_dirty_w, uint32_t& out_dirty_h)
{
    out_dirty_x = out_dirty_y = out_dirty_w = out_dirty_h = 0u;
    if (!dst_bgra || fb_w == 0 || fb_h == 0 || state.is_hovered || data.compact ||
        data.type != ChartType::Waveform || (!data.live && !state.stream_scroll_active) || !m_series_morph.is_settled()) {
        return false;
    }
    const auto& active_series = data.series;
    size_t max_count = 0;
    for (const auto& s : active_series) max_count = std::max(max_count, s.values().size());
    if (max_count < 3 || !state.stream_scroll_active) return false;

    const float view_x_min = std::clamp(state.view_x_min, 0.0f, 0.998f);
    const float view_x_max = std::clamp(state.view_x_max, view_x_min + 0.002f, 1.0f);
    if (view_x_min > 0.001f || view_x_max < 0.999f) return false;

    const bool manual_y = (std::isfinite(data.y_min) && std::isfinite(data.y_max) && data.y_max > data.y_min);
    if (!manual_y) return false;

    const float y_lo = data.y_min;
    const float y_hi = data.y_max;
    const float y_span = std::max(1e-4f, y_hi - y_lo);
    const float rs = std::clamp(render_scale, 1.0f, 2.5f);
    const int32_t sx0 = static_cast<int32_t>(std::lround(screen_plot_px.min_x));
    const int32_t sy0 = static_cast<int32_t>(std::lround(screen_plot_px.min_y));
    const int32_t sw_scr = static_cast<int32_t>(std::lround(screen_plot_px.max_x - screen_plot_px.min_x));
    const int32_t sh_scr = static_cast<int32_t>(std::lround(screen_plot_px.max_y - screen_plot_px.min_y));
    const uint32_t pw = m_plot_buf_w;
    const uint32_t ph = m_plot_buf_h;
    if (pw == 0u || ph == 0u ||
        std::abs(sw_scr - static_cast<int32_t>(pw)) > 2 ||
        std::abs(sh_scr - static_cast<int32_t>(ph)) > 2 ||
        m_plot_rgba.empty() || !m_stream_snap_valid ||
        std::abs(rs - m_plot_buf_scale) > 0.01f || m_plot_buf_dark != theme.is_dark ||
        std::abs(y_lo - m_stream_prev_y_lo) > 1e-4f || std::abs(y_hi - m_stream_prev_y_hi) > 1e-4f ||
        active_series.size() != m_stream_prev_series_cnt) {
        return false;
    }

    const float local_base_px = (y_lo < 0.0f && y_hi > 0.0f)
        ? std::clamp(static_cast<float>(ph) - ((0.0f - y_lo) / y_span) * static_cast<float>(ph), 0.0f, static_cast<float>(ph))
        : static_cast<float>(ph);

    const bool has_zero = (y_lo < 0.0f && y_hi > 0.0f);
    if (m_direct_bg_w != pw || m_direct_bg_h != ph || m_direct_bg_dark != theme.is_dark ||
        m_direct_bg_grid != data.show_grid || m_direct_bg_zero_line != has_zero ||
        std::abs(m_direct_bg_zero_y - local_base_px) > 0.5f) {
        m_direct_bg_bgra.resize(static_cast<size_t>(pw) * ph);
        const Color bg_c = theme.is_dark
            ? Color{0.105f, 0.115f, 0.145f, 1.0f}
            : Color{0.975f, 0.980f, 0.990f, 1.0f};
        const uint32_t bg_r = static_cast<uint32_t>(std::lround(bg_c.r * 255.0f));
        const uint32_t bg_g = static_cast<uint32_t>(std::lround(bg_c.g * 255.0f));
        const uint32_t bg_b = static_cast<uint32_t>(std::lround(bg_c.b * 255.0f));
        const uint32_t bg_px = bg_b | (bg_g << 8) | (bg_r << 16) | (255u << 24);
        std::fill(m_direct_bg_bgra.begin(), m_direct_bg_bgra.end(), bg_px);

        auto draw_hline_bg = [&](float y_f, Color lc) {
            const int32_t y_i = static_cast<int32_t>(std::lround(y_f));
            const int32_t thick = std::max<int32_t>(1, static_cast<int32_t>(std::lround(rs)));
            const uint32_t lr = static_cast<uint32_t>(std::lround(lc.r * 255.0f));
            const uint32_t lg = static_cast<uint32_t>(std::lround(lc.g * 255.0f));
            const uint32_t lb = static_cast<uint32_t>(std::lround(lc.b * 255.0f));
            const uint32_t la = static_cast<uint32_t>(std::lround(lc.a * 255.0f));
            const uint32_t inv_a = 255u - la;
            const uint32_t or_ = (lr * la + bg_r * inv_a + 127u) / 255u;
            const uint32_t og = (lg * la + bg_g * inv_a + 127u) / 255u;
            const uint32_t ob = (lb * la + bg_b * inv_a + 127u) / 255u;
            const uint32_t line_px = ob | (og << 8) | (or_ << 16) | (255u << 24);
            for (int32_t dy = 0; dy < thick; ++dy) {
                const int32_t py = y_i + dy;
                if (py >= 0 && py < static_cast<int32_t>(ph)) {
                    std::fill_n(m_direct_bg_bgra.data() + static_cast<size_t>(py) * pw, pw, line_px);
                }
            }
        };
        if (data.show_grid) {
            const Color gcol = ChartStyle::grid_color(theme.is_dark);
            for (int i = 0; i <= 4; ++i) {
                const float t = static_cast<float>(i) / 4.0f;
                draw_hline_bg(static_cast<float>(ph - 1u) - t * static_cast<float>(ph - 1u), gcol);
            }
            if (has_zero) {
                draw_hline_bg(local_base_px, ChartStyle::axis_color(theme.is_dark));
            }
        }
        m_direct_bg_w = pw;
        m_direct_bg_h = ph;
        m_direct_bg_dark = theme.is_dark;
        m_direct_bg_grid = data.show_grid;
        m_direct_bg_zero_line = has_zero;
        m_direct_bg_zero_y = local_base_px;
    }

    const int32_t cx0 = std::max<int32_t>({0, sx0, static_cast<int32_t>(clip_px.min_x)});
    const int32_t cy0 = std::max<int32_t>({0, sy0, static_cast<int32_t>(clip_px.min_y)});
    const int32_t cx1 = std::min<int32_t>({static_cast<int32_t>(fb_w), sx0 + static_cast<int32_t>(pw), static_cast<int32_t>(clip_px.max_x)});
    const int32_t cy1 = std::min<int32_t>({static_cast<int32_t>(fb_h), sy0 + static_cast<int32_t>(ph), static_cast<int32_t>(clip_px.max_y)});
    if (cx0 >= cx1 || cy0 >= cy1) return true;

    const uint32_t lx0 = static_cast<uint32_t>(cx0 - sx0);
    const uint32_t ly0 = static_cast<uint32_t>(cy0 - sy0);
    const uint32_t lx1 = static_cast<uint32_t>(cx1 - sx0);
    const uint32_t ly1 = static_cast<uint32_t>(cy1 - sy0);
    const size_t copy_bytes = static_cast<size_t>(lx1 - lx0) * 4u;

    // 1. 预烘焙底图+网格一次性 memcpy 到目标 BGRA8 DIB (仅 ~0.02 ms)
    for (int32_t py = cy0; py < cy1; ++py) {
        const uint32_t ly = static_cast<uint32_t>(py - sy0);
        const uint32_t* bg_row = m_direct_bg_bgra.data() + static_cast<size_t>(ly) * pw + lx0;
        uint32_t* dst_row = reinterpret_cast<uint32_t*>(dst_bgra) + static_cast<size_t>(py) * fb_w + cx0;
        std::memcpy(dst_row, bg_row, copy_bytes);
    }

    // 2. 全亚像素连续直接光栅化到 BGRA8 DIB (零整数 memmove 量子化抖动、零中间缓冲拷贝)
    for (size_t si = 0; si < active_series.size(); ++si) {
        const auto& s = active_series[si];
        const Color col = ChartStyle::resolve_color(s.color(), si, theme.is_dark);
        rasterize_series_hybrid(
            dst_bgra, fb_w, sx0, sy0, true,
            pw, ph, lx0, ly0, lx1, ly1,
            s, data.type, data.compact, theme.is_dark,
            true, state.stream_scroll_phase, 0.0f, 1.0f,
            y_lo, y_span, local_base_px, rs, col,
            m_stroke_cov, m_mono_slopes, m_poly_pts);
    }
    m_plot_dirty = true; // 若后续退回普通全帧，确保 m_plot_rgba 同步最新亚像素相位

    out_dirty_x = static_cast<uint32_t>(cx0);
    out_dirty_y = static_cast<uint32_t>(cy0);
    out_dirty_w = static_cast<uint32_t>(cx1 - cx0);
    out_dirty_h = static_cast<uint32_t>(cy1 - cy0);
    return true;
}


} // namespace ktui
