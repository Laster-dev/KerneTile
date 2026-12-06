#pragma once

#include <ktui/binding/binding.hpp>
#include <ktui/pal/platform_types.hpp>
#include <ktui/widgets/widget.hpp>
#include <memory>
#include <string>

namespace ktui {

// Svg 数据层契约 (Data Layer)
struct SvgData {
    std::string src;
    std::string xml;
    std::string path;
    float viewbox{24.0f};
    float stroke_width{0.0f};
    bool fill{true};
    bool preserve_color{false};
    float width{20.0f};
    float height{20.0f};
    Color tint{0.0f, 0.0f, 0.0f, -1.0f}; // 默认自动跟随当前主题文字色
    float rotation{0.0f};
};

// Svg 交互状态模型 (Data Layer)
struct SvgInteractiveState {
    bool is_hovered{false};
    bool is_pressed{false};
    bool is_focused{false};
    bool is_disabled{false};
};

} // namespace ktui
