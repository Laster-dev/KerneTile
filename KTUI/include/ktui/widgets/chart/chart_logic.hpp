#pragma once

#include "chart_data.hpp"
#include "chart_style.hpp"
#include <ktui/animation/spring_curve.hpp>
#include <ktui/binding/binding.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <ktui/widgets/widget.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace ktui {

// ============================================================================
// 框架内置数据可视化图表渲染盒 (RenderChart)
// 支持折线图 (Line)、波形图 (Waveform)、柱形图 (Bar)、扇形图 (Pie) 与环形图 (Donut)
// 内置坐标网格、图例、悬停准星与数据提示胶囊
// ============================================================================
class RenderChart : public RenderBox {
public:
    RenderChart() noexcept;
    ~RenderChart() override = default;

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_data(const ChartData& data);
    void set_type(ChartType type);
    void set_series(std::vector<ChartSeries> series);
    void set_series_immediate(std::vector<ChartSeries> series);
    void set_slices(std::vector<ChartSlice> slices);
    void set_x_labels(std::vector<std::string> labels) {
        m_data.x_labels = std::move(labels);
        mark_needs_paint();
    }
    void set_title(std::string title) {
        if (m_data.title != title) {
            m_data.title = std::move(title);
            mark_needs_paint();
        }
    }
    void set_live(bool enabled) {
        if (m_data.live != enabled) {
            m_data.live = enabled;
            m_has_live_tick = false;
            mark_needs_paint();
        }
    }
    void set_show_grid(bool show) {
        if (m_data.show_grid != show) {
            m_data.show_grid = show;
            m_plot_dirty = true;
            mark_needs_paint();
        }
    }
    void set_show_points(bool show) {
        if (m_data.show_points != show) {
            m_data.show_points = show;
            m_plot_dirty = true;
            mark_needs_paint();
        }
    }
    void set_donut_ratio(float ratio) {
        const float clamped = std::clamp(ratio, 0.25f, 0.80f);
        if (std::abs(m_data.donut_ratio - clamped) > 0.001f) {
            m_data.donut_ratio = clamped;
            if (m_data.type == ChartType::Donut) {
                if (!m_donut_ratio_init) {
                    m_donut_ratio_spring.reset(clamped);
                    m_donut_ratio_init = true;
                } else {
                    m_donut_ratio_spring.rebind(m_donut_ratio_spring.value(), m_donut_ratio_spring.velocity(), clamped);
                    m_has_anim_tick = false;
                }
                mark_needs_paint();
            }
        }
    }
    void set_y_range(float min_val, float max_val) {
        if (std::abs(m_data.y_min - min_val) > 0.001f || std::abs(m_data.y_max - max_val) > 0.001f) {
            m_data.y_min = min_val;
            m_data.y_max = max_val;
            m_plot_dirty = true;
            mark_needs_paint();
        }
    }
    // 实时流式追加单个采样点（滚动窗口，零形变延迟，适合示波器/实时帧率）
    void push_stream_sample(size_t series_idx, float value, size_t max_points = 96);
    // 设置流式滚动亚像素相位 [0, 1)，让波形在每一渲染帧按亚像素连续平滑左移
    void set_stream_scroll_phase(float phase) {
        const float clamped = std::clamp(phase, 0.0f, 1.0f);
        if (!m_stream_scroll_active || std::abs(m_stream_scroll_phase - clamped) > 0.0002f) {
            m_stream_scroll_active = true;
            m_stream_scroll_phase = clamped;
            m_plot_dirty = true;
            mark_needs_paint();
        }
    }

    void perform_layout() override;
    void paint(PaintContext& ctx) override;

private:
    void paint_line_or_waveform(PaintContext& ctx, const Rect& plot, const Theme& theme);
    void paint_bar(PaintContext& ctx, const Rect& plot, const Theme& theme);
    void paint_pie_or_donut(PaintContext& ctx, const Rect& area, const Theme& theme);
    void paint_legend(PaintContext& ctx, const Rect& area, const Theme& theme);
    void paint_tooltip_box(PaintContext& ctx, PointF anchor, const Rect& bounds_rect,
                           const std::vector<std::string>& lines, const Theme& theme);
    static std::string format_number(float v);
    bool step_springs();
    std::vector<ChartSeries> current_interpolated_series() const;
    std::vector<ChartSlice> current_interpolated_slices() const;
    void begin_series_transition();
    void begin_slices_transition();

    ChartData m_data;
    bool m_has_initialized{false};
    std::vector<ChartSeries> m_from_series;
    std::vector<ChartSlice> m_from_slices;
    SpringSolver m_series_morph{1.0f, SpringConfig(240.0f, 31.0f)};
    SpringSolver m_slices_morph{1.0f, SpringConfig(220.0f, 30.0f)};
    SpringSolver m_donut_ratio_spring{0.0f, SpringConfig(220.0f, 30.0f)};
    bool m_donut_ratio_init{false};
    bool m_hovered{false};
    PointF m_hover_pos{0.0f, 0.0f};
    SpringSolver m_crosshair_x{0.0f, SpringConfig(260.0f, 34.0f)};
    bool m_crosshair_init{false};
    SpringSolver m_bar_band_x{0.0f, SpringConfig(260.0f, 34.0f)};
    bool m_bar_band_init{false};
    std::vector<SpringSolver> m_slice_pops;
    bool m_has_anim_tick{false};
    std::chrono::steady_clock::time_point m_last_anim_tick{};
    bool m_has_live_tick{false};
    std::chrono::steady_clock::time_point m_last_live_tick{};
    bool m_stream_scroll_active{false};
    float m_stream_scroll_phase{0.0f};
    // 波形/折线独立 RGBA8 离屏绘图区缓冲（原地 draw_image 覆写，零 R8 图集溢出频闪）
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

