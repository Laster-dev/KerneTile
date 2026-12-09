#include <ktui/widgets/progress_ring/progress_ring_style.hpp>

#include <atomic>
#include <cmath>
#include <cstring>

namespace ktui {

ResolvedProgressRingStyle ProgressRingStyleResolver::resolve(const ProgressRingData& data,
                                            const ProgressRingInteractiveState& state,
                                            const Theme& theme) {
    ResolvedProgressRingStyle style;
    style.size = data.size > 0.0f ? data.size : 32.0f;
    if (data.stroke_width > 0.0f) {
        style.stroke_width = data.stroke_width;
    } else {
        // WinUI 3 官方标准比例: 32px 对应 3.5px，16px 对应 2.0px，64px 对应 6.0px
        style.stroke_width = std::clamp(style.size * 0.105f, 2.0f, 8.0f);
    }
    style.show_track = data.show_track;

    if (theme.is_dark) {
        style.track_color = Color{1.0f, 1.0f, 1.0f, 0.08f};
        style.indicator_color = Color{0.0f, 0.525f, 0.941f, 1.0f}; // WinUI 3 Dark Accent (#0086F0)
    } else {
        style.track_color = Color{0.0f, 0.0f, 0.0f, 0.08f};
        style.indicator_color = Color{0.0f, 0.47f, 0.84f, 1.0f};   // WinUI 3 Light Accent (#0078D4)
    }

    if (state.is_disabled) {
        style.track_color.a *= 0.40f;
        style.indicator_color = theme.is_dark
            ? Color{1.0f, 1.0f, 1.0f, 0.25f}
            : Color{0.0f, 0.0f, 0.0f, 0.22f};
    }

    return style;
}

FluentProgressRingStyle::FluentProgressRingStyle() noexcept {
    static std::atomic<uint64_t> s_next_ring_id{1};
    const uint64_t id = s_next_ring_id.fetch_add(1, std::memory_order_relaxed);
    m_ring_cache_key = 0xB7069107ULL ^ (id * 0x9E3779B97F4A7C15ULL);
}

Vec2 FluentProgressRingStyle::measure(const ProgressRingData& data,
                                      const ProgressRingInteractiveState& /*state*/,
                                      const BoxConstraints& constraints,
                                      const Theme& /*theme*/) const {
    float d = constraints.constrain_width(data.size > 0.0f ? data.size : 32.0f);
    d = constraints.constrain_height(d);
    return Vec2{d, d};
}

void FluentProgressRingStyle::on_value_changed(float new_value, bool animate, StyleHost& host) {
    float clamped = std::clamp(new_value, 0.0f, 1.0f);
    if (!animate || !MotionSettings::animations_enabled()) {
        m_displayed_val = clamped;
    } else {
        m_last_anim_time = std::chrono::steady_clock::now();
    }
    host.request_paint();
}

void FluentProgressRingStyle::on_indeterminate_changed(bool /*indeterminate*/, StyleHost& host) {
    m_last_anim_time = std::chrono::steady_clock::now();
    host.request_paint();
}

void FluentProgressRingStyle::on_disabled_changed(bool disabled, StyleHost& host) {
    if (disabled) {
        m_last_anim_time = {};
    } else {
        m_last_anim_time = std::chrono::steady_clock::now();
    }
    host.request_paint();
}

void FluentProgressRingStyle::update_animations(const ProgressRingData& data,
                                                const ProgressRingInteractiveState& state,
                                                StyleHost& host) {
    if (state.is_disabled || !MotionSettings::animations_enabled()) {
        m_last_anim_time = {};
        if (!data.indeterminate) {
            m_displayed_val = data.value;
        }
        return;
    }
    auto now = std::chrono::steady_clock::now();
    if (m_last_anim_time.time_since_epoch().count() == 0) {
        m_last_anim_time = now;
        if (data.indeterminate || std::abs(m_displayed_val - data.value) > 0.001f) {
            host.request_paint();
        }
        return;
    }
    float dt = std::chrono::duration<float>(now - m_last_anim_time).count();
    m_last_anim_time = now;
    dt = std::clamp(dt, 0.0f, 0.05f);

    bool animating = false;

    if (data.indeterminate) {
        m_time += dt;
        if (m_time >= 3000.0f) m_time = std::fmod(m_time, 6.0f); // 保持精度
        animating = true;
    } else {
        float diff = data.value - m_displayed_val;
        if (std::abs(diff) > 0.001f) {
            m_displayed_val += diff * std::min(1.0f, dt * 26.0f);
            if (std::abs(data.value - m_displayed_val) <= 0.001f) {
                m_displayed_val = data.value;
            }
            animating = true;
        } else {
            m_displayed_val = data.value;
        }
    }

    if (animating) {
        host.request_paint();
    }
}

void FluentProgressRingStyle::paint(PaintContext& ctx,
                                    Vec2 size,
                                    const ProgressRingData& data,
                                    const ProgressRingInteractiveState& state,
                                    const Theme& theme,
                                    StyleHost& host) {
    if (ctx.is_invisible()) {
        return;
    }
    update_animations(data, state, host);

    ResolvedProgressRingStyle style = ProgressRingStyleResolver::resolve(data, state, theme);

    const float cx = size.x * 0.5f;
    const float cy = size.y * 0.5f;
    const float stroke_w = std::max(0.5f, style.stroke_width);
    const float r = std::max(1.0f, (std::min(size.x, size.y) - stroke_w) * 0.5f);
    constexpr float kPi = 3.14159265358979323846f;

    float start_ang = -kPi * 0.5f;
    float span = 0.0f;
    bool has_arc = false;

    if (data.indeterminate) {
        // =========================================================================
        // Windows 11 WinUI 3 官方标准 Indeterminate 动效:
        // 匀速公转 (2.0s 周期) + 累计推进伸缩弧 (1.5s 周期，每轮无缝累计推进 270° = 0.75 圈)
        // 跨周期头尾角度严格连续 (cycle * 0.75 + 0.75 == (cycle + 1) * 0.75 + 0.0)，彻底消除回跳
        // =========================================================================
        constexpr float kDashPeriod = 1.5f;
        constexpr float kCycleAdvance = 0.75f;

        const float cycle_idx = std::floor(m_time / kDashPeriod);
        const float t_dash = (m_time - cycle_idx * kDashPeriod) / kDashPeriod;
        const float rot_ang = (m_time / 2.0f) * (2.0f * kPi);

        auto ease = [](float t) noexcept -> float {
            t = std::clamp(t, 0.0f, 1.0f);
            return (t < 0.5f) ? (4.0f * t * t * t)
                              : (1.0f - std::pow(-2.0f * t + 2.0f, 3.0f) * 0.5f);
        };

        float head_frac = 0.0f;
        float tail_frac = 0.0f;
        if (t_dash < 0.5f) {
            const float p = ease(t_dash * 2.0f);
            tail_frac = p * 0.12f;
            head_frac = p * kCycleAdvance;
        } else {
            const float p = ease((t_dash - 0.5f) * 2.0f);
            tail_frac = 0.12f + p * (kCycleAdvance - 0.12f);
            head_frac = kCycleAdvance;
        }

        const float base_cycle_ang = cycle_idx * kCycleAdvance * (2.0f * kPi);
        start_ang = rot_ang + base_cycle_ang + tail_frac * (2.0f * kPi) - kPi * 0.5f;
        const float end_ang = rot_ang + base_cycle_ang + head_frac * (2.0f * kPi) - kPi * 0.5f;
        span = std::clamp(end_ang - start_ang, 0.08f, 2.0f * kPi);
        has_arc = (style.indicator_color.a > 0.001f);
    } else if (m_displayed_val > 0.001f && style.indicator_color.a > 0.001f) {
        start_ang = -kPi * 0.5f;
        span = 2.0f * kPi * std::clamp(m_displayed_val, 0.0f, 1.0f);
        has_arc = true;
    }

    const bool has_track = style.show_track && (style.track_color.a > 0.001f);
    if (!has_track && !has_arc) {
        return;
    }

    // 解析圆形有向距离场 (Exact Euclidean Circular SDF + Round Cap):
    // 同心合成可选底轨圆环与前景进度弧，彻底消除多段 draw_line 折线棱角、胶囊叠印锯齿与径向错位
    const float rs = std::clamp(ctx.render_scale(), 0.5f, 4.0f);
    const float outer_r = r + stroke_w * 0.5f;
    const uint32_t box_px = static_cast<uint32_t>(std::clamp(std::lround(outer_r * 2.0f * rs) + 4L, 8L, 1024L));
    const uint32_t need_cap = (box_px + 15u) & ~15u;

    auto near_eq = [](float a, float b) noexcept { return std::abs(a - b) <= 1e-4f; };
    auto color_eq = [&](const Color& a, const Color& b) noexcept {
        return near_eq(a.r, b.r) && near_eq(a.g, b.g) && near_eq(a.b, b.b) && near_eq(a.a, b.a);
    };

    const bool dirty = !m_ring_valid ||
                       m_ring_cap_px < need_cap ||
                       m_cached_key.box_px != box_px ||
                       !near_eq(m_cached_key.scale, rs) ||
                       !near_eq(m_cached_key.radius, r) ||
                       !near_eq(m_cached_key.stroke_width, stroke_w) ||
                       m_cached_key.show_track != has_track ||
                       (has_track && !color_eq(m_cached_key.track_color, style.track_color)) ||
                       m_cached_key.has_arc != has_arc ||
                       (has_arc && (!color_eq(m_cached_key.indicator_color, style.indicator_color) ||
                                    !near_eq(m_cached_key.start_ang, start_ang) ||
                                    !near_eq(m_cached_key.span, span)));

    if (dirty) {
        if (need_cap > m_ring_cap_px) {
            m_ring_cap_px = need_cap;
            m_ring_rgba.assign(static_cast<size_t>(m_ring_cap_px) * m_ring_cap_px * 4u, 0);
        } else {
            for (uint32_t py = 0; py < box_px; ++py) {
                std::memset(m_ring_rgba.data() + static_cast<size_t>(py) * m_ring_cap_px * 4u,
                            0, static_cast<size_t>(box_px) * 4u);
            }
        }

        const float buf_c = static_cast<float>(box_px) * 0.5f;
        const float r_px = r * rs;
        const float half_w_px = std::max(0.5f, stroke_w * rs * 0.5f);
        const float min_r_bound = std::max(0.0f, r_px - half_w_px - 1.5f);
        const float max_r_bound = r_px + half_w_px + 1.5f;
        const float min_r_sq = min_r_bound * min_r_bound;
        const float max_r_sq = max_r_bound * max_r_bound;

        const bool full_arc = has_arc && (span >= 2.0f * kPi - 1e-4f);
        const float mid_ang = start_ang + span * 0.5f;
        const float half_span = span * 0.5f;
        const float cos_m = std::cos(mid_ang);
        const float sin_m = std::sin(mid_ang);
        const float ux = std::cos(half_span);
        const float uy = std::sin(half_span);
        const float cap_x = r_px * ux;
        const float cap_y = r_px * uy;

        const float trk_r = style.track_color.r;
        const float trk_g = style.track_color.g;
        const float trk_b = style.track_color.b;
        const float trk_a = std::clamp(style.track_color.a, 0.0f, 1.0f);

        const float ind_r = style.indicator_color.r;
        const float ind_g = style.indicator_color.g;
        const float ind_b = style.indicator_color.b;
        const float ind_a = std::clamp(style.indicator_color.a, 0.0f, 1.0f);

        for (uint32_t py = 0; py < box_px; ++py) {
            const float vy = (static_cast<float>(py) + 0.5f) - buf_c;
            const float vy2 = vy * vy;
            uint8_t* row = m_ring_rgba.data() + static_cast<size_t>(py) * m_ring_cap_px * 4u;
            for (uint32_t px = 0; px < box_px; ++px) {
                const float vx = (static_cast<float>(px) + 0.5f) - buf_c;
                const float len2 = vx * vx + vy2;
                if (len2 < min_r_sq || len2 > max_r_sq) {
                    continue;
                }

                const float len = std::sqrt(len2);
                const float d_ring = std::abs(len - r_px) - half_w_px;
                const float cov_track = has_track ? std::clamp(0.5f - d_ring, 0.0f, 1.0f) : 0.0f;

                float cov_arc = 0.0f;
                if (has_arc) {
                    float d_arc = d_ring;
                    if (!full_arc) {
                        const float lx = vx * cos_m + vy * sin_m;
                        const float ly = std::abs(-vx * sin_m + vy * cos_m);
                        const float d_mid = (lx * uy > ly * ux)
                            ? std::abs(len - r_px)
                            : std::hypot(lx - cap_x, ly - cap_y);
                        d_arc = d_mid - half_w_px;
                    }
                    cov_arc = std::clamp(0.5f - d_arc, 0.0f, 1.0f);
                }

                const float src_a = ind_a * cov_arc;
                const float dst_a = trk_a * cov_track;
                const float out_a = src_a + dst_a * (1.0f - src_a);
                if (out_a <= 1e-4f) {
                    continue;
                }

                const float inv_oa = 1.0f / out_a;
                const float w_dst = dst_a * (1.0f - src_a);
                uint8_t* dst = row + static_cast<size_t>(px) * 4u;
                dst[0] = static_cast<uint8_t>(std::clamp(std::lround(((ind_r * src_a + trk_r * w_dst) * inv_oa) * 255.0f), 0L, 255L));
                dst[1] = static_cast<uint8_t>(std::clamp(std::lround(((ind_g * src_a + trk_g * w_dst) * inv_oa) * 255.0f), 0L, 255L));
                dst[2] = static_cast<uint8_t>(std::clamp(std::lround(((ind_b * src_a + trk_b * w_dst) * inv_oa) * 255.0f), 0L, 255L));
                dst[3] = static_cast<uint8_t>(std::clamp(std::lround(out_a * 255.0f), 0L, 255L));
            }
        }

        if (++m_ring_rev == 0) {
            m_ring_rev = 1;
        }
        m_cached_key = CachedRingKey{
            box_px, rs, r, stroke_w,
            has_track, style.track_color,
            has_arc, style.indicator_color,
            start_ang, span
        };
        m_ring_valid = true;
    }

    const float inv_rs = 1.0f / rs;
    const float box_log = static_cast<float>(box_px) * inv_rs;
    const float half_log = box_log * 0.5f;
    const Rect dst_rect = Rect::from_xywh(cx - half_log, cy - half_log, box_log, box_log);
    const float uv_end = static_cast<float>(box_px) / static_cast<float>(std::max(1u, m_ring_cap_px));
    ctx.draw_image(m_ring_cache_key, dst_rect, m_ring_cap_px, m_ring_cap_px, m_ring_rgba.data(),
                   0.0f, Color::white(), Rect{0.0f, 0.0f, uv_end, uv_end}, m_ring_rev);
}

} // namespace ktui
