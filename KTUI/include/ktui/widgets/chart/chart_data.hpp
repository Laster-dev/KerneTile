#pragma once

#include <ktui/pal/platform_types.hpp>
#include <ktui/widgets/widget.hpp>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <string>
#include <vector>

namespace ktui {

class RenderChart;

enum class ChartType : uint8_t {
    Line = 0, ///< 折线图
    Waveform = 1, ///< 实时波形图
    Bar = 2, ///< 柱状图
    Pie = 3, ///< 饼图
    Donut = 4, ///< 环形图
    Scatter = 5, ///< 散点图
    Step = 6 ///< 阶梯图
};

enum class ChartSeriesKind : uint8_t {
    Auto = 0, ///< 跟随图表主 ChartType
    Line = 1, ///< 折线图层
    Area = 2, ///< 面积折线图层
    Bar = 3, ///< 柱状图层
    Scatter = 4, ///< 散点图层
    Step = 5, ///< 阶梯图层
    ReferenceLine = 6 ///< 水平参考警戒线
};

class ChartSeries {
public:
    ChartSeries() = default;
    explicit ChartSeries(std::string name) { m_props.name = std::move(name); }
    ChartSeries(std::string name, std::vector<float> values) {
        m_props.name = std::move(name);
        m_props.values = std::move(values);
    }

    KTUI_FLUENT_PROP(ChartSeries, m_props.name, name, std::string)
    KTUI_FLUENT_PROP(ChartSeries, m_props.values, values, std::vector<float>)
    KTUI_FLUENT_PROP_NOEXCEPT(ChartSeries, m_props.color, color, Color) ///< 前景色 / 文本或分割线颜色
    KTUI_FLUENT_PROP_NOEXCEPT(ChartSeries, m_props.stroke_width, stroke_width, float) ///< SVG 路径或环形弧线描边宽度
    KTUI_FLUENT_PROP_NOEXCEPT(ChartSeries, m_props.fill_area, fill_area, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(ChartSeries, m_props.dashed, dashed, bool) ///< 是否采用虚线绘制（如任务管理器读取/写入、接收/发送区分）
    KTUI_FLUENT_PROP_NOEXCEPT(ChartSeries, m_props.dash_length, dash_length, float)
    KTUI_FLUENT_PROP_NOEXCEPT(ChartSeries, m_props.dash_gap, dash_gap, float)
    KTUI_FLUENT_PROP_NOEXCEPT(ChartSeries, m_props.kind, kind, ChartSeriesKind) ///< 图层类型 (支持单图多图层自由叠加)

    ChartSeries& values(std::initializer_list<float> list) & {
        m_props.values.assign(list.begin(), list.end());
        return *this;
    }
    ChartSeries&& values(std::initializer_list<float> list) && {
        m_props.values.assign(list.begin(), list.end());
        return std::move(*this);
    }

    [[nodiscard]] const std::string& name() const noexcept { return m_props.name; }
    [[nodiscard]] std::vector<float>& values() noexcept { return m_props.values; }
    [[nodiscard]] const std::vector<float>& values() const noexcept { return m_props.values; }
    [[nodiscard]] Color color() const noexcept { return m_props.color; }
    [[nodiscard]] float stroke_width() const noexcept { return m_props.stroke_width; }
    [[nodiscard]] bool fill_area() const noexcept { return m_props.fill_area; }
    [[nodiscard]] bool dashed() const noexcept { return m_props.dashed; }
    [[nodiscard]] float dash_length() const noexcept { return m_props.dash_length; }
    [[nodiscard]] float dash_gap() const noexcept { return m_props.dash_gap; }
    [[nodiscard]] ChartSeriesKind kind() const noexcept { return m_props.kind; }

    bool operator==(const ChartSeries&) const = default;

private:
    struct Props {
        std::string name{};
        std::vector<float> values{};
        Color color{0.0f, 0.0f, 0.0f, -1.0f};
        float stroke_width{2.0f};
        bool fill_area{false};
        bool dashed{false};
        float dash_length{5.0f};
        float dash_gap{4.0f};
        ChartSeriesKind kind{ChartSeriesKind::Auto};

        bool operator==(const Props&) const = default;
    } m_props;
};

class ChartSlice {
public:
    ChartSlice() = default;
    ChartSlice(std::string label, float value) {
        m_props.label = std::move(label);
        m_props.value = value;
    }

    KTUI_FLUENT_PROP(ChartSlice, m_props.label, label, std::string) ///< 旁侧说明标签文本
    KTUI_FLUENT_PROP_NOEXCEPT(ChartSlice, m_props.value, value, float) ///< 当前数值或单选项对应的整数值
    KTUI_FLUENT_PROP_NOEXCEPT(ChartSlice, m_props.color, color, Color) ///< 前景色 / 文本或分割线颜色

    [[nodiscard]] const std::string& label() const noexcept { return m_props.label; }
    [[nodiscard]] float value() const noexcept { return m_props.value; }
    [[nodiscard]] Color color() const noexcept { return m_props.color; }

    bool operator==(const ChartSlice&) const = default;

private:
    struct Props {
        std::string label{};
        float value{0.0f};
        Color color{0.0f, 0.0f, 0.0f, -1.0f};

        bool operator==(const Props&) const = default;
    } m_props;
};

struct ChartData {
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
};

} // namespace ktui