    // 扇形/环形图独立 RGBA8 离屏缓冲（解析扇环 SDF 合成 + draw_image 原地覆写，彻底消除切换/形变时 R8 图集溢出频闪）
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

struct ChartProps {
    ChartType type{ChartType::Line};
    std::string title{};
    std::vector<std::string> x_labels{};
    std::vector<ChartSeries> series{};
    std::vector<ChartSlice> slices{};
    float width{-1.0f};
    float height{240.0f};
    bool show_grid{true};
    bool show_legend{true};
    bool show_tooltip{true};
    bool show_points{false};
    float y_min{0.0f};
    float y_max{0.0f};
    float donut_ratio{0.56f};
    bool live{true};
    std::function<void(RenderChart&, float)> on_tick{nullptr};
};

// SwiftUI / Flutter 风格流式链式图表控件 (Chart)
class Chart : public FluentMixin<Chart, RenderChart> {
public:
    Chart() = default;
    explicit Chart(ChartType type) noexcept { m_props.type = type; }
    explicit Chart(std::string title) { m_props.title = std::move(title); }

    KTUI_FLUENT_PROP_NOEXCEPT(Chart, m_props.type, type, ChartType)
    KTUI_FLUENT_PROP(Chart, m_props.title, title, std::string)
    KTUI_FLUENT_PROP(Chart, m_props.x_labels, x_labels, std::vector<std::string>)
    KTUI_FLUENT_PROP(Chart, m_props.series, series, std::vector<ChartSeries>)
    KTUI_FLUENT_PROP(Chart, m_props.slices, slices, std::vector<ChartSlice>)
    KTUI_FLUENT_PROP_NOEXCEPT(Chart, m_props.width, width, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Chart, m_props.height, height, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Chart, m_props.show_grid, show_grid, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Chart, m_props.show_legend, show_legend, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Chart, m_props.show_tooltip, show_tooltip, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Chart, m_props.show_points, show_points, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Chart, m_props.y_min, y_min, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Chart, m_props.y_max, y_max, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Chart, m_props.donut_ratio, donut_ratio, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Chart, m_props.live, live, bool)
    KTUI_FLUENT_PROP(Chart, m_props.on_tick, on_tick, std::function<void(RenderChart&, float)>)

    Chart& size(float w, float h) & noexcept { m_props.width = w; m_props.height = h; return *this; }
    Chart&& size(float w, float h) && noexcept { m_props.width = w; m_props.height = h; return std::move(*this); }

    Chart& y_range(float min_val, float max_val) & noexcept {
        m_props.y_min = min_val;
        m_props.y_max = max_val;
        return *this;
    }
    Chart&& y_range(float min_val, float max_val) && noexcept {
        m_props.y_min = min_val;
        m_props.y_max = max_val;
        return std::move(*this);
    }

    Chart& x_labels(std::initializer_list<std::string> list) & {
        m_props.x_labels.assign(list.begin(), list.end());
        return *this;
    }
    Chart&& x_labels(std::initializer_list<std::string> list) && {
        m_props.x_labels.assign(list.begin(), list.end());
        return std::move(*this);
    }

    Chart& series(std::initializer_list<ChartSeries> list) & {
        m_props.series.assign(list.begin(), list.end());
        return *this;
    }
    Chart&& series(std::initializer_list<ChartSeries> list) && {
        m_props.series.assign(list.begin(), list.end());
        return std::move(*this);
    }

    Chart& slices(std::initializer_list<ChartSlice> list) & {
        m_props.slices.assign(list.begin(), list.end());
        return *this;
    }
    Chart&& slices(std::initializer_list<ChartSlice> list) && {
        m_props.slices.assign(list.begin(), list.end());
        return std::move(*this);
    }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    ChartProps m_props;
};

class ChartWidget : public Widget {
public:
    explicit ChartWidget(const ChartProps& desc) : m_desc(desc) {}
    explicit ChartWidget(ChartProps&& desc) noexcept : m_desc(std::move(desc)) {}

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderChart>();
        apply(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto c = std::static_pointer_cast<RenderChart>(node)) {
            apply(c);
        }
        apply_bindings(node);
    }

private:
    void apply(const std::shared_ptr<RenderChart>& node) const {
        ChartData d{};
        d.type = m_desc.type;
        d.title = m_desc.title;
        d.x_labels = m_desc.x_labels;
        d.series = m_desc.series;
        d.slices = m_desc.slices;
        d.width = m_desc.width;
        d.height = m_desc.height;
        d.show_grid = m_desc.show_grid;
        d.show_legend = m_desc.show_legend;
        d.show_tooltip = m_desc.show_tooltip;
        d.show_points = m_desc.show_points;
        d.y_min = m_desc.y_min;
        d.y_max = m_desc.y_max;
        d.donut_ratio = m_desc.donut_ratio;
        d.live = m_desc.live;
        d.on_tick = m_desc.on_tick;
        node->set_data(d);
    }

    ChartProps m_desc;
};

inline Chart::operator WidgetPtr() const& {
    return finalize_widget(make_widget<ChartWidget>(m_props));
}
inline Chart::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<ChartWidget>(std::move(m_props)));
}

} // namespace ktui
