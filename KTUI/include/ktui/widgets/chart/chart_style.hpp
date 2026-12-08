#pragma once

#include "chart_data.hpp"
#include <ktui/animation/spring_curve.hpp>
#include <ktui/layout/box_constraints.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace ktui {

// 保留静态配色工具以兼容外部访问
struct ChartStyle {
    static Color palette_color(size_t index, bool is_dark) noexcept {
        static constexpr Color kDarkPalette[8] = {
            {0.28f, 0.72f, 1.00f, 1.0f}, // Fluent Blue
            {0.20f, 0.82f, 0.72f, 1.0f}, // Teal
            {0.66f, 0.52f, 1.00f, 1.0f}, // Purple
            {0.98f, 0.70f, 0.28f, 1.0f}, // Amber
            {0.96f, 0.44f, 0.58f, 1.0f}, // Rose
            {0.34f, 0.84f, 0.48f, 1.0f}, // Green
            {1.00f, 0.56f, 0.34f, 1.0f}, // Coral
            {0.58f, 0.74f, 0.96f, 1.0f}  // Steel
        };
        static constexpr Color kLightPalette[8] = {
            {0.00f, 0.47f, 0.84f, 1.0f},
            {0.02f, 0.56f, 0.50f, 1.0f},
            {0.46f, 0.30f, 0.82f, 1.0f},
            {0.82f, 0.48f, 0.04f, 1.0f},
            {0.82f, 0.18f, 0.38f, 1.0f},
            {0.10f, 0.58f, 0.26f, 1.0f},
            {0.84f, 0.36f, 0.10f, 1.0f},
            {0.24f, 0.46f, 0.72f, 1.0f}
        };
        return is_dark ? kDarkPalette[index % 8] : kLightPalette[index % 8];
    }

    static Color resolve_color(Color custom, size_t index, bool is_dark) noexcept {
        return (custom.a >= 0.0f) ? custom : palette_color(index, is_dark);
    }

    static Color grid_color(bool is_dark) noexcept {
        return is_dark ? Color{1.0f, 1.0f, 1.0f, 0.07f} : Color{0.0f, 0.0f, 0.0f, 0.07f};
    }

    static Color axis_color(bool is_dark) noexcept {
        return is_dark ? Color{1.0f, 1.0f, 1.0f, 0.16f} : Color{0.0f, 0.0f, 0.0f, 0.16f};
    }

    static Color card_bg(bool is_dark) noexcept {
        return is_dark ? Color{1.0f, 1.0f, 1.0f, 0.032f} : Color{1.0f, 1.0f, 1.0f, 0.72f};
    }

    static Color card_border(bool is_dark) noexcept {
        return is_dark ? Color{1.0f, 1.0f, 1.0f, 0.075f} : Color{0.0f, 0.0f, 0.0f, 0.065f};
    }
};

// Chart 交互只读快照
struct ChartInteractiveState {
    bool is_hovered{false};
    PointF hover_pos{0.0f, 0.0f};
    bool stream_scroll_active{false};
    float stream_scroll_phase{0.0f};
    uint64_t stream_seq{0};
    float view_x_min{0.0f};
    float view_x_max{1.0f};
};

// =========================================================================
// Chart 样式抽象接口 (Chart Pluggable Style Interface)
// =========================================================================
class IChartStyle {
public:
    virtual ~IChartStyle() = default;

    [[nodiscard]] virtual std::unique_ptr<IChartStyle> clone() const = 0;

    [[nodiscard]] virtual Vec2 measure(const ChartData& data,
                                       const BoxConstraints& constraints,
                                       const Theme& theme) const = 0;

    virtual void on_hover_exit(StyleHost& /*host*/) {}
    virtual void on_data_will_change(const ChartData& /*old_data*/, const ChartData& /*new_data*/, bool /*animate*/) {}
    virtual void on_series_will_change(const ChartData& /*old_data*/, bool /*animate*/) {}
    virtual void on_slices_will_change(const ChartData& /*old_data*/, size_t /*new_count*/, bool /*animate*/) {}
    virtual void on_type_or_ratio_changed(ChartType /*type*/, float /*donut_ratio*/) {}
    virtual void on_plot_invalidated() {}

    virtual void paint(PaintContext& ctx,
                       Vec2 size,
                       const ChartData& data,
                       const ChartInteractiveState& state,
                       const Theme& theme,
                       StyleHost& host) = 0;
};

// =========================================================================
// 默认 WinUI 3 / Fluent 2 Chart 样式 (FluentChartStyle)
// 包含折线/波形 Catmull-Rom 离屏缓冲、柱状图、扇形/环形解析 SDF 离屏缓冲与弹簧动效
// =========================================================================
class FluentChartStyle : public IChartStyle {
public:
    FluentChartStyle() noexcept;
    ~FluentChartStyle() override = default;

