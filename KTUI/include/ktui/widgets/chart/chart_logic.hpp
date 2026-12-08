#pragma once

#include "chart_data.hpp"
#include "chart_style.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <ktui/widgets/widget.hpp>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <type_traits>

namespace ktui {

// ============================================================================
// 框架内置数据可视化图表渲染盒 (RenderChart - Pure Logic Layer)
// ============================================================================
class RenderChart : public RenderBox, public StyleHost {
public:
    RenderChart() noexcept;
    ~RenderChart() override = default;

    // StyleHost 接口实现
    void request_paint() override { mark_needs_paint(); }
    void request_layout() override { mark_needs_layout(); }

    void set_style(std::unique_ptr<IChartStyle> style) {
        m_style = style ? std::move(style) : StyleRegistry::create<IChartStyle, FluentChartStyle>();
        if (m_style) {
            m_style->on_type_or_ratio_changed(m_data.type, m_data.donut_ratio);
            m_style->on_plot_invalidated();
        }
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] IChartStyle* style() const noexcept { return m_style.get(); }
    [[nodiscard]] const ChartData& data() const noexcept { return m_data; }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_data(const ChartData& data);
    void set_type(ChartType type);
    void set_series(std::vector<ChartSeries> series);
    void set_series_immediate(std::vector<ChartSeries> series);
    void set_slices(std::vector<ChartSlice> slices);
    void set_x_labels(std::vector<std::string> labels) {
        m_data.x_labels = std::move(labels);
        if (m_style) m_style->on_plot_invalidated();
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
            if (m_style) m_style->on_plot_invalidated();
            mark_needs_paint();
        }
    }
    void set_show_points(bool show) {
        if (m_data.show_points != show) {
            m_data.show_points = show;
            if (m_style) m_style->on_plot_invalidated();
            mark_needs_paint();
        }
    }
    void set_donut_ratio(float ratio) {
        const float clamped = std::clamp(ratio, 0.25f, 0.80f);
        if (std::abs(m_data.donut_ratio - clamped) > 0.001f) {
            m_data.donut_ratio = clamped;
            if (m_data.type == ChartType::Donut) {
                if (m_style) m_style->on_type_or_ratio_changed(m_data.type, clamped);
                mark_needs_paint();
            }
        }
    }
    void set_y_range(float min_val, float max_val) {
        if (std::abs(m_data.y_min - min_val) > 0.001f || std::abs(m_data.y_max - max_val) > 0.001f) {
            m_data.y_min = min_val;
            m_data.y_max = max_val;
            if (m_style) m_style->on_plot_invalidated();
            mark_needs_paint();
        }
    }
    void push_stream_sample(size_t series_idx, float value, size_t max_points = 96);
    void set_stream_scroll_phase(float phase) {
        const float clamped = std::clamp(phase, 0.0f, 1.0f);
        if (!m_stream_scroll_active || std::abs(m_stream_scroll_phase - clamped) > 0.0001f) {
            m_stream_scroll_active = true;
            m_stream_scroll_phase = clamped;
            mark_needs_paint();
        }
    }
    void set_interactive_zoom(bool enabled) {
        if (m_data.interactive_zoom != enabled) {
            m_data.interactive_zoom = enabled;
            if (!enabled) {
                reset_zoom();
            }
        }
    }
    void reset_zoom() {
        if (m_view_x_min != 0.0f || m_view_x_max != 1.0f) {
            m_view_x_min = 0.0f;
            m_view_x_max = 1.0f;
            if (m_style) m_style->on_plot_invalidated();
            mark_needs_paint();
        }
    }

    void perform_layout() override;
    void paint(PaintContext& ctx) override;
    bool try_direct_cpu_repaint(
        uint8_t* dst_bgra, uint32_t fb_w, uint32_t fb_h,
        float render_scale,
        const Rect& screen_plot_px,
        const Rect& clip_px,
        uint32_t& out_dirty_x, uint32_t& out_dirty_y,
        uint32_t& out_dirty_w, uint32_t& out_dirty_h) override;

private:
    ChartData m_data;
    bool m_has_initialized{false};
    bool m_hovered{false};
    PointF m_hover_pos{0.0f, 0.0f};
    bool m_has_live_tick{false};
    std::chrono::steady_clock::time_point m_last_live_tick{};
    bool m_stream_scroll_active{false};
    float m_stream_scroll_phase{0.0f};
    uint64_t m_stream_seq{0};
    float m_view_x_min{0.0f};
    float m_view_x_max{1.0f};
    bool m_panning{false};
    float m_pan_start_x{0.0f};
    float m_pan_start_vmin{0.0f};
    float m_pan_start_vmax{1.0f};
    std::unique_ptr<IChartStyle> m_style;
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
    bool compact{false};
    bool interactive_zoom{false};
    float corner_radius{-1.0f};
    float title_font_size{-1.0f};
    std::function<void(RenderChart&, float)> on_tick{nullptr};
    std::function<std::unique_ptr<IChartStyle>()> style_factory;
    uintptr_t style_tag{0};
};

