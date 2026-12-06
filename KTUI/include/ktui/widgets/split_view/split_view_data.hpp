#pragma once

#include "../widget.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/pal/platform_types.hpp>
#include <memory>

namespace ktui {

// SplitView 交互状态模型 (Data Layer)
struct SplitViewInteractiveState {
    bool is_hovered{false};
    bool is_dragging{false};
    bool is_focused{false};
    bool is_disabled{false};
};

} // namespace ktui