    [[nodiscard]] std::unique_ptr<IChartStyle> clone() const override {
        return std::make_unique<FluentChartStyle>();
    }

    [[nodiscard]] Vec2 measure(const ChartData& data,
                               const BoxConstraints& constraints,
                               const Theme& theme) const override;

    void on_hover_exit(StyleHost& host) override;
    void on_data_will_change(const ChartData& old_data, const ChartData& new_data, bool animate) override;
    void on_series_will_change(const ChartData& old_data, bool animate) override;
    void on_slices_will_change(const ChartData& old_data, size_t new_count, bool animate) override;
    void on_type_or_ratio_changed(ChartType type, float donut_ratio) override;
    void on_plot_invalidated() override { m_plot_dirty = true; }

    void paint(PaintContext& ctx,
               Vec2 size,
               const ChartData& data,
               const ChartInteractiveState& state,
               const Theme& theme,
               StyleHost& host) override;

private:
    void paint_line_or_waveform(PaintContext& ctx, const Rect& bounds_rect, const Rect& plot,
                                const ChartData& data, const ChartInteractiveState& state,
                                const Theme& theme, StyleHost& host);
    void paint_bar(PaintContext& ctx, const Rect& bounds_rect, const Rect& plot,
                   const ChartData& data, const ChartInteractiveState& state,
                   const Theme& theme, StyleHost& host);
    void paint_pie_or_donut(PaintContext& ctx, const Rect& bounds_rect, const Rect& area,
                            const ChartData& data, const ChartInteractiveState& state,
                            const Theme& theme, StyleHost& host);
    void paint_legend(PaintContext& ctx, const Rect& area, const ChartData& data, const Theme& theme);
    void paint_tooltip_box(PaintContext& ctx, PointF anchor, const Rect& bounds_rect,
                           const std::vector<std::string>& lines, const Theme& theme);
    static std::string format_number(float v);
    bool step_springs();
    std::vector<ChartSeries> current_interpolated_series(const ChartData& data) const;
    std::vector<ChartSlice> current_interpolated_slices(const ChartData& data) const;

    std::vector<ChartSeries> m_from_series;
    std::vector<ChartSlice> m_from_slices;
    SpringSolver m_series_morph{1.0f, SpringConfig(240.0f, 31.0f)};
    SpringSolver m_slices_morph{1.0f, SpringConfig(220.0f, 30.0f)};
    SpringSolver m_donut_ratio_spring{0.0f, SpringConfig(220.0f, 30.0f)};
    bool m_donut_ratio_init{false};
    SpringSolver m_crosshair_x{0.0f, SpringConfig(260.0f, 34.0f)};
    bool m_crosshair_init{false};
    SpringSolver m_bar_band_x{0.0f, SpringConfig(260.0f, 34.0f)};
    bool m_bar_band_init{false};
    std::vector<SpringSolver> m_slice_pops;
    bool m_has_anim_tick{false};
    std::chrono::steady_clock::time_point m_last_anim_tick{};

    uint64_t m_plot_cache_key{0};
    uint32_t m_plot_buf_w{0};
    uint32_t m_plot_buf_h{0};
    uint32_t m_plot_buf_cap_w{0};
    uint32_t m_plot_buf_cap_h{0};
    float m_plot_buf_scale{0.0f};
    bool m_plot_buf_dark{false};
    uint32_t m_plot_rev{1};
    bool m_plot_dirty{true};
    std::vector<uint8_t> m_plot_rgba;
    // 实时流式 L1 画布增量滚动状态 (仅 memmove 左移 + 重绘最右侧 Δx 列)
    bool m_stream_snap_valid{false};
    int64_t m_stream_prev_px{0};
    float m_stream_prev_y_lo{0.0f};
    float m_stream_prev_y_hi{0.0f};
    size_t m_stream_prev_series_cnt{0};
    float m_stream_prev_vmin{0.0f};
    float m_stream_prev_vmax{1.0f};

    struct PieSliceCacheEntry {
        float start_ang{0.0f};
        float sweep{0.0f};
        float pop{0.0f};
        Color color{};
    };
    uint64_t m_pie_cache_key{0};
    uint32_t m_pie_cap_px{0};
    uint32_t m_pie_box_px{0};
    uint32_t m_pie_rev{1};
    float m_pie_buf_scale{0.0f};
    float m_pie_buf_radius{0.0f};
    float m_pie_buf_inner_r{0.0f};
    bool m_pie_buf_dark{false};
    bool m_pie_valid{false};
    std::vector<PieSliceCacheEntry> m_pie_cached_slices;
    std::vector<uint8_t> m_pie_rgba;
};

} // namespace ktui
