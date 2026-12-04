#pragma once

#include <ktui/pal/platform_types.hpp>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace ktui {

class RenderChart;

enum class ChartType : uint8_t {
    Line = 0,
    Waveform = 1,
    Bar = 2,
    Pie = 3,
    Donut = 4
};

struct ChartSeries {
    std::string name{};
    std::vector<float> values{};
    Color color{0.0f, 0.0f, 0.0f, -1.0f}; // alpha < 0 使用默认 Fluent 调色板
    float stroke_width{2.0f};
    bool fill_area{false};

    bool operator==(const ChartSeries&) const = default;
};

struct ChartSlice {
    std::string label{};
    float value{0.0f};
    Color color{0.0f, 0.0f, 0.0f, -1.0f}; // alpha < 0 使用默认 Fluent 调色板

    bool operator==(const ChartSlice&) const = default;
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
    float y_max{0.0f}; // y_max <= y_min 时自动计算数据范围
    float donut_ratio{0.56f};
    bool live{true};
    std::function<void(RenderChart&, float)> on_tick{nullptr};
};

} // namespace ktui
