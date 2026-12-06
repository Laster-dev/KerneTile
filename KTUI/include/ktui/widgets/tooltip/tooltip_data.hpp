#pragma once

#include "../widget.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/pal/platform_types.hpp>
#include <memory>
#include <string>

namespace ktui {

// Tooltip 数据层契约 (Data Layer)
struct TooltipData {
    std::string text;
};

// Tooltip 交互状态模型 (Data Layer)
struct TooltipInteractiveState {
    bool is_hovered{false};
    bool is_pressed{false};
    bool is_focused{false};
    bool is_disabled{false};
};

} // namespace ktui
