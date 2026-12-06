#pragma once

#include "../widget.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/pal/platform_types.hpp>
#include <limits>
#include <memory>
#include <string>

namespace ktui {

// Expander 数据模型 (Data Layer)
struct ExpanderData {
    std::string header;
    std::string subtitle;
    std::string svg_path;
    bool is_expanded{false};
    bool disabled{false};
};

// Expander 交互状态模型 (Data Layer)
struct ExpanderInteractiveState {
    bool is_hovered{false};
    bool is_pressed{false};
    bool is_focused{false};
    bool is_disabled{false};
    bool pointer_in_header{false};
    PointF pointer_local_pos{0.0f, 0.0f};
};

} // namespace ktui