// SwiftUI / Flutter 风格流式链式图表控件 (Chart)
class Chart : public FluentMixin<Chart, RenderChart> {
public:
    Chart() = default;
    explicit Chart(ChartType type) noexcept { m_props.type = type; }
    explicit Chart(std::string title) { m_props.title = std::move(title); }

    KTUI_FLUENT_PROP_NOEXCEPT(Chart, m_props.type, type, ChartType) ///< 图表类型或控件子类型枚举
    KTUI_FLUENT_PROP(Chart, m_props.title, title, std::string) ///< 主标题文案
    KTUI_FLUENT_PROP(Chart, m_props.x_labels, x_labels, std::vector<std::string>) ///< 图表 X 轴分类刻度标签列表
    KTUI_FLUENT_PROP(Chart, m_props.series, series, std::vector<ChartSeries>) ///< 折线图/柱状图的数据序列集合
    KTUI_FLUENT_PROP(Chart, m_props.slices, slices, std::vector<ChartSlice>) ///< 饼图/环形图扇区数据列表
    KTUI_FLUENT_PROP_NOEXCEPT(Chart, m_props.width, width, float) ///< 显式宽度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Chart, m_props.height, height, float) ///< 显式高度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Chart, m_props.show_grid, show_grid, bool) ///< 是否在图表背景绘制参考网格线
    KTUI_FLUENT_PROP_NOEXCEPT(Chart, m_props.show_legend, show_legend, bool) ///< 是否显示图表图例
    KTUI_FLUENT_PROP_NOEXCEPT(Chart, m_props.show_tooltip, show_tooltip, bool) ///< 鼠标悬停图表数据点时是否显示数值气泡
    KTUI_FLUENT_PROP_NOEXCEPT(Chart, m_props.show_points, show_points, bool) ///< 折线图是否在数据点处绘制圆点标记
    KTUI_FLUENT_PROP_NOEXCEPT(Chart, m_props.y_min, y_min, float) ///< 图表 Y 轴手动下限
    KTUI_FLUENT_PROP_NOEXCEPT(Chart, m_props.y_max, y_max, float) ///< 图表 Y 轴手动上限
    KTUI_FLUENT_PROP_NOEXCEPT(Chart, m_props.donut_ratio, donut_ratio, float) ///< 环形图内径镂空比例（0.0 ~ 1.0）
    KTUI_FLUENT_PROP_NOEXCEPT(Chart, m_props.live, live, bool) ///< 是否启用实时波形连续滚动刷新
    KTUI_FLUENT_PROP_NOEXCEPT(Chart, m_props.compact, compact, bool) ///< 紧凑缩略图模式（去边距/坐标轴/标题，满框绘制）
    KTUI_FLUENT_PROP_NOEXCEPT(Chart, m_props.interactive_zoom, interactive_zoom, bool) ///< 是否启用滚轮缩放与拖拽平移视口
    KTUI_FLUENT_PROP_NOEXCEPT(Chart, m_props.corner_radius, corner_radius, float) ///< 显式圆角半径（<0 使用样式默认值）
    KTUI_FLUENT_PROP_NOEXCEPT(Chart, m_props.title_font_size, title_font_size, float) ///< 显式标题字号（<0 使用默认值 13.5）
    KTUI_FLUENT_PROP(Chart, m_props.on_tick, on_tick, std::function<void(RenderChart&, float)>) ///< 实时图表每帧采样更新回调

    Chart& size(float w, float h) & noexcept { m_props.width = w; m_props.height = h; return *this; } ///< 同时设置控件宽高或预设尺寸规格
    Chart&& size(float w, float h) && noexcept { m_props.width = w; m_props.height = h; return std::move(*this); }

    Chart& y_range(float min_val, float max_val) & noexcept { ///< 设置图表 Y 轴显示上下限
        m_props.y_min = min_val;
        m_props.y_max = max_val;
        return *this;
    }
    Chart&& y_range(float min_val, float max_val) && noexcept {
        m_props.y_min = min_val;
        m_props.y_max = max_val;
        return std::move(*this);
    }

    Chart& x_labels(std::initializer_list<std::string> list) & { ///< 设置图表 X 轴刻度标签
        m_props.x_labels.assign(list.begin(), list.end());
        return *this;
    }
    Chart&& x_labels(std::initializer_list<std::string> list) && {
        m_props.x_labels.assign(list.begin(), list.end());
        return std::move(*this);
    }

    Chart& series(std::initializer_list<ChartSeries> list) & { ///< 设置图表数据序列集合
        m_props.series.assign(list.begin(), list.end());
        return *this;
    }
    Chart&& series(std::initializer_list<ChartSeries> list) && {
        m_props.series.assign(list.begin(), list.end());
        return std::move(*this);
    }

    Chart& slices(std::initializer_list<ChartSlice> list) & { ///< 设置饼图/环形图扇区数据
        m_props.slices.assign(list.begin(), list.end());
        return *this;
    }
    Chart&& slices(std::initializer_list<ChartSlice> list) && {
        m_props.slices.assign(list.begin(), list.end());
        return std::move(*this);
    }

    // 方式 1: 按样式类型直接替换 (例如 Chart().style<CustomChartStyle>())
    template<typename StyleT>
        requires std::derived_from<StyleT, IChartStyle>
    Chart& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<IChartStyle> {
            return std::make_unique<StyleT>();
        };
        m_props.style_tag = style_type_tag<StyleT>();
        return *this;
    }

    template<typename StyleT>
        requires std::derived_from<StyleT, IChartStyle>
    Chart&& style() && {
        return std::move(style<StyleT>());
    }

    // 方式 2: 传入带参数的自定义样式原型对象
    template<typename StyleT>
        requires std::derived_from<std::decay_t<StyleT>, IChartStyle>
    Chart& style(StyleT&& proto) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        auto shared_proto = std::make_shared<std::decay_t<StyleT>>(std::forward<StyleT>(proto));
        m_props.style_factory = [shared_proto]() -> std::unique_ptr<IChartStyle> {
            return shared_proto->clone();
        };
        m_props.style_tag = next_instance_style_tag();
        return *this;
    }

    template<typename StyleT>
        requires std::derived_from<std::decay_t<StyleT>, IChartStyle>
    Chart&& style(StyleT&& proto) && {
        return std::move(style(std::forward<StyleT>(proto)));
    }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    template<typename T>
    static uintptr_t style_type_tag() noexcept {
        static const char s_anchor = 0;
        return reinterpret_cast<uintptr_t>(&s_anchor);
    }

    static uintptr_t next_instance_style_tag() noexcept {
        static std::atomic<uintptr_t> s_counter{1};
        return (s_counter.fetch_add(1, std::memory_order_relaxed) << 1) | 1u;
    }

    ChartProps m_props;
};

class ChartWidget : public Widget {
public:
    explicit ChartWidget(const ChartProps& desc) : m_desc(desc) {}
    explicit ChartWidget(ChartProps&& desc) noexcept : m_desc(std::move(desc)) {}

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderChart>();
        apply_style_to_node(node);
        apply(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto c = std::static_pointer_cast<RenderChart>(node)) {
            apply_style_to_node(c);
            apply(c);
        }
        apply_bindings(node);
    }

private:
    void apply_style_to_node(const std::shared_ptr<RenderChart>& node) {
        if (m_desc.style_factory && m_desc.style_tag != m_applied_style_tag) {
            node->set_style(m_desc.style_factory());
            m_applied_style_tag = m_desc.style_tag;
        }
    }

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
        d.compact = m_desc.compact;
        d.interactive_zoom = m_desc.interactive_zoom;
        d.corner_radius = m_desc.corner_radius;
        d.title_font_size = m_desc.title_font_size;
        d.on_tick = m_desc.on_tick;
        node->set_data(d);
    }

    ChartProps m_desc;
    uintptr_t m_applied_style_tag{0};
};

inline Chart::operator WidgetPtr() const& {
    return finalize_widget(make_widget<ChartWidget>(m_props));
}
inline Chart::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<ChartWidget>(std::move(m_props)));
}

} // namespace ktui
